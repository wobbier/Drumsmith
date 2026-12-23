#pragma once
#include "ECS/Component.h"
#include "ECS/ComponentDetail.h"
#include "Math/Vector3.h"
#include <memory>
#include <string>

class VenueVisualGroup;

// Markers a venue author places in a Havana scene (.lvl) to say where the game puts things. They
// are plain data: nothing here moves, spawns or draws anything; the venue loader reads them.
//
// Venue space: metres, +x is the crowd's right, +y is up, +z runs from the crowd toward the band
// and the back wall. The crowd faces +z and the band faces -z (back at the crowd). Each marker's
// position, rotation and scale come from the entity's Transform; the facing of each marker is
// stated on its own class.


// One per venue scene: names the venue and describes the room the director and lights work in. The
// room numbers mirror Director::Room. The Build toggles default off because a scene venue brings
// its own geometry; switching one on also adds the built-in version of that piece.
class VenueInfo
    : public Component<VenueInfo>
{
    ME_REFLECTABLE( VenueInfo )
public:
    VenueInfo();

    virtual void Init() final;

    std::string Name;
    std::string Author;
    bool Outdoor = false;
    // Metres, venue space. RoomBack and RoomCeiling are the back wall's z and the ceiling's y (the
    // defaults are far enough away to mean "no wall" / "no ceiling").
    float RoomBack = -1000.f;
    float RoomCeiling = 1000.f;
    float RoomHalfWidth = 30.f;
    // The sound desk's z, where the crowd's far edge and the Desk camera sit.
    float DeskZ = -22.f;
    bool BuildStage = false;    // Also add the built-in stage deck
    bool BuildSet = false;      // Also add the built-in set dressing
    bool BuildRig = false;      // Also add the built-in light rig
    bool BuildFx = false;       // Also add the built-in effects
    // The room's look, all optional. AmbientColor: indoors, the colour the camera clears to,
    // which also lights the whole room a little (black leaves a faint grey base). FogColor: the
    // light the haze scatters, which lifts whatever is far off. Haze: how thick the haze hangs
    // (1 the usual; out of doors it is already under half that). SkyTime, MoonBrightness and
    // CloudCoverage: out of doors, the night sky's hour (0-24; 20 is dusk), its moon, and how much
    // of it is cloud (0 runs no cloud pass at all).
    // Haze is the venue's fog density: a multiplier on the show haze's (PostProcess::FogDensity).
    // Exposure: stops added to every shot's exposure here (0 as the rooms; -1 half as bright).
    Vector3 AmbientColor{ 0.f, 0.f, 0.f };
    Vector3 FogColor{ 0.01f, 0.01f, 0.015f };
    // Clear distance from the camera in metres and the maximum fraction of the view obscured.
    // A negative value leaves that setting to the room and its light show.
    static constexpr float kMaxFogStartDistance = 500.f;
    float FogStartDistance = -1.f;
    float FogMaxOpacity = -1.f;
    float Haze = 1.f;
    float Exposure = 0.f;
    float SkyTime = 22.f;
    float MoonBrightness = 1.f;
    float CloudCoverage = 0.25f;
    // Light the show's haze from the froxel grid instead of the per-pixel march: about 2 ms
    // cheaper at 5120 x 1440 on the Backyard, and suited to broad haze rather than crisp beams.
    bool HazeFroxels = false;
    // Who filmed the show when it plays as a live show (the music video always has the real
    // cameras). Broadcast: the director's crew. Camcorder / Phone: only the guests' own 2000s
    // camcorders or flip phones, from the guest/ camera spots (Docs/Venue-Authoring.md). Mixed:
    // some of each, a device per spot.
    enum class FootageKind : int { Broadcast = 0, Camcorder, Phone, Mixed };
    FootageKind Footage = FootageKind::Broadcast;
    // How the venue's picture is drawn. Film: as shot. Ascii: as text on a terminal, each
    // character cell a glyph as dense as the scene is bright there, with outlines in line
    // characters (the Ascii post graph; the note highway and the HUD are not part of it).
    enum class PictureKind : int { Film = 0, Ascii };
    PictureKind Picture = PictureKind::Film;
    // The whole venue is on the move (a stage on a truck at speed): every camera but an aerial
    // one rattles, heaves and takes the road's bumps, this hard (0 none, 1 a fast highway). It
    // stops once the story flag RideUntil is set (empty: it never stops). (A song's ride_<percent>
    // story flags take over from both while it has any: VenueShow::UpdateStoryRide.)
    float Ride = 0.f;
    std::string RideUntil;
    // Apparent airflow at the stage, including motion faked by scrolling the scenery.
    // Direction points downwind in venue space. Zero speed leaves the air still.
    static constexpr float kMaxWindSpeed = 200.f;
    Vector3 WindDirection{ 0.f, 0.f, -1.f };
    float WindSpeed = 0.f;
    float WindGust = 0.f;
    std::string WindFrom;
    std::string WindUntil;
    // Colours a look that takes the colour out (black and white, sepia) leaves in, in this venue:
    // how much of the reds and the blues (0 none, 1 all), and how far the reds reach into orange
    // and yellow (0 pure red, 1 fire). Between the story flags LightsFrom and LightsUntil (either
    // may be empty; both empty: never) it keeps all three: police lights and fire.
    float KeepRed = 0.f;
    float KeepBlue = 0.f;
    float KeepWarmth = 0.f;
    std::string LightsFrom;
    std::string LightsUntil;
    // A chart with no looks of its own plays its quiet sections (intro, bridge, breakdown) in the
    // black and white concert look (Director::BuildFallbackLooks). Off: this venue stays in
    // colour through them (a set that tells a story with its police lights and its fire).
    bool QuietLook = true;
};
ME_REGISTER_COMPONENT_FOLDER( VenueInfo, "Venue" )


