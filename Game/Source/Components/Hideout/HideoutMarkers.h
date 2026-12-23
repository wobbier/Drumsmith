#pragma once
#include "ECS/Component.h"
#include "ECS/ComponentDetail.h"
#include "Math/Vector3.h"
#include <string>

class PlayerProfile;
class Progression;

// Markers placed in a hideout room scene (Assets/Hideout/*.lvl; Docs/Hideout-and-Progression.md),
// read by the main menu's Hideout. Plain data, like the venue markers.


// Something in the room the player can go to: the kit plays a song, the practice pad opens the
// lessons and so on. The entity's position is what the camera looks at; ViewOffset is where the
// camera stands, relative to it, when the station is chosen.
class HideoutStation
    : public Component<HideoutStation>
{
    ME_REFLECTABLE( HideoutStation )
public:
    enum class Kind : int { Kit = 0, PracticePad, Radio, Laptop, TrophyWall, Mixer, GigBoard, Door, Wishlist, Records, Slots, Band, BandName, VocalTest };

    HideoutStation();

    virtual void Init() final;

    Kind Station = Kind::Kit;
    // The label over it; empty uses the station's usual name.
    std::string Label;
    Vector3 ViewOffset{ 0.f, 0.6f, -1.6f };
    float FieldOfView = 45.f;
    // Where the label (and the hover light) sits, from the entity's position: for a station whose
    // camera looks at something the overview can't see. All zero: on the station itself.
    Vector3 LabelOffset{ 0.f, 0.f, 0.f };
};
ME_REGISTER_COMPONENT_FOLDER( HideoutStation, "Hideout" )


// Where an unlockable item stands (CoreGame/Progression.h: an item's Slot). The entity and its
// children are the item: they are taken out of the room until the item is unlocked. A slot that
// no item names stays unless it needs a mod's definition. WhenLocked turns it around: a stand-in for the item (an outline in tape on
// the bench, a note saying what goes there) shown only until the item is unlocked.
class HideoutItemSlot
    : public Component<HideoutItemSlot>
{
    ME_REFLECTABLE( HideoutItemSlot )
public:
    HideoutItemSlot();

    virtual void Init() final;

    std::string Slot;
    bool WhenLocked = false;
    bool RequireDefinition = false;
    // Where the new items' tour stands to show it, from the middle of its pieces. All zero: back
    // from it toward the doorway, as far as its size needs.
    Vector3 ViewOffset{ 0.f, 0.f, 0.f };
};
ME_REGISTER_COMPONENT_FOLDER( HideoutItemSlot, "Hideout" )


// Life for a prop (Hideout::UpdateMotions): the entity's local rotation, scale or Light is moved
// every frame around how the scene left it. Most kinds can follow the radio instead of a clock
// (Music): the beat of the song it's playing (from the chart's beat grid) and how loud it is.
//   Sway     swings Amount degrees about Axis, Speed swings a second (a hanging bulb: put the
//            entity at the hook and the bulb below it). With Music, it nods on each beat instead.
//   Flicker  the Light dips at random by up to Amount (0..1); Speed is how restless it is. A
//            fluorescent tube: Amount 1 drops out completely now and then.
//   Pulse    the Light (or, without one, the scale) jumps by Amount on each beat and decays; with
//            no music, a slow glow at Speed.
//   Spin     turns about Axis at Speed degrees a second (a record, a fan).
//   Breathe  scales by Amount along Axis, Speed breaths a second (a sleeping cat).
//   Blink    the light or glow is on for a fraction Amount of each cycle at Speed Hz.
//            Without either, the whole prop switches on and off.
//   Bob      moves Amount metres along Axis on each beat (a speaker cone, a dancing toy), or
//            Speed bobs a second without music.
//   Pass     every 1 / Speed seconds (Phase: how far into that wait it starts), sweeps Amount
//            metres either way along Axis in 2.5 s while its Light swells and fades: a car's
//            headlights going past the window.
//   Hour, Minute, Second  a clock's hands: turned about Axis to the player's own clock (a full
//            turn is 12 hours, an hour, a minute). Put the entity at the clock's middle.
class HideoutMotion
    : public Component<HideoutMotion>
{
    ME_REFLECTABLE( HideoutMotion )
public:
    enum class Kind : int { Sway = 0, Flicker, Pulse, Spin, Breathe, Blink, Bob, Pass, Hour, Minute, Second };

    HideoutMotion();

    virtual void Init() final;

    Kind Motion = Kind::Sway;
    float Amount = 1.f;
    float Speed = 1.f;
    Vector3 Axis{ 0.f, 0.f, 1.f };
    // 0..1: where in its cycle it starts, so a row of the same thing doesn't move as one.
    float Phase = 0.f;
    bool Music = false;
};
ME_REGISTER_COMPONENT_FOLDER( HideoutMotion, "Hideout" )


