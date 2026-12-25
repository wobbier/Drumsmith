#pragma once
#include "CoreGame/StageLights.h"
#include "CoreGame/TrackList.h"
#include "Venue/Band.h"
#include "Venue/CampaignFinale.h"
#include "Venue/Crowd.h"
#include "Venue/Director.h"
#include "Venue/LyricBoard.h"
#include "Venue/StageFx.h"
#include "Venue/StageSet.h"
#include "Venue/VenueKit.h"
#include "Venue/VenuePlan.h"
#include "Venue/VenueRegistry.h"
#include "Venue/VenueScene.h"
#include "Components/Venue/VenueMarkers.h"
#include "ECS/EntityHandle.h"
#include "Camera/ProceduralSkySettings.h"
#include <array>
#include <chrono>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

class World;
class FinaleAlbum;
namespace BandRoster { struct Member; }

// The venue under the note highway (Docs/Venue-and-Band.md): a stage with its band, a crowd, the
// light show and a camera crew, all built from a chart's venue data and played on the song clock.
// It lives far from the highway; its camera becomes the screen's main camera and the highway's
// camera turns into an overlay drawn on top (Camera::Overlay), so the venue can change underneath
// without touching the highway. NoteHighwayCore owns it.
class VenueShow
{
public:
    VenueShow();
    ~VenueShow();
    CampaignFinale::Frame FinaleFrame() const;
    const FinaleAlbum* DevelopedAlbum() const;
    std::string FinaleText() const;
    double FinaleLeadInSeconds() const;
    bool IsOfflineFinaleCapture() const;
    double CaptureSeconds() const;

    // The room around the stage. The stage, band and rig are the same in each
    // (VenuePlan::ForStyle).
    enum class Style : int { Arena = 0, Club, Festival, Count };
    static const char* StyleName( Style inStyle );

    // inHighwayCamera: the highway's camera entity, made an overlay while the show runs. Without
    // a style the venue is the registry's pick (VenueRegistry::ChooseForSong: --venue, a venue
    // scene, --venue-style, the song's, the player's, the VenueStyle setting); with one, that room.
    void Build( World& inWorld, const TrackData& inTrack, const EntityHandle& inHighwayCamera, int inStyle = -1 );
    // The same from a floor plan of the caller's (a scene venue's markers): where the band, crowd
    // and screens go and which built-in pieces go up. The plan's Style is the room it dresses as.
    void Build( World& inWorld, const TrackData& inTrack, const EntityHandle& inHighwayCamera, const VenuePlan& inPlan );
    // The show around a venue scene that is already in the world, where it stands (a venue .lvl
    // played in Havana: Cores/VenuePreviewCore): its markers read in place, the band, crowd,
    // cameras and cued lights built around it at the world's origin, no highway. Ignores the
    // Venue setting (it was asked for). False, with the reason, when the scene isn't a venue.
    bool BuildAround( World& inWorld, const TrackData& inTrack, const std::vector<EntityHandle>& inSceneRoots, std::string& outProblem );
    void Clear();