// Where one band member stands. The entity's position is the performer's feet. The performer
// faces the entity's local -Z, so a spot with identity rotation faces the crowd; a fresh entity
// placed in Havana is already facing the right way. Yaw it to turn the performer.
class VenueSpot
    : public Component<VenueSpot>
{
    ME_REFLECTABLE( VenueSpot )
public:
    // Same order as VenueData::Member.
    enum class Role : int { Drummer = 0, Guitar, Bass, Vocals, Keys };

    VenueSpot();

    virtual void Init() final;

    Role Member = Role::Drummer;
    float SeatHeight = 0.f;
    float WindExposure = 1.f;
    // Planted wide with nowhere to walk (legs apart, knees bent, leaning back into it): a
    // guitarist or bassist up on something, like a truck's roof.
    bool PowerStance = false;
    // The amp, wedges and mic stand that go up at a stage spot. Off: only the player and what
    // they hold.
    bool Gear = true;
    // A seated singer at the wheel (a driver): the steering wheel's hub in the performer's own
    // space (their feet at the origin, facing +Z, their right +X), its axis out of its face
    // toward them, and its rim's radius. Their free hand holds the rim. Zero radius: no wheel.
    Vector3 Wheel = Vector3( 0.f, 0.f, 0.f );
    Vector3 WheelAxis = Vector3( 0.f, 0.5f, -0.87f );
    float WheelRadius = 0.f;
    // A story flag: this is the member's spot only in a story song that has the flag (set before
    // it, at its cue or in one of its moments), and there it is theirs instead of their plain
    // spot. Empty: their spot whatever the song. A singer with nothing to sing in one song of a
    // set stands somewhere else for it.
    std::string Flag;
    // At a station (a desk, a console, a lectern): they never leave the mark, hold no mic and
    // play no percussion, and their hands go to the scene's VenueHold markers.
    bool Station = false;
};
ME_REGISTER_COMPONENT_FOLDER( VenueSpot, "Venue" )


