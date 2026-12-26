#pragma once
#include "CoreGame/AudioPack.h"
#include "CoreGame/BandRoster.h"
#include "CoreGame/RecordCollection.h"
#include "CoreGame/TrackList.h"
#include "ECS/EntityHandle.h"
#include "Hideout/GigBoardNav.h"
#include "Hideout/GigPreview.h"
#include "Hideout/HangoutMotion.h"
#include "Hideout/RecordDisplayPlan.h"
#include "JSON.h"
#include "Venue/Band.h"
#include "Venue/VenueKit.h"
#include "Math/Vector2.h"
#include "Math/Vector3.h"
#include <glm/gtc/quaternion.hpp>
#include <future>
#include <map>
#include <string>
#include <vector>

class RmlUiCore;
class World;
class Entity;
struct ProgressionAudition;
struct ProgressionGig;
struct ProgressionStorySet;
class Transform;
class Camera;
namespace Moonlight { class Texture; }

// The main menu's room (Docs/Hideout-and-Progression.md): the hideout tier's scene loaded behind
// the menu, its unlocked items, the camera flying between the stations, and the labels over them
// in the "main_menu" model. MainMenuController owns one and hands it the events it doesn't know.
class Hideout
{
public:
    // What choosing a station asks of the menu.
    enum class Action { None, OpenLibrary, OpenSettings, ShowRadio, OpenDLC, OpenSlots, Quit };

    Hideout() = default;
    // Gives the radio back its full sound.
    ~Hideout();

    // Loads the profile's room under the menu camera's world. False (and the old flat menu
    // stays) when there is no room to load. inLibrary starts at the song library's shelf
    // (SetLibraryMode), with the hideout's own arrival left for when it is first shown.
    bool Start( World& inWorld, const EntityHandle& inCamera, bool inLibrary = false );
    void Clear();
    bool IsReady() const { return m_ready; }
    // The room again, from the profile as it is now (the debug menu's changes). inEvaluate runs
    // the progression rules first, as coming back to the menu does.
    bool Reload( bool inEvaluate );
    // The camera's way in again (HideoutView::IntroEye), when the room has one.
    void ReplayIntro();
    // The new items' tour through these items (ids), or every unlocked item in the room.
    void Tour( const std::vector<std::string>& inItems );

    // Day or night in the room (HideoutWhen): the player's clock unless overridden.
    enum class TimeOfDay : int { Auto = 0, Day, Night };
    static TimeOfDay& TimeOverride();
    static bool IsDay();
    // Seconds since midnight on the room's clock (the player's, or a time of day the override picked).
    static double ClockSeconds();

    // Event names Update may hand to HandleEvent.
    static const std::vector<const char*>& Events();
    // Sets every value the page binds, before the first Update (RmlUi reloads a page whose model
    // gains a key later).
    static void RegisterModel( RmlUiCore& inUi, const char* inModel );

    // The camera, the labels' places, the panels. Returns what the menu should do this frame.
    Action Update( float inDeltaTime, RmlUiCore& inUi, const char* inModel );
    // True when it was one of the hideout's events.
    bool HandleEvent( const std::string& inEvent, const json& inArgs, RmlUiCore& inUi, const char* inModel );
    // The station whose label the pointer (or focus) is on: it's lit a little. -1: none.
    void Hover( int inStation ) { m_hover = inStation; }
    // Escape: closes a panel or leaves a station. False when there was nothing to leave.
    bool Back();
    // The hideout debug menu (F2; Hideout/HideoutDebug.cpp): non-Retail builds, or --hideout-debug.
    static bool DebugAllowed();
    // Back to the overview (the settings panel closed).
    void ReturnToOverview() { Choose( -1 ); }
    // The open panel: "", "records" (STATS), "gigs", "wishlist", "collection" (RECORDS), "radio".
    const std::string& Panel() const { return m_panel; }
    // The front-end menu's label and hint for each station kind it names (FrontEnd.json): a
    // station's panel is titled as the menu calls it, whatever the room or KindName says.
    void SetPanelLabels( std::map<int, std::pair<std::string, std::string>> inLabels ) { m_panelLabels = std::move( inLabels ); }

