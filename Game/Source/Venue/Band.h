#pragma once
#include "CoreGame/TrackList.h"
#include "Venue/Performer.h"
#include "ECS/EntityHandle.h"
#include <array>
#include <memory>
#include <string>
#include <vector>

class Transform;
namespace Moonlight { class Material; }
class VenueKit;
struct VenuePlan;

// The band on stage (Docs/Venue-and-Band.md): a drummer whose sticks land on the chart's notes
// (the PART DRUMS animation notes when the chart has them), a guitarist and bassist strumming
// their parts, a singer working the mic through the sung notes, and a keyboard player when the
// show plan includes one. Each member's state ("idle", "play", "mellow", "intense", "play_solo") comes from
// its PART track, or from the song's sections and notes when the chart has none.
class Band
{
public:
    // inPlan: where each member stands and faces, and who's there at all (VenuePlan::Spot).
    void Build( VenueKit& inKit, Transform* inStage, const VenuePlan& inPlan, const VenueData& inVenue, const std::vector<NoteData>& inNotes, const std::vector<BeatData>& inBeats, float inBpm );
    void Clear();
    // When 0 or more, the cast (each member's character and skin) is this one whatever the song,
    // instead of a different cast every song. The hideout's drummer is always the player's.
    int CastSeed = -1;
    // A member the player has picked (a hired seat's saved look, CoreGame/BandRoster.h): this
    // character in this skin whatever CastSeed or the song would cast. Both are BandRoster
    // indices. Unpicked seats (-1) still draw only from the Town cast.
    struct Pick
    {
        int Model = -1;
        int Skin = -1;
        SkinColors Colors;
        std::vector<std::string> Attachments;
    };
    std::array<Pick, VenueData::MemberCount> Picks;
    // A keyboardist's hand over the chart's keys (VenueData::m_keysLeftHand / m_keysRightHand):
    // the key it is over (0 = C3 to 24 = C5; a chord's middle, gliding to the next chord in the
    // moment before it) and how far it presses (0 to 1: down while a key is held, up after). False
    // when the hand has no keys charted.
    static bool KeyHandAt( const std::vector<VenueData::SpanData>& inKeys, double inSeconds, float& outKey, float& outPress );
    // The characters (People::kPeople indices) no member on stage is: the crowd's.
    std::vector<int> SpareModels() const;
    // Look up from an instrument at a nearby friend. Target is in venue space.
    struct Glance
    {
        int Player = -1;
        Vector3 Target;
        float Weight = 0.f;
    };
    void Update( double inSeconds, float inDeltaTime, float inCrowdEnergy, const Vector3& inWind = {}, const Glance* inGlance = nullptr );
    // Story mode's hold on the band (VenueShow's band_ story flags). The pose moves each member,
    // instrument and all, off their spot: Hidden (gone: posed figures stand in), Falling
    // (tumbling, each their own way), Rising (lifted off the floor and away), Down (on their
    // backs), Floating (drifting and bobbing in place). A fall that lasts turns into a dive: once
    // the tumble is over everyone but the drummer goes head first, the amps and wedges tumble
    // loose beside them, the mic stands are gone and the singer has a mic in hand. inTo has held
    // inToSeconds; it blends in
    // from inFrom (held inFromSeconds when inTo came) by inBlend, 0 to 1. inGhost 0 to 1 turns
    // them see-through and pale, glowing: a ghost of themselves. Reach and Shield are Aloft
    // with the singer's free hand at work: up toward the light overhead, the fingers spread
    // (Reach), then brought across in front of the eyes against it (Shield).
    // Pulled is a fall toward something (SetPull's point: a black hole) instead of down: they
    // come off the floor tumbling, turn to face it and go at it head first, strung out along the
    // way, the kit going over with its drummer. Adrift is weightless with nothing under them and
    // no gear: turning slowly over, each their own way, limbs loose.
    enum class StoryPose : int { Playing = 0, Hidden, Falling, Rising, Down, Floating, Aloft, Reach, Shield, Struck, Pulled, Adrift };
    void SetStoryState( StoryPose inFrom, float inFromSeconds, StoryPose inTo, float inToSeconds, float inBlend, float inGhost );
    // The bird (the story flag band_bird, or --band-bird; set before SetStoryState): a fall's band
    // holds on to the kit as one shape instead of each diving on their own. The kit goes over
    // nose first with the drummer still playing it, the guitarist and bassist hang off its cymbal
    // stands stretched out to either side (the wings) and the singer off the throne behind the
    // drummer (the tail). inShape picks the shape (BirdShapeNamed); inSeconds is how long ago the
    // bird was asked for (they come together from then or from the fall's start, the later).
    // Off, a fall is as it always was.
    void SetBird( bool inBird, int inShape = 0, float inSeconds = 1e6f );
    // The pull (set before SetStoryState): the point, in world space, that a Pulled band dives at
    // and that what they play is torn away toward. inStrippedSeconds: how long ago everything the
    // standing players hold or stand beside was taken (the story flag band_stripped; negative:
    // it has not been). Amps, wedges and mic stands go first, then the mic, the guitar and the
    // bass: each strains toward the pull with its player's hands still on it, snaps free and is
    // gone, tumbling, and the hands are empty from then on. inKitSeconds: the same for the
    // drummer's kit (band_kit_taken), a piece at a time, cymbals first and the sticks last; the
    // drummer comes off the throne as it goes. inKitDecaySeconds: how long ago the kit started
    // to decay (band_kit_decays): from then each piece is torn off as its own last note of the
    // song has been played (the pieces with nothing left to play go first), then the stands,
    // the throne and the sticks, so the drummer plays out the song on less and less of a kit.
    void SetPull( const Vector3& inWorldPoint, float inStrippedSeconds, float inKitSeconds, float inKitDecaySeconds = -1.f );
    // The stretch (the story's stretch_<percent> flags; call after SetStoryState, which places
    // them): every member's body, and whatever is in their hands, is drawn out toward the pull
    // (SetPull's point) about their own chest and thinned across the way, the end nearer the
    // pull the most. The vertex shader stretches each body. As a fully gathered dive unwinds,
    // the groups also move inward so their trailing ends line up along the pull.
    // inAmount adds that many body lengths at the chest (5 makes them six times as long).
    // inGathered (0..1, the story's gather_<percent>): the threads close on one point ahead of
    // the band, on the way to the pull, each member's shoulders landing on it and what is
    // ahead of them going on from it as one thread: sewn together. inSplit (metres, the story's
    // split_<millimetres>): their colours part, a red and a blue strand wound round each
    // thread, closing again where they are gathered (the engine's StretchSplit). inSwirl (turns,
    // the story's swirl_<degrees>): each thread's way in to the gather point winds round the
    // line through it toward the pull, all the same way, tightening onto it: stirred into one.
    void SetStretch( float inAmount, float inGathered = 0.f, float inSplit = 0.f, float inSwirl = 0.f );
    // Hands on things (the scene's VenueHold markers), each frame before Update: ReleaseHolds
    // lets every hand go, then Hold puts a member's hand (0 left, 1 right) on a thing that is on
    // show: where it is in the world, and its turn (the palm goes toward its -y, the fingers
    // along its +z). inGrip closes the hand, inWatch turns the head to look at it. A hand eases
    // on to a hold and off it; between two holds it goes straight across.
    void ReleaseHolds();
    void Hold( int inMember, int inSide, const Vector3& inWorldAt, const glm::quat& inWorldTurn, float inGrip, float inWatch );
    // The notes a singer mouths in a chart that has lyrics but no sung notes (spoken lines): a
    // short one on each syllable, ended by the next.
    static std::vector<VenueData::SpanData> NotesFromLyrics( const std::vector<TimedCueData>& inLyrics );
    // Also used by the credits' doubles, who can be in view while the stage singer is hidden.
    bool Singing( int inMember, double inSeconds, float* outOpen = nullptr ) const;
    // A bird shape by name ("eagle", "stoop"), -1 for none.
    static int BirdShapeNamed( const std::string& inName );
    // A member's spot on something that moves (a trailer on its hitch, a truck on the road):
    // where its marker is now (venue space) and how far it has turned since the scene was read.
    // The member and their gear go with it, and their body rides it on a spring: a jolt of the
    // deck throws them a little off it and they come down again, swaying against the lurch.
    void Carry( int inMember, const Vector3& inFeet, const glm::quat& inTurn, float inDeltaTime );
    // The member's character and clothes as cast for this song (a VenueFigure dressed as them).
    bool LookOf( int inMember, Performer::Look& ioLook ) const;