// Where the player's drummer sits (the throne's position; the kit is built in front of them, the
// way Yaw faces: 180 faces -z). The drummer plays along with whatever the radio is playing, from that
// song's chart (Band), and sits idle at the kit between songs.
class HideoutDrummer
    : public Component<HideoutDrummer>
{
    ME_REFLECTABLE( HideoutDrummer )
public:
    HideoutDrummer();

    virtual void Init() final;

    // Which character plays (Band::CastSeed): the same one whatever the song.
    int Cast = 0;
    // Degrees about +y (Band: 180 faces -z). A field rather than the entity's rotation, which
    // comes back from its quaternion as whichever Euler angles it likes.
    float Yaw = 180.f;
    // How hard they go at it, 0 to 1 (Band::Update's energy).
    float Energy = 0.55f;
    // The kit gets better with the room: the drum shells' lacquer (the kick, snare and toms),
    // its metallic and roughness. All zero keeps the kit's own oxblood.
    Vector3 Finish{ 0.f, 0.f, 0.f };
    float FinishMetallic = 0.f;
    float FinishRoughness = 0.4f;
};
ME_REGISTER_COMPONENT_FOLDER( HideoutDrummer, "Hideout" )


// Where a band member hangs out in the room once the seat is filled (PlayerProfile::BandMembers):
// not playing, just there, in the look the player hired them in (the candidate's Body and
// Clothes). The entity's position is the figure's root: the feet standing, the hips' place on
// the seat sitting. Nobody in the seat, nobody here.
class HideoutMember
    : public Component<HideoutMember>
{
    ME_REFLECTABLE( HideoutMember )
public:
    // Lounge: sat back on a couch. Perch: sat forward on a stool or a case, elbows on the knees.
    // Stand: on their feet, weight on one leg. Floor: sat on the floor, knees up, leaning back on
    // their hands.
    enum class Rest : int { Lounge = 0, Perch, Stand, Floor };

    HideoutMember();

    virtual void Init() final;

    // The seat (Progression's audition seats): "bass", "guitar", "vocals" or "keys".
    std::string Seat;
    Rest How = Rest::Lounge;
    // Degrees about +y, 0 facing +z (a field, as HideoutDrummer's).
    float Yaw = 0.f;
    // Sitting: the hip joints' height (a couch's cushion is about 0.6 m, so 0.68).
    float SeatHeight = 0.68f;
    // On their phone: both hands holding it, the head down to it, looking up now and then.
    bool Phone = false;
    // Which way they glance now and then (room space; all zero: just ahead).
    Vector3 LookAt{ 0.f, 0.f, 0.f };
};
ME_REGISTER_COMPONENT_FOLDER( HideoutMember, "Hideout" )


// What the room's radio plays through (RoomSpeaker, AudioPack::SetSpeaker): the sound standing at
// it, which gets better with the room. A boombox plays a narrow band, honks in the mids, breaks
// up and is near mono; a hi-fi plays the song as it is (the defaults). Across the room it's
// narrower still. One per room, on the radio's station; a room without one plays the song clean.
class HideoutSpeaker
    : public Component<HideoutSpeaker>
{
    ME_REFLECTABLE( HideoutSpeaker )
public:
    HideoutSpeaker();

    virtual void Init() final;

    float LowCut = 20.f;
    float HighCut = 20000.f;
    float Honk = 0.f;
    float HonkAt = 1500.f;
    float Width = 1.f;
    float Drive = 0.f;
};
ME_REGISTER_COMPONENT_FOLDER( HideoutSpeaker, "Hideout" )


// Part of the band's name in the room (the bedsheet, the kick head): shown only while the band has
// no name (Unnamed: the "BAND NAME TBD" pictures) or only once it has one (Named: a blank sheet,
// and a TextRenderer, whose Text becomes the name). PlayerProfile::BandName.
class HideoutBandName
    : public Component<HideoutBandName>
{
    ME_REFLECTABLE( HideoutBandName )
public:
    enum class When : int { Unnamed = 0, Named };

    HideoutBandName();

    virtual void Init() final;

    When Show = When::Named;
    // A TextRenderer's size is cut down so a name this many letters long (or longer) still fits.
    int FitLetters = 9;
};
ME_REGISTER_COMPONENT_FOLDER( HideoutBandName, "Hideout" )


