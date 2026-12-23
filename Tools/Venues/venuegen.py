"""venuegen: a tiny stdlib-only writer for MitchEngine scene format v2 (.lvl), used to generate
venue scenes (Assets/Venues/<Id>/). Output is deterministic: GUIDs derive from a seed and the
entity's creation order, and JSON is dumped with a fixed layout, so rerunning a generator gives
byte-identical files.

Conventions (see Game/Source/Components/Venue/VenueMarkers.h):
  metres; +x is the crowd's right, +y up, +z from the crowd toward the band and back wall.
  Transform "Rotation" is Euler DEGREES (x, y, z); glm applies them as Rz * Ry * Rx, so a
  yaw+pitch pair is "pitch first, then yaw", which is what look_at() produces.
  A camera, Light or VenueCameraSpot looks along local +Z; positive X rotation pitches DOWN.
  A VenueSpot (performer) faces local -Z; a VenueCrowdArea faces local +Z.
  The engine's primitive cube is 2 m on each side (half extent 1), so box() takes metres and
  halves them into Transform.Scale.
"""
import hashlib
import json
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import content_paths  # noqa: E402


def _r(v):
    """Round floats so the file doesn't carry 0.30000000000000004 noise."""
    return round(float(v), 4) + 0.0


def vec(v):
    return [_r(x) for x in v]


def look_rotation(eye, target):
    """Euler degrees [pitch, yaw, 0] that make local +Z point from eye to target."""
    dx, dy, dz = (target[i] - eye[i] for i in range(3))
    horiz = math.hypot(dx, dz)
    yaw = math.degrees(math.atan2(dx, dz))
    pitch = math.degrees(math.atan2(-dy, horiz))  # positive = look down
    return [pitch, yaw, 0.0]


def yaw_rotation(deg):
    return [0.0, deg, 0.0]


class Entity:
    def __init__(self, scene, name, parent, guid):
        self.scene = scene
        self.name = name
        self.parent = parent
        self.guid = guid
        self.components = []
        self.prefab_parts = []
        self.prefab_link = None

    def add(self, comp):
        self.components.append(comp)
        return self

    def to_json(self):
        d = {"GUID": self.guid, "Name": self.name, "DestroyOnLoad": True}
        if self.parent is not None:
            d["Parent"] = self.parent.guid
        if self.prefab_link:
            d["Prefab"] = self.prefab_link
        d["Components"] = self.components
        return d