    // Venue-space points for the director and the lights: a member's head, chest and hands (for
    // a member who isn't there, points over their spot).
    Transform* KickTransform() const;
    Vector3 HeadOf( int inMember ) const;
    // Which way the member's face looks (venue space, unit length).
    Vector3 GazeOf( int inMember ) const;
    Vector3 ChestOf( int inMember ) const;
    Vector3 HandsOf( int inMember ) const;
    // Where their feet stand: their spot, and as far over it as a story pose has the band lifted.
    Vector3 FeetOf( int inMember ) const;
    // How far off the floor a story pose has the band (0 on it): the director's floor-placed
    // cameras ride up with them.
    float Lift() const;
    // The band are ghosts (see-through: they write no depth, so a lens focused on them can't be).
    bool Ghosted() const { return m_ghost > 0.f; }
    // A guitarist's or bassist's instrument in venue space, for the neck camera: the headstock,
    // the middle of the body, the fretboard's facing and the neck's upper edge (toward the
    // player's head). False for anyone without one.
    bool NeckOf( int inMember, Vector3& outHeadstock, Vector3& outBody, Vector3& outFace, Vector3& outEdge ) const;
    // Every member's body has loaded and can be posed (Performer::IsReady).
    bool BodiesReady();
    bool HasMember( int inMember ) const { return inMember >= 0 && inMember < VenueData::MemberCount && m_members[inMember].Present; }
    // A silhouette around a member's body (Performer::SetOutline), or none.
    void SetOutline( int inMember, bool inOn, const Vector3& inColor, float inWidth );
    // How busy a member is around a time (0 resting, 1 flat out), for the director's choices.
    float Activity( int inMember, double inSeconds ) const;
    std::string StateOf( int inMember, double inSeconds ) const;
    // 0 to 1 a backing singer leaning into their mic, zero without a stand.
    float AtSingalong( int inMember, double inSeconds ) const;

private:
    using Limb = VenueData::Limb;
    using Piece = VenueData::DrumPiece;
    // The singer's percussion: tambourine, cowbell or clap sections (m_percussion) and their hits.
    enum class Percussion : int { Tambourine = 0, Cowbell, Clap };
    struct PercussionSpan
    {
        float Start = 0.f;
        float End = 0.f;
        Percussion Kind = Percussion::Tambourine;
    };