    // The song library is a page over the same room (MainMenuController and
    // TrackListMenuController; Docs/Hideout-and-Progression.md → The library's shelf): the camera
    // flies to its shelf (HideoutRecords) and back. While it is up, UpdateLibrary runs instead of
    // Update: nothing is saved and no RmlUi model is written.
    void SetLibraryMode( bool inOn );
    void UpdateLibrary( float inDeltaTime );
    // Flies to the room's first station of that kind, as picking its label does. False when the
    // room has none.
    bool ChooseKind( int inKind );
    // The room has a station of that kind (HideoutStation::Kind): the menu lists its entry.
    bool HasStation( int inKind ) const;
    // The overview with nothing over it (no station picked, no panel, notice, intro, tour, band
    // panel or naming, the overlay not hidden, not the library): the menu's lists are up.
    bool AtOverview() const;
    // The front-end menu as the room shows it (MainMenuController fills it every frame;
    // Docs/Hideout-and-Progression.md → The front-end menu over the room): a label floats over
    // each entry's prop (one with no prop here sits in the corner), the focused entry's prop is
    // lit, and while the keys or the kit lead the camera turns a little toward it.
    struct MenuView
    {
        bool Shown = false;         // the labels are up (the overview with nothing over it)
        struct Tag
        {
            std::string Label;
            std::string Entry;      // the entry's id
            int Kind = -1;          // the prop's HideoutStation::Kind; -1: a corner label
        };
        std::vector<Tag> Tags;      // every label, in the menu's order
        std::string Focus;          // the entry the focus is on: its prop is lit
        bool Lean = false;          // the camera turns toward the focused entry's prop
    };
    void SetMenuView( MenuView inView ) { m_menuView = std::move( inView ); }
    // The laptop's screen shows the song store (a UISurface page; MainMenuController opens it
    // once Update returns Action::OpenDLC): the room has one.
    bool HasLaptopScreen() const;
    // The slot machine's screen (a UISurface page with a SlotMachineController; MainMenuController
    // opens it once Update returns Action::OpenSlots): the room has one.
    bool HasSlotsScreen() const;
    // A song on the shelf: its track (an index into TrackDatabase's list) and what it's owned on.
    struct ShelfRecord
    {
        int Track = -1;
        RecordFormat Format = RecordFormat::None;
    };
    // The library's list, in its order, and the hovered song (a track index; -1: the first).
    void SetShelf( std::vector<ShelfRecord> inRecords, int inSelectedTrack );
    // The hovered song: its record slides out. A track not on the shelf leaves it as it is.
    void SelectRecord( int inTrack );
    // The room has a shelf for the library.
    bool HasShelf() const { return m_shelf.Has; }

    // The room's own displays of the player's collection as built when it loaded (HideoutRecords
    // without Library; Hideout::BuildRecords), in scene order: the marker, the storage unit it is
    // part of, where it is and which way it runs (room space), and the records it shows, in its
    // order. A display whose unit isn't in the room yet isn't here.
    struct RecordDisplay
    {
        std::string Name;       // the marker entity's name
        int Mode = 0;           // HideoutRecords::Kind
        std::string Unit;
        bool UnknownUnit = false;   // Unit names no storage unit of the rules (it shows nothing)
        int Capacity = 0;       // the marker's (0: the rest of its unit or list)
        Vector3 Centre;         // the marker's position
        Vector3 Along;
        Vector3 Out;
        std::vector<RecordEntry> Records;
    };
    const std::vector<RecordDisplay>& RecordDisplays() const { return m_displays; }

private:
    struct Station
    {
        int Kind = 0;
        std::string Label;
        Vector3 Position;
        Vector3 LabelAt;        // Position + HideoutStation::LabelOffset: the label and hover light
        Vector3 ViewOffset;
        float FieldOfView = 45.f;
        // A screen at the station with a page on it (UISurface): the camera frames it instead.
        EntityHandle Screen;
        EntityHandle Poster;    // GigBoard only, the open print in front of the cork.
        EntityHandle Handbills; // The three prints and tacks visible from across the room.
        EntityHandle Handbill;  // The next booking, visible from across the room.
    };
    struct Pose
    {
        Vector3 Eye;
        Vector3 Target;
        float FieldOfView = 55.f;
    };