// Something a band member's hand is on: a lever, a dial, a fader, a rail. While this entity is
// shown (not under a VenueStory group that is hidden) the member's hand goes to its origin and
// stays on it as it moves, the palm toward its local -Y (down on to it) and the fingers along
// its local +Z, so a hand on a dial turns with the dial and one on a fader rides it. When it is
// hidden the hand lets go, back to whatever it was doing. With two shown for one hand, the later
// in the scene has it. For a member at a Station spot, whose hands are otherwise free.
class VenueHold : public Component<VenueHold>
{
    ME_REFLECTABLE( VenueHold )
public:
    enum class Side : int { Left = 0, Right };

    VenueHold() : Component( "VenueHold" ) {}
    void Init() final {}
    VenueSpot::Role Member = VenueSpot::Role::Vocals;
    Side Hand = Side::Right;
    // How far the hand closes on it: 0 an open hand laid on it, 1 a fist round it.
    float Grip = 0.5f;
    // How far the member's head turns to look at it while they hold it, 0 to 1.
    float Watch = 0.f;
};
ME_REGISTER_COMPONENT_FOLDER( VenueHold, "Venue" )


// A floor rectangle the crowd fills. Position is the centre of the rectangle, scale x and z are
// its full width and depth in metres (scale y is ignored), and the crowd faces the entity's local
// +Z, so identity rotation faces the band. Yaw it for a crowd that looks somewhere else.
class VenueCrowdArea
    : public Component<VenueCrowdArea>
{
    ME_REFLECTABLE( VenueCrowdArea )
public:
    VenueCrowdArea();

    virtual void Init() final;

    // Who stands here. Mob: the cheap instanced figures that bob, jump and put their hands up, for
    // the back of a crowd. Posed: the full figures of the built-in rooms' front rows, each with its
    // own moves, cheers, phones and lighters, and the crowd surfer (from the first posed area);
    // they cost more, so keep them to the people near the stage.
    enum class Kind : int { Mob = 0, Posed };
    Kind Figures = Kind::Mob;
    bool DanceFloor = false;
    // How many people stand in the rectangle at a full house.
    int HeadCount = 60;
    // Spread of each person from their grid position, as a fraction of the grid spacing (0 is a
    // neat grid, 1 is a loose mob). Mob only: posed rows have their own looseness.
    float Jitter = 0.5f;
    // Mob: its first this many rows from the front are posed figures instead (as the built-in
    // rooms' front rows before their back of the house), from one rectangle. 0: all mob.
    int PosedRows = 0;
    // The edge posed rows fill from (and the crowd surfer is carried toward). PlusZ: the
    // rectangle's +Z edge in venue space, whichever way it faces. Facing: the edge it faces (of the
    // four, the nearest the marker's local +Z), for a crowd beside or behind the stage.
    enum class Edge : int { PlusZ = 0, Facing };
    Edge RowsFrom = Edge::PlusZ;
    // The floor the crowd stands on, seen from above. Bounds: the axis-aligned bounds of the
    // marker's rectangle (a turned marker fills the square around it; every venue before DRU-71).
    // Rectangle: the marker's own rectangle, turned as it is. Oval: the ellipse inside it.
    enum class Shape : int { Bounds = 0, Rectangle, Oval };
    Shape Outline = Shape::Bounds;
};
ME_REGISTER_COMPONENT_FOLDER( VenueCrowdArea, "Venue" )


// Floor the crowd keeps off (DRU-71): a mixing desk, a pillar, a tree, a pool. A box or a round
// (an upright cylinder, or an elliptical one when scaled unevenly) centred on the entity: scale x
// and z are its full width and depth (a round's diameters) and scale y its height, turned and
// carried by its parents like anything else (parent it to the prop it guards). It cuts a hole in
// every VenueCrowdArea it overlaps whose floor lies within its height (from a quarter metre under
// its bottom to its top): no mob figure, posed row or crowd surfer's lane there, and the area's
// head count shrinks to what still fits. The director's cameras keep out of it below its top.
class VenueCrowdKeepOut
    : public Component<VenueCrowdKeepOut>
{
    ME_REFLECTABLE( VenueCrowdKeepOut )
public:
    enum class Shape : int { Box = 0, Round };

    VenueCrowdKeepOut() : Component( "VenueCrowdKeepOut" ) {}
    void Init() final {}

    Shape Form = Shape::Box;
    // Metres of floor kept clear around the shape as well (a figure's own width and stray).
    float Margin = 0.3f;
};
ME_REGISTER_COMPONENT_FOLDER( VenueCrowdKeepOut, "Venue" )