    // A venue that wins over the registry's pick for every Build without a style, process-wide:
    // the Track Editor's preview showing the venue its author picked (Editor/Chart/PreviewSession).
    // inVenue is what --venue takes: a registry id (hidden ones too), a room name (Arena, Club,
    // Festival) or a .lvl path. It's resolved at each Build, so a registry Reload in between is
    // seen. F7 steps on from it as usual. Empty clears it.
    static void SetOverride( const std::string& inVenue );
    static const std::string& GetOverride();
    // What the last Build under the override came to: the scene or room built, or why the scene
    // couldn't be a venue and which room stood in. Empty until one is built.
    static const std::string& GetOverrideOutcome();
    // The last Build under the override couldn't build what it named (no such venue, or a scene
    // that can't be one) and built a room instead.
    static bool OverrideFellBack();
    // Tears the venue down and builds the next one in its place, mid-song (F7): Arena, Club,
    // Festival, then each venue scene the menu lists, and round again. The highway on top carries
    // on regardless.
    void NextStyle();
    // One venue F7 can step to: a built-in room, or a venue scene from the registry.
    struct VenueStop
    {
        std::string Label;
        int Style = -1;          // the room, when SceneId is empty
        std::string SceneId;     // the registry id
        std::string ScenePath;
        bool Hidden = false;     // usable (--venue) but not listed in the menu, nor stepped to by F7
    };
    // Every venue F7 steps through, in its order (the rooms, then the listed scenes), and with
    // inHidden the hidden ones after them: the debug panel's venue list.
    static std::vector<VenueStop> Stops( bool inHidden );
    // Tears the venue down and builds inStop in its place, mid-song, as F7 does.
    void ShowStop( const VenueStop& inStop );
    bool IsShowing( const VenueStop& inStop ) const;
    // The room, or the room a scene venue dresses as.
    Style GetStyle() const { return m_style; }
    // The venue scene showing (its registry id or path); empty for a procedural room.
    const std::string& GetSceneId() const { return m_sceneId; }
    // The floor plan the show was built from (an empty default before Build).
    const VenuePlan& GetPlan() const { return m_plan; }
    // Air velocity for this frame in venue space (m/s). All props and performers share it.
    const Vector3& GetWindVelocity() const { return m_windVelocity; }
    void Update( double inSongTimeMs, float inDeltaTime );

    void OnHit( PadId inPad );
    void OnMiss();
    // The player's form: 0 struggling .. 1 on a long streak (the crowd reads it).
    void SetPerformance( float inPerformance ) { m_performance = inPerformance; }
    // How well the player is playing, for the set's dressing (VenueMood, VenueBeat::Calm): 0 at
    // their worst .. 1 at their best, from their recent hits and misses and their streak; 0.8
    // until they have played a note (a preview, a venue capture); --venue-mood <0..1> holds it.
    float Mood() const;
    void OnStreak( int inCombo );

    // What reaches the screen: the highway over the venue (a play), or one of them alone (the
    // Track Editor's preview: a charter watches the notes, a venue author the show). Kept across
    // Build and Clear.
    enum class Presentation : int { Both = 0, HighwayOnly, VenueOnly };
    void SetPresentation( Presentation inPresentation );
    Presentation GetPresentation() const { return m_presentation; }
    // How much of the highway shows over the venue, 0 to 1: below 1 it melts away from its far end
    // toward the strike bar, and the last of it fades as a whole (NoteHighwayCore::UpdateHighwayRests). Only
    // over a venue (Presentation::Both); kept across Build.
    void SetHighwayShown( float inShown );

    // Whether a venue scene's ambience (venue.json's Ambience: a crowd waiting for the band) plays:
    // on for a play, off for the Track Editor's preview. Kept across Build and Clear. It plays from
    // the Build and fades out over the song's first seconds (Update); the pause menu holds it.
    void SetAmbienceWanted( bool inWanted ) { m_ambienceWanted = inWanted; }
    void SetAmbiencePaused( bool inPaused );