    struct Stroke
    {
        float Time = 0.f;
        Piece Target = Piece::Snare;
        bool Soft = false;
        // A hi-hat stroke with the pedal up (the chart's open hi-hat spans, or an open hi-hat gem).
        bool Open = false;
    };

    struct KitPiece
    {
        EntityHandle Entity;
        Vector3 Rest;          // its rotation (euler degrees) at rest
        float HitTime = 0.f;
        float Wobble = 0.f;    // cymbals swing after a hit, drums squash
        float Loose = 0.f;     // the hi-hat struck open (1) rocks further than struck closed (0)
        bool Cymbal = false;
        Vector3 Scale;
        Vector3 At;            // where it stands, in the kit's space
    };

    struct Member
    {
        bool Present = false;
        EntityHandle Group;    // at the member's spot, facing the crowd
        // What stands on the floor at their spot (kit, rug, amp, wedges, mic stand, keyboard): a
        // sibling of Group in the same frame. It stays down when they rise and isn't there
        // while they float (SetStoryState).
        EntityHandle Backline;
        // The gear that comes loose in a fall (amps, wedges): each tumbles its own way beside
        // them (SetStoryState), from where it stands in the backline.
        struct LoosePiece
        {
            EntityHandle Entity;
            Vector3 Rest;
            glm::quat Turn{ 1.f, 0.f, 0.f, 0.f };
            float Seed = 0.f;
            // Its own size at rest: a wedge is a box sized by its scale, an amp a group at 1.
            Vector3 Scale = Vector3( 1.f, 1.f, 1.f );
        };
        std::vector<LoosePiece> Loose;
        EntityHandle HandMic;      // the singer's, in their hand while in the air (hidden otherwise)
        EntityHandle Rug;          // the drummer's: it stays behind when the kit leaves the floor
        EntityHandle Hardware;     // the drummer's stands, pedals and throne (one model)
        EntityHandle Keyboard;     // the keyboard player's
        Vector3 MicStandAt;        // where the mic stand stands, in the backline's space
        Performer Body;
        int Model = -1;            // which character (BandRoster::BodyIndex)
        Performer::Pose Pose;
        std::vector<TimedCueData> States;
        std::vector<float> Strums;
        std::vector<VenueData::SpanData> Frets;   // the fretting hand's position (m_member 0-19)
        std::vector<TimedCueData> Maps;           // "[map ...]": hand and strum maps
        std::array<std::vector<VenueData::SpanData>, 2> KeyHands;   // the keyboardist's: left, right (KeyHandAt)
        EntityHandle Tambourine;   // the singer's percussion, shown only while playing it
        EntityHandle Cowbell;
        EntityHandle Instrument;   // guitar or bass (a group), the mic for the singer
        float StringScale = 0.f;   // nut to bridge saddle in metres, also used by the neck camera
        float HangDepth = 0.f;     // how far ahead of the spine's base it hangs: against this player's belly
        // The guitar's pose relative to the figure's step (pose.Offset), damped: it hangs on a
        // strap and has weight, so it follows the torso's lean and bob without its jerks.
        // Two cascaded eases (a critically damped follow), the second stage drawn.
        // The guitar on its strap (SwingInstrument): springs on its place and its tilt.
        glm::vec3 GuitarAt{};
        glm::vec3 GuitarVelocity{};
        glm::quat GuitarTilt{ 1.f, 0.f, 0.f, 0.f };
        glm::vec3 GuitarSpin{};    // angular velocity, radians a second about each world axis
        bool GuitarHung = false;   // false: snap on the next swing (first frame, a seek)
        std::array<EntityHandle, 2> Sticks;
        EntityHandle MicStand;
        float Phase = 0.f;         // a per-member offset for idle motion
        bool GeneratedStrums = false; // use the drum part for dynamics, not the synthetic pulse
        Vector3 Spot;              // the plan's, whether they're there or not (where Carry has it)
        float Yaw = 180.f;
        float SeatHeight = 0.f;
        float WindExposure = 1.f;
        bool PowerStance = false;
        bool Gear = true;
        // At a desk or console (VenueSpot::Station): never off the mark, no mic, hands for the holds.
        bool Station = false;
        // A hand on something (Hold): where the thing is and how the hand lies on it, in the
        // member's own space; how far the hand has gone over to it (0 to 1) and where it is.
        struct HeldHand
        {
            bool Shown = false;
            glm::vec3 Target{ 0.f };
            glm::vec3 Palm{ 0.f, -1.f, 0.f };
            glm::vec3 Fingers{ 0.f, 0.f, 1.f };
            float Grip = 0.5f;
            float Watch = 0.f;
            float Weight = 0.f;
            glm::vec3 At{ 0.f };
        };
        std::array<HeldHand, 2> Held;
        // A seated driver's steering wheel (the spot's, in their own space at rest): the hub,
        // its axis toward them and the rim's radius. Zero radius: no wheel.
        glm::vec3 Wheel{ 0.f };
        glm::vec3 WheelAxis{ 0.f, 0.5f, -0.87f };
        float WheelRadius = 0.f;
        // Carried (Carry): the spot's turn since the scene was read, and the spring between the
        // deck and the body: how far the body is off its spot, and its own velocity.
        bool Carried = false;
        glm::quat CarryTurn{ 1.f, 0.f, 0.f, 0.f };
        glm::vec3 Jolt{ 0.f };
        glm::vec3 JoltVelocity{ 0.f };
        // Standing on what carries them (not seated, not the drummer): the feet stay planted on
        // the deck and the throw goes into the body above them (CarryPose), in their own space,
        // and the degrees it tips them forward and to their right.
        bool Planted = false;
        glm::vec3 Thrown{ 0.f };
        float ThrownLean = 0.f;
        float ThrownSide = 0.f;
    };
    // A carried member's group and backline placed on their spot, the body off it by the spring.
    void PlaceCarried( int inIndex );
    // How far PlaceCarried throws a body off its spot (unless it's planted) and the tip it gives
    // it about the feet; returns that tip in degrees.
    float SeatThrow( int inIndex, glm::vec3& outJolt, glm::quat& outTip ) const;