class VenueAccent : public Component<VenueAccent>
{
    ME_REFLECTABLE( VenueAccent )
public:
    VenueAccent() : Component( "VenueAccent" ) {}
    void Init() final {}
    float Beats = 12.f;
    int Particles = 0;
    bool FullLightingOnly = false;
};
ME_REGISTER_COMPONENT_FOLDER( VenueAccent, "Venue" )


// One of the show's effects (StageFx) where the author wants it: a flame pot, a CO2 jet, a spark
// fountain, a confetti cannon or a fireworks launcher. Flames, CO2 and sparks shoot from the
// entity along its local +Y (identity: straight up), and a cannon blows its paper along +Y too
// (tip it toward the crowd); fireworks burst around the entity, up to Spread metres off it. The
// game builds the emitter under the entity, so it moves with whatever the entity is parented to
// (and a VenueStory group hides it); leave the entity's scale at 1. Cue says which of the show's
// moments set it off. Independent of VenueInfo's BuildFx (the stock effects at stock places).
class VenueFx : public Component<VenueFx>
{
    ME_REFLECTABLE( VenueFx )
public:
    enum class Effect : int { Flame = 0, CO2, Sparks, Confetti, Fireworks };
    // Show: as the stock effect of its kind (flames on the chart's pyro and on peaks; CO2 on
    // lifts and peaks; sparks and confetti on peaks; fireworks on lifts and peaks). Peak: only
    // the show's peaks. Lift: every lift and peak. Pyro: only the chart's [bonusfx].
    enum class When : int { Show = 0, Peak, Lift, Pyro };

    VenueFx() : Component( "VenueFx" ) {}
    void Init() final {}
    Effect Kind = Effect::Flame;
    When Cue = When::Show;
    // A scale on the effect: how high and wide it reaches.
    float Size = 1.f;
    // The stock base under it (the flame pot, the jet's box, the fountain's can). Off: the scene
    // dresses its own.
    bool Housing = true;
    // Flames: the warm point light that flares with them.
    bool Glow = true;
    // Confetti and fireworks: the two colours it is loaded with (black: one of the stock pairs).
    Vector3 ColorA = Vector3( 0.f, 0.f, 0.f );
    Vector3 ColorB = Vector3( 0.f, 0.f, 0.f );
    // Fireworks: how far from the entity a shell bursts (metres, half that up and down).
    float Spread = 6.f;
};
ME_REGISTER_COMPONENT_FOLDER( VenueFx, "Venue" )


// A camera position the director can cut to. Position is the eye and the camera looks along the
// entity's local +Z (the engine's forward axis, same as Camera and Light), so rotate it toward the
// target as you would any camera.
// A sequence can switch the visuals under a moving pivot without stopping its own clock.
// Use held Shown keys. VenueScene binds the runtime group while the venue is playing.
class VenueVisibility : public Component<VenueVisibility>
{
    ME_REFLECTABLE( VenueVisibility )
public:
    VenueVisibility() : Component( "VenueVisibility" ) {}
    void Init() final {}
    void OnPropertyChanged( const std::string& ) override;
    float Shown = 1.f;
    std::weak_ptr<VenueVisualGroup> Visuals;
};
ME_REGISTER_COMPONENT_FOLDER( VenueVisibility, "Venue" )