class Scene:
    def __init__(self, seed):
        self.seed = seed
        self.entities = []
        self._guids = set()

    # ---- entities --------------------------------------------------------------------------
    def _guid(self, name):
        n = 0
        while True:
            h = hashlib.sha1(f"{self.seed}:{len(self.entities)}:{name}:{n}".encode()).hexdigest()[:16]
            # Keep the top bit clear so a signed 64-bit read never goes negative.
            h = format(int(h, 16) & 0x7FFFFFFFFFFFFFFF, "016x")
            if h not in self._guids and h != "0" * 16:
                self._guids.add(h)
                return h
            n += 1

    def entity(self, name, parent=None, pos=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1)):
        e = Entity(self, name, parent, self._guid(name))
        e.add(transform(pos, rot, scale))
        self.entities.append(e)
        return e

    def group(self, name, parent=None, pos=(0, 0, 0)):
        """An empty named parent so the hierarchy is navigable in Havana."""
        return self.entity(name, parent, pos)

    def prop_prefab(self, asset, parent, pos, rot=None):
        """Place a single-root v2 prop with local transforms. Sequence targets must
        belong to the prefab. Other entity-reference fields are not supported.
        rot: the instance's Euler degrees (None keeps the prefab root's)."""
        with open(content_paths.physical(asset)) as f:
            source = json.load(f)["Entities"]
        root, *parts = source
        instance = self.entity(root["Name"], parent)
        instance.components = root["Components"]
        transform = next(c for c in instance.components if c["Type"] == "Transform")
        transform["Position"] = vec(pos)
        if rot is not None:
            transform["Rotation"] = vec(rot)
        instance.prefab_link = {"Asset": asset, "Source": root["GUID"]}
        ids = {root["GUID"]: instance.guid}
        for part in parts:
            guid = part["GUID"]
            # Key by source identity so editing a prefab keeps the surrounding room's IDs stable.
            ids[guid] = hashlib.sha1(f"{instance.guid}:{guid}".encode()).hexdigest()[:16]
        # A looping clip usually targets a child that follows it in source order.
        for entity in source:
            for component in entity["Components"]:
                if component["Type"] == "Sequence":
                    for binding in component.get("Bindings", []):
                        binding["Target"] = ids[binding["Target"]]
        for part in parts:
            guid = part["GUID"]
            instance.prefab_parts.append(dict(part, GUID=ids[guid], Parent=ids[part["Parent"]],
                                              Prefab={"Asset": asset, "Source": guid}))
        return instance

    # ---- geometry --------------------------------------------------------------------------
    def box(self, name, parent, pos, size, color, rot=(0, 0, 0), rough=0.9, metallic=0.0,
            emissive=None, emissive_intensity=1.0, shadows=True, shape="Cube"):
        """A coloured primitive (shape Cube | Sphere | Cylinder | Capsule | Plane; all are 2 m across
        at scale 1, so the size is the full extent in metres). pos is the CENTRE."""
        e = self.entity(name, parent, pos, rot, [s / 2.0 for s in size])
        mat = {"Type": "StandardMaterial", "DiffuseColor": vec(color), "Metallic": _r(metallic),
               "Roughness": _r(rough)}
        if emissive is not None:
            mat["EmissiveColor"] = vec(emissive)
            mat["EmissiveIntensity"] = _r(emissive_intensity)
        e.add({"Type": "Mesh", "MeshType": shape, "CastShadows": shadows, "Material": mat})
        return e

    def slab(self, name, parent, x0, x1, y0, y1, z0, z1, color, **kw):
        """A box from min/max corners (handy for floors and walls)."""
        return self.box(name, parent, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2),
                        (x1 - x0, y1 - y0, z1 - z0), color, **kw)

    def prop(self, name, parent, model, pos, yaw=0.0, scale=1.0):
        """A model prop by project-relative path (e.g. Assets/Models/Venue/Keg.obj). The Model
        component builds its own Mesh children from the file and its .mtl."""
        e = self.entity(name, parent, pos, yaw_rotation(yaw), (scale, scale, scale))
        e.add({"Type": "Model", "ModelPath": model})
        return e

    # ---- lights ----------------------------------------------------------------------------
    def light(self, name, parent, pos, kind="Point", color=(1, 1, 1), intensity=1.0, range_=10.0,
              rot=(0, 0, 0), inner=20.0, outer=30.0, shadows=False, show=None, group=0, fog=1.0):
        """An engine Light. show = None for a plain light, or a VenueShowLight role name.
        intensity is the engine's (a point or spot falls off as intensity / d^2: a few hundred
        lights a band from 3-4 m); for a cued light it is its level at full. fog: how strongly it
        shows in the volumetric haze (Light::VolumetricMultiplier); 0 leaves it out of the haze,
        which the fog pass then skips entirely (small practicals)."""
        e = self.entity(name, parent, pos, rot)
        comp = {"Type": "Light", "LightType": kind, "Color": vec(color), "Intensity": _r(intensity),
                "Range": _r(range_)}
        if kind == "Spot":
            comp["InnerConeAngle"] = _r(inner)
            comp["OuterConeAngle"] = _r(outer)
        if kind == "Directional":
            comp["DirectionalSource"] = "Manual"
        if shadows:
            comp["CastShadows"] = True
        if fog != 1.0:
            comp["VolumetricMultiplier"] = _r(fog)
        e.add(comp)
        if show is not None:
            e.add({"Type": "VenueShowLight", "Kind": show, "Group": int(group)})
        return e

    # ---- markers ---------------------------------------------------------------------------
    def info(self, parent, name, author, outdoor=False, room_back=-1000.0, room_ceiling=1000.0,
             half_width=30.0, desk_z=-22.0, build_stage=False, build_set=False, build_rig=False,
             build_fx=False, entity_name="VenueInfo", ambient=(0.0, 0.0, 0.0),
             fog_color=(0.01, 0.01, 0.015), haze=1.0, sky_time=22.0, moon=1.0, clouds=0.25,
             haze_froxels=False, footage="Broadcast", ride=0.0, ride_until="",
             keep_red=0.0, keep_blue=0.0, keep_warmth=0.0, lights_from="", lights_until="", quiet_look=True,
             exposure=0.0, picture="Film", fog_start=None, fog_max_opacity=None,
             wind_direction=(0, 0, -1), wind_speed=0.0, wind_gust=0.0, wind_from="", wind_until=""):
        """The room and its look. ambient: indoors, the colour behind everything (it also lights
        the room a little). fog_color: the light the haze scatters. haze: its thickness, the
        venue's fog density (a multiplier on the show haze's; 1 the usual). fog_start gives
        metres of clear air and fog_max_opacity caps the fraction obscured by haze.
        exposure: stops added to
        every shot here (0 as the built-in rooms; -1 half as bright). sky_time / moon / clouds: out of doors, the night sky's hour, the moon's brightness
        and the cloud coverage (0 runs no cloud pass). haze_froxels: light the haze from the froxel
        grid (cheaper, softer beams).
        footage: who films the live show, Broadcast (the crew) | Camcorder | Phone | Mixed (the
        guests, from the guest/ camera spots). ride: the venue is on the move, every camera takes
        the road this hard (1 a fast highway) until the story flag ride_until is set.
        Air moves toward wind_direction in venue space at wind_speed m/s. wind_gust is
        the fractional variation. wind_from and wind_until are optional story flags.
        keep_red / keep_blue / keep_warmth: what a black and white look leaves in colour (reds,
        blues, how far the reds reach into fire); between the story flags lights_from and
        lights_until it keeps all of it (police lights and fire). quiet_look: off, a chart with
        no looks of its own doesn't play its quiet sections in black and white here.
        picture: how it is drawn, Film (as shot) | Ascii (as text on a terminal)."""
        e = self.entity(entity_name, parent)
        e.add({"Type": "VenueInfo", "Name": name, "Author": author, "Outdoor": bool(outdoor),
               "RoomBack": _r(room_back), "RoomCeiling": _r(room_ceiling),
               "RoomHalfWidth": _r(half_width), "DeskZ": _r(desk_z),
               "BuildStage": build_stage, "BuildSet": build_set, "BuildRig": build_rig,
               "BuildFx": build_fx, "AmbientColor": vec(ambient), "FogColor": vec(fog_color),
               "Haze": _r(haze), "SkyTime": _r(sky_time), "MoonBrightness": _r(moon),
               "CloudCoverage": _r(clouds)})
        if fog_start is not None:
            e.components[-1]["FogStartDistance"] = _r(fog_start)
        if fog_max_opacity is not None:
            e.components[-1]["FogMaxOpacity"] = _r(fog_max_opacity)
        if haze_froxels:
            e.components[-1]["HazeFroxels"] = True
        if footage != "Broadcast":
            e.components[-1]["Footage"] = footage
        if picture != "Film":
            e.components[-1]["Picture"] = picture
        if ride > 0:
            e.components[-1]["Ride"] = _r(ride)
            e.components[-1]["RideUntil"] = ride_until
        if wind_speed > 0:
            e.components[-1].update(WindDirection=vec(wind_direction), WindSpeed=_r(wind_speed),
                                    WindGust=_r(wind_gust), WindFrom=wind_from, WindUntil=wind_until)
        for key, value in (("KeepRed", keep_red), ("KeepBlue", keep_blue), ("KeepWarmth", keep_warmth)):
            if value > 0:
                e.components[-1][key] = _r(value)
        for key, value in (("LightsFrom", lights_from), ("LightsUntil", lights_until)):
            if value:
                e.components[-1][key] = value
        if not quiet_look:
            e.components[-1]["QuietLook"] = False
        if exposure:
            e.components[-1]["Exposure"] = _r(exposure)
        return e

    def spot(self, parent, member, pos, yaw=0.0, seat_height=0.0, power=False, gear=True, wheel=None, flag=None,
             station=False, wind_exposure=1.0):
        """member: Drummer | Guitar | Bass | Vocals | Keys. pos is the feet; yaw 0 faces the crowd.
        power: planted wide with nowhere to walk; gear False: no amp, wedges or mic stand. A spot
        under something that moves carries its member with it. flag: the member's spot only in a
        story song that has this flag, in place of their plain one. station: at a desk, hands for
        the scene's holds (hold()). wind_exposure is the fraction of venue wind reaching the spot."""
        e = self.entity(f"Spot_{member}_{flag}" if flag else f"Spot_{member}", parent, pos, yaw_rotation(yaw))
        spot = {"Type": "VenueSpot", "Member": member}
        if flag:
            spot["Flag"] = flag
        if station:
            spot["Station"] = True
        if seat_height:
            spot["SeatHeight"] = seat_height
        if wind_exposure != 1.0:
            spot["WindExposure"] = _r(wind_exposure)
        if power:
            spot["PowerStance"] = True
        if not gear:
            spot["Gear"] = False
        if wheel:
            # (hub, axis, radius): a seated singer's steering wheel, in the performer's own space
            # (feet at the origin, facing +z, their right +x); their free hand holds the rim.
            hub, axis, radius = wheel
            spot["Wheel"] = [round(c, 3) for c in hub]
            spot["WheelAxis"] = [round(c, 3) for c in axis]
            spot["WheelRadius"] = round(radius, 3)
        e.add(spot)
        return e

    def crowd(self, name, parent, center, width, depth, heads, jitter=0.5, yaw=0.0, figures="Mob",
              posed_rows=0, rows_from="PlusZ", outline="Bounds"):
        """A crowd rectangle: centre, full width (x) and depth (z) in metres. figures: Mob (cheap
        instanced figures) | Posed (the full front-row figures; fill from the +Z edge back).
        posed_rows: on a Mob, its first rows from the front are posed figures (the rest stay
        mob). rows_from: PlusZ (the rectangle's +Z edge in venue space) | Facing (the edge the
        area faces, for a crowd beside or behind the stage): where posed rows fill from and the
        crowd surfer is carried to. outline: Bounds (the x/z-aligned bounds of the turned
        rectangle) | Rectangle (the turned rectangle itself) | Oval (the ellipse inside it).
        Cut holes in it with keep_out()."""
        e = self.entity(name, parent, center, yaw_rotation(yaw), (width, 1.0, depth))
        c = {"Type": "VenueCrowdArea"}
        if figures != "Mob":
            c["Figures"] = figures
        c.update({"HeadCount": int(heads), "Jitter": _r(jitter)})
        if posed_rows:
            c["PosedRows"] = int(posed_rows)
        if rows_from != "PlusZ":
            c["RowsFrom"] = rows_from
        if outline != "Bounds":
            c["Outline"] = outline
        e.add(c)
        return e

    def keep_out(self, name, parent, center, width, depth, height=2.0, shape="Box", yaw=0.0,
                 margin=0.3, rot=None):
        """A VenueCrowdKeepOut: floor no crowd area stands on (a desk, a pillar, a pool). center
        is the middle of the shape (put it half its height up to stand it on the floor); width
        (x) and depth (z) its full size in metres (a Round's diameters), height its height: it
        cuts every crowd area whose floor lies within it (from 0.25 m under its bottom to its
        top). shape: Box | Round (an upright cylinder). margin: metres kept clear around it as
        well. Parent it to the prop it guards and it turns with it; rot overrides yaw."""
        e = self.entity(name, parent, center, rot if rot is not None else yaw_rotation(yaw),
                        (width, height, depth))
        c = {"Type": "VenueCrowdKeepOut"}
        if shape != "Box":
            c["Form"] = shape
        if margin != 0.3:
            c["Margin"] = _r(margin)
        e.add(c)
        return e

    def fx(self, name, parent, pos, kind="Flame", cue="Show", rot=(0, 0, 0), size=1.0, housing=True,
           glow=True, colors=None, spread=6.0):
        """A VenueFx: one of the show's effects where it stands. kind: Flame | CO2 | Sparks (shoot
        along local +Y from pos; identity is straight up) | Confetti (blows along +Y: tip it at the
        crowd with rot) | Fireworks (shells burst within spread metres of pos, half that up and
        down). cue: Show (as the stock effect of its kind) | Peak | Lift (lifts and peaks) | Pyro
        (the chart's bonus effects). size scales the effect; housing False leaves out the stock
        base (pot, box, can); glow False: a flame without its point light. colors: an (a, b) pair
        for confetti and fireworks (None: a stock pair). Parent it to what it moves with."""
        e = self.entity(name, parent, pos, rot)
        c = {"Type": "VenueFx", "Kind": kind}
        if cue != "Show":
            c["Cue"] = cue
        if size != 1.0:
            c["Size"] = _r(size)
        if not housing:
            c["Housing"] = False
        if not glow:
            c["Glow"] = False
        if colors:
            c["ColorA"] = vec(colors[0])
            c["ColorB"] = vec(colors[1])
        if spread != 6.0:
            c["Spread"] = _r(spread)
        e.add(c)
        return e

    def hold(self, name, parent, pos, hand="Right", member="Vocals", rot=(0, 0, 0), grip=0.5, watch=0.0):
        """Something a member's hand is on while this entity is shown (VenueHold): the palm goes
        toward its local -Y and the fingers along its local +Z, and the hand goes with it."""
        e = self.entity(name, parent, pos, rot)
        e.add({"Type": "VenueHold", "Member": member, "Hand": hand, "Grip": _r(grip), "Watch": _r(watch)})
        return e

    def camera_spot(self, name, parent, eye, target, shot="Wide", fov=55.0, tag="", roll=0.0):
        """shot: Wide | Desk | Crane | Close | Custom. Aimed at target. roll: degrees about the
        way it looks (a Dutch angle); positive tips the camera to its right, so the horizon
        climbs to the right of the picture."""
        e = self.entity(name, parent, eye, look_rotation(eye, target))
        e.add({"Type": "VenueCameraSpot", "Shot": shot, "FieldOfView": _r(fov), "Tag": tag})
        if roll:
            e.components[-1]["Roll"] = _r(roll)
        return e

    def screen(self, name, parent, center, width, height, feed="Stage", emissive=2.0, yaw=0.0):
        """A feed quad (feed Stage | Program | Lyrics). The picture faces local -Z, so yaw 0 faces the
        crowd; a Lyrics band turns with yaw too (its height is its own). Also gets a Plane-less
        dark Cube backing is NOT added: put a box behind it if you want a frame."""
        e = self.entity(name, parent, center, yaw_rotation(yaw), (width, height, 1.0))
        e.add({"Type": "VenueScreen", "Source": feed, "Emissive": _r(emissive)})
        return e

    def story(self, name, parent, flag, when_set=True, fade=0.75, pos=(0, 0, 0), unless=None, cull=False):
        """A story-mode group (VenueStory): its children show only while the story flag is set
        (when_set False: only until it is set). They grow from the group's pivot, so put pos where
        the thing stands. Lights dim with the group and particle systems stop emitting while
        it is hidden. Hidden groups keep their animation clocks running by default. Set cull
        to suspend the whole group until shortly before its cue."""
        e = self.entity(name, parent, pos)
        data = {"Type": "VenueStory", "Flag": flag, "WhenSet": bool(when_set), "FadeSeconds": _r(fade)}
        if unless:
            # A later flag that takes this one back (with when_set False: gone from flag until unless).
            data["Unless"] = unless
        if cull:
            data["Cull"] = True
        e.add(data)
        return e

    def camera(self, name, parent, eye, target, fov=55.0, far=400.0):
        """A real engine Camera (for debug renders only; venue scenes must not ship a current one)."""
        e = self.entity(name, parent, eye, look_rotation(eye, target))
        e.add({"Type": "Camera", "ClearType": "Color", "ClearColor": [0.02, 0.03, 0.06],
               "IsCurrent": True, "Near": 0.1, "Far": _r(far), "FieldOfView": _r(fov)})
        return e

    # ---- output ----------------------------------------------------------------------------
    def ordered_entities(self):
        """self.entities with every parent before its children (the loader needs it): stable, so an
        entity moves only when its parent would come after it, and a valid creation order is unchanged."""
        out, done = [], set()

        def emit(e):
            chain = []
            while e is not None and id(e) not in done:
                chain.append(e)
                done.add(id(e))
                e = e.parent
            out.extend(reversed(chain))

        for e in self.entities:
            emit(e)
        return out

    def to_json(self):
        return {"Version": 2, "Cores": [], "Entities": [part for e in self.ordered_entities() for part in (e.to_json(), *e.prefab_parts)]}

    def write_prefab(self, asset):
        """Write a v2 prefab with the asset identity first, as required by the asset scan."""
        path = content_paths.physical(asset)
        guid = None
        if os.path.isfile(path):
            with open(path) as f:
                guid = json.load(f).get("AssetGUID")
        if not guid:
            digest = hashlib.sha1(("prefab:" + asset).encode()).hexdigest()[:16]
            guid = format(int(digest, 16) & 0x7FFFFFFFFFFFFFFF, "016x")
        self.write(path, asset_guid=guid)

    def write(self, path, asset_guid=None):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", newline="\n") as f:
            data = self.to_json()
            json.dump({"AssetGUID": asset_guid, **data} if asset_guid else data, f, indent=1)
            f.write("\n")