    void BuildDrums( VenueKit& inKit, Member& ioMember );
    void BuildStringed( VenueKit& inKit, Member& ioMember, bool inBass );
    void BuildVocals( VenueKit& inKit, Member& ioMember );
    void BuildKeys( VenueKit& inKit, Member& ioMember );
    void BuildMicStand( VenueKit& inKit, Member& ioMember, const Vector3& inPosition, float inHeight );
    void DeriveStrokes( const std::vector<NoteData>& inNotes );
    // Which crash each crash note is, for a chart that doesn't say (ioPieces: inNotes' pieces).
    void ChooseCrashes( const std::vector<const NoteData*>& inNotes, std::vector<Piece>& ioPieces ) const;
    void DeriveFallbacks( const VenueData& inVenue );
    void DerivePercussion( const VenueData& inVenue );
    void DeriveHarmonies( const VenueData& inVenue );
    const PercussionSpan* PercussionAt( double inSeconds ) const;
    float PercussionStrike( double inSeconds, double inBeat ) const;

    void UpdateDrums( Member& ioMember, double inSeconds, double inBeat, float inEnergy, float inDeltaTime );
    void UpdateStringed( Member& ioMember, int inIndex, double inSeconds, double inBeat, float inEnergy, float inDeltaTime );
    // Eases a guitar or bass toward where the torso holds it and places it; returns where it is.
    void SwingInstrument( Member& ioMember, const glm::vec3& inOffset, glm::vec3& ioPosition, glm::quat& ioRotation, float inDeltaTime );
    void UpdateVocals( Member& ioMember, double inSeconds, double inBeat, float inEnergy );
    void UpdateKeys( Member& ioMember, double inSeconds, double inBeat, float inEnergy );
    void UpdateKit( double inSeconds, float inDeltaTime );
    // A fall's dive (m_dive) laid over a playing pose, before the body stands in it: the back
    // arched, the head up to see where they're going, the legs trailing and kicking.
    // A planted carried member's throw (PlaceCarried) put into their pose: the body off the feet.
    void CarryPose( const Member& inMember, Performer::Pose& ioPose ) const;
    // The hands a member has on the scene's holds (Hold), after their own pose is applied: the
    // arms reach for what they hold, the head turns to it, and the body is posed again.
    void ApplyHolds( Member& ioMember, float inDeltaTime, bool inSnap );
    void DivePose( const Member& inMember, Performer::Pose& ioPose, bool inKeepLean ) const;
    // The tumble and dive alone (DivePose, once it is a fall).
    void DiveOnly( const Member& inMember, Performer::Pose& ioPose, bool inKeepLean ) const;
    // The bird (m_birdForm), laid over the dive: where a member hangs on the kit (the kit's own
    // space: the throne at the origin, the kit toward +z, the drummer's right +x), the body as it
    // hangs there (DivePose calls it), their hands on what they hold (before the body's Apply),
    // and each group and the kit moved into the shape (SetStoryState).
    bool BirdSeat( int inIndex, glm::vec3& outPosition, glm::quat& outRotation ) const;
    void BirdBody( int inIndex, const Performer::Pose& inPlaying, Performer::Pose& ioPose ) const;
    void BirdHands( Member& ioMember, int inIndex, Performer::Pose& ioPose, double inSeconds ) const;
    // --band-debug: the nearest that one member's head, trunk, arms (and the drummer's sticks)
    // come to another's in the bird, logged once a second.
    void BirdClearance( double inSeconds ) const;
    void PlaceBird( int inIndex );
    // Hanging aloft (m_aloft), laid over a playing pose before DivePose: nothing under the feet,
    // so the legs dangle and tread the air slowly, each out of step with the other.
    void FloatPose( const Member& inMember, Performer::Pose& ioPose ) const;
    // Something torn away toward the pull (SetPull), in its parent's space: inSince seconds after
    // the flag that takes it, it lets go at inSnap. Before that it strains toward the pull and
    // shakes (ioPosition moved, false returned: still held); after, it is gone down the line to
    // the pull, tumbling, and shrinks to nothing (true, outScale reaches zero at the end of flight).
    // outStrain is how hard it is being pulled before it goes, 0 to 1. inLinger: how many times
    // as long as usual it takes to get there.
    bool Torn( Transform& inParent, float inSince, float inSnap, float inSeed, glm::vec3& ioPosition, glm::quat& ioRotation, float& outScale, float* outStrain = nullptr, float inLinger = 1.f ) const;
    // An arm with nothing in its hand (after Torn has taken what it held, inSince seconds ago):
    // floating loose, flailing through a tumble, and in a dive swept back or stretched out ahead.
    void EmptyHand( const Member& inMember, int inIndex, int inSide, float inSince, Performer::Arm& outArm ) const;
    // When each thing goes, in seconds after its flag (SetPull).
    static float StripSnap( int inMember );
    // The kit taken or decaying (SetPull): for each piece (by DrumPiece), the stands and throne,
    // the drummer's seat and the two sticks, the seconds since it let go at inSeconds of the
    // song (negative: that long until it does; it strains for the last of that, Torn).
    enum : int { kKitHardware = 10, kKitUnseated = 11, kKitSticks = 12, kKitThings = 14 };
    using KitTimes = std::array<float, kKitThings>;
    KitTimes KitGone( double inSeconds ) const;