// Story mode (Docs/Venue-Authoring.md -> Story props): shows this entity and its children only
// while a story flag is set, or with WhenSet off only until it is. A set's songs set the flags:
// the songs before the one playing from its start, the song's own at its cue.
// A fade grows from the pivot and dims the lights. At the endpoint the visuals switch off.
//
// Mode Play leaves it shown and plays the Sequences on it and under it once when the flag lands
// (a flag set before the song starts them at their end): the trailer slewing, a figure walking
// down the stairs. Mode SlowMotion runs those Sequences at Speed until the flag lands, then at
// full speed (the rescue in slow motion until the band wakes).
class VenueStory : public Component<VenueStory>
{
    ME_REFLECTABLE( VenueStory )
public:
    enum class Motion : int { Show = 0, Play, SlowMotion, Clock };

    VenueStory() : Component( "VenueStory" ) {}
    void Init() final {}
    std::string Flag;
    // Another flag that takes Flag back: while it is set, Flag counts as not set (with WhenSet
    // off: hidden from Flag until Unless, the thing that goes away for a while and comes back).
    std::string Unless;
    bool WhenSet = true;
    float FadeSeconds = 0.75f;
    Motion Mode = Motion::Show;
    float Speed = 0.3f;
    std::weak_ptr<VenueVisualGroup> Visuals;
    // Large groups can also sleep between cues. Their clocks wake before their visuals.
    bool Cull = false;
    // Mode Clock: the clips run at the song's rush_<percent> story flags instead of at one speed
    // (rush_100 is theirs, rush_300 three times it, turning from each flag to the next), still
    // held to the song's clock: where they are is the speed's sum since the flag landed, so a
    // loop that streams by speeds up without a jump and a seek lands where it should.
    bool Rush = false;
};
ME_REGISTER_COMPONENT_FOLDER( VenueStory, "Venue" )


// Moves its entity in time with the song (VenueShow::UpdateBeats): out by Offset on the beat and
// back before the next, like a head nodding or a body dipping; with Sway, smoothly from side to
// side instead. For set dressing that should feel the music: figures baked into a mesh, a lamp
// on a chain. The entity's own position is where it rests.
class VenueBeat : public Component<VenueBeat>
{
    ME_REFLECTABLE( VenueBeat )
public:
    VenueBeat() : Component( "VenueBeat" ) {}
    void Init() final {}
    // Where it is at the peak of the move, from its resting position, in its parent's space.
    Vector3 Offset = Vector3( 0.f, -0.08f, 0.f );
    // One move every this many beats, and how many beats late it starts.
    float Every = 1.f;
    float Phase = 0.f;
    // Sample the local Sequence over the whole beat cycle, including its wind-up.
    bool SyncSequence = false;
    bool Sway = false;
    // Out at once on the beat and straight back, with no gathering before the next: a blip (the
    // trace on a heart monitor), not a nod.
    bool Sharp = false;
    // Turned this far at the peak of the move (degrees, about its own origin, on top of its own
    // rotation): a cage swinging from its chain, a tree lashing from its root, a push leaning in.
    Vector3 Turn = Vector3( 0.f, 0.f, 0.f );
    // A VenueFigure on the same entity nods its head this far at the peak (degrees, on top of its
    // own Nod): a cop at the wheel banging his head to the band.
    float Nod = 0.f;
    // A shader graph parameter of this entity's own Mesh and Model that is set to how far out the
    // move is (0 at rest, 1 at its peak; a Sway runs -1 to 1): a wall that lights up on the
    // beat, by a graph with a parameter of that name. Empty: none.
    std::string Param;
    // How much of the move there is while the player is playing at their worst (VenueShow's mood:
    // 1, the same whatever the playing; 0.2, a wallflower who hardly moves unless they play well).
    float Calm = 1.f;
    // What sets it off. Beat: the song's beats (Every, Phase). Hit: each note the player hits.
    // Accent: each crash or kick they hit (the big notes). Miss: each note they miss (a stumble, a
    // bump). On an event it goes out at once and eases back.
    enum class Cue : int { Beat = 0, Hit, Accent, Miss };
    Cue Trigger = Cue::Beat;
};
ME_REGISTER_COMPONENT_FOLDER( VenueBeat, "Venue" )