    // Start's work, and Reload's: the room's scene, its markers, the drummer.
    bool Load( bool inEvaluate );
    // The player is in the hideout itself, in a room just loaded or for the first time since:
    // its intro, the new items' tour, the notices, the capture flags.
    void Arrive( bool inIntro );
    void Choose( int inStation );
    static float WindowAspect();
    static float FitToWindow( float inVerticalDegrees );
    Pose PoseOf( int inStation ) const;
    // Square on to a station's screen, filling most of the picture.
    bool PoseOfScreen( const Station& inStation, Pose& outPose ) const;
    void ApplyCamera( float inDeltaTime );
    // The menu music as the radio in the room plays it: muffled and off to its side from across
    // the room, all the room's speaker can play once the camera is at it (TrackRadio::SetSpeaker).
    void ApplyRadio( float inDeltaTime );
    // The band's name on the bedsheet and the kick (HideoutBandName), from PlayerProfile::BandName.
    void ApplyBandName();
    // The radio's beat and loudness (m_music), then every HideoutMotion in the room.
    void UpdateMusic( float inDeltaTime );
    void UpdateMotions( float inDeltaTime );
    // The player's drummer at the kit (HideoutDrummer): rebuilt for each song the radio plays,
    // from that song's chart, and played along with the radio's position.
    void UpdateDrummer( float inDeltaTime );
    void BuildBand( const TrackData* inTrack );
    // Depth of field on the menu camera: focused on whatever the camera is looking at.
    void UpdateFocus( float inDeltaTime );
    // The label pass: the menu's labels (menu_tags), each projected through the camera onto its
    // prop and pushed apart where two would overlap; one with no prop here is a corner label.
    void UpdateLabels( RmlUiCore& inUi, const char* inModel );
    MenuView m_menuView;
    // The room's HideoutZone markers, by zone id (the rooms' layout; no view uses them yet).
    std::map<std::string, Pose> m_zones;
    // Where a prop of a kind is for the menu: its label point and the station (-1 none) when the
    // room has the station; else, for Band and BandName, what stands in (the band members' spots,
    // the band's name on the wall).
    bool PropPoint( int inKind, Vector3& outTag, int& outStation, std::vector<Vector3>* outPoints ) const;
    // The camera's goal while no station is chosen: the overview, turned a little toward the
    // focused label's prop while the keys or the kit lead (MenuView::Lean).
    Pose MenuPose() const;
    struct TagSpot
    {
        std::string Label;
        std::string Entry;
        int Station = -1;
        bool Corner = false;    // no prop here: drawn in the corner, not over the room
        Vector3 At;
    };
    std::vector<TagSpot> m_tags;
    // The focused entry's prop, lit like a hovered label (m_hover wins).
    bool m_menuLit = false;
    Vector3 m_menuLitAt;
    // The words in the room that come from the player (HideoutReadout).
    void UpdateReadouts( float inDeltaTime );
    void FillRecords( RmlUiCore& inUi, const char* inModel ) const;
    void FillGigs( RmlUiCore& inUi, const char* inModel );
    void BuildGigBoard( Station& inStation );
    void UpdateGigBoard( float inDeltaTime, RmlUiCore& inUi, const char* inModel );
    void FillPoster( RmlUiCore& inUi, const char* inModel, int inIndex );
    void UpdateGigPreview( float inDeltaTime, RmlUiCore& inUi, const char* inModel, bool inInteractive );
    // The wishlist: every item, whether it's in, and how to get the ones that aren't.
    void FillWishlist( RmlUiCore& inUi, const char* inModel ) const;
    std::string NextGoal() const;
    // The debug menu (HideoutDebug.cpp): its rows, and what its buttons do.
    void DebugUpdate( RmlUiCore& inUi, const char* inModel );
    bool DebugEvent( const std::string& inEvent, const json& inArgs, RmlUiCore& inUi, const char* inModel );