    // Where a piece is struck (the drummer's space): its middle, or where a hand's (0 left, 1
    // right) stick lands on it.
    glm::vec3 StrikePoint( Piece inPiece, int inHand = -1 ) const;
    glm::vec3 StickTip( int inLimb, double inSeconds, float& outLift ) const;
    const std::vector<VenueData::SpanData>& MicLines( int inMember ) const;
    // How far the singer is from the mic (0 at it, 1 out working the stage); outBreak numbers the break.
    float AwayFromMic( double inSeconds, uint32_t* outBreak = nullptr ) const;
    float StrumPhase( const Member& inMember, double inSeconds, int& outCount ) const;

    Transform* m_stage = nullptr;
    std::array<Member, VenueData::MemberCount> m_members;
    // SetStoryState's ghost as last applied, and each material's own look to go back to.
    struct GhostedMaterial
    {
        std::weak_ptr<Moonlight::Material> Material;
        Vector3 Emissive;
        float Opacity = 1.f;
        bool Transparent = false;
        float Rim = 0.f;
        bool Shell = false;
        // The singer's own (their body, not what they play): backlit through Free Bird's plea.
        bool Singer = false;
        bool Body = false;
    };
    std::vector<GhostedMaterial> m_ghosted;
    // How far the singer is a dark shape against the light (the plea's hand up into it, 0 to 1),
    // as last applied.
    float m_backlit = 0.f;
    // Place a member's group for a story pose and report whether the pose shows it.
    bool StoryPlacement( int inIndex, StoryPose inPose, float inSeconds, Vector3& outPosition, Vector3& outRotation, bool inBackline ) const;
    // Adds the StandardMaterials under inRoot that m_ghosted doesn't have yet; true if any were new.
    bool GatherGhosted( Transform& inRoot, bool inSinger = false, Transform* inBody = nullptr );
    float m_ghost = 0.f;
    // SetStoryState has the band (it places the members from then on).
    bool m_storied = false;
    // SetStoryState's fall as last set: how much of the band's hold is Falling (0 to 1), how long
    // the fall has lasted, and how far into the dive they are (0 the tumble, 1 head first).
    float m_fall = 0.f;
    float m_fallSeconds = 0.f;
    float m_dive = 0.f;
    // The bird (SetBird): asked for, which shape, and how far into it the fall is (0 to 1: they
    // come together over the first seconds of the fall, as the others would go head first).
    bool m_bird = false;
    int m_birdShape = 0;
    float m_birdSeconds = 0.f;
    float m_birdForm = 0.f;
    float m_air = 0.f;          // how far the band is in the air with its gear (a fall, or aloft)
    // How far the band hangs aloft (StoryPose Aloft, Reach, Shield), 0 to 1: the legs float
    // (FloatPose) on the song's clock (m_poseSeconds, set each Update).
    float m_aloft = 0.f;
    // How far the band lies on its back where it stands (StoryPose Down), 0 to 1: tipped over
    // about their spots, so nobody is off walking the stage (DivePose).
    float m_down = 0.f;
    // Visibility during Hidden to Down, before the instruments appear.
    float m_emergence = 1.f;
    float m_poseSeconds = 0.f;
    // The pull (SetPull): its point in the stage's space and in the world, and how long ago the
    // band was stripped and the kit taken (negative: not).
    glm::vec3 m_pull{ 0.f, 400.f, 0.f };
    Vector3 m_pullWorld{ 0.f, 400.f, 0.f };
    float m_stripped = -1.f;
    float m_kitTaken = -1.f;
    float m_kitDecay = -1.f;
    // The song's seconds each piece of the kit is last played at (by DrumPiece; never: far back).
    std::array<float, 10> m_kitLast{};
    // The fall is at the pull, not down (StoryPose Pulled is in the hold).
    bool m_pulled = false;
    // SetStretch's amount as last applied.
    float m_stretch = 0.f;
    // The singer's plea (StoryPose Reach, Shield) as last set: how far the free hand is up toward
    // the light (0 to 1), how far it has come across the eyes, and how long the pose has held.
    float m_reach = 0.f;
    float m_shield = 0.f;
    float m_reachSeconds = 0.f;
    std::array<std::vector<Stroke>, 4> m_strokes;       // per limb
    std::array<size_t, 4> m_strokeCursor{};
    std::array<KitPiece, 10> m_kit;                     // by DrumPiece
    std::vector<VenueData::SpanData> m_vocalNotes;
    std::vector<VenueData::SpanData> m_vocalPhrases;    // the chart's lyric lines (notes 105/106)
    std::vector<VenueData::SpanData> m_singalong;
    std::vector<PercussionSpan> m_percussion;
    std::vector<float> m_percussionHits;
    std::vector<BeatData> m_beats;
    std::vector<float> m_drumTimes;                     // every drum note, for activity
    float m_bpm = 120.f;
    double m_lastSeconds = -1000.0;
    // After the song's [music_end] / [end]: everyone takes the applause.
    float m_endTime = 1e9f;
};