// Answers to how well the player is playing (VenueShow::Mood: 0 at their worst, 1 at their best,
// from their recent hits and misses and their streak). Offset moves its entity there at the
// worst playing (Cerberus falling behind the band), lerped back to where it rests at the best.
// Show Good / Bad shows it (with a fade from its pivot) only while the mood is
// at or over Threshold / under it: a crowd that dances when the drums are right and one that is
// thrown about when they aren't. Its own Sequence runs at Speed at the worst playing (1 at the
// best). Particles and lights under it are not switched: keep a Good or Bad group to meshes and
// motion.
class VenueMood : public Component<VenueMood>
{
    ME_REFLECTABLE( VenueMood )
public:
    enum class Shown : int { Always = 0, Good, Bad };

    std::weak_ptr<VenueVisualGroup> Visuals;
    VenueMood() : Component( "VenueMood" ) {}
    void Init() final {}
    Vector3 Offset = Vector3( 0.f, 0.f, 0.f );
    Shown Show = Shown::Always;
    float Threshold = 0.5f;
    // About how long it takes to follow a change in the playing.
    float Seconds = 1.f;
    float Speed = 1.f;
};
ME_REGISTER_COMPONENT_FOLDER( VenueMood, "Venue" )


// Keeps its entity's local +Z on a point in the venue however its parents move
// (VenueShow::UpdateAims): the searchlight slung under a helicopter that hovers and turns, held
// on the stage. Put it on a Spot light, or on the parent of a lamp housing and its light. With
// Wander the aim strays about the point and is pulled back, the way a hand-held light does.
class VenueAim : public Component<VenueAim>
{
    ME_REFLECTABLE( VenueAim )
public:
    VenueAim() : Component( "VenueAim" ) {}
    void Init() final {}
    // The point it is held on, in the venue's space.
    Vector3 Target = Vector3( 0.f, 0.f, 0.f );
    // How far from the point the aim strays, in metres (0: dead on it).
    float Wander = 0.f;
    // Roughly how long one drift across the point takes.
    float Seconds = 3.f;
};
ME_REGISTER_COMPONENT_FOLDER( VenueAim, "Venue" )

// A black hole: where this entity is, gravity bends the picture, and (from the song's first
// cross_ flag) the hole itself is drawn there (Director::SetLens / SetHole, the GravityLens and
// GravityFringe post-process graphs; Docs/Venue-Authoring.md, VenueLens). One to a venue.
//
// The song's lens_<percent> story flags bend the scene's own picture round it: what stands beside
// it is drawn out into arcs, ripples go out from it and the colours part (none: no bend).
//
// From the song's first cross_<percent> flag the hole is traced: behind everything the scene
// draws, each pixel's light is followed back round a Schwarzschild black hole to its accretion
// disk (in this entity's XZ plane, turning about its up) or out to a night sky of stars and a
// Milky Way. It is not a picture, so it holds up from any distance and from inside: hide the
// scene's own picture of the hole and its stars on the same flag. Shadow says how big it is,
// and at cross_0 it is seen from where the camera stands. The flags then bring the camera down
// to its horizon, whatever the scene's distances are: cross_<percent> is how much of the sky
// its black takes, as an angle (50: half the sky, the camera on the photon sphere; past that the
// sky is a circle behind the camera, closing to a point at 100, the horizon). red_<percent>
// shifts what is left of the outside's light to the red and dims it.
class VenueLens : public Component<VenueLens>
{
    ME_REFLECTABLE( VenueLens )
public:
    VenueLens() : Component( "VenueLens" ) {}
    void Init() final {}
    // How far off the mass the light is turned the most at lens_100, in degrees of the camera's
    // view: the reach of the bend.
    float Radius = 20.f;
    // How strong the ripples going out from it and the twist round it are (0 none).
    float Ripple = 0.5f;
    // The tint of the traced disk's light.
    Vector3 Light = Vector3( 1.f, 1.f, 1.f );
    // The radius of the hole's black disc seen from far off, in this entity's own metres (it
    // grows with the entity's scale; about 2.6 times its horizon's radius). Give it the size of
    // the scene's own picture of the hole and the traced one takes over at the same size.
    float Shadow = 0.f;
    // What is nearer the camera than this is left unbent once the hole's black is a good part
    // of the sky (metres; 0: everything bends): the band falls in with the camera.
    float Near = 0.f;
    // The traced disk: its inner and outer edge in horizon radii, and how bright it burns.
    float DiskInner = 1.65f;
    float DiskOuter = 10.f;
    float DiskHeat = 1.f;
    // The traced night sky: the Milky Way lies round SkyPole and is brightest toward SkyCentre
    // (world directions), and how bright its stars and its Milky Way are.
    Vector3 SkyPole = Vector3( 0.f, 1.f, 0.f );
    Vector3 SkyCentre = Vector3( 0.f, 0.f, 1.f );
    float Stars = 1.f;
    float MilkyWay = 1.f;
    // Where the traced hole is seen from, in the venue's space: every camera has it in the
    // direction it has from here and at this distance, as the sky is (a camera across the room
    // sees the same hole, and is no nearer the disk's plane).
    Vector3 SeenFrom = Vector3( 0.f, 0.f, 0.f );
};
ME_REGISTER_COMPONENT_FOLDER( VenueLens, "Venue" )