    bool m_ready = false;
    World* m_world = nullptr;
    EntityHandle m_camera;
    std::vector<EntityHandle> m_roots;
    std::vector<Station> m_stations;
    Pose m_overview;
    Pose m_current;
    bool m_hasCurrent = false;
    int m_chosen = -1;
    // Seconds since the station was chosen: its action runs once the camera is nearly there.
    float m_chosenAge = 0.f;
    bool m_actionDone = true;
    // The open panel: "", "records", "gigs", "radio".
    std::string m_panel;
    std::vector<std::string> m_notices;
    bool m_noticeShown = false;
    // The wall and the lifted print are surfaces that share the same navigation and booking.
    VenueKit m_gigKit;
    GigBoardNav m_gigNav;
    GigPreview m_gigPreview;
    int m_wallSong = -1;
    Vector2 m_gigPointer;
    bool m_gigPointerMoved = false;
    float m_posterTime = 0.f;
    int m_gigFocus = -1;       // level waiting for its surface and autofocus row
    struct GigSong
    {
        std::string Title, Artist, State, Detail, Play;
        std::string Percent, Grade;
        bool Open = false;
        bool Beaten = false;
        bool Practise = false;
    };
    struct BoardRow
    {
        const ProgressionAudition* Audition = nullptr;
        const ProgressionStorySet* Story = nullptr;
        const ProgressionGig* Gig = nullptr;
        std::vector<int> Setlist;
        std::vector<int> RadioTracks;
        bool Finished = false;
        bool GetCampaign = false;
        std::string Print, Name, Description, Edition, Detail, State, Need;
        bool Booked = false;
        bool Proposed = false;
        std::vector<GigSong> Songs;
        int NextSong = 0;
    };
    std::vector<BoardRow> m_board;
    // The menu's labels and hints by station kind (SetPanelLabels).
    std::map<int, std::pair<std::string, std::string>> m_panelLabels;
    // The wishlist's SHOW ME: the row it was pressed on, and the panel comes back to it once the
    // camera has shown the item (m_wishReturn), landing there (m_wishKeep).
    int m_wishAt = 0;
    bool m_wishReturn = false;
    bool m_wishKeep = false;
    std::string m_status;
    float m_radioOpen = 0.f;
    // What the room's radio plays through (HideoutSpeaker): better with each room.
    RoomSpeaker m_speaker;
    // The hover light (a soft point light over the station whose label is under the pointer).
    int m_hover = -1;
    EntityHandle m_highlight;
    float m_highlightLevel = 0.f;
    Vector3 m_parallax;
    // New items' tour: after the notice, the camera visits each item just unlocked.
    struct Reveal
    {
        std::string Label;      // "NEW: Practice pad", "SOON: Neon sign"
        std::string How;        // a second line: how to get it
        Vector3 Centre;
        float Size = 0.f;       // how far its pieces reach from the centre, metres
        Vector3 View;           // where the camera stands, from the centre (HideoutItemSlot::ViewOffset, or RevealView's)
        float Seconds = 2.6f;
        std::string Slot;       // the item's slot: its own pieces never stand in the way
        bool Placed = false;    // View worked out (as the reveal comes up)
    };
    // Where the tour's camera stands to see a slot's item, from its centre: the slot's own
    // ViewOffset, or the first spot round it from the doorway's side whose line to it is clear
    // of the room's furniture (m_obstacles), other than the item's own pieces.
    Vector3 RevealView( const std::string& inSlot, const Vector3& inCentre, float inSize, const Vector3& inView ) const;
    // What's drawn in the room big enough to stand in the camera's way, as boxes (a sphere,
    // cylinder or capsule as the box round it, a model's piece as its bounds), and the item slot
    // each belongs to, if any. Gathered as each reveal comes up.
    struct Obstacle
    {
        glm::vec3 Centre;
        glm::quat Rotation = glm::quat( 1.f, 0.f, 0.f, 0.f );
        glm::vec3 Half;
        std::string Slot;
        bool Small = false;     // too small to hide anything: it only keeps the camera away
    };
    std::vector<Obstacle> m_obstacles;
    void GatherObstacles();
    std::vector<Reveal> m_reveals;
    int m_reveal = -1;          // the one being shown; -1 before the tour, m_reveals.size() after it
    float m_revealAge = 0.f;
    Pose PoseOfReveal( const Reveal& inReveal ) const;
    // The first visit's camera move (HideoutView's IntroEye): seconds into it, < 0 when there's none.
    float m_intro = -1.f;
    Pose m_introFrom;
    bool m_hasIntro = false;
    static constexpr float kIntroSeconds = 4.5f;
    // The move to the library's shelf and back (SetLibraryMode): seconds into it, < 0 when
    // there's none, and how high it arcs over the higher of its ends.
    float m_flight = -1.f;
    Pose m_flightFrom;
    static constexpr float kFlightSeconds = 0.8f;
    static constexpr float kFlightRise = 0.45f;
    // The first visit after moving into this room (PlayerProfile::SeenTier): the boxes are out.
    bool m_movingIn = false;
    // Every item slot in the room (not the stand-ins), the locked ones' too: where its pieces
    // are, how big, and where it's best seen from. The tour and the wishlist's SHOW ME use them.
    struct SlotView
    {
        std::string Slot;
        Vector3 Centre;
        float Size = 0.f;
        Vector3 View;
    };
    std::vector<SlotView> m_slots;
    // The wishlist's SHOW ME: the camera to where the item is (or will be), with how to get it.
    void ShowItem( int inItem );