// The room's overview: where the camera stands when no station is chosen. It looks along the
// entity's local +Z. One per room.
class HideoutView
    : public Component<HideoutView>
{
    ME_REFLECTABLE( HideoutView )
public:
    HideoutView();

    virtual void Init() final;

    float FieldOfView = 55.f;
    // The first time the menu opens in a session, the camera starts here (looking at IntroTarget)
    // and comes to the overview: down the stairs, into the room. Off when IntroEye is all zero.
    Vector3 IntroEye{ 0.f, 0.f, 0.f };
    Vector3 IntroTarget{ 0.f, 0.f, 0.f };
};
ME_REGISTER_COMPONENT_FOLDER( HideoutView, "Hideout" )


// Where the camera looks from while a category of the front-end menu (UI/FrontEndMenu.h) is
// highlighted or open: Zone names the category's zone ("play", "collection", "arcade", "band",
// "settings"; Assets/UI/FrontEnd.json). The entity is the eye; it looks along local +Z, as
// HideoutView does. A zone without one is framed from its stations (Hideout/ZoneFraming.h).
// Its own type, not a HideoutView: the room takes any HideoutView as its overview.
class HideoutZone
    : public Component<HideoutZone>
{
    ME_REFLECTABLE( HideoutZone )
public:
    HideoutZone();

    virtual void Init() final;

    std::string Zone;
    float FieldOfView = 50.f;
};
ME_REGISTER_COMPONENT_FOLDER( HideoutZone, "Hideout" )


// Part of the room that is only there sometimes. Day and Night follow the player's clock (day is
// 7:00 to 19:00; the hideout debug menu and --hideout-time day|night override it): the sun through
// the window by day, the streetlight by night. MovingIn is the first visit after moving into the
// room (boxes not unpacked yet), Settled every visit after. Menu is there only in a room without
// a library shelf: where there is one (HideoutRecords), its real records take the place of these.
class HideoutWhen
    : public Component<HideoutWhen>
{
    ME_REFLECTABLE( HideoutWhen )
public:
    enum class When : int { Day = 0, Night, MovingIn, Settled, Menu, Story, Gig, Member };

    HideoutWhen();

    virtual void Init() final;

    When Show = When::Night;
    // Progression dressing reads the record, independent of what is open to play.
    std::string Id;         // Story set, side gig or band seat
    int Songs = 0;          // Story: songs beaten, or the whole set when zero
    std::string Candidate;  // Member: only this hire, or anyone when empty
    bool Invert = false;    // Show the earlier version of the prop

    bool MatchesProgress( const Progression& inProgression, const PlayerProfile& inProfile ) const;
};
ME_REGISTER_COMPONENT_FOLDER( HideoutWhen, "Hideout" )


// Words in the room that come from the player (a TextRenderer on the same entity; Hideout keeps
// its Text up to date): the song on the radio's display, the songs on the setlist taped to the
// floor, the wishlist on the wall with what's been ticked off.
//   NowPlaying   the radio's song: "TITLE - ARTIST"
//   RecentSong   the Line-th song played most recently (0 the latest), else what the radio played
//   SongsPlayed, FullCombos, GigsPlayed, LessonsPassed   a count
//   Wishlist     the item named by Item (or the Line-th unlockable one): "[x] Practice pad" once
//                it's in, "[ ] ..." before
//   NextGoal     what to do next, as the header says it
//   BandName     the band's name, or "BAND NAME TBD"
//   Clock        the time, "21:47"
class HideoutReadout
    : public Component<HideoutReadout>
{
    ME_REFLECTABLE( HideoutReadout )
public:
    enum class Source : int { NowPlaying = 0, RecentSong, SongsPlayed, FullCombos, GigsPlayed, LessonsPassed, Wishlist, NextGoal, BandName, Clock };

    HideoutReadout();

    virtual void Init() final;

    Source Show = Source::NowPlaying;
    int Line = 0;
    // Wishlist: the item's id (Assets/Progression/Progression.json).
    std::string Item;
    // Put before the value ("SONGS: ").
    std::string Prefix;
    // Longer text is cut to this many letters (with "..."), 0 for no limit.
    int MaxLetters = 0;
    bool Upper = false;
    // NowPlaying: scrolls through a longer title instead of cutting it, a letter every this many seconds.
    float Scroll = 0.f;
};
ME_REGISTER_COMPONENT_FOLDER( HideoutReadout, "Hideout" )