    bool IsActive() const { return static_cast<bool>( m_root ); }
    const Director& GetDirector() const { return m_director; }
    // When a story flag lands this song (song seconds; a flag set from before the song, the
    // song's start), or under 0 when the song never sets it.
    double StoryFlagLands( const std::string& inFlag ) const;
    // Where what pulls at the venue (its VenueLens marker: the black hole) is on the picture the
    // venue's camera shows: x and y its place on screen (-1..1 edge to edge; further out when it is
    // off screen), z ahead of the camera (under 0: behind it). False with no venue up.
    bool PullOnScreen( Vector3& outScreen );
    // A story moment's caption showing at inSeconds (a line said on screen), else empty.
    std::string StoryCaption( double inSeconds ) const;
    // Whether the story has switched the picture off by inSeconds (the flag tv_off): the HUD goes
    // dark with the venue's picture.
    bool PictureOff( double inSeconds ) const { return IsActive() && StoryFlagSet( "tv_off", inSeconds ); }
    // When a story cue falls in a chart (seconds): a song cue ("intro", "solo", "song_end"...),
    // "section:<name>", "at:<share of the song>", "time:<seconds>", "drums_in" (the first note),
    // "last_note" or "start", each optionally moved by "+<seconds>" or "-<seconds>". An unknown
    // one is halfway.
    static double StoryCueTime( const VenueData& inVenue, const std::string& inCue, double inLength, double inFirstNote, double inLastNote );
    // Resolve the lineup before building the stage so the band, backline and cameras
    // agree on the occupied spots. Only suppress optional spots in the show's copy of the plan.
    static void CastBand( Band& outBand, VenuePlan& ioPlan, const VenueData& inVenue, const VenueRegistry::StoryStage& inStory,
        const std::vector<BandRoster::Member>& inRoster );
    // --story <set id> [--story-song N]: stages that story song when no gig has staged one (a
    // preview). Before the chart is read as well as when the venue is built, so the song is cut
    // where its set cuts it (ProgressionStorySong::NotesUntil).
    static void StagePreviewStory();
    // A story track (rush_, ride_...: keys of seconds and value, in order, each turned to
    // steadily from the one before) summed from one time to another, in its value times seconds:
    // how far a Clock group marked Rush has run (VenueStory::Rush) is this over 100.
    static double StoryTrackSumOf( const std::vector<std::pair<double, float>>& inKeys, double inFrom, double inTo );
    // When a story moment lands: where the chart's own Story cues put one of its flags
    // (VenueData::m_story, the Track Editor's Story track), else at the set's cue.
    static double StoryMomentTime( const VenueData& inVenue, const std::set<std::string>& inFlags, const std::string& inCue, double inLength, double inFirstNote, double inLastNote );

private:
    // Whether a show goes up at all (the Venue setting, --no-venue, a practice lesson).
    bool Wanted( const TrackData& inTrack ) const;
    // Builds the venue a pick came to: its scene (falling back to a room when the scene can't be
    // a venue) or a room.
    void BuildChoice( World& inWorld, const TrackData& inTrack, const EntityHandle& inHighwayCamera, const VenueChoice& inChoice );
    // A crowd stands, posed or mob (a scene's may be all mob).
    bool CrowdUp() const { return m_crowd.Size() + m_crowd.MobSize() > 0; }
    // Build's work once the plan is settled.
    void BuildShow( World& inWorld, const TrackData& inTrack, const EntityHandle& inHighwayCamera, const VenuePlan& inPlan, bool inPrepared = false );
    void BuildStage( Transform& inRoot );
    void BuildArena( Transform& inRoot );
    void BuildArenaDetail( Transform& inRoot );
    void BuildClub( Transform& inRoot );
    void BuildFestival( Transform& inRoot );
    // One song, two roots at most. Private to the show so going back to a room on this tape
    // never rewrites the actual gig state that progression, scoring and retry read.
    struct Montage;
    std::unique_ptr<Montage> m_montage;
    void UpdateFinale( double inSeconds );
    void ClearRoom();
    const VenueRegistry::StoryStage& Stage() const;
    // --highway-log: the venue's main-thread cost, every five seconds.
    void LogUpdateCost( std::chrono::steady_clock::time_point inStarted );
    void BuildScreen( Transform& inRoot, const VenuePlan::Screen& inScreen );
    // The show's hype (Docs/Venue-and-Band.md, Hype): how hot it's running now, and the big
    // moments that set off the effects.
    void UpdateHype( double inSeconds, float inDeltaTime );
    void StartAccent( double inSeconds, int inLevel );
    // Story mode's props (VenueStory markers): what each was authored as, read once the scene is
    // in, and each frame shown or hidden by the story's flags (VenueRegistry::Story).
    void BuildStory( double inLength, double inFirstNote, double inLastNote );
    void UpdateStory( double inSeconds, float inDeltaTime );
    // Whether a story flag is set at inSeconds: before the song, at its cue, or at a moment.
    bool StoryFlagSet( const std::string& inFlag, double inSeconds ) const;

    void SampleAccents( double inBeat );
    // inLevel 1: a lift (jets, a hit on the blinders). 2: a peak (confetti, sparks, flames, a
    // hero shot). Ignored while the last one is still ringing.
    void BigMoment( double inSeconds, int inLevel );

    // The ambience's looping, streamed AudioSource under the venue root, faded on the song clock.
    void StartAmbience( const VenueAmbience& inAmbience );
    void UpdateAmbience( double inSongTimeMs );