    // A prop's motion and how the scene left it.
    struct Motion
    {
        EntityHandle Entity;
        int Kind = 0;
        float Amount = 1.f;
        float Speed = 1.f;
        Vector3 Axis;
        float Phase = 0.f;
        bool Music = false;
        Vector3 BaseEuler;
        Vector3 BasePosition;
        Vector3 BaseScale;
        float BaseIntensity = 0.f;
        bool HasLight = false;
        // A glowing mesh on the same entity (StandardMaterial): its emissive follows the Light's
        // motion, or is the motion when there's no Light.
        float BaseEmissive = 0.f;
        bool HasEmissive = false;
        // Flicker: the current dip and how long it lasts.
        float Dip = 0.f;
        float DipLeft = 0.f;
        uint32_t Random = 1;
    };
    std::vector<Motion> m_motions;
    float m_time = 0.f;

    // What the radio is playing, as the room hears it.
    struct MusicClock
    {
        const void* Track = nullptr;      // the song the beats are for
        std::vector<float> Beats;         // seconds
        std::vector<bool> Measures;       // a bar starts on this beat
        bool HasBeat = false;             // the song is playing and has a beat grid
        int Beat = 0;                     // the beat it's in
        float BeatPhase = 0.f;            // 0..1 through it
        float SinceBeat = 10.f;           // seconds since it started
        bool Downbeat = false;
        float Envelope = 0.f;             // 1 on the beat, decaying (louder songs hit harder)
        float Level = 0.f;                // smoothed loudness, 0..1
    };
    MusicClock m_music;
    // A song's beat grid being read from its chart file, off the main thread (parsing a chart
    // takes milliseconds, and the library's previews change song with every hover).
    struct BeatGrid
    {
        std::vector<float> Beats;
        std::vector<bool> Measures;
    };
    std::future<BeatGrid> m_beatRead;
    const void* m_beatReadTrack = nullptr;
    bool m_beatReadWanted = false;

    struct Readout
    {
        EntityHandle Entity;
        int Source = 0;
        int Line = 0;
        std::string Item;
        std::string Prefix;
        int MaxLetters = 0;
        bool Upper = false;
        float Scroll = 0.f;
        std::string Shown;
    };
    std::vector<Readout> m_readouts;
    float m_readoutTime = 0.f;
    // PlayerProfile::RecentSongs as the songs' names (looked up when the list changes).
    std::vector<std::string> m_recentKeys;
    std::vector<std::string> m_recentNames;