// Plays a sound once when a story flag lands (VenueShow::UpdateSounds): a crash, a siren winding
// down, what a song's outro is heard by (ProgressionStorySong::OutroSeconds). 2D, at Volume, and
// gone with the venue: keep it shorter than what is left of the song.
class VenueSound : public Component<VenueSound>
{
    ME_REFLECTABLE( VenueSound )
public:
    VenueSound() : Component( "VenueSound" ) {}
    void Init() final {}
    std::string Flag;
    // The sound file's asset path.
    std::string Sound;
    float Volume = 1.f;
    // How long after the flag it starts.
    float Delay = 0.f;
};
ME_REGISTER_COMPONENT_FOLDER( VenueSound, "Venue" )


// A person in the scene: one of the band's rigged characters (Performer), skinned and posed from
// these fields every frame, so a hand lands where it is sent and a shoulder bends as a shoulder.
// The entity is the figure's feet (kneeling: the floor under its knees) and it faces local +Z;
// every point and direction below is in that space, in metres. A Sequence can key any of the
// numbers and vectors (LeftArm.Hand, Bow, RightLeg.Foot ...): chest compressions, a run.
// An arm that reaches On Chest finds the chest of the figure lying under it, and that figure's
// ribcage, head and arms give to the push.
// Each is a skinned draw of its own, so this is for the few people a shot is about; a crowd stays
// in baked or instanced pieces. One hidden by a VenueStory group costs nothing until it shows.
class VenueFigure : public Component<VenueFigure>
{
    ME_REFLECTABLE( VenueFigure )
public:
    enum class Stance : int { Standing = 0, Seated, Kneeling };
    // Whose look the figure wears: its own (Character and Atlas), or a band member's, as cast for
    // the song (Band), so that the band's own bodies are theirs.
    enum class Dress : int { Own = 0, Drummer, Guitar, Bass, Vocals, Keys };

    struct Arm
    {
        ME_REFLECTABLE( Arm )
    public:
        // By angles, in degrees: Raise swings the arm forward from hanging (90 ahead, 180 up),
        // Spread out to the side, Elbow bends the forearm forward.
        float Raise = 5.f;
        float Spread = 8.f;
        float Elbow = 12.f;
        // Reach: the palm goes to Hand instead, the elbow bending toward Pole (a direction).
        bool Reach = false;
        Vector3 Hand = Vector3( 0.f, 0.f, 0.f );
        // Reach, with the hand on a patient's chest: Hand is measured from the breastbone of the
        // figure lying under this one's hands (the nearest other figure's, within a metre and a
        // half) instead of from this figure's feet, still in this figure's directions. Up off the
        // skin is above zero; below zero pushes the chest in, and the patient's body gives under
        // it. With nobody there the arm goes by its angles.
        bool OnChest = false;
        Vector3 Pole = Vector3( 0.f, -1.f, 0.f );
        // Which way the fingers point and what the palm faces (zero: left to the arm).
        Vector3 Fingers = Vector3( 0.f, 0.f, 0.f );
        Vector3 Palm = Vector3( 0.f, 0.f, 0.f );
        float Grip = 0.15f;
    };

