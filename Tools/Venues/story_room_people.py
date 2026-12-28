"""Loop independently timed VenueFigure channels, with optional matching prop tracks."""
from story_afterlife_people import arm, clip, ftrack, track


def play(anchor, figure, venue, name, end, channels, speed=1., beat=None, props=()):
    """Keys start at frame zero, at 30 fps. Close each channel back on its rest pose.
    A prop entry is (slot, entity, {Transform property: keys}) in its parent's space.
    """
    def loop(keys):
        frames = [frame for frame, _ in keys]
        if frames[0] != 0 or frames[-1] >= end or frames != sorted(set(frames)):
            raise ValueError(f"Invalid keys in {name}: {frames}")
        return [*keys, (end, keys[0][1])]

    tracks = [ftrack(prop, loop(keys), "SmoothStep") for prop, keys in channels.items()]
    bindings = [{"Slot": "Body", "Target": figure.guid}]
    for slot, entity, transforms in props:
        bindings.append({"Slot": slot, "Target": entity.guid})
        for prop, keys in transforms.items():
            tracks.append(dict(track(prop, loop(keys), "SmoothStep"), Binding=slot))
    if beat:
        anchor.add({"Type": "VenueBeat", "Every": beat[0], "Phase": beat[1], "Offset": [0, 0, 0], "SyncSequence": True})
    anchor.add({"Type": "Sequence", "Clip": clip(venue, name, end, tracks), "PlayOnStart": True,
                "Loop": True, "Speed": 0. if beat else speed, "Bindings": bindings})


def applause(pose, channels, beats):
    """Both palms meet at the same mark. Hold contact briefly before the wrists rebound."""
    for side, key in ((-1, "LeftArm"), (1, "RightArm")):
        hands = [(frame, (side * x, y, z)) for frame, x, y, z in beats]
        pose[key] = arm(hand=hands[0][1], pole=(side, -1, 0), fingers=(0, 1, .55), palm=(-side, 0, 0), grip=.04)
        channels[key + ".Hand"] = hands