    // This build is the override's (SetOverride): BuildChoice reports what it came to.
    bool m_fromOverride = false;
    bool m_ambienceWanted = false;
    // Until it has faded out (then it's stopped and let go; the kit deletes it with the venue).
    EntityHandle m_ambience;
    // Its voice is going (from a random point in the clip).
    bool m_ambienceStarted = false;
    VenueAmbience m_ambienceSettings;
    VenueKit m_kit;
    // The venue scene showing (none in a procedural room), and its registry id.
    VenueScene m_scene;
    std::string m_sceneId;
    // Entities with a VenueBeat marker, and where each rests.
    struct BeatProp
    {
        EntityHandle Entity;
        Vector3 Rest;
        Quaternion RestRotation;
        // How far out it is this frame (0 at rest, 1 at the peak): a figure's nod reads it.
        float Amount = 0.f;
    };
    std::vector<BeatProp> m_beatProps;
    void UpdateBeats( double inSeconds );
    // Entities with a VenueMood marker: where each rests, its own size and its Sequence's speed,
    // and the mood it is following (eased by its Seconds) and how far it shows.
    struct MoodProp
    {
        EntityHandle Entity;
        Vector3 Rest;
        Vector3 Scale;
        float Speed = 1.f;
        float Followed = -1.f;
        float Shown = -1.f;
    };
    std::vector<MoodProp> m_moodProps;
    void UpdateMoods( float inDeltaTime );
    // The mood the beat markers' Calm reads, eased over about a second.
    float m_moodEased = 0.8f;
    // The player's hits and misses for Mood(): a running share of notes hit (each note counts
    // for about a tenth), the hits since the last miss, and whether a note has been judged yet.
    float m_moodHitShare = 1.f;
    int m_moodStreak = 0;
    bool m_moodPlayed = false;
    // The song time of the player's last hit, last crash or kick hit, and last miss (VenueBeat's
    // Trigger), -1e9 before any.
    double m_lastHitAt = -1e9;
    double m_lastAccentAt = -1e9;
    double m_lastMissAt = -1e9;
    // Turns each entity with a VenueAim marker onto its point.
    void UpdateAims( double inSeconds );
    // The scene's VenueSound markers whose flag lands this song: a voice each, started once when
    // the song reaches At.
    struct StorySound
    {
        EntityHandle Voice;
        double At = 0.0;
        bool Started = false;
    };
    std::vector<StorySound> m_storySounds;
    void BuildSounds( const std::vector<std::pair<std::string, double>>& inLanding );
    void UpdateSounds( double inSeconds );
    // The scene's people (VenueFigure markers): each a Performer under its marker, built with the
    // show and posed from the marker's fields every frame it is in view of the story.
    struct Figure
    {
        EntityHandle Entity;
        Performer Body;
        // Its entity's VenueBeat (an index into m_beatProps), for the nod on the beat; -1 none.
        int Beat = -1;
        // This frame's pose (Posed: it is shown, so it has one), and the push on its chest as
        // the rest of its body feels it.
        Performer::Pose Pose;
        bool Posed = false;
        float Rock = 0.f;
    };
    std::vector<Figure> m_figures;
    static void BuildFigure( VenueKit& inKit, const Band& inBand, const EntityHandle& inEntity, std::vector<Figure>& outFigures );
    void UpdateFigures( double inSeconds, float inDeltaTime );
    // The band's spots that ride something that moves (a VenueSpot under a swaying trailer):
    // each member goes where their marker is now (Band::Carry).
    void CarrySpots( float inDeltaTime );
    struct StoryProp
    {
        std::shared_ptr<VenueVisualGroup> Visuals;
        EntityHandle Entity;
        std::string Flag;
        std::string Unless;     // a flag that takes Flag back while it is set (VenueStory::Unless)
        bool WhenSet = true;
        float Fade = 0.75f;
        Vector3 Scale;
        float Shown = -1.f;     // 0 hidden to 1 shown; -1 before the first update (it snaps)
        VenueStory::Motion Mode = VenueStory::Motion::Show;
        float Speed = 0.3f;
        // Mode Play / SlowMotion / Clock: the entities with a Sequence under it, and whether it's played.
        std::vector<EntityHandle> Sequences;
        bool Played = false;
        // Mode Clock: when its flag lands, in song seconds.
        double Landed = 0.0;
        // Mode Show: switched off while hidden (VenueStory::Cull).
        bool Cull = false;
        // Mode Clock: run at the song's rush_ flags (VenueStory::Rush).
        bool Rush = false;
    };
    // A ParticleSystem under Show props: it emits only while every one of them is shown (so a hidden
    // prop cannot leave its fire burning at its pivot), and starts over
    // when they show, so a one-shot burst goes off as its flag lands.
    struct StoryParticles
    {
        EntityHandle Entity;
        std::vector<size_t> Props;
        int On = -1;            // -1 before the first update
    };
    std::vector<StoryParticles> m_storyParticles;
    // A VenueShowLight under Show props: the rig still cues it, and it is dimmed with the props
    // after the cue is applied (hell's red washes stay dark until the band lands there).
    struct StoryShowLight
    {
        EntityHandle Entity;
        std::vector<size_t> Props;
        float Cued = 0.f;       // the level the rig last gave it
        float Written = -1.f;   // what was left in the Light after dimming
    };
    std::vector<StoryShowLight> m_storyShowLights;
    // A scene light (not the rig's) under Show props, and its own intensity: it shines by the
    // least shown of every prop above it. (One group nested in another: a light of the fall is
    // out until they fall, though its inner "until they land" group is showing all along.)
    struct StoryLight
    {
        EntityHandle Entity;
        float Intensity = 0.f;
        std::vector<size_t> Props;
    };
    std::vector<StoryLight> m_storyLights;
    void DimStoryShowLights();
    // A story shot's own sky (Director::ShotSky): on the main camera while the shot holds.
    void UpdateShotSky();
    bool m_shotSkyOn = false;
    int m_shotSkyClear = 0;
    Moonlight::ProceduralSkySettings m_shotSkySaved;
    // The sky_ story flags: the main camera under the procedural sky, its hour turning from one
    // flag to the next (sky_<hour> is the hour as that flag lands, past 24 for the next day;
    // sky_off gives the venue's own background back). Under it, alt_<metres> flags are how high
    // the sky is seen from (Moonlight::ProceduralSkySettings::ViewerAltitude: the set stays where
    // it is and the cloud comes down to it, round it and away below), and cover_<percent> flags
    // how much of the sky is cloud; both turn from one flag to the next like the hour. Inside a
    // cloud the scene is fogged by how thick the cloud is there. towers_<percent> (the sky's
    // Convection: heaped tops, cumulonimbus far off) and clear_<percent> (CloudClearing: the gap
    // in the layer round the camera they climb through; the heaps keep off the set the whole
    // time, CloudHeapClearing) turn the same way, and so do
    // heaps_<percent> (CloudHeaps: cumulus congestus standing up from the cloud base, near the
    // set as well as far off), high_<percent> (HighCloud: cirrus and altocumulus far above) and
    // north_<degrees> (NorthOffset: where north lies, so which side the sun lights the set from).
    // detail_<percent> is the sky's CloudQuality (detail_400: its clouds at four times the
    // standard's cost); it doesn't turn, it holds from each flag to the next (m_storyDetail).
    void UpdateStorySky( double inSeconds );
    struct StorySkyKey
    {
        double At = 0.0;
        float Hour = 0.f;       // the key's value: an hour, metres or a percentage
        bool Off = false;
        // The flag ends in '!': taken at once as it lands (the key before it holds until then).
        bool Step = false;
    };
    std::vector<StorySkyKey> m_storySky;
    std::vector<StorySkyKey> m_storyAltitude;
    std::vector<StorySkyKey> m_storyCover;
    std::vector<StorySkyKey> m_storyTowers;
    std::vector<StorySkyKey> m_storyClearing;
    std::vector<StorySkyKey> m_storyHeaps;
    std::vector<StorySkyKey> m_storyHigh;
    std::vector<StorySkyKey> m_storyNorth;
    std::vector<StorySkyKey> m_storyDetail;
    // ride_<percent>: how hard the cameras shake (100: VenueInfo::Ride 1); lens_<percent>: how
    // much of the venue's VenueLens bends the picture; cross_<percent>: how far through its
    // horizon the camera is (from the first, the hole is traced); red_<percent>: how far the
    // outside's light is shifted to the red. All turn from flag to flag, as the sky's.
    std::vector<StorySkyKey> m_storyRide;
    std::vector<StorySkyKey> m_storyLens;
    std::vector<StorySkyKey> m_storyCross;
    std::vector<StorySkyKey> m_storyRed;
    // rush_<percent>: the speed of the Clock groups marked Rush (100: their own); far_<metres>:
    // how far the venue's camera sees (its far plane), for a place bigger than a room.
    std::vector<StorySkyKey> m_storyRush;
    std::vector<StorySkyKey> m_storyFar;
    // The far plane the camera had before the song's far_ flags took it (0: they have not).
    float m_storyFarSaved = 0.f;
    void UpdateStoryFar( double inSeconds );
    // haze_<percent>: how much of the venue's own haze there is (100: all of it; 0: none, for
    // a place with no air in it, where the haze that thickens below a stage would paint out
    // everything under the camera).
    std::vector<StorySkyKey> m_storyHaze;
    bool m_storyHazeOn = false;
    void UpdateStoryHaze( double inSeconds );
    // taken_<percent>: how much of the house has been taken, a guest at a time, by what pulls
    // at the venue (Crowd::SetTaking, UpdateStoryTaken).
    std::vector<StorySkyKey> m_storyTaken;
    void UpdateStoryTaken( double inSeconds );
    // stretch_<percent>: how far the band is drawn out toward what pulls at the venue, in
    // hundredths of their own length added (Band::SetStretch).
    // gather_<percent>: how far their threads close on one point ahead of them; split_<mm>: how
    // far their colours part (both Band::SetStretch, and only while they are stretched).
    std::vector<StorySkyKey> m_storyStretch;
    std::vector<StorySkyKey> m_storyGather;
    std::vector<StorySkyKey> m_storySplit;
    std::vector<StorySkyKey> m_storySwirl;
    void UpdateStoryStretch( double inSeconds );
    // The scene's VenueHold markers: the band's hands on what is on show (Band::Hold).
    void UpdateHolds();
    // What pulls at the venue (band_pulled, band_stripped, taken_): its VenueLens marker, in the world.
    Vector3 StoryPull();
    // A track's sum from one time to another, in its value times seconds (before its first key
    // and after its last it holds their values, as StoryTrackAt).
    static double StoryTrackSum( const std::vector<StorySkyKey>& inKeys, double inFrom, double inTo );
    // The value of a track of keys at a time (held before the first and after the last); false
    // when it has none.
    static bool StoryTrackAt( const std::vector<StorySkyKey>& inKeys, double inSeconds, float& outValue );
    bool m_storySkyOn = false;
    int m_storySkyClear = 0;
    Moonlight::ProceduralSkySettings m_storySkySaved;
    Vector3 m_storySkyFog;
    float m_storySkyFogOpacity = 0.f;
    float m_storySkyFogFalloff = 0.f;
    float m_storySkyFar = 0.f;
    void UpdateStoryMotion( StoryProp& ioProp, bool inSet, double inSeconds );
    // When the flag lands this song, in song seconds (0: set before it, or never).
    double StoryFlagTime( const std::string& inFlag ) const;
    // The band_ story flags on the band (Band::SetStoryState).
    void UpdateStoryBand( double inSeconds, float inDeltaTime );
    // The lens_ and cross_ story flags and the venue's VenueLens on the picture (Director::SetLens,
    // SetCrossing).
    void UpdateStoryLens( double inSeconds );
    // The crowd_gone / crowd_back story flags on the crowd's floor.
    void UpdateStoryCrowd( double inSeconds, float inDeltaTime );
    // Every flag landing this song (flags set before it at -1e9), for the band's pose.
    std::vector<std::pair<std::string, double>> m_storyLanding;
    // The band has been put in a story pose this song (so it's kept up to date from then on).
    bool m_bandStoried = false;
    struct StoryCaptionLine
    {
        double From = 0.0;
        double Until = 0.0;
        std::string Text;
    };
    std::vector<StoryCaptionLine> m_storyCaptions;
    std::vector<StoryProp> m_storyProps;
    // When the song's own flags land (its cue), in song seconds; -1 for no story.
    double m_storyCue = -1.0;
    // The song clock at the last UpdateStory: a jump from it (a seek) re-times the Play props.
    double m_storySeconds = 0.0;
    // Since then: the clock jumped, it stood still, the Play props are to be re-timed; and when
    // that update was (a gap in them re-times too).
    bool m_storyJumped = false;
    bool m_storyStalled = false;
    bool m_storyRetime = false;
    // A culled story group came back on this frame: the clips under it stood still while it
    // was off, and are put back on the song's clock on the next update.
    bool m_storyWoken = false;
    std::chrono::steady_clock::time_point m_storyUpdated;
    // The song's moments: when each lands, and its flags.
    std::vector<std::pair<double, std::set<std::string>>> m_storyMoments;
    // How much of the highway shows (SetHighwayShown), as last put on its camera.
    float m_highwayShown = 1.f;
    Band m_band;
    // Which members' spots have moved since the scene was read (CarrySpots carries those).
    std::array<bool, 5> m_carried{};
    Crowd m_crowd;
    // The crowd's floor: everyone stands under it, so a story can take the house away
    // (crowd_gone / crowd_back: UpdateStoryCrowd). How much of it shows; under 0: not set yet.
    EntityHandle m_crowdFloor;
    float m_crowdShown = -1.f;
    double m_crowdSeconds = 0.0;
    Director m_director;
    StageLights m_lights;
    EntityHandle m_root;
    EntityHandle m_highwayCamera;
    World* m_world = nullptr;
    const TrackData* m_track = nullptr;
    Style m_style = Style::Arena;
    VenuePlan m_plan;
    Vector3 m_windVelocity;
    VenueData m_venue;
    Lyrics m_lyrics;
    LyricBoard m_lyricBoard;
    std::vector<BeatData> m_beats;
    float m_bpm = 120.f;
    float m_performance = 0.5f;
    // Where the follow spots aim, eased toward the members (VenueShow::Update).
    Vector3 m_spotAims[5] = { Vector3( 1e4f, 0.f, 0.f ), Vector3( 1e4f, 0.f, 0.f ), Vector3( 1e4f, 0.f, 0.f ), Vector3( 1e4f, 0.f, 0.f ), Vector3( 1e4f, 0.f, 0.f ) };
    double m_updateMs = 0.0;
    int m_updateFrames = 0;
    // Looks with a frame rate (the concert look) step the venue: it's updated once a step, on the
    // step's time, and held in between, like a camera feed at a low frame rate. The highway, an
    // overlay camera, stays smooth.
    int64_t m_lastStep = INT64_MIN;
    float m_stepDelta = 0.f;
    float m_frameSeconds = 1.f / 60.f;

    StageSet m_set;
    StageFx m_fx;
    // Hype: eased 0 calm .. 1 peak, from the chart's energy and the player's streak.
    float m_hype = 0.f;
    double m_lastMoment = -1000.0;
    double m_accentBeat = -10000.;
    bool m_accentPlaying = false;
    int m_accentLevel = 0;
    double m_captureElapsed = 0.;
    double m_lastSeconds = -1000.0;
    double m_lastPlayerPeak = -1000.0;   // the last peak the player's streak set off
    int m_pendingMoment = 0;       // a big moment asked for off the song clock (OnStreak)
    float m_kick = 0.f;            // 1 on the player's kick, decaying (the riser's fascia)
    // The chart's own peaks, found at build: when each chorus or intense passage starts.
    std::vector<float> m_peaks;
    float m_finale = 1e9f;         // the last chorus, or the big rock ending

    // Puts m_presentation on the cameras.
    void ApplyPresentation();
    Presentation m_presentation = Presentation::Both;
    // The highway's camera has the screen to itself (Presentation::HighwayOnly).
    bool m_highwayAlone = false;

    // The highway camera as it was.
    bool m_savedHighway = false;
    bool m_highwayFog = false;
    bool m_highwaySunShadows = true;
};