    // The debug menu: open, the overlay hidden for a clean look at the room, the player's own
    // profile as it was before the menu changed anything (put back by its Restore button).
    bool m_debugOpen = false;
    bool m_overlayHidden = false;
    // Free look (the debug menu): the camera flown by hand. Right-drag looks, WASD moves, Q/E
    // down and up, Shift faster, the wheel zooms; Escape leaves it.
    bool m_freeLook = false;
    Vector3 m_freeEye;
    float m_freeYaw = 0.f;
    float m_freePitch = 0.f;
    float m_freeFov = 60.f;
    Vector2 m_freeMouse;
    bool m_freeDragging = false;
    void SetFreeLook( bool inOn );
    void UpdateFreeLook( float inDeltaTime );
    bool m_debugHasBackup = false;
    json m_debugBackup;
    std::string m_debugStatus;
    // The debug menu's campaign and records rows: the story set shown (an index into
    // Progression::StorySets; -1 until the menu first opens, then the player's next set) and the
    // song the record buttons change (a song key, as PlayerProfile::Songs; empty for none).
    int m_debugSet = -1;
    std::string m_debugSong;
    // What those rows show, worked out again (DebugRefresh) after every debug change and when the
    // menu opens, not every frame: the collection is a pass over the library.
    struct DebugSongRow
    {
        std::string Key;    // empty: the library has no chart for it
        std::string Name;
        std::string State;
        bool Beaten = false;
    };
    bool m_debugDirty = true;
    std::vector<DebugSongRow> m_debugRows;
    std::string m_debugSetName;
    std::string m_debugSongLine;
    std::string m_debugOwnedLine;
    void DebugRefresh();

    struct BandNamePart
    {
        EntityHandle Entity;
        bool Named = true;
        int FitLetters = 9;
        Vector3 Scale;
        float TextSize = 0.f;
    };
    std::vector<BandNamePart> m_bandNameParts;
    bool m_naming = false;

    // The band panel (THE BAND under the goal): every hired member, and one made over at a time.
    // The draft is what the panel shows and the room's figure wears while it's open; KEEP IT
    // writes it to the profile (PlayerProfile::MemberLooks, through BandRoster::Keep), anything
    // else puts the member back as saved.
    bool m_rosterOpen = false;
    std::string m_rosterSeat;           // the member being made over; empty: the list
    std::string m_rosterHover;          // the seat whose name is under the pointer (or focused) in the list
    // Outlines the figure (or the drummer) whose name is pointed at in the band panel.
    void UpdateRosterHover();
    BandRoster::Member m_rosterDraft;
    int m_rosterOtherSkin = -1;   // last skin from the other palette while editing this member
    std::string m_rosterStatus;
    // The member row the list lands on: the player first, then the one last opened.
    int m_rosterAt = 0;
    // AS THEY CAME just put the draft back (its row goes): the rows land on KEEP IT, not BODY.
    bool m_rosterReset = false;
    void OpenRoster( const std::string& inSeat, RmlUiCore& inUi, const char* inModel );
    // Back to the list (inClose: closes the panel too), the member's figure as saved.
    void LeaveRoster( bool inClose );
    void FillRoster( RmlUiCore& inUi, const char* inModel );
    // The camera on the member being made over, in front of them, the panel to their left: a
    // figure at inFeet facing inYaw with its head at inHead, clear of the drummer and kit (unless
    // inSkipDrummer) and of every member but inSkipMember.
    Pose PoseOfFigure( const glm::vec3& inFeet, float inYaw, const glm::vec3& inHead, bool inStanding, float inSeatHeight, int inSkipMember, bool inSkipDrummer ) const;
    Pose PoseOfMember( int inMember ) const;
    // Where the camera goes while the band panel has someone open: false when it has nobody, or
    // nobody this room shows (a hired member with no spot here).
    bool RosterPose( Pose& outPose ) const;
    // The room's figure for the member being made over (into m_members), -1 when this room has none.
    int RosterFigure() const;

    // The drummer: where, who, and the chart of the song they're playing along with.
    bool m_hasDrummer = false;
    EntityHandle m_kickLogo;
    Vector3 m_drummerFeet;
    float m_drummerYaw = 180.f;
    int m_drummerCast = 0;
    float m_drummerEnergy = 0.55f;
    // The kit's finish (HideoutDrummer::Finish), put on each song's kit once its drums have loaded.
    Vector3 m_finish;
    float m_finishMetallic = 0.f;
    float m_finishRoughness = 0.4f;
    bool m_finishDone = true;
    float m_finishWait = 0.f;
    void ApplyFinish( float inDeltaTime );
    VenueKit m_kit;
    // The band's stage: an empty group at the room's origin (Band needs one to update).
    EntityHandle m_stage;
    // What the band is built from, cleared before each song's build: the drummer and kit of the
    // song before go with it.
    VenueKit m_bandKit;
    Band m_band;
    TrackData m_chart;
    const void* m_bandTrack = reinterpret_cast<const void*>( 1 );   // nothing built yet
    double m_bandSeconds = 0.0;
    bool m_bandShown = true;
    float m_focus = 3.f;
    // In the library: how far off the hovered record is as it comes to the camera (-1: none), so
    // the depth of field holds on it however near it is held.
    float m_shelfFocus = -1.f;