    struct Leg
    {
        ME_REFLECTABLE( Leg )
    public:
        float Spread = 3.f;
        float Toe = 0.f;
        // Reach: the sole goes to Foot instead of the floor under the hip, the knee bending
        // toward Knee (a direction).
        bool Reach = false;
        Vector3 Foot = Vector3( 0.f, 0.f, 0.f );
        Vector3 Knee = Vector3( 0.f, 0.4f, 1.f );
    };

    VenueFigure() : Component( "VenueFigure" ) {}
    void Init() final {}

    // A T-posed Rigify character (Assets/Models/People) and the atlas its UVs index.
    std::string Character = "Assets/Models/People/BodyType1_Rigged.fbx";
    std::string Atlas = "Assets/Models/Venue/PolygonTown_01_A.png";
    Dress As = Dress::Own;
    bool TuckTail = false;
    float Height = 1.f;
    Stance Stand = Stance::Standing;
    float SeatHeight = 0.67f;
    Vector3 Offset = Vector3( 0.f, 0.f, 0.f );
    float Crouch = 0.f;
    float Bow = 0.f;
    float Lean = 0.f;
    float Side = 0.f;
    float Turn = 0.f;
    float Nod = 0.f;
    float HeadTurn = 0.f;
    float HeadTilt = 0.f;
    float Mouth = 0.f;
    Arm LeftArm;
    Arm RightArm;
    Leg LeftLeg;
    Leg RightLeg;
};
ME_REGISTER_COMPONENT_FOLDER( VenueFigure, "Venue" )


class VenueCameraSpot
    : public Component<VenueCameraSpot>
{
    ME_REFLECTABLE( VenueCameraSpot )
public:
    enum class Kind : int { Wide = 0, Desk, Crane, Close, Custom };

    VenueCameraSpot();

    virtual void Init() final;

    Kind Shot = Kind::Wide;
    // Degrees, vertical.
    float FieldOfView = 55.f;
    // Free text to tell Custom shots apart.
    std::string Tag;
    // Degrees the camera is rolled about the way it looks (a Dutch angle): positive tips it to
    // its right, so the horizon climbs to the right of the picture. The marker's own rotation
    // only aims the camera; its roll is ignored (the picture is level at 0).
    float Roll = 0.f;
};
ME_REGISTER_COMPONENT_FOLDER( VenueCameraSpot, "Venue" )


// A screen that shows a feed. The entity's Transform is the quad: scale x and y are its width and
// height in metres. The picture faces the entity's local -Z, the same way a VenueSpot faces, so a
// screen behind the band with identity rotation already faces the crowd.
class VenueScreen
    : public Component<VenueScreen>
{
    ME_REFLECTABLE( VenueScreen )
public:
    enum class Feed : int { Stage = 0, Program, Lyrics };

    VenueScreen();

    virtual void Init() final;

    Feed Source = Feed::Stage;
    // HDR multiplier on the picture's emitted light.
    float Emissive = 2.f;
};
ME_REGISTER_COMPONENT_FOLDER( VenueScreen, "Venue" )


// Tags a light so the show can cue it. Put it on an entity that also has a Light component; the
// light's own type, colour and cone still come from that Light.
class VenueShowLight
    : public Component<VenueShowLight>
{
    ME_REFLECTABLE( VenueShowLight )
public:
    enum class Role : int { Wash = 0, Beam, Spot, Blinder, Strobe, Static };

    VenueShowLight();

    virtual void Init() final;

    Role Kind = Role::Wash;
    // Lights in the same group are cued together; 0 is the default group.
    int Group = 0;
};
ME_REGISTER_COMPONENT_FOLDER( VenueShowLight, "Venue" )