// Where the room keeps records (Docs/Hideout-and-Progression.md → The library's shelf, and → The
// room's record displays). With Library set, the song library (which loads the player's room
// behind it) fills it with the library's list in its order: a window of Slots records around the
// hovered song, which slides out to show its cover. The entity's position is the middle of the
// run, at the bottom of the records. Directions are room space (an entity's Euler angles come back
// from its quaternion as any equivalent set, so they aren't used). Of the markers the room keeps
// (a locked shelf's stand-in crate has one too), the library takes the first with Library set.
//
// Without Library it is one of the room's own displays of the player's collection, built when the
// room loads (Hideout::BuildRecords), each record wearing its album art:
//   Shelf, Crate  records standing in a row from the front (-Along) back, covers to the front,
//                 leaning back by Lean; the entity is the middle of a full run (Capacity of them),
//                 at the bottom of the records. Tapes stand in the row as cassettes.
//   Tapes         the same, for a unit of tapes (a shoebox, a rack).
//   Wall          the most played records, from Rank: covers facing Out, in rows of Columns along
//                 Along, the entity the middle of the whole grid.
//   Turntable     a record on the platter at the entity, spinning while the radio plays, its label
//                 the radio song's art. Sleeve.x is the record's width.
// A display naming a Unit is that storage unit (RecordStorageUnit::Id): a row shows the unit's
// records (two rows of one unit share them, in scene order), and until the unit is in the room
// the entity and everything under it (the crate, the shoebox) are taken out of it.
class HideoutRecords
    : public Component<HideoutRecords>
{
    ME_REFLECTABLE( HideoutRecords )
public:
    // How the records are kept. The library builds Shelf and Crate (records standing in a row);
    // without Library, all five are the room's own displays of the collection.
    enum class Kind : int { Shelf = 0, Crate, Wall, Tapes, Turntable };

    HideoutRecords();

    virtual void Init() final;

    Kind Mode = Kind::Shelf;
    bool Library = true;
    // The collection's storage unit it shows (RecordStorageUnit::Id) and how many records it
    // holds (0: the rest of its unit, or of the list), for the room's own displays; the library's
    // shelf doesn't use them.
    std::string Unit;
    int Capacity = 0;
    // A wall's first rank (0: the most played); a row without a Unit's first record of the
    // collection (in shelf order).
    int Rank = 0;
    // A wall's records a row (0: one row).
    int Columns = 0;
    // A row's records whose covers are printed, from the front (0: all); the rest show only their
    // tops and spines, as behind the front few in a crate. Fewer textures to load.
    int Covers = 0;
    // A row lies in a pile instead, covers up, Spacing apart going up (a stack of tapes).
    bool Stack = false;
    // A wall's frames' colour; all zero: no frame (sleeves on the bare wall).
    Vector3 Frame{ 0.f, 0.f, 0.f };
    // A wall's records hang up to this many degrees off straight, each its own way (taped up).
    float Crooked = 0.f;
    // A wall: the gold pressings first, in their most-played order.
    bool GoldFirst = false;
    // The run, first record to last, and the way a record comes out (into the room; up for a crate).
    Vector3 Along{ 0.f, 0.f, 1.f };
    Vector3 Out{ -1.f, 0.f, 0.f };
    float Spacing = 0.035f;
    // Records on show at once, the hovered one in the middle (odd).
    int Slots = 13;
    // A record's full size: across the cover, its height, its thickness.
    Vector3 Sleeve{ 0.31f, 0.31f, 0.006f };
    // How far the hovered record comes out of the run, and rises, before it is held up to the
    // camera. It always comes out at least far enough to clear its neighbours.
    float SlideOut = 0.2f;
    float Lift = 0.03f;
    // How far the resting records lean back, degrees.
    float Lean = 6.f;
    // The library's camera: where it stands from the entity (room space; back far enough to
    // show the room), its vertical field of view, and where across the screen (0 left .. 1
    // right) the run and the record held up over it sit.
    Vector3 ViewOffset{ -2.f, 0.75f, -0.9f };
    float FieldOfView = 40.f;
    float ScreenX = 0.585f;
};
ME_REGISTER_COMPONENT_FOLDER( HideoutRecords, "Hideout" )