    // The band members the player has hired, hanging out in the room (HideoutMember): each in the
    // look they were hired in, listening to the radio and watching the drummer.
    struct Member
    {
        std::string Seat;
        HideoutMember::Rest How = HideoutMember::Rest::Lounge;
        float SeatHeight = 0.68f;
        bool Phone = false;
        glm::vec3 LookAt{ 0.f }; // performer space
        Vector3 Feet;           // room space
        float Yaw = 0.f;
        Performer Body;
        BandRoster::Member Look; // who they are and what they wear, as built
        EntityHandle PhoneBody; // the phone, carried in their hands
        bool Shown = false;
        HangoutMotion::State Motion;
    };
    std::vector<Member> m_members;
    VenueKit m_memberKit;
    EntityHandle m_memberGroup;
    // Builds one at each HideoutMember whose seat is filled.
    void BuildMembers( World& inWorld, const std::vector<Entity*>& inEntities );
    // BuildMembers again from the room's HideoutMember markers (a seat just filled).
    void RebuildMembers();
    // The member's figure again in inLook (the band panel's preview): hidden until it has loaded.
    void DressMember( Member& ioMember, const BandRoster::Member& inLook );
    void UpdateMembers( float inDeltaTime );
    std::vector<EntityHandle> m_hangouts;   // the room's HideoutMember markers
    std::vector<EntityHandle> m_memberProps; // props that change at an audition

    // The song library is up over the room (SetLibraryMode).
    bool m_library = false;
    // Arrive() has run for this scene.
    bool m_arrived = false;
    // What a frame of the room does whoever it's for: the camera, the radio as the room hears it
    // (inRadio), the motions, the drummer, the members, the focus, the readouts.
    void UpdateRoom( float inDeltaTime, bool inRadio );

    // The library's shelf (HideoutRecords.cpp): the marker's run, the records on show, and the
    // library's list they show a window of.
    struct ShelfRun
    {
        bool Has = false;
        int Mode = 0;           // HideoutRecords::Kind
        Vector3 Base;
        Vector3 Along;
        Vector3 Out;
        float Spacing = 0.035f;
        int Slots = 13;
        Vector3 Sleeve;
        float SlideOut = 0.2f;
        float Lift = 0.03f;
        float Lean = 6.f;
        Vector3 ViewOffset;
        float FieldOfView = 40.f;
        float ScreenX = 0.585f;
    };
    ShelfRun m_shelf;
    // One record on show, kept and rebound as the window moves: a sleeve (vinyl, gold, or a plain
    // one for a song not owned) or a tape.
    struct Sleeve
    {
        EntityHandle Root;
        EntityHandle Body;
        EntityHandle Front;     // the cover, both faces
        EntityHandle Back;
        EntityHandle Disc;
        EntityHandle Label;     // the disc's paper label: the album art, on both faces
        EntityHandle Sticker;   // a gold pressing's mark
        EntityHandle Case;      // a tape
        EntityHandle Card;
        EntityHandle Spine;
        EntityHandle Player;    // a song not owned: an MP3 player, the album art on its screen
        EntityHandle Screen;
        int Bound = -1;         // the list position it shows
        RecordFormat Format = RecordFormat::None;
        SharedPtr<Moonlight::Texture> Art;
        bool ArtShown = false;
        Vector3 Tint;
        float Out = 0.f;        // 0 resting .. 1 out
        float DiscOut = -1.f;   // how far out of its sleeve the disc was last put (-1: not yet)
        bool Shown = false;
    };
    std::vector<Sleeve> m_sleeves;
    VenueKit m_recordKit;
    EntityHandle m_recordGroup;
    std::vector<ShelfRecord> m_shelfList;
    int m_shelfPos = 0;         // the hovered list position
    float m_shelfScroll = 0.f;  // the run's middle, easing toward it
    bool m_shelfSnap = true;
    // Each track's album art file, worked out once ("" for none).
    std::vector<std::string> m_artByTrack;
    std::vector<bool> m_artKnown;
    // The marker of the room's shelf (the first with Library set), then the records built.
    void LoadShelf( World& inWorld, const std::vector<Entity*>& inMarkers );
    void ClearShelf();
    void BindSleeve( Sleeve& ioSleeve, int inPosition );
    void UpdateShelf( float inDeltaTime );
    const std::string& ArtOf( int inTrack );
    Pose PoseOfShelf() const;
    // How far in front of the camera the pointed-at record is held.
    float HoldDistance( float inFieldOfView ) const;