def transform(pos=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1)):
    return {"Type": "Transform", "Position": vec(pos), "Rotation": vec(rot), "Scale": vec(scale)}


def bind_visibility(entity, track):
    """Give the live sequence target its frame-zero visibility before the first sample."""
    return entity.add({"Type": "VenueVisibility", "Shown": track["Keys"][0]["Value"][0]})


def visibility_track(keys, binding="Body", *, target=None):
    """Discrete (frame, shown) keys for a clip slot or an inline sequence target."""
    track = {"Binding": binding} if target is None else {"Target": target.guid}
    track.update(Component="VenueVisibility", Property="Shown", Keys=[
        {"Frame": frame, "Value": [float(shown), 0, 0, 0], "Interpolation": "Hold"} for frame, shown in keys])
    if target is not None:
        bind_visibility(target, track)
    return track


def write_venue_json(folder, name, scene_file, author="Drumsmith", preview=None, version=1, ambience=None):
    d = {"Name": name, "Author": author, "Scene": scene_file}
    if preview:
        d["Preview"] = preview
    if ambience:
        d["Ambience"] = ambience
    d["Version"] = version
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "venue.json"), "w", newline="\n") as f:
        json.dump(d, f, indent=1)
        f.write("\n")


def repo_root():
    return os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))


def venue_folder(venue_id, *more):
    """The venue's folder on disk: Assets/Venues/<id>, or the campaign mod's for a story venue
    (Tools/content_paths.py). Scenes still name its files by logical path, Assets/Venues/<id>/..."""
    return content_paths.assets("Venues", venue_id, *more)