    // The room's own record displays (HideoutRecords.cpp; Docs/Hideout-and-Progression.md → The
    // room's record displays): built once as the room loads, from the plan Load made for the
    // markers that stayed (RecordDisplayPlanner), each record wearing its album art.
    std::vector<RecordDisplay> m_displays;
    VenueKit m_displayKit;
    EntityHandle m_displayGroup;
    // Each album art file's texture, by path and size, held while the room is up.
    std::map<std::string, SharedPtr<Moonlight::Texture>> m_displayArt;
    // A cover or label whose art is still loading: the art goes on once it is in.
    struct PendingArt
    {
        EntityHandle Piece;
        SharedPtr<Moonlight::Texture> Art;
        Vector3 Tint;
        bool Label = false;
    };
    std::vector<PendingArt> m_pendingArt;
    // A turntable's record: spun while the radio plays, its label the radio song's art.
    struct Turntable
    {
        EntityHandle Spin;
        EntityHandle Label;
        std::string Song = "-"; // the radio song shown (its file, m_trackSourcePath); "-" before the first
        SharedPtr<Moonlight::Texture> Art;  // its label's art, held while it is shown
        float Angle = 0.f;
    };
    std::vector<Turntable> m_turntables;
    void BuildRecords( World& inWorld, const std::vector<Entity*>& inMarkers, const std::vector<RecordDisplayPlan>& inPlans );
    void ClearRecords();
    void UpdateRecords( float inDeltaTime );
    // One record of a display at inPosition, its cover facing inFacing (turned inRoll degrees
    // about it): a sleeve, or a cassette for a tape. inWall: always a sleeve, and a gold pressing
    // shows only its sticker, no disc out of the top. inPrinted: its cover
    // is printed (the art, or the drawn fallback); otherwise only its body shows.
    void BuildDisplayRecord( Transform* inParent, const RecordEntry& inEntry, const Vector3& inPosition, const Vector3& inFacing, float inRoll, const Vector3& inSleeve,
        bool inPrinted, bool inWall, uint32_t inArtSize );
    // The texture for an art file at that size (held), or null when there is no such file.
    SharedPtr<Moonlight::Texture> DisplayArt( const std::string& inPath, uint32_t inSize );

    // The records station's panel (HideoutRecords.cpp; Docs/Hideout-and-Progression.md → The
    // records station): the collection as covers, the most played on top, the counts and the next
    // storage unit, and the picked record with what it takes to press it and three ways to play
    // it. Read when the panel opens (Progression::Collection), not every frame.
    static void RegisterCollection( RmlUiCore& inUi, const char* inModel );
    void FillCollection( RmlUiCore& inUi, const char* inModel );
    // The picked record's details (coll_* values) and which tile is on.
    void FillCollectionPick( RmlUiCore& inUi, const char* inModel );
    // coll_pick(i, at), coll_open(i, at), coll_radio, coll_play, coll_practise.
    bool CollectionEvent( const std::string& inEvent, const json& inArgs, RmlUiCore& inUi, const char* inModel );
    std::vector<RecordEntry> m_collection;
    // Each record's track (an index into TrackDatabase's list; -1: none has its key any more).
    std::vector<int> m_collectionTracks;
    std::vector<int> m_collectionStrip;
    int m_collectionPick = -1;  // an index into m_collection; -1 before the panel picks one
    // The picked record's three actions are the active list (Accept on a cover; Back closes
    // them), and the cover the covers' list lands on: its place across the strip and the grid.
    bool m_collectionActions = false;
    int m_collectionAt = 0;
    // A record was just put on the radio: Update asks the menu to show the radio widget.
    bool m_collectionRadioShown = false;
};
