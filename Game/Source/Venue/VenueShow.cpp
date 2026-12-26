#include "Venue/VenueShow.h"
#include "Venue/FinaleAlbum.h"
#include "Venue/FinaleTapeMotion.h"
#include "Components/Hideout/HideoutMarkers.h"
#include "Venue/VenueLayout.h"
#include "Venue/VenueDisplay.h"
#include "Venue/VenueRegistry.h"
#include "Venue/VenueTiming.h"
#include "Components/Audio/AudioSource.h"
#include "Components/Animation/Sequence.h"
#include "Components/Effects/ParticleSystem.h"
#include "Components/Camera.h"
#include "Components/Graphics/Mesh.h"
#include "Components/Graphics/Model.h"
#include "Components/Graphics/PostProcess.h"
#include "Components/Lighting/Light.h"
#include "Components/Transform.h"
#include "Config/GameSettings.h"
#include "CoreGame/BandRoster.h"
#include "CoreGame/GigSession.h"
#include "CoreGame/Progression.h"
#include "Core/CommandLine.h"
#include "Engine/Engine.h"
#include "Engine/PlayerSettings.h"
#include "Engine/World.h"
#include "Graphics/DynamicSky.h"
#include "Graphics/Texture.h"
#include "Renderer.h"
#include "Materials/ShaderGraphMaterial.h"
#include "Materials/StandardMaterial.h"
#include "Resource/ResourceCache.h"
#include "Dementia.h"
#include "CLog.h"
#include "Venue/FinaleParty.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <optional>
#include <random>
#include <unordered_map>

namespace
{
    using Shape = Moonlight::MeshType;
    // The highway fades into the venue between these distances from its camera.
    // Hands On Chest (VenueFigure): how far from a figure the chest it works on can be, metres,
    // and how far behind the push the rest of the patient's body follows it, seconds.
    constexpr float kChestReach = 1.5f;
    constexpr float kRockLag = 0.08f;
    constexpr float kHighwayFadeStart = 42.f;
    constexpr float kHighwayFadeEnd = 120.f;
    constexpr float kHighwayBoardOpacity = 0.6f;
    // It is gone by the top of the screen, fading over this much of the screen's height, so it
    // never runs into the top edge whatever the window's shape.
    constexpr float kHighwayTopFade = 0.3f;
    // Only the generated audience (transform + mesh trees) can be staged awake. Park it
    // below every possible venue view, including the story camera's 100 km far plane.
    const Vector3 kOffstageAudience( -500.f, -131072.f, 0.f );
    // The last of a melting highway (SetHighwayShown below this) fades as a whole.
    constexpr float kHighwayShownSolid = 0.25f;
    // The follow spots' floor: a front light on the band in every look.
    constexpr float kFrontFill = 0.18f;
    // The arena's floor plan behind the crowd (VenueLayout): its geometry is built here.
    using VenueLayout::kArenaDeskZ;
    using VenueLayout::kArenaStandsZ;
    using VenueLayout::kArenaTiers;
    using VenueLayout::kArenaSideTiers;
    using VenueLayout::kArenaTierDepth;
    using VenueLayout::kArenaTierRise;
    using VenueLayout::kArenaBackWallZ;
    using VenueLayout::kArenaSideStandsX;

    float CaptureFrom()
    {
        static const float start = CommandLine::Has( "--venue-only" ) ? CommandLine::GetFloat( "--venue-capture-from", -1.f ) : -1.f;
        return start;
    }

    // VenueShow::SetOverride's venue, and what its last build came to.
    std::string& OverrideVenue()
    {
        static std::string venue;
        return venue;
    }


    std::string& OverrideOutcome()
    {
        static std::string outcome;
        return outcome;
    }


    bool& OverrideFallback()
    {
        static bool fellBack = false;
        return fellBack;
    }
}


void VenueShow::SetOverride( const std::string& inVenue )
{
    OverrideVenue() = inVenue;
    OverrideOutcome().clear();
    OverrideFallback() = false;
}


const std::string& VenueShow::GetOverride()
{
    return OverrideVenue();
}


const std::string& VenueShow::GetOverrideOutcome()
{
    return OverrideOutcome();
}


bool VenueShow::OverrideFellBack()
{
    return OverrideFallback();
}


struct VenueShow::Montage
{
    // No camera, light rig, ambience, or song events until this room goes live. The root
    // stays inactive even after marker collection. Cancelling a seek drops the entire slot.
    struct Room
    {
        int Index = -1;
        VenueSceneStream Stream;
        VenueScene Scene;
        VenueKit Kit;
        std::unique_ptr<VenueKit> House;
        EntityHandle Root, Floor;
        VenuePlan Plan;
        Band Players;
        Crowd Audience;
        std::vector<Figure> Figures;
        std::unique_ptr<FinaleTape::Party> Party;
        size_t NextFigure = 0;
        enum class Phase { Read, Cast, Figures, Rows, Stands, Ready };
        Phase Step = Phase::Read;

        void Cancel()
        {
            Stream.Clear();
            Scene.Clear();
            Kit.Clear();
        }
    };
    CampaignFinale Edit;
    CampaignFinale::Frame Frame;
    std::optional<float> VocalMouth;
    Band::Glance Glance;
    std::unique_ptr<FinaleTape::Party> Party;
    FinaleAlbum Album;
    double PreviousSeconds = 0.;
    std::unique_ptr<Room> Next;
    int Live = 0;
    std::set<int> Missing;

    // Generated audience parts have no scene scripts, lights, sounds or cameras. Let them
    // enter render cores in batches, independent of the sleeping venue. At the cut a single
    // floor transform moves them all. Keep the outgoing mesh owners through the last sync.
    std::unique_ptr<VenueKit> House;
    std::deque<std::unique_ptr<VenueKit>> Retiring;
    bool LastBatch = false;

    void Retire( std::unique_ptr<VenueKit>& house, const EntityHandle& floor )
    {
        if( !house ) return;
        if( floor ) floor->GetComponent<Transform>().SetPosition( kOffstageAudience );
        Retiring.push_back( std::move( house ) );
    }

    void Drain()
    {
        if( LastBatch ) Retiring.pop_front();
        LastBatch = !Retiring.empty() && Retiring.front()->RetireBatch( 256 );
    }

    void CancelNext()
    {
        if( !Next ) return;
        Retire( Next->House, Next->Floor );
        Next->Cancel();
        Next.reset();
    }

    void Clear()
    {
        Album.Clear();
        CancelNext();
        if( House ) House->Clear();
        for( auto& house : Retiring ) house->Clear();
    }
};


VenueShow::VenueShow() = default;


VenueShow::~VenueShow() = default;


const VenueRegistry::StoryStage& VenueShow::Stage() const
{
    return m_montage ? m_montage->Edit.Stops()[m_montage->Live].Stage : VenueRegistry::Story();
}


CampaignFinale::Frame VenueShow::FinaleFrame() const
{
    return m_montage ? m_montage->Frame : CampaignFinale::Frame{};
}


const FinaleAlbum* VenueShow::DevelopedAlbum() const
{
    return m_montage && m_montage->Album.Ready() ? &m_montage->Album : nullptr;
}


std::string VenueShow::FinaleText() const
{
    return m_montage ? m_montage->Edit.Text() : std::string();
}


double VenueShow::FinaleLeadInSeconds() const
{
    // No extra wait when the player has turned venues off.
    return m_montage && IsActive() ? m_montage->Edit.LeadInSeconds() : 0.0;
}


bool VenueShow::IsOfflineFinaleCapture() const
{
    return m_montage && IsActive() && CaptureFrom() >= 0.f && CommandLine::Has( "--no-audio" );
}


double VenueShow::CaptureSeconds() const
{
    // A full reel opens on the TV. A positive offset still addresses the recording exactly.
    return m_captureElapsed + ( CaptureFrom() == 0.f ? -FinaleLeadInSeconds() : CaptureFrom() );
}


void VenueShow::Clear()
{
    if( m_montage ) m_montage->Clear();
    m_montage.reset();
    m_captureElapsed = 0.;
    ClearRoom();
}


void VenueShow::ClearRoom()
{
    // Give the screen back to the highway's camera before the venue's goes.
    if( m_savedHighway && m_highwayCamera && m_highwayCamera->HasComponent<Camera>() )
    {
        Camera& camera = m_highwayCamera->GetComponent<Camera>();
        camera.Overlay = false;
        camera.OverlayDarkOpacity = 1.f;
        camera.OverlayOpacity = 1.f;
        camera.OverlayTopFade = 0.f;
        camera.CullingMask = 0xFFFFFFFFu;
        camera.SetCurrent();
        camera.SunShadows = m_highwaySunShadows;
        if( m_highwayCamera->HasComponent<PostProcess>() )
        {
            m_highwayCamera->GetComponent<PostProcess>().Fog = m_highwayFog;
        }
    }
    m_savedHighway = false;
    m_highwayCamera = {};
    m_fromOverride = false;
    if( m_accentPlaying ) SampleAccents( m_accentBeat );
    m_lights.Clear();
    m_director.Clear();
    m_crowd.Clear();
    m_band.Clear();
    m_figures.clear();
    m_lyricBoard.Clear();
    m_lyrics.Clear();
    m_accentPlaying = false;
    m_accentBeat = -10000.;
    // A preview borrows the open scene. Leave any group we put to sleep awake again.
    for( const StoryProp& prop : m_storyProps )
    {
        if( prop.Cull && prop.Entity && !prop.Entity->IsActiveSelf() ) prop.Entity->SetActive( true );
    }
    m_storyProps.clear();
    m_scene.Clear();
    m_kit.Clear();
    m_root = {};
    m_crowdFloor = {};
    m_crowdShown = -1.f;
    m_ambience = {};
    m_ambienceSettings = VenueAmbience();
    m_sceneId.clear();
    m_set.Clear();
    m_fx.Clear();
    m_hype = 0.f;
    m_lastMoment = -1000.0;
    m_lastSeconds = -1000.0;
    m_lastPlayerPeak = -1000.0;
    m_pendingMoment = 0;
    m_kick = 0.f;
    m_peaks.clear();
    m_finale = 1e9f;
    m_beatProps.clear();
    m_storyParticles.clear();
    m_storyShowLights.clear();
    m_storyLights.clear();
    m_storyMoments.clear();
    m_storyLanding.clear();
    m_storyCaptions.clear();
    m_storySounds.clear();
    m_shotSkyOn = false;
    m_storySky.clear();
    m_storyRide.clear();
    m_storyLens.clear();
    m_storyCross.clear();
    m_storyRed.clear();
    m_storyRush.clear();
    m_storyFar.clear();
    m_storyFarSaved = 0.f;
    m_storyHaze.clear();
    m_storyTaken.clear();
    m_storyStretch.clear();
    m_storyGather.clear();
    m_storySplit.clear();
    m_storySwirl.clear();
    m_storyHazeOn = false;
    m_storySkyOn = false;
    m_bandStoried = false;
    m_storyCue = -1.0;
    m_storySeconds = 0.0;
    m_storyStalled = false;
    m_moodProps.clear();
    m_venue.Clear();
    m_plan = VenuePlan();
    m_windVelocity = Vector3();
    m_beats.clear();
    m_lastStep = INT64_MIN;
    m_stepDelta = 0.f;
}


const char* VenueShow::StyleName( Style inStyle )
{
    switch( inStyle )
    {
    case Style::Arena: return "Arena";
    case Style::Club: return "Club";
    case Style::Festival: return "Festival";
    default: return "";
    }
}


void VenueShow::NextStyle()
{
    if( !m_world || !m_track || !m_highwayCamera )
    {
        return;
    }
    World& world = *m_world;
    const TrackData& track = *m_track;
    const EntityHandle highway = m_highwayCamera;
    // Arena, Club, Festival, then each venue scene the menu lists, then the arena again.
    const std::vector<VenueEntry>& venues = VenueRegistry::GetInstance().Get();
    size_t from = 0;
    if( m_sceneId.empty() && m_style != Style::Festival )
    {
        Build( world, track, highway, static_cast<int>( m_style ) + 1 );
        return;
    }
    if( !m_sceneId.empty() )
    {
        // After the scene showing (a song's own venue, or a hidden one, starts the list over).
        for( size_t i = 0; i < venues.size(); ++i )
        {
            if( venues[i].Id == m_sceneId ) from = i + 1;
        }
    }
    for( size_t i = from; i < venues.size(); ++i )
    {
        if( venues[i].Hidden ) continue;
        VenueChoice choice;
        choice.IsScene = true;
        choice.ScenePath = venues[i].ScenePath;
        choice.Id = venues[i].Id;
        choice.Reason = "F7";
        Clear();
        m_world = &world;
        m_track = &track;
        if( Wanted( track ) ) BuildChoice( world, track, highway, choice );
        return;
    }
    Build( world, track, highway, static_cast<int>( Style::Arena ) );
}


std::vector<VenueShow::VenueStop> VenueShow::Stops( bool inHidden )
{
    std::vector<VenueStop> stops;
    for( int style = 0; style < static_cast<int>( Style::Count ); ++style )
    {
        VenueStop stop;
        stop.Label = StyleName( static_cast<Style>( style ) );
        stop.Style = style;
        stops.push_back( stop );
    }
    VenueRegistry& registry = VenueRegistry::GetInstance();
    if( registry.Get().empty() )
    {
        registry.Reload();
    }
    // The listed scenes in NextStyle's order, then (asked for) the hidden ones.
    for( const bool hidden : { false, true } )
    {
        if( hidden && !inHidden )
        {
            break;
        }
        for( const VenueEntry& venue : registry.Get() )
        {
            if( venue.Hidden != hidden )
            {
                continue;
            }
            VenueStop stop;
            stop.Label = venue.Name.empty() ? venue.Id : venue.Name;
            stop.SceneId = venue.Id;
            stop.ScenePath = venue.ScenePath;
            stop.Hidden = venue.Hidden;
            stops.push_back( stop );
        }
    }
    return stops;
}


void VenueShow::ShowStop( const VenueStop& inStop )
{
    if( !m_world || !m_track || !m_highwayCamera )
    {
        return;
    }
    World& world = *m_world;
    const TrackData& track = *m_track;
    const EntityHandle highway = m_highwayCamera;
    if( inStop.SceneId.empty() )
    {
        Build( world, track, highway, inStop.Style );
        return;
    }
    VenueChoice choice;
    choice.IsScene = true;
    choice.ScenePath = inStop.ScenePath;
    choice.Id = inStop.SceneId;
    choice.Reason = "the debug panel";
    Clear();
    m_world = &world;
    m_track = &track;
    if( Wanted( track ) ) BuildChoice( world, track, highway, choice );
}


bool VenueShow::IsShowing( const VenueStop& inStop ) const
{
    if( !IsActive() )
    {
        return false;
    }
    return inStop.SceneId.empty() ? m_sceneId.empty() && static_cast<int>( m_style ) == inStop.Style : m_sceneId == inStop.SceneId;
}


bool VenueShow::Wanted( const TrackData& inTrack ) const
{
    // A practice lesson has no show: just the highway and the click.
    return GameSettings::GetInstance().Venue > 0 && !inTrack.m_practice && !inTrack.m_calibration && !CommandLine::Has( "--no-venue" );
}


void VenueShow::Build( World& inWorld, const TrackData& inTrack, const EntityHandle& inHighwayCamera, int inStyle )
{
    Clear();
    m_world = &inWorld;
    m_track = &inTrack;
    StagePreviewStory();
    if( inStyle < 0 && OverrideVenue().empty() && !CommandLine::Has( "--venue" ) && !CommandLine::Has( "--venue-style" )
        && VenueRegistry::Story().Has( "campaign_finale" ) && !inTrack.m_practice && !inTrack.m_calibration )
    {
        auto reel = std::make_unique<Montage>();
        if( reel->Edit.Load( inTrack.m_duration ) )
        {
            const float start = CaptureFrom();
            reel->Live = reel->Edit.StopAt( start >= 0.f ? start : CommandLine::GetFloat( "--venue-time", 0.f ) );
            m_montage = std::move( reel );
        }
    }
    // This film is the whole screen. The gameplay venue preference only
    // controls what is rendered behind a playable highway.
    if( !Wanted( inTrack ) && !( m_montage && m_presentation == Presentation::VenueOnly ) )
    {
        return;
    }
    VenueChoice choice;
    if( inStyle >= 0 )
    {
        // A room asked for by name (F7 stepping through the rooms).
        choice.Style = std::clamp( inStyle, 0, static_cast<int>( Style::Count ) - 1 );
        choice.Reason = "F7";
    }
    else if( !OverrideVenue().empty() )
    {
        // The Track Editor preview's pick, resolved as --venue would be (hidden venues too).
        VenueRegistry& registry = VenueRegistry::GetInstance();
        if( registry.Get().empty() )
        {
            registry.Reload();
        }
        VenueChoiceInputs inputs;
        inputs.CommandVenue = OverrideVenue();
        inputs.SongVenues = false;
        inputs.VenueStyle = GameSettings::GetInstance().VenueStyle;
        inputs.SongHash = VenueSongHash( inTrack.m_trackName );
        inputs.Registry = &registry.Get();
        choice = ChooseVenue( inputs );
        // (ChooseVenue answers "--venue..." when the name matched; otherwise it fell through to the setting.)
        if( choice.Reason.rfind( "--venue", 0 ) != 0 )
        {
            choice.Id = OverrideVenue();
            choice.Reason = "a fallback for the editor's venue " + OverrideVenue() + ", which matches no venue id, room or .lvl path";
        }
        else
        {
            choice.Reason = "the editor's venue override";
        }
        m_fromOverride = true;
    }
    else
    {
        // --venue, --venue-style, the song's venue, the player's pick, the VenueStyle setting
        // (VenueRegistry: ChooseVenue), the same pick every time for a song.
        auto& registry = VenueRegistry::GetInstance();
        choice = registry.ChooseForSong( inTrack );
        if( m_montage )
        {
            const auto& stop = m_montage->Edit.Stops()[m_montage->Live];
            const auto* first = registry.Find( stop.Venue );
            if( first || !stop.HideoutScene.empty() )
            {
                choice = {};
                choice.IsScene = true;
                choice.Id = stop.Venue;
                choice.ScenePath = stop.HideoutScene.empty() ? first->ScenePath : stop.HideoutScene;
                choice.Reason = "the campaign finale";
            }
            if( m_montage->Edit.Stops().back().Shots.back().End )
                m_montage->Album.Begin( inWorld, BandRoster::Members( Progression::GetInstance(), PlayerProfile::GetInstance() ) );
        }
    }
    BuildChoice( inWorld, inTrack, inHighwayCamera, choice );
}


void VenueShow::BuildChoice( World& inWorld, const TrackData& inTrack, const EntityHandle& inHighwayCamera, const VenueChoice& inChoice )
{
    VenueChoice choice = inChoice;
    if( choice.IsScene )
    {
        // The venue root first: the scene is instanced under it.
        m_kit.Begin( inWorld );
        m_root = m_kit.Group( "Venue", nullptr, VenueLayout::kVenueOrigin );
        std::string problem;
        const bool hideout = m_montage && !m_montage->Edit.Stops()[m_montage->Live].HideoutScene.empty();
        if( m_root && m_scene.Load( inWorld, choice.ScenePath, m_root->GetComponent<Transform>(), problem, nullptr, &Stage(), hideout ) )
        {
            m_sceneId = choice.Id;
            if( m_fromOverride )
            {
                OverrideOutcome() = "\"" + m_scene.GetMarkers().Plan.Name + "\" (" + choice.ScenePath + ")";
                OverrideFallback() = false;
            }
            INFO_FMT( "[Venues]", "Venue: scene \"%s\" (%s), chosen by %s; %d entities in the world before the show", m_scene.GetMarkers().Plan.Name.c_str(), choice.ScenePath.c_str(),
                choice.Reason.c_str(), static_cast<int>( inWorld.GetEntityCount() ) );
            if( m_ambienceWanted && !m_montage )
            {
                StartAmbience( choice.Ambience );
            }
            BuildShow( inWorld, inTrack, inHighwayCamera, m_scene.GetMarkers().Plan );
            return;
        }
        // Not a venue after all: the room the pick would have made without scenes.
        const VenueChoice room = VenueRegistry::GetInstance().ChooseRoomForSong( inTrack );
        YIKES_FMT( "[Venues] Venue scene %s can't be used (%s): the %s instead", choice.ScenePath.c_str(), problem.c_str(), StyleName( static_cast<Style>( std::clamp( room.Style, 0, 2 ) ) ) );
        m_scene.Clear();
        choice = room;
        choice.Reason = "a fallback for " + inChoice.Id;
        if( m_fromOverride )
        {
            OverrideOutcome() = std::string( "the " ) + StyleName( static_cast<Style>( std::clamp( room.Style, 0, 2 ) ) ) + ": " + inChoice.ScenePath + " can't be a venue (" + problem + ")";
            OverrideFallback() = true;
        }
    }
    else if( m_fromOverride )
    {
        const std::string room = std::string( "the " ) + StyleName( static_cast<Style>( std::clamp( choice.Style, 0, static_cast<int>( Style::Count ) - 1 ) ) );
        OverrideFallback() = choice.Reason.rfind( "a fallback", 0 ) == 0;
        OverrideOutcome() = OverrideFallback() ? room + ": " + choice.Id + " matches no venue" : room;
    }
    const int style = std::clamp( choice.Style, 0, static_cast<int>( Style::Count ) - 1 );
    VenuePlan plan = VenuePlan::ForStyle( style );
    if( CommandLine::Has( "--venue-plan-test" ) )
    {
        // A plan unlike the rooms': no bassist or keyboard player, the drummer and kit moved
        // down onto the deck in the bassist's place and turned in toward the middle. Everything
        // of a member should follow their spot, and nothing should be left of the missing.
        plan.Members[VenueData::Bass].Present = false;
        plan.Members[VenueData::Keys].Present = false;
        plan.Members[VenueData::Drums].Feet = Vector3( 3.6f, plan.Stage.Height, 3.4f );
        plan.Members[VenueData::Drums].Yaw = 215.f;
        const Vector3& feet = plan.Members[VenueData::Drums].Feet;
        BRUH_FMT( "Venue: plan test: no bass or keys, the drummer at (%.2f, %.2f, %.2f) turned to %.0f degrees", feet.x, feet.y, feet.z, plan.Members[VenueData::Drums].Yaw );
    }
    INFO_FMT( "[Venues]", "Venue: the %s, chosen by %s; %d entities in the world before the show", StyleName( static_cast<Style>( style ) ), choice.Reason.c_str(),
        static_cast<int>( inWorld.GetEntityCount() ) );
    BuildShow( inWorld, inTrack, inHighwayCamera, plan );
}


void VenueShow::Build( World& inWorld, const TrackData& inTrack, const EntityHandle& inHighwayCamera, const VenuePlan& inPlan )
{
    // (By value before Clear: the plan may be this show's own, GetPlan.)
    const VenuePlan plan = inPlan;
    Clear();
    m_world = &inWorld;
    m_track = &inTrack;
    if( !Wanted( inTrack ) )
    {
        return;
    }
    BuildShow( inWorld, inTrack, inHighwayCamera, plan );
}


bool VenueShow::BuildAround( World& inWorld, const TrackData& inTrack, const std::vector<EntityHandle>& inSceneRoots, std::string& outProblem )
{
    Clear();
    m_world = &inWorld;
    m_track = &inTrack;
    // The scene stays where it was authored: venue space is world space.
    m_kit.Begin( inWorld );
    m_root = m_kit.Group( "Venue", nullptr, Vector3( 0.f, 0.f, 0.f ) );
    if( !m_root || !m_scene.Adopt( inSceneRoots, m_root->GetComponent<Transform>(), outProblem ) )
    {
        Clear();
        return false;
    }
    m_sceneId = "(open scene)";
    INFO_FMT( "[Venues]", "Venue: the open scene \"%s\", built in place; %d entities in the world before the show", m_scene.GetMarkers().Plan.Name.c_str(),
        static_cast<int>( inWorld.GetEntityCount() ) );
    BuildShow( inWorld, inTrack, EntityHandle(), m_scene.GetMarkers().Plan );
    return true;
}


void VenueShow::CastBand( Band& outBand, VenuePlan& ioPlan, const VenueData& inVenue, const VenueRegistry::StoryStage& inStory,
    const std::vector<BandRoster::Member>& inRoster )
{
    // Seed the unassigned seats from the set (FNV-1a, stable across platforms).
    uint32_t hash = 2166136261u;
    for( const char c : inStory.Set )
    {
        hash = ( hash ^ static_cast<uint8_t>( c ) ) * 16777619u;
    }
    outBand.CastSeed = inStory.Active() ? static_cast<int>( hash & 0x7fffffffu ) : -1;
    // A touring act fills vacant seats. Hired members keep their full saved look
    // on every song, including the accessories and palette of a custom body.
    outBand.Picks = {};
    for( const auto& guest : inStory.Guests )
    {
        outBand.Picks[guest.Member] = { guest.Body, guest.Skin, {}, {} };
    }
    for( const BandRoster::Member& member : inRoster )
    {
        const int index = BandRoster::StageMember( member.Seat );
        if( index >= 0 && index < VenueData::MemberCount )
        {
            outBand.Picks[index] = { member.Body, member.Skin, member.Colors, member.Attachments };
        }
    }
    // Resolve the keyboard spot once for the player, backline and camera crew.
    // Story bookings use the hired keyboardist or a guest even on drum-only charts.
    auto& keys = ioPlan.Members[VenueData::Keys];
    if( keys.Present )
    {
        keys.Present = inStory.Active() ? outBand.Picks[VenueData::Keys].Model >= 0
                                        : !inVenue.m_keysStrums.empty() || !inVenue.m_bandStates[VenueData::Keys].empty();
    }
}


namespace
{
    // Both the regular show and the incoming room start with the same plan, band and crowd
    // settings. Stage lighting and the Director must wait for the actual camera cut.
    void SeatAudience( VenueKit& kit, Transform* root, const VenuePlan& plan, const Band& band,
        const TrackData& track, float bpm, Crowd& crowd, EntityHandle& floor, bool staging = false )
    {
        if( GameSettings::GetInstance().Venue < 2 || !plan.BuildCrowd ) return;
        const auto size = plan.SizeCrowd( CommandLine::GetInt( "--crowd-size", -1 ) );
        crowd.SetModels( band.SpareModels() );
        floor = kit.Group( "Crowd", root, root ? Vector3( 0.f ) : staging ? kOffstageAudience : VenueLayout::kVenueOrigin );
        if( !floor ) return;
        crowd.Build( kit, &floor->GetComponent<Transform>(), plan, track.m_venue, track.m_beats, bpm, size.Posed, staging );
        crowd.PlanHouse( plan, size.MobScale );
    }
}


FinaleTape::View VenueShow::FrameTape( const FinaleTape::Cue& inCue, float inProgress )
{
    auto view = FinaleTape::Sample( inCue, inProgress );
    if( m_montage->Party ) return m_montage->Party->Act( &inCue, inProgress, m_montage->VocalMouth ) ? view : FinaleTape::View{};
    if( inCue.Bit == FinaleTape::Action::Doorway )
    {
        // Downstairs at the streetcar stop, away from the stage spots.
        if( !m_band.HasMember( VenueData::Bass ) || !m_band.HasMember( VenueData::Vocals ) ) return {};
        for( const auto& spot : m_plan.Cameras )
        {
            if( spot.Tag != "finale/entrance" || !spot.Marker || !spot.Shown( true ) ) continue;
            auto& hall = spot.Marker->GetComponent<Transform>();
            view.Eye = hall.TransformPoint( view.Eye ) - VenueLayout::kVenueOrigin;
            view.Target = hall.TransformPoint( view.Target ) - VenueLayout::kVenueOrigin;
            return view;
        }
        return {};
    }
    if( inCue.Bit == FinaleTape::Action::HoodSelfie )
    {
        // The vocals spot is the now empty driver's seat. The phone is a
        // child of the double on the moving tractor, so sample its live lens.
        for( const auto& spot : m_plan.Cameras )
        {
            if( spot.Tag != "finale/hood-phone" || !spot.Marker || !spot.Shown( true ) ) continue;
            auto& lens = spot.Marker->GetComponent<Transform>();
            view.Eye = lens.GetWorldPosition() - VenueLayout::kVenueOrigin;
            view.Target = lens.TransformPoint( view.Target ) - VenueLayout::kVenueOrigin;
            view.Fov = spot.FieldOfView;
            return view;
        }
        return {};
    }
    if( inCue.Bit == FinaleTape::Action::KneeDrums || inCue.Bit == FinaleTape::Action::PileIn )
    {
        // A hideout hire sits under the room's marker, away from their instrument.
        for( auto& figure : m_figures )
        {
            const auto* seat = figure.Entity ? figure.Entity->TryGetComponent<HideoutMember>() : nullptr;
            if( !seat || BandRoster::StageMember( seat->Seat ) != inCue.Lead ) continue;
            if( !VenueDisplay::Active( figure.Entity, true ) || !figure.Body.IsReady() ) return {};
            auto& mark = figure.Entity->GetComponent<Transform>();
            view.Eye = mark.TransformPoint( view.Eye ) - VenueLayout::kVenueOrigin;
            view.Target = mark.TransformPoint( view.Target ) - VenueLayout::kVenueOrigin;
            return view;
        }
        return {};
    }
    if( !m_band.HasMember( inCue.Lead ) ) return {};
    // TurnOffset expects a player facing the audience (-Z). Flip the local X and Z first.
    const auto place = [&]( const Vector3& point ) {
        return m_plan.SpotOf( inCue.Lead ).Feet + m_plan.TurnOffset( inCue.Lead, { -point.x, point.y, -point.z } );
    };
    view.Eye = place( view.Eye );
    view.Target = place( view.Target );
    return view;
}


void VenueShow::UpdateFinale( double inSeconds )
{
    auto& reel = *m_montage;
    reel.Drain();
    // The song clock keeps moving on slow frames. Stage roughly one slice per
    // 60th of a second, with a cap so a seek never builds a whole room at once.
    const double elapsed = std::clamp( inSeconds - reel.PreviousSeconds, 0., 0.1 );
    reel.PreviousSeconds = inSeconds;
    const int slices = std::max( 1, static_cast<int>( std::lround( elapsed * 60. ) ) );
    const int batches = std::min( slices, 2 );
    const auto& stops = reel.Edit.Stops();
    const int wanted = reel.Edit.StopAt( inSeconds );
    reel.Frame = reel.Edit.At( inSeconds );
    reel.Glance = {};
    if( !m_root ) return; // Venue off. The titles still run.
    reel.Album.Develop();

    // A seek goes straight to the requested room. A missing or late room never forces the
    // audio thread to wait. Keep shooting the live one and prepare the next usable stop.
    int load = wanted == reel.Live ? wanted + 1 : wanted;
    while( load < static_cast<int>( stops.size() ) && ( reel.Missing.count( load ) || load == reel.Live ) ) ++load;
    if( reel.Next && reel.Next->Index != load )
    {
        reel.CancelNext();
    }
    if( load < static_cast<int>( stops.size() ) )
    {
        const auto& stop = stops[load];
        const VenueEntry* entry = VenueRegistry::GetInstance().Find( stop.Venue );
        std::string problem;
        const bool hideout = !stop.HideoutScene.empty();
        if( !entry && !hideout )
        {
            problem = "not registered";
        }
        else
        {
            using Room = Montage::Room;
            const auto& path = hideout ? stop.HideoutScene : entry->ScenePath;
            if( !reel.Next )
            {
                reel.Next = std::make_unique<Room>();
                reel.Next->Index = load;
                reel.Next->Stream.Request( path, stop.Stage, hideout );
            }
            Room& next = *reel.Next;
            switch( next.Step )
            {
            case Room::Phase::Read:
                for( int i = 0; i < slices && !next.Stream.Ready(); ++i )
                    next.Stream.Update( *m_world );
                if( !next.Stream.Ready() ) break;
                next.Kit.Begin( *m_world );
                next.Root = next.Kit.Group( "Venue", nullptr, VenueLayout::kVenueOrigin );
                if( !next.Root )
                {
                    problem = "could not create a venue root";
                    break;
                }
                next.Root->SetActive( false );
                if( next.Scene.Load( *m_world, path, next.Root->GetComponent<Transform>(), problem, &next.Stream, &stop.Stage, hideout ) )
                {
                    next.Plan = next.Scene.GetMarkers().Plan;
                    next.Step = Room::Phase::Cast;
                }
                break;
            case Room::Phase::Cast:
                CastBand( next.Players, next.Plan, m_venue, stop.Stage, BandRoster::Members( Progression::GetInstance(), PlayerProfile::GetInstance() ) );
                next.Players.Build( next.Kit, &next.Root->GetComponent<Transform>(), next.Plan, m_venue, m_track->m_noteData, m_beats, m_bpm );
                if( stop.Stage.Set == "Gig/backyard-party" )
                {
                    next.Party = std::make_unique<FinaleTape::Party>();
                    next.Party->Build( next.Kit, next.Root->GetComponent<Transform>() );
                }
                next.Step = Room::Phase::Figures;
                break;
            case Room::Phase::Figures:
            {
                // Family, friends and story doubles use their own skinned meshes. Importing
                // even one cold costume on the cut can cost several frames in the editor.
                const auto& figures = next.Scene.GetMarkers().Figures;
                for( int i = 0; i < batches && next.NextFigure < figures.size(); ++i )
                    BuildFigure( next.Kit, next.Players, figures[next.NextFigure++], next.Figures );
                if( next.NextFigure == figures.size() ) next.Step = Room::Phase::Rows;
                break;
            }
            case Room::Phase::Rows:
                next.House = std::make_unique<VenueKit>();
                next.House->Begin( *m_world );
                SeatAudience( *next.House, nullptr, next.Plan, next.Players, *m_track, m_bpm, next.Audience, next.Floor, true );
                next.Step = Room::Phase::Stands;
                break;
            case Room::Phase::Stands:
                if( !next.Floor || next.Audience.FillHouse( *next.House, next.Floor->GetComponent<Transform>(), 48 * std::min( slices, 3 ) ) )
                    next.Step = Room::Phase::Ready;
                break;
            case Room::Phase::Ready:
                if( load != wanted ) break;
                {
                    const auto start = std::chrono::steady_clock::now();
                    const auto highway = m_highwayCamera;
                    const float heat = m_hype;
                    // A new camera defaults to 720p until the next viewport update.
                    // Keep this cut at the outgoing camera's size and aspect on its first frame.
                    const auto& outgoing = m_director.MainCamera();
                    const Vector2 output = outgoing ? outgoing->GetComponent<Camera>().OutputSize : Vector2( 0.f, 0.f );
                    reel.Retire( reel.House, m_crowdFloor );
                    ClearRoom();
                    reel.Live = wanted;
                    m_sceneId = stop.Venue;
                    m_root = next.Root;
                    reel.House = std::move( next.House );
                    m_crowdFloor = next.Floor;
                    if( m_crowdFloor ) m_crowdFloor->GetComponent<Transform>().SetPosition( VenueLayout::kVenueOrigin );
                    m_scene = std::move( next.Scene );
                    m_kit = std::move( next.Kit );
                    m_band = std::move( next.Players );
                    m_crowd = std::move( next.Audience );
                    m_figures = std::move( next.Figures );
                    reel.Party = std::move( next.Party );
                    m_root->SetActive( true );
                    BuildShow( *m_world, *m_track, highway, next.Plan, true );
                    if( const auto& incoming = m_director.MainCamera(); incoming && !output.IsZero() )
                        incoming->GetComponent<Camera>().OutputSize = output;
                    m_hype = heat;
                    reel.Next.reset();
                    const auto ms = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - start ).count();
                    INFO_FMT( "[Venues]", "Finale: %s live at %.3f (cue %.3f), hand-off %.2f ms", stop.Venue.c_str(), inSeconds, stop.At(), ms );
                }
                break;
            }
        }
        if( !problem.empty() )
        {
            YIKES_FMT( "[Venues] Finale: skipping %s (%s)", stop.Venue.c_str(), problem.c_str() );
            reel.Missing.insert( load );
            reel.CancelNext();
        }
    }

    // The doubles follow the same chart and song clock as the live singer. Zero is
    // a breath. Only a chart without vocals keeps the take's original expression.
    reel.VocalMouth.reset();
    if( !m_venue.m_vocalNotes.empty() || !m_venue.m_lyrics.empty() )
        m_band.Singing( VenueData::Vocals, inSeconds, &reel.VocalMouth.emplace() );

    // No orphaned cast names or story labels over an unrelated room. Production credits and
    // the band's sign-off still read if a late-game venue is missing from this installation.
    const auto& shot = *reel.Frame.Picture;
    if( wanted != reel.Live || ( shot.Member >= 0 && !m_band.HasMember( shot.Member ) ) )
    {
        if( reel.Party ) reel.Party->Act( nullptr, 0.f );
        if( !shot.Independent ) reel.Frame.Opacity = 0.f;
        m_director.SetFinaleShot( Director::kFinaleRoom, 0.f );
        return;
    }
    static const bool original = CommandLine::Has( "--finale-no-tape" ) || CommandLine::Has( "--venue-shot" );
    const bool record = shot.Tape && !original && PlayerSettings::Get().GetDocument().at( "Accessibility" ).at( "ReduceMotion" ) != true;
    if( !record && reel.Party ) reel.Party->Act( nullptr, 0.f );
    const auto tape = record ? FrameTape( *shot.Tape, reel.Frame.Progress ) : FinaleTape::View{};
    if( tape.Recording && tape.Glance > 0.f ) reel.Glance = { tape.Recording->Lead, tape.Eye, tape.Glance };
    m_director.SetFinaleShot( shot.Wide ? Director::kFinaleWide : shot.Member, reel.Frame.Progress, shot.Right, shot.Tag, shot.Focus, tape );
}


void VenueShow::BuildShow( World& inWorld, const TrackData& inTrack, const EntityHandle& inHighwayCamera, const VenuePlan& inPlan, bool inPrepared )
{
    m_plan = inPlan;
    m_style = static_cast<Style>( std::clamp( inPlan.Style, 0, static_cast<int>( Style::Count ) - 1 ) );
    m_venue = inTrack.m_venue;
    m_beats = inTrack.m_beats;
    m_bpm = inTrack.m_bpm > 30 ? static_cast<float>( inTrack.m_bpm ) : 120.f;
    if( !m_root )
    {
        // (A scene venue's root is already up, the scene under it.)
        m_kit.Begin( inWorld );
        m_root = m_kit.Group( "Venue", nullptr, VenueLayout::kVenueOrigin );
    }
    if( !m_root )
    {
        return;
    }
    StagePreviewStory();
    if( !inPrepared ) CastBand( m_band, m_plan, m_venue, Stage(), BandRoster::Members( Progression::GetInstance(), PlayerProfile::GetInstance() ) );
    Transform& root = m_root->GetComponent<Transform>();
    BuildStage( root );
    // Karaoke on the plan's lyric band (the LED wall's lower part, above the drummer's head).
    m_lyrics.Build( m_venue.m_lyrics, m_venue.m_vocalPhrases, m_venue.m_vocalNotes );
    if( GameSettings::GetInstance().LyricsInVenue() && m_plan.Lyrics.Present )
    {
        // A turned lyric screen (VenueScreen Lyrics, DRU-69): the board is built facing -z, so it
        // goes up inside a pivot at its centre turned by the screen's yaw.
        Transform* lyricRoot = &root;
        Vector3 lyricCentre = m_plan.Lyrics.Centre;
        if( m_plan.Lyrics.Yaw != 0.f )
        {
            if( EntityHandle pivot = m_kit.Group( "Lyrics pivot", &root, lyricCentre ) )
            {
                lyricRoot = &pivot->GetComponent<Transform>();
                lyricRoot->SetRotation( Vector3( 0.f, m_plan.Lyrics.Yaw, 0.f ) );
                lyricCentre = Vector3( 0.f, 0.f, 0.f );
            }
        }
        m_lyricBoard.Build( m_kit, *lyricRoot, lyricCentre, m_plan.Lyrics.Width, m_lyrics );
    }

    float lastNote = 0.f;
    for( const NoteData& note : inTrack.m_noteData ) lastNote = std::max( lastNote, note.m_triggerTime );
    m_carried = {};
    if( !inPrepared )
    {
        m_band.Build( m_kit, &root, m_plan, m_venue, inTrack.m_noteData, m_beats, m_bpm );
        if( m_montage )
        {
            if( Stage().Set == "Gig/backyard-party" )
            {
                m_montage->Party = std::make_unique<FinaleTape::Party>();
                m_montage->Party->Build( m_kit, root );
            }
            m_montage->House = std::make_unique<VenueKit>();
            m_montage->House->Begin( inWorld );
        }
        VenueKit& house = m_montage ? *m_montage->House : m_kit;
        SeatAudience( house, m_montage ? nullptr : &root, m_plan, m_band, inTrack, m_bpm, m_crowd, m_crowdFloor );
        if( m_crowdFloor ) m_crowd.FillHouse( house, m_crowdFloor->GetComponent<Transform>(), SIZE_MAX );
    }
    m_director.Build( inWorld, m_plan, m_venue, m_beats, m_bpm, std::max( lastNote + 4.f, inTrack.m_duration ), GameSettings::GetInstance().VenueCamera == 1, &m_band );
    float firstNote = lastNote;
    for( const NoteData& note : inTrack.m_noteData ) firstNote = std::min( firstNote, note.m_triggerTime );
    if( !inPrepared && m_scene.IsLoaded() )
    {
        for( const auto& entity : m_scene.GetMarkers().Figures ) BuildFigure( m_kit, m_band, entity, m_figures );
    }
    BuildStory( std::max( lastNote + 4.f, inTrack.m_duration ), firstNote, lastNote );
    VenueKit* kit = &m_kit;
    const VenueScene::Markers* scene = m_scene.IsLoaded() ? &m_scene.GetMarkers() : nullptr;
    if( m_plan.BuildRig || ( scene && !scene->Lights.empty() ) )
    {
        m_lights.Build( inWorld, &root, m_director.MainCamera(), inTrack, m_plan,
            [kit]( const Vector3& inPosition, const Vector3& inScale, const Vector3& inColor, const Vector3& inEmissive, Transform* inParent ) { return kit->Piece( Shape::Cube, inPosition, inScale, inColor, inParent, inEmissive, false ); },
            []( const EntityHandle& inTarget, const Vector3& inColor, const Vector3& inEmissive ) { VenueKit::SetColor( inTarget, inColor, inEmissive ); } );
    }
    if( scene )
    {
        // The scene's own show lights join the rig (or are the rig).
        for( const VenueScene::ShowLight& light : scene->Lights )
        {
            m_lights.AdoptFixture( light.Light, light.Role, light.Group );
        }
    }
    if( scene && !m_plan.BuildRig && !scene->HasDirectional )
    {
        // A scene lit only by its own lights, with no sun or moon of its own: a key light, soft
        // under the show and the house light without one. Without any directional the renderer
        // would light the room with a daylight sun.
        if( EntityHandle key = m_kit.Group( "VenueKeyLight", &root ) )
        {
            key->GetComponent<Transform>().LookDirection( Vector3( 0.15f, -0.8f, 0.6f ).Normalized() );
            Light& light = key->AddComponent<Light>();
            light.LightType = Moonlight::LightType::Directional;
            light.DirectionalSource = Moonlight::DirectionalSource::Manual;
            light.Color = m_lights.IsActive() ? Vector3( 0.85f, 0.9f, 1.f ) : Vector3( 1.f, 0.92f, 0.8f );
            light.Intensity = m_lights.IsActive() ? 2.f : 7.f;
            light.CastShadows = false;
        }
    }
    else if( !scene && !m_lights.IsActive() )
    {
        // Stage Lights off: no rig, but a soft house light so the band still reads. Without any
        // directional the renderer would light the room with a daylight sun.
        if( EntityHandle key = m_kit.Group( "VenueKeyLight", &root ) )
        {
            key->GetComponent<Transform>().LookDirection( Vector3( 0.15f, -0.8f, 0.6f ).Normalized() );
            Light& light = key->AddComponent<Light>();
            light.LightType = Moonlight::LightType::Directional;
            light.DirectionalSource = Moonlight::DirectionalSource::Manual;
            light.Color = Vector3( 1.f, 0.92f, 0.8f );
            light.Intensity = 7.f;
            // No shadows: every room has a roof or a canopy over the stage, and a shadowed
            // house light leaves the band in the dark.
            light.CastShadows = false;
        }
    }
    m_director.SetRoom( m_plan.Bounds );
    // The chart's own peaks: where each chorus or intense passage starts. The last is the finale.
    std::string mood;
    for( const TimedCueData& crowd : m_venue.m_crowd )
    {
        if( crowd.m_name == "intense" && mood != "intense" ) m_peaks.push_back( crowd.m_time );
        if( crowd.m_name == "intense" || crowd.m_name == "normal" || crowd.m_name == "mellow" || crowd.m_name == "realtime" ) mood = crowd.m_name;
    }
    for( const TimedCueData& section : m_venue.m_sections )
    {
        if( VenueTiming::Contains( section.m_name, "chorus" ) ) m_peaks.push_back( section.m_time );
    }
    std::sort( m_peaks.begin(), m_peaks.end() );
    // Peaks that crowd each other (a chorus that's also marked intense) count once.
    std::vector<float> peaks;
    for( float peak : m_peaks )
    {
        if( peaks.empty() || peak - peaks.back() > 12.f ) peaks.push_back( peak );
    }
    m_peaks = peaks;
    m_finale = m_peaks.size() >= 2 ? m_peaks.back() : 1e9f;
    // Less haze out of doors, a touch more in a club.
    m_lights.SetHazeScale( m_plan.HazeScale );
    if( m_plan.Bounds.Outdoor )
    {
        // Out of doors: a night sky.
        if( const EntityHandle& camera = m_director.MainCamera() )
        {
            Camera& sky = camera->GetComponent<Camera>();
            sky.ClearType = Moonlight::ClearColorType::Procedural;
            sky.ProceduralSky.Time = m_plan.SkyTime;
            sky.ProceduralSky.StarBrightness = 2.f;
            sky.ProceduralSky.MoonPhase = 0.5f;
            sky.ProceduralSky.MoonBrightness = m_plan.MoonBrightness;
            // 0 skips the cloud pass (DRU-80: at night it lit almost nothing for 0.24 ms).
            sky.ProceduralSky.CloudCoverage = m_plan.CloudCoverage;
            if( camera->HasComponent<PostProcess>() )
            {
                camera->GetComponent<PostProcess>().FogMaxOpacity = 0.55f;
            }
        }
    }
    if( scene )
    {
        // A scene's look (VenueInfo): the colour behind it all, which lights the room a little
        // indoors, and the light its haze scatters.
        if( const EntityHandle& camera = m_director.MainCamera() )
        {
            camera->GetComponent<Camera>().ClearColor = m_plan.Background;
            if( camera->HasComponent<PostProcess>() )
            {
                StageLights::ApplyVenueFog( m_plan, camera->GetComponent<PostProcess>() );
            }
        }
    }

    // The highway draws over the venue from now on, fading into it toward its far end instead of
    // into black fog.
    m_highwayCamera = inHighwayCamera;
    if( m_highwayCamera && m_highwayCamera->HasComponent<Camera>() )
    {
        if( m_highwayCamera->HasComponent<PostProcess>() )
        {
            m_highwayFog = m_highwayCamera->GetComponent<PostProcess>().Fog;
        }
        m_highwaySunShadows = m_highwayCamera->GetComponent<Camera>().SunShadows;
        m_savedHighway = true;
        m_highwayAlone = false;
        ApplyPresentation();
    }
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Venue: %d camera cuts, %d looks, crowd of %d posed and %d mob; effects: %d flame, %d CO2, %d sparks, %d confetti, %d fireworks", static_cast<int>( m_director.CutCount() ),
            static_cast<int>( m_venue.m_postFx.size() ), static_cast<int>( m_crowd.Size() ), static_cast<int>( m_crowd.MobSize() ), m_fx.Count( VenueFx::Effect::Flame ),
            m_fx.Count( VenueFx::Effect::CO2 ), m_fx.Count( VenueFx::Effect::Sparks ), m_fx.Count( VenueFx::Effect::Confetti ), m_fx.Count( VenueFx::Effect::Fireworks ) );
    }
}


void VenueShow::SetPresentation( Presentation inPresentation )
{
    if( m_presentation != inPresentation )
    {
        m_presentation = inPresentation;
        ApplyPresentation();
    }
}


void VenueShow::ApplyPresentation()
{
    if( !m_savedHighway || !m_highwayCamera || !m_highwayCamera->HasComponent<Camera>() )
    {
        return;
    }
    Camera& camera = m_highwayCamera->GetComponent<Camera>();
    PostProcess* post = m_highwayCamera->HasComponent<PostProcess>() ? &m_highwayCamera->GetComponent<PostProcess>() : nullptr;
    if( m_presentation == Presentation::HighwayOnly )
    {
        // The highway's camera takes the screen back, as it has it without a venue.
        camera.Overlay = false;
        camera.OverlayDarkOpacity = 1.f;
        camera.OverlayOpacity = 1.f;
        camera.OverlayTopFade = 0.f;
        camera.CullingMask = 0xFFFFFFFFu;
        camera.SetCurrent();
        camera.SunShadows = m_highwaySunShadows;
        if( post )
        {
            post->Fog = m_highwayFog;
        }
        m_highwayAlone = true;
        return;
    }
    camera.Overlay = true;
    // Over a venue it draws the highway alone: the venue is in the same world, and a big one (Free
    // Bird's Earth, 3 km of ground) reaches the highway's path, where it would hide the notes and
    // dim the picture as the highway's see-through board.
    camera.CullingMask = 1u << VenueLayout::kHighwayLayer;
    // Over the venue the highway draws no sun cascades of its own (DRU-81): four shadow passes
    // for a few notes, whose shadows don't read against the see-through board.
    camera.SunShadows = false;
    // A rest draws it in toward the strike bar (SetHighwayShown), and the last of it fades as a
    // whole: at 0 nothing of the highway is left on the screen, its glow and edges included.
    camera.OverlayFadeStart = kHighwayFadeStart * m_highwayShown;
    camera.OverlayFadeEnd = std::max( kHighwayFadeEnd * m_highwayShown, 0.001f );
    camera.OverlayOpacity = std::clamp( m_highwayShown / kHighwayShownSolid, 0.f, 1.f );
    camera.OverlayTopFade = kHighwayTopFade;
    // The dark board lets the stage show through; notes, lines and pads stay solid.
    camera.OverlayDarkOpacity = kHighwayBoardOpacity;
    if( CommandLine::Has( "--venue-capture-highway" ) )
    {
        // A venue capture that judges framing against the highway: all of it, board and rails.
        camera.OverlayFadeStart = kHighwayFadeStart;
        camera.OverlayFadeEnd = kHighwayFadeEnd;
        camera.OverlayOpacity = 1.f;
    }
    else if( m_presentation == Presentation::VenueOnly || CommandLine::Has( "--venue-only" ) )
    {
        // Fade the whole highway out, to frame the venue.
        camera.OverlayFadeStart = 0.f;
        camera.OverlayFadeEnd = 0.001f;
        camera.OverlayOpacity = 0.f;
    }
    if( post )
    {
        post->Fog = false;
    }
    if( m_highwayAlone )
    {
        m_highwayAlone = false;
        if( const EntityHandle& main = m_director.MainCamera() )
        {
            main->GetComponent<Camera>().SetCurrent();
        }
    }
}


void VenueShow::SetHighwayShown( float inShown )
{
    inShown = std::clamp( inShown, 0.f, 1.f );
    if( std::fabs( inShown - m_highwayShown ) < 1e-4f )
    {
        return;
    }
    m_highwayShown = inShown;
    if( m_presentation == Presentation::Both && !m_highwayAlone )
    {
        ApplyPresentation();
    }
}


void VenueShow::BuildScreen( Transform& inRoot, const VenuePlan::Screen& inScreen )
{
    // A frame, and a plane facing the crowd whose emission is the feed camera's image.
    const Vector3& centre = inScreen.Centre;
    const Vector3 size( inScreen.Width, inScreen.Height, 0.f );
    const float yaw = inScreen.Yaw;
    const char* texture = inScreen.Source == VenuePlan::Screen::Feed::Stage ? Director::kFeedTexture : Director::kProgramTexture;
    // The frame sits behind the picture, turned with it.
    const float turn = yaw * 3.14159265f / 180.f;
    const Vector3 behind( 0.08f * std::sin( turn ), 0.f, 0.08f * std::cos( turn ) );
    EntityHandle frame = m_kit.Box( centre + behind, Vector3( size.x + 0.3f, size.y + 0.3f, 0.14f ), Vector3( 0.02f, 0.02f, 0.02f ), &inRoot );
    if( frame ) frame->GetComponent<Transform>().SetRotation( Vector3( 0.f, yaw, 0.f ) );
    EntityHandle screen = m_kit.Piece( Shape::Plane, centre, Vector3( size.x, 1.f, size.y ), Vector3( 0.f, 0.f, 0.f ), &inRoot, Vector3( 1.f, 1.f, 1.f ) );
    if( !screen )
    {
        return;
    }
    // The plane lies in XZ facing +y: stand it up facing the crowd (-z).
    screen->GetComponent<Transform>().SetRotation( Quaternion::FromEulerDegrees( Vector3( 0.f, yaw, 0.f ) ) * Quaternion::FromEulerDegrees( Vector3( -90.f, 0.f, 0.f ) ) );
    if( StandardMaterial* material = VenueKit::MaterialOf( screen ) )
    {
        material->SetTexture( Moonlight::TextureType::Emissive, ResourceCache::GetInstance().Get<Moonlight::Texture>( Path( texture ) ) );
        material->SetEmissiveColor( Vector3( 1.f, 1.f, 1.f ) );
        material->SetEmissiveIntensity( inScreen.Emissive );
        material->SetRoughness( 0.9f );
        material->SetTiling( Vector2( 1.f, -1.f ) );
        material->SetOffset( Vector2( 0.f, 1.f ) );
    }
}


void VenueShow::BuildStage( Transform& inRoot )
{
    const VenuePlan::StageDims& stage = m_plan.Stage;
    const Vector3 black( 0.015f, 0.015f, 0.018f );
    const Vector3 deckColor( 0.05f, 0.05f, 0.055f );
    // The stage, the same in every room: the deck, the drum riser, the back wall with its LED
    // wall and the speaker stacks. StageSet dresses it and StageFx arms it.
    if( m_plan.BuildStage )
    {
        m_kit.Box( Vector3( 0.f, stage.Height * 0.5f, stage.Depth * 0.5f + 0.3f ), Vector3( stage.HalfWidth * 2.f, stage.Height, stage.Depth + 0.6f ), deckColor, &inRoot );
        m_kit.Box( Vector3( 0.f, stage.Height * 0.5f, -0.02f ), Vector3( stage.HalfWidth * 2.f, stage.Height, 0.06f ), black, &inRoot );
        // The riser under the drummer, turned with them (the rooms' sits square at x 0).
        const Vector3 riser = m_plan.TurnWith( VenueData::Drums, Vector3( m_plan.SpotOf( VenueData::Drums ).Feet.x, stage.Height + stage.RiserHeight * 0.5f, stage.RiserZ + 0.5f ) );
        EntityHandle riserBox = m_kit.Box( riser, Vector3( 3.4f, stage.RiserHeight, 2.8f ), Vector3( 0.06f, 0.06f, 0.07f ), &inRoot );
        if( riserBox && m_plan.SpotOf( VenueData::Drums ).Yaw != 180.f ) riserBox->GetComponent<Transform>().SetRotation( Vector3( 0.f, m_plan.SpotOf( VenueData::Drums ).Yaw - 180.f, 0.f ) );
        m_kit.Box( Vector3( 0.f, 6.f, stage.BackWallZ + 0.2f ), Vector3( 24.f, 12.f, 0.4f ), black, &inRoot );
        for( float side : { -1.f, 1.f } )
        {
            for( int box = 0; box < 3; ++box )
            {
                const Vector3 centre( side * ( stage.HalfWidth + 1.1f ), 0.75f + box * 1.45f, 1.2f );
                m_kit.Box( centre, Vector3( 1.8f, 1.4f, 1.2f ), Vector3( 0.02f, 0.02f, 0.02f ), &inRoot );
                m_kit.Box( centre + Vector3( 0.f, 0.f, -0.61f ), Vector3( 1.6f, 1.2f, 0.02f ), Vector3( 0.05f, 0.05f, 0.055f ), &inRoot );
            }
        }
    }
    // The LED wall and any other screens the plan has.
    for( const VenuePlan::Screen& screen : m_plan.Screens )
    {
        BuildScreen( inRoot, screen );
    }
    // The truss, backline, dressing and LED pieces (StageSet), and the effects (StageFx).
    uint32_t seed = 2166136261u;
    if( m_track )
    {
        for( char c : m_track->m_trackName ) seed = ( seed ^ static_cast<uint8_t>( c ) ) * 16777619u;
    }
    if( m_plan.BuildSet )
    {
        m_set.Build( m_kit, inRoot, m_plan, m_plan.HasMember( VenueData::Keys ), seed );
    }
    if( m_plan.BuildFx )
    {
        m_fx.Build( m_kit, inRoot, m_plan, m_venue );
    }
    // A scene's own effects (VenueFx), where its markers stand, alongside or instead of those.
    if( m_scene.IsLoaded() )
    {
        for( const EntityHandle& marker : m_scene.GetMarkers().Fx )
        {
            const VenueFx* fx = marker ? marker->TryGetComponent<VenueFx>() : nullptr;
            if( fx ) m_fx.Add( m_kit, marker->GetComponent<Transform>(), *fx, m_venue );
        }
    }
    if( m_plan.BuildRoom )
    {
        switch( m_style )
        {
        case Style::Club: BuildClub( inRoot ); break;
        case Style::Festival: BuildFestival( inRoot ); break;
        default: BuildArena( inRoot ); break;
        }
    }
}


void VenueShow::BuildArena( Transform& inRoot )
{
    // A big dark hall: the floor full to the mixing desk and beyond, stands rising at the back
    // and along the sides, a roof with the rigging grid, PA hangs either side of the stage.
    const Vector3 black( 0.015f, 0.015f, 0.018f );
    const Vector3 metal( 0.18f, 0.18f, 0.2f );
    const Vector3 seating( 0.035f, 0.03f, 0.04f );
    const Vector3 aisleGlow( 0.5f, 0.28f, 0.08f );
    const float back = kArenaBackWallZ;
    const float length = m_plan.Stage.BackWallZ + 1.f - back;
    const float middle = ( m_plan.Stage.BackWallZ + 1.f + back ) * 0.5f;
    m_kit.Box( Vector3( 0.f, -0.05f, middle ), Vector3( 70.f, 0.1f, length + 4.f ), Vector3( 0.03f, 0.03f, 0.035f ), &inRoot );
    m_kit.Box( Vector3( 0.f, 11.f, m_plan.Stage.BackWallZ + 0.6f ), Vector3( 70.f, 22.f, 0.4f ), black, &inRoot );
    m_kit.Box( Vector3( 0.f, 11.f, back - 0.2f ), Vector3( 70.f, 22.f, 0.4f ), black, &inRoot );
    // The roof, and the grid the house rig hangs from.
    m_kit.Box( Vector3( 0.f, 22.f, middle ), Vector3( 46.f, 0.4f, length ), Vector3( 0.012f, 0.012f, 0.014f ), &inRoot );
    for( float z = -2.f; z > back + 2.f; z -= 9.f )
    {
        m_kit.Box( Vector3( 0.f, 19.5f, z ), Vector3( 40.f, 0.35f, 0.35f ), metal * 0.6f, &inRoot );
    }
    for( float x : { -12.f, 0.f, 12.f } )
    {
        m_kit.Box( Vector3( x, 19.5f, middle - 4.f ), Vector3( 0.35f, 0.35f, length - 14.f ), metal * 0.6f, &inRoot );
    }
    // The back stands: tiers rising to the back wall, an aisle light along each step.
    for( int tier = 0; tier < kArenaTiers; ++tier )
    {
        const float top = kArenaTierRise * static_cast<float>( tier + 1 );
        const float z = kArenaStandsZ - kArenaTierDepth * ( static_cast<float>( tier ) + 0.5f );
        m_kit.Box( Vector3( 0.f, top * 0.5f, z ), Vector3( 43.f, top, kArenaTierDepth ), seating, &inRoot );
        m_kit.Box( Vector3( 0.f, top + 0.01f, z + kArenaTierDepth * 0.5f - 0.05f ), Vector3( 43.f, 0.03f, 0.05f ), Vector3( 0.f, 0.f, 0.f ), &inRoot, aisleGlow );
    }
    m_kit.Box( Vector3( 0.f, kArenaTierRise * kArenaTiers + 0.55f, back + 0.5f ), Vector3( 43.f, 1.1f, 0.2f ), metal * 0.4f, &inRoot );
    for( float side : { -1.f, 1.f } )
    {
        m_kit.Box( Vector3( side * 22.f, 11.f, middle ), Vector3( 0.5f, 22.f, length + 4.f ), black, &inRoot );
        m_kit.Box( Vector3( side * 14.f, 4.2f, 2.3f ), Vector3( 0.2f, 2.8f, 0.2f ), metal, &inRoot );
        // The side stands, from beside the stage back to the back stands.
        for( int tier = 0; tier < kArenaSideTiers; ++tier )
        {
            const float top = kArenaTierRise * static_cast<float>( tier + 1 );
            const float x = side * ( kArenaSideStandsX + kArenaTierDepth * ( static_cast<float>( tier ) + 0.5f ) );
            const float z0 = kArenaStandsZ;
            const float z1 = -3.f;
            m_kit.Box( Vector3( x, top * 0.5f, ( z0 + z1 ) * 0.5f ), Vector3( kArenaTierDepth, top, z1 - z0 ), seating, &inRoot );
            m_kit.Box( Vector3( x - side * ( kArenaTierDepth * 0.5f - 0.05f ), top + 0.01f, ( z0 + z1 ) * 0.5f ), Vector3( 0.05f, 0.03f, z1 - z0 ), Vector3( 0.f, 0.f, 0.f ), &inRoot, aisleGlow );
        }
        // PA hangs either side of the stage.
        m_kit.Box( Vector3( side * 11.5f, 11.f, -0.4f ), Vector3( 1.2f, 4.6f, 1.1f ), black, &inRoot );
        m_kit.Box( Vector3( side * 11.5f, 16.f, -0.4f ), Vector3( 0.06f, 5.4f, 0.06f ), metal, &inRoot );
        // Exit signs over the side stands.
        m_kit.Box( Vector3( side * 21.7f, 4.6f, -20.f ), Vector3( 0.05f, 0.3f, 0.8f ), Vector3( 0.f, 0.f, 0.f ), &inRoot, Vector3( 0.1f, 2.f, 0.3f ) );
        m_kit.Box( Vector3( side * 9.f, kArenaTierRise * kArenaTiers + 2.f, back + 0.05f ), Vector3( 0.8f, 0.3f, 0.05f ), Vector3( 0.f, 0.f, 0.f ), &inRoot, Vector3( 0.1f, 2.f, 0.3f ) );
    }
    // Front of house: the mixing desk on its riser in the middle of the floor.
    m_kit.Box( Vector3( 0.f, 0.45f, kArenaDeskZ ), Vector3( 6.f, 0.9f, 4.f ), Vector3( 0.05f, 0.05f, 0.055f ), &inRoot );
    m_kit.Box( Vector3( 0.f, 1.35f, kArenaDeskZ + 0.6f ), Vector3( 4.2f, 0.9f, 1.f ), Vector3( 0.06f, 0.06f, 0.065f ), &inRoot );
    m_kit.Box( Vector3( 0.f, 1.81f, kArenaDeskZ + 0.6f ), Vector3( 4.f, 0.02f, 0.9f ), Vector3( 0.f, 0.f, 0.f ), &inRoot, Vector3( 0.15f, 0.35f, 0.5f ) );
    for( float x : { -1.2f, 1.2f } )
    {
        m_kit.Box( Vector3( x, 2.2f, kArenaDeskZ + 1.f ), Vector3( 0.9f, 0.55f, 0.04f ), Vector3( 0.f, 0.f, 0.f ), &inRoot, Vector3( 0.3f, 0.6f, 1.f ) );
    }
    BuildArenaDetail( inRoot );
}


void VenueShow::BuildArenaDetail( Transform& inRoot )
{
    const Vector3 steel( 0.22f, 0.25f, 0.29f );
    const Vector3 charcoal( 0.025f, 0.032f, 0.045f );
    const Vector3 dark( 0.f, 0.f, 0.f );
    const Vector3 cyan( 0.06f, 0.75f, 1.2f );
    const Vector3 amber( 1.2f, 0.34f, 0.06f );
    // Static accents stay modest: the chart-controlled washes remain the brightest elements.
    const auto box = [&]( const Vector3& p, const Vector3& size, const Vector3& color ) {
        return m_kit.Box( p, size, color, &inRoot );
    };
    const auto glow = [&]( const Vector3& p, const Vector3& size, const Vector3& color ) {
        return m_kit.Box( p, size, dark, &inRoot, color );
    };
    const auto beam = [&]( const Vector3& a, const Vector3& b, float width ) {
        const Vector3 delta = b - a;
        EntityHandle piece = box( ( a + b ) * 0.5f, Vector3( width, width, delta.Length() ), steel );
        if( piece ) piece->GetComponent<Transform>().LookDirection( delta.Normalized() );
    };

    // Twin portal frames and staggered LED fins give the stage a recognizable silhouette,
    // leaving the video wall, lyrics and all performer positions clear.
    for( float side : { -1.f, 1.f } )
    {
        for( int fin = 0; fin < 3; ++fin )
        {
            const float x = side * ( 6.8f + fin * 1.05f );
            const float height = 8.f - fin * 1.2f;
            box( Vector3( x, 1.2f + height * 0.5f, 10.05f ), Vector3( 0.65f, height, 0.38f ), charcoal );
            for( int cell = 0; cell < 8; ++cell )
            {
                glow( Vector3( x, 1.4f + cell * ( height - 0.4f ) / 8.f, 9.84f ),
                    Vector3( 0.48f, ( height - 0.4f ) / 8.f - 0.09f, 0.035f ), cell % 3 == 0 ? amber : cyan * 0.45f );
            }
        }
        box( Vector3( side * 10.5f, 6.4f, 7.8f ), Vector3( 0.65f, 12.8f, 0.7f ), charcoal );
        glow( Vector3( side * 10.5f, 6.4f, 7.42f ), Vector3( 0.08f, 12.4f, 0.04f ), cyan );
        // Pleated wing curtains behind the side-screen towers.
        for( int fold = 0; fold < 11; ++fold )
            box( Vector3( side * ( 12.f + fold * 0.75f ), 5.4f, 8.8f + ( fold % 2 ) * 0.18f ),
                Vector3( 0.72f, 10.8f, 0.35f ), fold % 2 ? Vector3( 0.055f, 0.025f, 0.035f ) : charcoal );
        // Real speaker cones and cases make the wings read as a working touring stage.
        for( int stack = 0; stack < 3; ++stack )
            m_kit.Prop( "Assets/Models/Venue/Speaker.obj", Vector3( side * 8.2f, 1.2f + stack * 1.05f, 5.8f ), 1.f, 180.f, &inRoot );
        for( int crate = 0; crate < 3; ++crate )
            m_kit.Prop( "Assets/Models/Venue/RoadCase.obj", Vector3( side * ( 12.2f + crate * 1.4f ), 0.f, 5.2f + ( crate % 2 ) * 1.1f ), 1.f, side * 12.f, &inRoot );
        // Stage access stairs, with warm tread markings.
        for( int step = 0; step < 4; ++step )
        {
            const float height = ( step + 1 ) * 0.3f;
            box( Vector3( side * 9.8f, height * 0.5f, 2.1f + step * 0.4f ), Vector3( 1.4f, height, 0.4f ), steel * 0.45f );
            glow( Vector3( side * 9.8f, height + 0.01f, 1.92f + step * 0.4f ), Vector3( 1.25f, 0.025f, 0.035f ), amber * 0.4f );
        }
        // A concourse fascia and acoustic wall bays give the seating bowl a human scale.
        box( Vector3( side * 21.45f, 7.2f, -18.f ), Vector3( 0.5f, 0.9f, 32.f ), charcoal );
        glow( Vector3( side * 21.16f, 6.8f, -18.f ), Vector3( 0.04f, 0.06f, 32.f ), cyan * 0.55f );
        for( int bay = 0; bay < 6; ++bay )
        {
            const float z = -5.f - bay * 6.6f;
            box( Vector3( side * 21.55f, 13.4f, z ), Vector3( 0.45f, 10.f, 0.45f ), steel * 0.55f );
            box( Vector3( side * 21.65f, 12.7f, z - 2.6f ), Vector3( 0.15f, 7.f, 4.2f ), Vector3( 0.065f, 0.075f, 0.1f ) );
            glow( Vector3( side * 21.5f, 12.7f, z - 0.6f ), Vector3( 0.04f, 6.6f, 0.07f ), cyan * 0.35f );
        }
        // Segmented PA grilles, rigging cables and spreader bars on the existing hangs.
        for( int cabinet = 0; cabinet < 8; ++cabinet )
            box( Vector3( side * 11.5f, 8.85f + cabinet * 0.56f, -0.97f ), Vector3( 1.08f, 0.48f, 0.08f ), steel * 0.32f );
        box( Vector3( side * 11.5f, 13.5f, -0.4f ), Vector3( 1.6f, 0.15f, 1.4f ), steel );
    }
    box( Vector3( 0.f, 12.8f, 7.8f ), Vector3( 21.65f, 0.65f, 0.7f ), charcoal );
    glow( Vector3( 0.f, 12.8f, 7.42f ), Vector3( 21.f, 0.08f, 0.04f ), cyan );

    // Open web roof trusses: depth and diagonal members instead of isolated solid bars.
    for( float z : { -2.f, -11.f, -20.f, -29.f, -38.f } )
    {
        box( Vector3( 0.f, 18.1f, z ), Vector3( 42.f, 0.13f, 0.13f ), steel );
        for( int bay = 0; bay < 14; ++bay )
        {
            const float x = -21.f + bay * 3.f;
            beam( Vector3( x, 18.1f, z ), Vector3( x + 1.5f, 19.5f, z ), 0.1f );
            beam( Vector3( x + 1.5f, 19.5f, z ), Vector3( x + 3.f, 18.1f, z ), 0.1f );
        }
    }
    // Rear fascia, with vertical breaks echoing the stage's LED fins.
    box( Vector3( 0.f, 8.f, kArenaBackWallZ + 0.3f ), Vector3( 43.f, 1.3f, 0.25f ), charcoal );
    glow( Vector3( 0.f, 7.38f, kArenaBackWallZ + 0.45f ), Vector3( 43.f, 0.06f, 0.04f ), cyan * 0.55f );
    for( float x : { -18.f, -12.f, -6.f, 0.f, 6.f, 12.f, 18.f } )
    {
        box( Vector3( x, 13.f, kArenaBackWallZ + 0.3f ), Vector3( 3.6f, 6.f, 0.25f ), charcoal );
        glow( Vector3( x - 1.7f, 13.f, kArenaBackWallZ + 0.45f ), Vector3( 0.07f, 5.8f, 0.04f ), amber * 0.45f );
    }
    // FOH railings stay inside the crowd's existing KeepClear rectangle.
    for( float side : { -1.f, 1.f } )
    {
        beam( Vector3( side * 2.9f, 1.9f, kArenaDeskZ - 1.8f ), Vector3( side * 2.9f, 1.9f, kArenaDeskZ + 1.8f ), 0.07f );
        for( float z : { -1.8f, 0.f, 1.8f } )
            box( Vector3( side * 2.9f, 1.4f, kArenaDeskZ + z ), Vector3( 0.07f, 1.f, 0.07f ), steel );
        m_kit.Prop( "Assets/Models/Venue/RoadCase.obj", Vector3( side * 2.f, 0.9f, kArenaDeskZ - 1.f ), 0.8f, 0.f, &inRoot );
    }
    for( int channel = 0; channel < 16; ++channel )
    {
        const float x = -1.8f + channel * 0.24f;
        box( Vector3( x, 1.83f, kArenaDeskZ + 0.55f ), Vector3( 0.025f, 0.02f, 0.55f ), charcoal );
        glow( Vector3( x, 1.85f, kArenaDeskZ + 0.35f + ( channel % 4 ) * 0.1f ), Vector3( 0.09f, 0.025f, 0.045f ), channel % 3 == 0 ? amber : cyan );
    }
}


void VenueShow::BuildClub( Transform& inRoot )
{
    // A sweaty club: brick walls close in, a low ceiling, neon on the walls and a bar at the back.
    const Vector3 brick( 0.16f, 0.06f, 0.045f );
    const Vector3 ceiling( 0.03f, 0.03f, 0.03f );
    m_kit.Box( Vector3( 0.f, -0.05f, -3.f ), Vector3( 28.f, 0.1f, 30.f ), Vector3( 0.06f, 0.04f, 0.03f ), &inRoot );
    m_kit.Box( Vector3( 0.f, 10.6f, -3.f ), Vector3( 28.f, 0.3f, 30.f ), ceiling, &inRoot );
    m_kit.Box( Vector3( 0.f, 5.f, -17.f ), Vector3( 28.f, 10.f, 0.4f ), brick, &inRoot );
    for( float side : { -1.f, 1.f } )
    {
        m_kit.Box( Vector3( side * 12.8f, 5.f, -3.f ), Vector3( 0.4f, 10.f, 30.f ), brick, &inRoot );
        // Neon: a zigzag and a ring of tubes on each side wall.
        const Vector3 neon = side < 0.f ? Vector3( 3.f, 0.25f, 2.2f ) : Vector3( 0.25f, 2.2f, 3.f );
        for( int i = 0; i < 4; ++i )
        {
            EntityHandle tube = m_kit.Box( Vector3( side * 12.55f, 5.f + ( i % 2 ) * 0.5f, -6.f + i * 0.9f ), Vector3( 0.06f, 0.08f, 1.1f ), Vector3( 0.f, 0.f, 0.f ), &inRoot, neon );
            if( tube ) tube->GetComponent<Transform>().SetRotation( Vector3( ( i % 2 == 0 ? 30.f : -30.f ), 0.f, 0.f ) );
        }
        for( int i = 0; i < 8; ++i )
        {
            const float angle = i * 3.14159265f / 4.f;
            EntityHandle tube = m_kit.Box( Vector3( side * 12.55f, 5.2f + std::sin( angle ) * 0.9f, -11.f + std::cos( angle ) * 0.9f ), Vector3( 0.06f, 0.08f, 0.7f ), Vector3( 0.f, 0.f, 0.f ), &inRoot, side < 0.f ? Vector3( 0.3f, 2.5f, 1.f ) : Vector3( 3.f, 1.2f, 0.2f ) );
            if( tube ) tube->GetComponent<Transform>().SetRotation( Vector3( -angle * 180.f / 3.14159265f, 0.f, 0.f ) );
        }
    }
    // The bar along the back wall, its shelf of bottles lit from below.
    m_kit.Box( Vector3( 0.f, 0.55f, -15.6f ), Vector3( 14.f, 1.1f, 0.8f ), Vector3( 0.12f, 0.06f, 0.03f ), &inRoot );
    m_kit.Box( Vector3( 0.f, 1.12f, -15.2f ), Vector3( 14.f, 0.03f, 0.05f ), Vector3( 0.f, 0.f, 0.f ), &inRoot, Vector3( 2.f, 1.f, 0.3f ) );
    for( int i = 0; i < 24; ++i )
    {
        const float x = -6.5f + i * 0.56f;
        const Vector3 glass = i % 3 == 0 ? Vector3( 0.6f, 0.4f, 0.1f ) : i % 3 == 1 ? Vector3( 0.1f, 0.4f, 0.15f ) : Vector3( 0.5f, 0.5f, 0.55f );
        m_kit.Piece( Shape::Cylinder, Vector3( x, 2.2f, -16.6f ), Vector3( 0.12f, 0.36f, 0.12f ), glass, &inRoot, glass * 0.6f );
    }
    m_kit.Box( Vector3( 0.f, 2.f, -16.65f ), Vector3( 14.f, 0.04f, 0.3f ), Vector3( 0.1f, 0.06f, 0.04f ), &inRoot );
}


void VenueShow::BuildFestival( Transform& inRoot )
{
    // Open air at night: a field to the horizon, a roof over the stage, screens on towers, a
    // mixing tent in the crowd and delay towers further back.
    const Vector3 metal( 0.18f, 0.18f, 0.2f );
    const Vector3 canvas( 0.05f, 0.05f, 0.06f );
    m_kit.Box( Vector3( 0.f, -0.05f, -40.f ), Vector3( 400.f, 0.1f, 300.f ), Vector3( 0.02f, 0.04f, 0.02f ), &inRoot );
    // The roof: a canopy on four legs, a little above the truss.
    m_kit.Box( Vector3( 0.f, 12.4f, 4.8f ), Vector3( 24.f, 0.5f, 12.f ), canvas, &inRoot );
    for( float x : { -11.5f, 11.5f } )
    {
        for( float z : { -0.8f, 10.4f } )
        {
            m_kit.Box( Vector3( x, 6.2f, z ), Vector3( 0.6f, 12.4f, 0.6f ), metal, &inRoot );
        }
    }
    for( float side : { -1.f, 1.f } )
    {
        // Screen towers flanking the stage (the screens are the plan's).
        m_kit.Box( Vector3( side * 17.f, 5.f, 1.5f ), Vector3( 0.8f, 10.f, 0.8f ), metal, &inRoot );
        // Delay towers with a wash of their own colour.
        for( float z : { -26.f, -40.f } )
        {
            m_kit.Box( Vector3( side * 14.f, 4.f, z ), Vector3( 0.6f, 8.f, 0.6f ), metal, &inRoot );
            m_kit.Box( Vector3( side * 14.f, 8.2f, z ), Vector3( 1.4f, 0.8f, 0.8f ), Vector3( 0.02f, 0.02f, 0.02f ), &inRoot, Vector3( 0.4f, 0.2f, 1.f ) );
        }
    }
    // The mixing tent.
    m_kit.Box( Vector3( 0.f, 1.f, -24.f ), Vector3( 6.f, 2.f, 4.f ), Vector3( 0.03f, 0.03f, 0.03f ), &inRoot );
    m_kit.Box( Vector3( 0.f, 3.2f, -24.f ), Vector3( 7.f, 0.3f, 5.f ), Vector3( 0.15f, 0.15f, 0.16f ), &inRoot );
    m_kit.Box( Vector3( 0.f, 2.05f, -22.05f ), Vector3( 5.f, 0.06f, 0.04f ), Vector3( 0.f, 0.f, 0.f ), &inRoot, Vector3( 0.2f, 1.5f, 0.4f ) );
}


void VenueShow::Update( double inSongTimeMs, float inDeltaTime )
{
    if( !m_root )
    {
        if( m_montage ) UpdateFinale( inSongTimeMs / 1000.0 );
        return;
    }
    UpdateAmbience( inSongTimeMs );
    if( m_presentation == Presentation::HighwayOnly )
    {
        // Nothing of the venue is on screen.
        return;
    }
    const auto started = std::chrono::steady_clock::now();
    // --venue-time <seconds> shows the venue that far into the song (to frame a moment without
    // playing up to it).
    static const double kPreviewOffset = CommandLine::GetFloat( "--venue-time", 0.f );
    inSongTimeMs += kPreviewOffset * 1000.0;
    // Offline venue reels may render more slowly than the silent audio device plays.
    // Start on the requested chart time and advance by the capture step for every image.
    if( CaptureFrom() >= 0.f )
    {
        inSongTimeMs = CaptureSeconds() * 1000.0;
        m_captureElapsed += inDeltaTime;
    }
    double seconds = inSongTimeMs / 1000.0;
    if( m_montage ) UpdateFinale( seconds );
    // A look with a frame rate steps the venue: update it on each step's time with the time since
    // the last step, and hold it (skip the update) in between.
    const float stepRate = m_director.FrameRateAt( seconds );
    // (A smoothed frame time, so the feeds' interval doesn't jitter with it.)
    m_frameSeconds += ( inDeltaTime - m_frameSeconds ) * 0.05f;
    m_director.SetFeedStepRate( stepRate, m_frameSeconds );
    if( stepRate > 0.f )
    {
        m_stepDelta += inDeltaTime;
        const int64_t step = static_cast<int64_t>( std::floor( seconds * stepRate ) );
        if( step == m_lastStep )
        {
            LogUpdateCost( started );
            return;
        }
        m_lastStep = step;
        seconds = static_cast<double>( step ) / stepRate;
        inSongTimeMs = seconds * 1000.0;
        // (Capped: a pause piles up time without stepping.)
        inDeltaTime = std::min( m_stepDelta, 0.25f );
        m_stepDelta = 0.f;
        m_director.SetGrainFrame( static_cast<int>( ( step % 100000 + 100000 ) % 100000 ) );
    }
    else if( m_lastStep != INT64_MIN )
    {
        m_lastStep = INT64_MIN;
        m_stepDelta = 0.f;
        m_director.SetGrainFrame( -1 );
    }
    // Use the same stepped song time for the wind and everything it moves.
    m_windVelocity = m_plan.Wind.Sample( seconds, [this, seconds]( const std::string& flag ) { return StoryFlagSet( flag, seconds ); } );
    // A roar when the song ends.
    for( const TimedCueData& event : m_venue.m_songEvents )
    {
        if( ( event.m_name == "music_end" || event.m_name == "end" ) && seconds > event.m_time && seconds < event.m_time + 1.0 )
        {
            m_crowd.OnCheer( 1.f );
        }
    }
    // A crowd surfer on the chart's crowd-surf / stage-dive shots, and now and then when it's intense.
    const std::string& shot = m_director.CurrentShot();
    const bool surfShot = shot.find( "crowdsurf" ) != std::string::npos || shot.find( "stagedive" ) != std::string::npos;
    m_crowd.SetSurfing( surfShot || ( m_crowd.Mood( seconds ) == "intense" && std::fmod( seconds, 53.0 ) < 1.0 ) );
    const double sinceLift = seconds - m_lastMoment;
    m_crowd.Update( seconds, inDeltaTime, m_performance, sinceLift >= 0. && sinceLift < 12. * 60. / std::max( m_bpm, 1.f ) );
    Vector3 surfer;
    const bool surferUp = m_crowd.SurferUp( surfer );
    m_director.FollowSurfer( surferUp, surfer );
    // Resolve visibility before the band and director sample this frame's markers.
    UpdateStory( seconds, inDeltaTime );
    UpdateMoods( inDeltaTime );
    CarrySpots( inDeltaTime );
    UpdateHolds();
    m_band.Update( seconds, inDeltaTime, CrowdUp() ? m_crowd.Energy() : 0.6f, m_windVelocity, m_montage ? &m_montage->Glance : nullptr );
    m_lyricBoard.Update( seconds );
    m_director.SetHype( m_hype );
    // How much of the highway is over the picture, for the story shots that turn their subject
    // clear of it: none when the venue alone is on screen (--venue-capture-highway: all of it).
    // (--venue-lead: the turn as if all of it were there, without drawing it.)
    static const bool kCaptureHighway = CommandLine::Has( "--venue-capture-highway" ) || CommandLine::Has( "--venue-lead" );
    const bool venueAlone = m_presentation != Presentation::Both || m_highwayAlone || ( CommandLine::Has( "--venue-only" ) && !kCaptureHighway );
    m_director.SetHighwayShown( kCaptureHighway ? 1.f : venueAlone ? 0.f : m_highwayShown );
    // A venue on the move (VenueInfo::Ride): the cameras take the road until its flag lands. A
    // song with ride_<percent> story flags has its own: how hard, turning from each flag to the
    // next (a room that starts to shake and shakes harder).
    float ride = m_plan.Ride > 0.f && ( m_plan.RideUntil.empty() || !StoryFlagSet( m_plan.RideUntil, seconds ) ) ? m_plan.Ride : 0.f;
    float storyRide = 0.f;
    if( StoryTrackAt( m_storyRide, seconds, storyRide ) )
    {
        ride = seconds >= m_storyRide.front().At ? std::max( storyRide, 0.f ) / 100.f : 0.f;
    }
    m_director.SetRide( ride );
    // What a black and white look leaves in colour here (VenueInfo::KeepRed...), and all of it
    // between the venue's Lights flags (the crash: police lights and fire).
    const bool lights = ( !m_plan.LightsFrom.empty() || !m_plan.LightsUntil.empty() )
        && ( m_plan.LightsFrom.empty() || StoryFlagSet( m_plan.LightsFrom, seconds ) ) && ( m_plan.LightsUntil.empty() || !StoryFlagSet( m_plan.LightsUntil, seconds ) );
    m_director.SetColorKeep( lights ? Vector3( 1.f, 1.f, 1.f ) : m_plan.ColorKeep );
    m_director.Update( seconds, inDeltaTime );
    UpdateShotSky();
    UpdateBeats( seconds );
    UpdateAims( seconds );
    UpdateSounds( seconds );
    UpdateFigures( seconds, inDeltaTime );
    UpdateStoryBand( seconds, inDeltaTime );
    UpdateStoryStretch( seconds );
    UpdateStoryCrowd( seconds, inDeltaTime );
    UpdateStorySky( seconds );
    UpdateStoryFar( seconds );
    UpdateStoryHaze( seconds );
    UpdateStoryLens( seconds );
    // tv_off: the picture goes out like a tube television's (Director::SetPictureOff).
    m_director.SetPictureOff( StoryFlagSet( "tv_off", seconds ) ? static_cast<float>( seconds - StoryFlagTime( "tv_off" ) ) : -1.f );
    m_lights.SetCrowdEnergy( CrowdUp() ? m_crowd.Energy() : 0.6f );
    UpdateHype( seconds, inDeltaTime );
    // The follow spots keep a little front light on the band so they read in any look, and come
    // up full on whoever's soloing.
    const int spotMembers[5] = { VenueData::Keys, VenueData::Vocals, VenueData::Guitar, VenueData::Drums, VenueData::Bass };
    int soloist = -1;
    for( int slot = 0; slot < 5; ++slot )
    {
        const int member = spotMembers[slot];
        const bool solo = m_band.StateOf( member, seconds ) == "play_solo";
        m_lights.SetSpotlightFloor( slot, !m_band.HasMember( member ) ? 0.f : solo ? 0.45f : kFrontFill );
        if( solo && m_band.HasMember( member ) ) soloist = slot;
        if( m_band.HasMember( member ) )
        {
            // An operator keeps the spot on them, not on every bob: eased, snapped when far off
            // (the first frame, a room swap).
            const Vector3 chest = m_band.ChestOf( member );
            Vector3& aim = m_spotAims[slot];
            aim = ( aim - chest ).Length() > 3.f ? chest : aim + ( chest - aim ) * ( 1.f - std::exp( -std::clamp( inDeltaTime, 0.f, 0.1f ) * 5.f ) );
            m_lights.SetSpotlightTarget( slot, aim );
        }
    }
    m_lights.SetSoloist( soloist );
    m_lights.SetHype( m_hype );
    m_lights.SetBurn( m_fx.Burn() );
    m_lights.Update( inSongTimeMs, inDeltaTime );
    DimStoryShowLights();
    // The dressing's LED pieces follow the rig, the beat and the kick.
    m_kick *= std::exp( -std::clamp( inDeltaTime, 0.f, 0.1f ) * 8.f );
    StageSet::Show show;
    show.Seconds = seconds;
    int measureBeat = 0;
    VenueTiming::BeatAt( m_beats, m_bpm, seconds, show.Beat, measureBeat );
    show.Glow = m_lights.WashGlow();
    show.Kick = m_kick;
    show.Hype = m_hype;
    show.Energy = CrowdUp() ? m_crowd.Energy() : 0.6f;
    m_set.Update( show );
    LogUpdateCost( started );
}


void VenueShow::StartAmbience( const VenueAmbience& inAmbience )
{
    m_ambienceSettings = inAmbience;
    if( inAmbience.SoundPath.empty() || !m_root )
    {
        return;
    }
    m_ambience = m_kit.Group( "Venue ambience", &m_root->GetComponent<Transform>() );
    if( !m_ambience )
    {
        return;
    }
    // Streamed (a long loop shouldn't be decoded whole) and 2D. AudioCore opens the stream in
    // the background; UpdateAmbience starts it once it has, well inside the load and lead-in.
    AudioSource& source = m_ambience->AddComponent<AudioSource>( inAmbience.SoundPath );
    source.Stream = true;
    source.Loop = true;
    source.Volume = inAmbience.Volume;
    m_ambienceStarted = false;
    INFO_FMT( "[Venues]", "Venue ambience: %s at %.0f%%, fading over the song's first %.1f s", inAmbience.SoundPath.c_str(), inAmbience.Volume * 100.f, inAmbience.FadeSeconds );
}


void VenueShow::UpdateAmbience( double inSongTimeMs )
{
    if( !m_ambience || !m_ambience->HasComponent<AudioSource>() )
    {
        return;
    }
    AudioSource& source = m_ambience->GetComponent<AudioSource>();
    // Full through the load and the count-in (the song clock is negative until the song starts),
    // then an ease down to nothing over FadeSeconds.
    const double fadeMs = static_cast<double>( m_ambienceSettings.FadeSeconds ) * 1000.0;
    float gain = 1.f;
    if( inSongTimeMs > 0.0 )
    {
        if( inSongTimeMs >= fadeMs )
        {
            source.Stop();
            m_ambience = {};
            return;
        }
        const double pi = 3.14159265358979323846;
        gain = static_cast<float>( 0.5 * ( 1.0 + std::cos( pi * inSongTimeMs / fadeMs ) ) );
    }
    source.SetVolume( m_ambienceSettings.Volume * gain );
    if( !m_ambienceStarted && source.SoundInstance )
    {
        if( source.SoundInstance->HasFailed() )
        {
            YIKES_FMT( "[Venues] Venue ambience %s couldn't be opened", m_ambienceSettings.SoundPath.c_str() );
            m_ambience = {};
            return;
        }
        if( source.IsLoaded() )
        {
            // From a random point in the loop, so the crowd isn't the same few seconds every
            // song: started paused, moved there, then let go.
            static std::mt19937 random( std::random_device{}() );
            source.Play( true, true );
            if( const unsigned int lengthMs = source.GetLength() )
            {
                source.SetPositionMs( std::uniform_int_distribution<unsigned int>( 0, lengthMs - 1 )( random ) );
            }
            source.Resume();
            m_ambienceStarted = true;
        }
    }
}


void VenueShow::SetAmbiencePaused( bool inPaused )
{
    for( StorySound& sound : m_storySounds )
    {
        if( sound.Started && sound.Voice && sound.Voice->HasComponent<AudioSource>() )
        {
            AudioSource& source = sound.Voice->GetComponent<AudioSource>();
            if( inPaused )
            {
                source.Pause();
            }
            else
            {
                source.Resume();
            }
        }
    }
    if( !m_ambience || !m_ambience->HasComponent<AudioSource>() )
    {
        return;
    }
    AudioSource& source = m_ambience->GetComponent<AudioSource>();
    if( inPaused )
    {
        source.Pause();
    }
    else
    {
        source.Resume();
    }
}


void VenueShow::UpdateHype( double inSeconds, float inDeltaTime )
{
    // How hot the show runs: the chart's mood, lifted by the player's streak, with a kick after
    // each big moment. The rig, the cameras and the dressing all read it.
    const std::string mood = CrowdUp() ? m_crowd.Mood( inSeconds ) : std::string( "normal" );
    const float chart = mood == "intense" ? 0.75f : mood == "mellow" ? 0.2f : 0.45f;
    const float afterglow = 0.25f * std::exp( -static_cast<float>( std::max( 0.0, inSeconds - m_lastMoment ) ) / 6.f );
    const float target = std::clamp( chart * 0.75f + m_performance * 0.25f + afterglow, 0.f, 1.f );
    m_hype += ( target - m_hype ) * ( 1.f - std::exp( -std::clamp( inDeltaTime, 0.f, 0.25f ) * 1.5f ) );

    // The big moments. The chart's: each chorus or intense passage as it starts (the finale
    // biggest of all) and the song's end. The player's: asked for by OnStreak.
    const bool playing = inSeconds > m_lastSeconds && inSeconds - m_lastSeconds < 1.0;
    if( !m_scene.GetMarkers().Accents.empty() && ( inSeconds < m_lastSeconds || inSeconds - m_lastSeconds >= 1.0 ) )
    {
        if( m_accentPlaying ) SampleAccents( m_accentBeat );
        m_accentPlaying = false;
        m_director.SetAccentPhase( -1.f );
        m_accentBeat = -10000.;
    }
    if( playing )
    {
        for( float peak : m_peaks )
        {
            if( peak > m_lastSeconds && peak <= inSeconds )
            {
                BigMoment( inSeconds, peak >= m_finale ? 2 : 1 );
            }
        }
        for( const TimedCueData& event : m_venue.m_songEvents )
        {
            if( ( event.m_name == "music_end" || event.m_name == "end" ) && event.m_time > m_lastSeconds && event.m_time <= inSeconds )
            {
                m_lastMoment = -1000.0;
                BigMoment( inSeconds, 2 );
            }
        }
    }
    if( m_pendingMoment > 0 )
    {
        BigMoment( inSeconds, m_pendingMoment );
        m_pendingMoment = 0;
    }
    // --venue-moment N: a big moment every N seconds, to tune the effects.
    static const float kEvery = CommandLine::GetFloat( "--venue-moment", 0.f );
    if( kEvery > 0.f && std::floor( inSeconds / kEvery ) != std::floor( m_lastSeconds / kEvery ) )
    {
        m_lastMoment = -1000.0;
        BigMoment( inSeconds, 2 );
    }
    if( !m_scene.GetMarkers().Accents.empty() )
    {
        double beat; int barBeat;
        VenueTiming::BeatAt( m_beats, m_bpm, inSeconds, beat, barBeat );
        const bool loud = mood == "intense" || ( mood == "realtime" && m_performance > 0.8f );
        if( playing && loud && inSeconds >= 0. && beat - m_accentBeat >= 32. ) StartAccent( inSeconds, 1 );
        if( m_accentPlaying ) SampleAccents( beat );
    }
    m_lastSeconds = inSeconds;

    const bool gentle = GameSettings::GetInstance().StageLighting == 1;
    // Dry ice rolls in for the slow parts and clears when it's intense.
    m_fx.Update( inSeconds, inDeltaTime, gentle, mood == "mellow" ? 1.f : mood == "intense" ? 0.f : 0.3f );
    if( m_fx.Ignited() )
    {
        m_director.Kick( 1.f );
    }
}


namespace
{
    // The chart section a story cue names: the one called exactly that, else the first with that
    // in its name ("verse" finds verse_1). Exact first, so "verse_1" is not Bat Country's
    // preverse_1, which comes before it.
    const TimedCueData* SectionCalled( const VenueData& inVenue, const std::string& inName )
    {
        for( const TimedCueData& section : inVenue.m_sections )
        {
            if( section.m_name == inName )
            {
                return &section;
            }
        }
        for( const TimedCueData& section : inVenue.m_sections )
        {
            if( VenueTiming::Contains( section.m_name, inName.c_str() ) )
            {
                return &section;
            }
        }
        return nullptr;
    }
}


double VenueShow::StoryCueTime( const VenueData& inVenue, const std::string& inCue, double inLength, double inFirstNote, double inLastNote )
{
    // "a|b": cue a when the chart has the section it names, else b ("section:bre+5|at:0.96"), so
    // a set bound to one chart's sections still plays in order on a stand-in that has none.
    const size_t bar = inCue.find( '|' );
    if( bar != std::string::npos )
    {
        const std::string first = inCue.substr( 0, bar );
        bool found = true;
        if( first.rfind( "section:", 0 ) == 0 )
        {
            std::string name = first.substr( 8 );
            const size_t moved = name.find_last_of( "+-" );
            if( moved != std::string::npos && moved > 0 && moved + 1 < name.size() )
            {
                char* end = nullptr;
                std::strtod( name.c_str() + moved, &end );
                if( end && *end == '\0' )
                {
                    name.resize( moved );
                }
            }
            found = SectionCalled( inVenue, name ) != nullptr;
        }
        return StoryCueTime( inVenue, found ? first : inCue.substr( bar + 1 ), inLength, inFirstNote, inLastNote );
    }
    // Any cue can be moved by seconds: "last_note+2", "song_end-4.5".
    const size_t sign = inCue.find_last_of( "+-" );
    if( sign != std::string::npos && sign > 0 && sign + 1 < inCue.size() )
    {
        char* end = nullptr;
        const double offset = std::strtod( inCue.c_str() + sign, &end );
        if( end && *end == '\0' )
        {
            return std::clamp( StoryCueTime( inVenue, inCue.substr( 0, sign ), inLength, inFirstNote, inLastNote ) + offset, 0.0, inLength + 30.0 );
        }
    }
    // "at:<share>" and "time:<seconds>" place it by hand (until a chart has sections to bind to);
    // "section:<name>" is the chart section of that name, else the first with that in its name;
    // "drums_in" the first note and "last_note" the last.
    if( inCue == "last_note" )
    {
        return inLastNote;
    }
    if( inCue.rfind( "at:", 0 ) == 0 )
    {
        return std::clamp( std::atof( inCue.c_str() + 3 ), 0.0, 1.0 ) * inLength;
    }
    if( inCue.rfind( "time:", 0 ) == 0 )
    {
        return std::clamp( std::atof( inCue.c_str() + 5 ), 0.0, inLength );
    }
    if( inCue == "start" )
    {
        return 0.0;
    }
    if( inCue == "drums_in" )
    {
        return inFirstNote;
    }
    if( inCue.rfind( "section:", 0 ) == 0 )
    {
        const TimedCueData* section = SectionCalled( inVenue, inCue.substr( 8 ) );
        return section ? section->m_time : inLength * 0.5;
    }
    if( inCue == "song_end" || inCue == "end" )
    {
        double at = std::max( inLength - 6.0, 0.0 );
        for( const TimedCueData& event : inVenue.m_songEvents )
        {
            if( event.m_name == "music_end" || event.m_name == "end" ) at = event.m_time;
        }
        return at;
    }
    // The song's cue: its section of that name in the chart, else a share of the song.
    struct CueRule
    {
        const char* Cue;
        const char* Section;
        double Share;
    };
    static const CueRule kRules[] = { { "intro", "intro", 0.02 }, { "verse", "verse", 0.15 }, { "first_chorus", "chorus", 0.3 }, { "chorus", "chorus", 0.3 },
        { "bridge", "bridge", 0.6 }, { "solo", "solo", 0.55 }, { "outro", "outro", 0.85 } };
    for( const CueRule& rule : kRules )
    {
        if( inCue != rule.Cue )
        {
            continue;
        }
        for( const TimedCueData& section : inVenue.m_sections )
        {
            if( VenueTiming::Contains( section.m_name, rule.Section ) )
            {
                return section.m_time;
            }
        }
        return inLength * rule.Share;
    }
    return inLength * 0.5;
}


double VenueShow::StoryMomentTime( const VenueData& inVenue, const std::set<std::string>& inFlags, const std::string& inCue, double inLength, double inFirstNote, double inLastNote )
{
    for( const TimedCueData& cue : inVenue.m_story )
    {
        if( inFlags.count( cue.m_name ) > 0 )
        {
            return std::clamp( static_cast<double>( cue.m_time ), 0.0, inLength + 30.0 );
        }
    }
    return StoryCueTime( inVenue, inCue, inLength, inFirstNote, inLastNote );
}


void VenueShow::StagePreviewStory()
{
    // --story <set id> [--story-song N]: a story song's state with no gig, for previews.
    VenueRegistry::StoryStage& stage = VenueRegistry::Story();
    static const std::string kStorySet = CommandLine::GetString( "--story" );
    if( !stage.Active() && !kStorySet.empty() )
    {
        if( const ProgressionStorySet* set = Progression::GetInstance().FindStorySet( kStorySet ) )
        {
            GigSession::StageStory( *set, CommandLine::GetInt( "--story-song", 1 ) - 1 );
        }
        else
        {
            YIKES_FMT( "[Venues] --story %s is no story set", kStorySet.c_str() );
        }
    }
}


void VenueShow::BuildStory( double inLength, double inFirstNote, double inLastNote )
{
    m_storyProps.clear();
    m_storyMoments.clear();
    m_storyLanding.clear();
    m_storyCaptions.clear();
    m_storyCue = -1.0;
    m_bandStoried = false;
    const VenueRegistry::StoryStage& stage = Stage();
    const std::vector<EntityHandle> noMarkers;
    m_beatProps.clear();
    for( const EntityHandle& entity : m_scene.IsLoaded() ? m_scene.GetMarkers().Beats : noMarkers )
    {
        if( entity && entity->HasComponent<VenueBeat>() )
        {
            m_beatProps.push_back( { entity, entity->GetComponent<Transform>().GetPosition(), entity->GetComponent<Transform>().GetRotation() } );
        }
    }
    m_moodProps.clear();
    for( const EntityHandle& entity : m_scene.IsLoaded() ? m_scene.GetMarkers().Moods : noMarkers )
    {
        if( entity && entity->HasComponent<VenueMood>() )
        {
            MoodProp prop;
            prop.Entity = entity;
            prop.Rest = entity->GetComponent<Transform>().GetPosition();
            prop.Scale = entity->GetComponent<Transform>().GetScale();
            if( const Sequence* sequence = entity->TryGetComponent<Sequence>() )
            {
                prop.Speed = sequence->Speed;
            }
            m_moodProps.push_back( prop );
        }
    }
    // Resolve beat indices only once the live marker list has been filtered.
    for( auto& figure : m_figures )
    {
        for( size_t beat = 0; beat < m_beatProps.size(); ++beat )
        {
            if( m_beatProps[beat].Entity && m_beatProps[beat].Entity.Get() == figure.Entity.Get() )
            {
                figure.Beat = static_cast<int>( beat );
            }
        }
    }
    if( !m_figures.empty() )
    {
        INFO_FMT( "[Venues]", "Venue: %d skinned figures in the scene", static_cast<int>( m_figures.size() ) );
    }
    if( ( !m_beatProps.empty() || !m_moodProps.empty() ) && CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Venue: %d beat markers", static_cast<int>( m_beatProps.size() ) );
        BRUH_FMT( "Venue: %d mood markers", static_cast<int>( m_moodProps.size() ) );
    }
    m_storyParticles.clear();
    m_storyShowLights.clear();
    m_storyLights.clear();
    std::unordered_map<const Transform*, size_t> particleIndex;
    std::unordered_map<const Transform*, size_t> showLightIndex;
    std::unordered_map<const Transform*, size_t> lightIndex;
    for( const EntityHandle& entity : m_scene.IsLoaded() ? m_scene.GetMarkers().Story : noMarkers )
    {
        const VenueStory* marker = entity ? entity->TryGetComponent<VenueStory>() : nullptr;
        if( !marker || marker->Flag.empty() )
        {
            continue;
        }
        StoryProp prop;
        prop.Entity = entity;
        prop.Flag = marker->Flag;
        prop.Unless = marker->Unless;
        prop.WhenSet = marker->WhenSet;
        prop.Fade = std::max( marker->FadeSeconds, 0.f );
        prop.Mode = marker->Mode;
        prop.Visuals = marker->Visuals.lock();
        prop.Cull = marker->Cull && entity->IsActiveSelf() && marker->Mode == VenueStory::Motion::Show;
        prop.Rush = marker->Rush && marker->Mode == VenueStory::Motion::Clock;
        prop.Speed = std::clamp( marker->Speed, 0.01f, 1.f );
        Transform& transform = entity->GetComponent<Transform>();
        prop.Scale = transform.GetScale();
        // Its lights, to dim with it (a show light is the rig's to drive, so it's left alone).
        std::vector<Transform*> open = { &transform };
        while( !open.empty() )
        {
            Transform* at = open.back();
            open.pop_back();
            const EntityHandle& owner = at->Parent;
            // A one-shot group inside another has its own flag: what is under it is its own to
            // play (a circle of hell that arrives on one flag inside the group that leaves on the next).
            if( ( prop.Mode == VenueStory::Motion::Play || prop.Mode == VenueStory::Motion::Clock ) && at != &transform && owner )
            {
                const VenueStory* inner = owner->TryGetComponent<VenueStory>();
                if( inner && ( inner->Mode == VenueStory::Motion::Play || inner->Mode == VenueStory::Motion::Clock ) )
                {
                    continue;
                }
            }
            if( owner && prop.Mode == VenueStory::Motion::Show && owner->HasComponent<Light>() && !owner->HasComponent<VenueShowLight>() )
            {
                auto found = lightIndex.find( at );
                if( found == lightIndex.end() )
                {
                    found = lightIndex.emplace( at, m_storyLights.size() ).first;
                    StoryLight light;
                    light.Entity = owner;
                    light.Intensity = owner->GetComponent<Light>().Intensity;
                    m_storyLights.push_back( light );
                }
                m_storyLights[found->second].Props.push_back( m_storyProps.size() );
            }
            // Play drives only the one-shots under it (authored with PlayOnStart off): a loop that
            // plays from the start (a road scrolling under a group that slews, wings beating on an
            // angel that turns) is the scene's own and keeps running.
            if( owner && owner->HasComponent<Sequence>() && prop.Mode != VenueStory::Motion::Show
                && ( prop.Mode == VenueStory::Motion::SlowMotion || !owner->GetComponent<Sequence>().PlayOnStart ) )
            {
                prop.Sequences.push_back( owner );
            }
            if( owner && prop.Mode == VenueStory::Motion::Show && owner->HasComponent<Light>() && owner->HasComponent<VenueShowLight>() )
            {
                auto found = showLightIndex.find( at );
                if( found == showLightIndex.end() )
                {
                    found = showLightIndex.emplace( at, m_storyShowLights.size() ).first;
                    StoryShowLight light;
                    light.Entity = owner;
                    m_storyShowLights.push_back( light );
                }
                m_storyShowLights[found->second].Props.push_back( m_storyProps.size() );
            }
            // Its particle systems, to stop while it is hidden (an accent's are the show's).
            if( owner && prop.Mode == VenueStory::Motion::Show && owner->HasComponent<ParticleSystem>() && !owner->HasComponent<VenueAccent>() )
            {
                auto found = particleIndex.find( at );
                if( found == particleIndex.end() )
                {
                    found = particleIndex.emplace( at, m_storyParticles.size() ).first;
                    StoryParticles particles;
                    particles.Entity = owner;
                    m_storyParticles.push_back( particles );
                }
                m_storyParticles[found->second].Props.push_back( m_storyProps.size() );
            }
            for( Transform* child : at->GetChildren() )
            {
                open.push_back( child );
            }
        }
        m_storyProps.push_back( std::move( prop ) );
    }
    // When the song's flags land, and the story shots the venue has for them (Director::StoryShot:
    // a camera spot tagged "story/<flag>").
    std::vector<std::pair<std::string, double>> landing;
    if( stage.Active() )
    {
        m_storyCue = StoryMomentTime( m_venue, stage.AtCue, stage.Cue, inLength, inFirstNote, inLastNote );
        static const float kCueAt = CommandLine::GetFloat( "--story-cue-at", -1.f );
        if( kCueAt >= 0.f )
        {
            m_storyCue = kCueAt;
        }
        for( const std::string& flag : stage.AtCue )
        {
            landing.emplace_back( flag, m_storyCue );
        }
        for( const VenueRegistry::StoryStage::Moment& moment : stage.Moments )
        {
            const double at = StoryMomentTime( m_venue, moment.Flags, moment.Cue, inLength, inFirstNote, inLastNote );
            m_storyMoments.emplace_back( at, moment.Flags );
            for( const std::string& flag : moment.Flags )
            {
                landing.emplace_back( flag, at );
            }
            if( !moment.Caption.empty() )
            {
                m_storyCaptions.push_back( { at, at + std::max( moment.CaptionSeconds, 0.5 ), moment.Caption } );
            }
        }
        // --band-bird: every fall is the bird (Band::SetBird), as if each moment that has
        // band_falling had band_bird too, to set it beside the dive without touching the story.
        // (Only the song's moments: a fall set before the song or at its cue stays a dive.)
        static const bool kBird = CommandLine::Has( "--band-bird" );
        if( kBird )
        {
            for( auto& [at, flags] : m_storyMoments )
            {
                if( flags.count( "band_falling" ) > 0 && flags.insert( "band_bird" ).second )
                {
                    landing.emplace_back( "band_bird", at );
                }
            }
        }
        // --cloud-scraps: scraps of cloud go by wherever a set has them (the story flag
        // cloud_scraps, DRU-112: Free Bird's climb), as if the song set it at its first moment.
        static const bool kScraps = CommandLine::Has( "--cloud-scraps" );
        if( kScraps && !m_storyMoments.empty() && m_storyMoments.front().second.insert( "cloud_scraps" ).second )
        {
            landing.emplace_back( "cloud_scraps", m_storyMoments.front().first );
        }
    }
    // Every flag that lands this song, and those set before it (long ago), for the band's pose.
    for( const std::string& flag : stage.Flags )
    {
        m_storyLanding.emplace_back( flag, -1e9 );
    }
    m_storyLanding.insert( m_storyLanding.end(), landing.begin(), landing.end() );
    // The sky's hours (UpdateStorySky), in the order they land.
    m_storySky.clear();
    m_storyAltitude.clear();
    m_storyCover.clear();
    m_storyTowers.clear();
    m_storyClearing.clear();
    m_storyHeaps.clear();
    m_storyHigh.clear();
    m_storyNorth.clear();
    m_storyDetail.clear();
    m_storyRide.clear();
    m_storyLens.clear();
    m_storyCross.clear();
    m_storyRed.clear();
    m_storyRush.clear();
    m_storyFar.clear();
    m_storyHaze.clear();
    m_storyTaken.clear();
    m_storyStretch.clear();
    m_storyGather.clear();
    m_storySplit.clear();
    m_storySwirl.clear();
    for( const auto& [flag, at] : m_storyLanding )
    {
        // How high the sky is seen from, how much of it is cloud, how convective, the gap round
        // the camera, the heaps standing in it, the high cloud over it and where north lies.
        std::vector<StorySkyKey>* track = flag.rfind( "alt_", 0 ) == 0 ? &m_storyAltitude
            : flag.rfind( "cover_", 0 ) == 0 ? &m_storyCover
            : flag.rfind( "towers_", 0 ) == 0 ? &m_storyTowers
            : flag.rfind( "clear_", 0 ) == 0 ? &m_storyClearing
            : flag.rfind( "heaps_", 0 ) == 0 ? &m_storyHeaps
            : flag.rfind( "high_", 0 ) == 0 ? &m_storyHigh
            : flag.rfind( "north_", 0 ) == 0 ? &m_storyNorth
            : flag.rfind( "detail_", 0 ) == 0 ? &m_storyDetail
            : flag.rfind( "ride_", 0 ) == 0 ? &m_storyRide
            : flag.rfind( "lens_", 0 ) == 0 ? &m_storyLens
            : flag.rfind( "cross_", 0 ) == 0 ? &m_storyCross
            : flag.rfind( "red_", 0 ) == 0 ? &m_storyRed
            : flag.rfind( "rush_", 0 ) == 0 ? &m_storyRush
            : flag.rfind( "far_", 0 ) == 0 ? &m_storyFar
            : flag.rfind( "haze_", 0 ) == 0 ? &m_storyHaze
            : flag.rfind( "taken_", 0 ) == 0 ? &m_storyTaken
            : flag.rfind( "stretch_", 0 ) == 0 ? &m_storyStretch
            : flag.rfind( "gather_", 0 ) == 0 ? &m_storyGather
            : flag.rfind( "split_", 0 ) == 0 ? &m_storySplit
            : flag.rfind( "swirl_", 0 ) == 0 ? &m_storySwirl : nullptr;
        if( track )
        {
            StorySkyKey key;
            key.At = at;
            key.Hour = static_cast<float>( std::atof( flag.c_str() + flag.find( '_' ) + 1 ) );
            // "lens_0!": taken at once when it lands, with no turning to it from the key before.
            key.Step = flag.back() == '!';
            // "cross_off": the traced hole is gone from here (until the next cross_ flag).
            key.Off = flag.compare( flag.find( '_' ) + 1, std::string::npos, "off" ) == 0;
            key.Step = key.Step || key.Off;
            track->push_back( key );
            continue;
        }
        if( flag.rfind( "sky_", 0 ) != 0 )
        {
            continue;
        }
        StorySkyKey key;
        key.At = at;
        key.Off = flag == "sky_off";
        key.Hour = key.Off ? 0.f : static_cast<float>( std::atof( flag.c_str() + 4 ) );
        m_storySky.push_back( key );
    }
    for( std::vector<StorySkyKey>* keys : { &m_storySky, &m_storyAltitude, &m_storyCover, &m_storyTowers, &m_storyClearing, &m_storyHeaps, &m_storyHigh, &m_storyNorth, &m_storyDetail, &m_storyRide, &m_storyLens, &m_storyCross, &m_storyRed, &m_storyRush, &m_storyFar, &m_storyHaze, &m_storyTaken, &m_storyStretch, &m_storyGather, &m_storySplit, &m_storySwirl } )
    {
        std::stable_sort( keys->begin(), keys->end(), []( const StorySkyKey& a, const StorySkyKey& b ) { return a.At < b.At; } );
    }
    // taken_<percent>: how much of the house has been taken by what pulls at the venue, a guest
    // at a time (Crowd::SetTaking). A stepped key takes its share at once.
    std::vector<std::pair<double, float>> taken;
    for( const StorySkyKey& key : m_storyTaken )
    {
        if( key.Step && !taken.empty() )
        {
            taken.push_back( { key.At - 0.05, taken.back().second } );
        }
        taken.push_back( { key.At, std::clamp( key.Hour / 100.f, 0.f, 1.f ) } );
    }
    m_crowd.SetTaking( taken );
    m_director.SetStoryShots( landing );
    if( !m_montage || ( m_montage->Live == 0 && m_ambienceWanted && !IsOfflineFinaleCapture() ) ) BuildSounds( landing );
    INFO_FMT( "[Venues]", "story: %d props, set '%s' song %d, %d flags set, %d at the cue (%s, %.1f s), %d moments, %d story shots", static_cast<int>( m_storyProps.size() ), stage.Set.c_str(), stage.Song + 1,
        static_cast<int>( stage.Flags.size() ), static_cast<int>( stage.AtCue.size() ), stage.Cue.c_str(), m_storyCue, static_cast<int>( m_storyMoments.size() ), m_director.StoryShotCount() );
    if( CommandLine::Has( "--highway-log" ) )
    {
        for( const auto& [flag, at] : landing )
        {
            BRUH_FMT( "Venue: story flag %s lands at %.1f s", flag.c_str(), at );
        }
    }
}


bool VenueShow::StoryFlagSet( const std::string& inFlag, double inSeconds ) const
{
    // A reverse angle can uncover the other side of the set. The cover
    // angle, including Reduce Motion, must still see the original scenery.
    constexpr std::string_view tapePrefix = "finale/tape/";
    if( inFlag.starts_with( tapePrefix ) )
    {
        const auto* tape = m_montage ? m_director.CurrentTape() : nullptr;
        return tape && inFlag.compare( tapePrefix.size(), std::string::npos, tape->Name ) == 0;
    }
    const VenueRegistry::StoryStage& stage = Stage();
    if( stage.Flags.count( inFlag ) > 0 || ( stage.AtCue.count( inFlag ) > 0 && m_storyCue >= 0.0 && inSeconds >= m_storyCue ) )
    {
        return true;
    }
    for( const auto& [at, flags] : m_storyMoments )
    {
        // Ordinary songs open in their zero-cue state through the count-in.
        // The film has its own shots before zero. Only its opening cue is
        // already set there, so the camcorder really switches on at zero.
        const bool opening = at <= 0.0 && ( !m_montage || inFlag == "campaign_finale" );
        if( ( inSeconds >= at || opening ) && flags.count( inFlag ) > 0 )
        {
            return true;
        }
    }
    return false;
}


namespace
{
    // SetScale dirties the whole subtree. Only a visible fade needs to write it, including
    // the single step back to the authored size when the transition finishes or is skipped.
    void FadeVisuals( const std::shared_ptr<VenueVisualGroup>& inGroup, Transform& ioPivot,
                      const Vector3& inScale, float inBefore, float inShown )
    {
        if( inGroup ) inGroup->SetShown( inShown > 0.f );
        if( inShown > 0.f && inShown < 1.f )
        {
            ioPivot.SetScale( inScale * ( inShown * inShown * ( 3.f - 2.f * inShown ) ) );
        }
        else if( inBefore > 0.f && inBefore < 1.f )
        {
            ioPivot.SetScale( inScale );
        }
    }


    // A culled story group (VenueStory::Cull) is switched back on this long before it shows.
    constexpr double kStoryCullLead = 3.0;
}


void VenueShow::UpdateStory( double inSeconds, float inDeltaTime )
{
    if( m_storyProps.empty() )
    {
        return;
    }
    // The Play clips run on the frame's time, the story on the song's clock: they are put back on
    // the clock when it jumps (a seek, a retry, a practice loop), while it stands still (a pause:
    // a scrub with the song held shows each clip where the playhead is) and as it starts again,
    // and after a gap in the updates.
    const auto now = std::chrono::steady_clock::now();
    const bool gap = std::chrono::duration<double>( now - m_storyUpdated ).count() > 0.5;
    m_storyUpdated = now;
    const bool stalled = std::fabs( inSeconds - m_storySeconds ) < 1e-6;
    m_storyJumped = inSeconds < m_storySeconds - 0.05 || inSeconds - m_storySeconds > 1.0;
    m_storyRetime = m_storyJumped || stalled || m_storyStalled || gap || m_storyWoken;
    m_storyStalled = stalled;
    m_storyWoken = false;
    for( StoryProp& prop : m_storyProps )
    {
        if( !prop.Entity )
        {
            continue;
        }
        const bool set = StoryFlagSet( prop.Flag, inSeconds ) && ( prop.Unless.empty() || !StoryFlagSet( prop.Unless, inSeconds ) );
        if( prop.Mode != VenueStory::Motion::Show )
        {
            UpdateStoryMotion( prop, set == prop.WhenSet, inSeconds );
            continue;
        }
        const bool visible = set == prop.WhenSet;
        const float previous = prop.Shown;
        // Each finale flag lands on the cut. Keep the authored motion clips above,
        // but have the new props and actors already in place when the camera arrives.
        prop.Shown = VenueDisplay::StepVisibility( previous, visible, inDeltaTime, prop.Fade, m_montage || m_storyJumped );
        if( previous != prop.Shown )
        {
            FadeVisuals( prop.Visuals, prop.Entity->GetComponent<Transform>(), prop.Scale, previous, prop.Shown );
        }
        if( prop.Cull )
        {
            // Large groups can sleep. Warm up the simulation with the visuals still disabled.
            const double soon = inSeconds + kStoryCullLead;
            const bool shownSoon = ( StoryFlagSet( prop.Flag, soon ) && ( prop.Unless.empty() || !StoryFlagSet( prop.Unless, soon ) ) ) == prop.WhenSet;
            const bool off = prop.Shown <= 0.f && !visible && !shownSoon;
            if( prop.Entity->IsActiveSelf() == off )
            {
                prop.Entity->SetActive( !off );
                m_storyWoken = m_storyWoken || !off;
                if( CommandLine::Has( "--highway-log" ) )
                {
                    BRUH_FMT( "Venue: story group on '%s' switched %s at %.1f s", prop.Flag.c_str(), off ? "off" : "on", inSeconds );
                }
            }
        }
    }
    m_storySeconds = inSeconds;
    // Its lights dim with it: by every prop above them, so a group inside a hidden group is dark.
    for( const StoryLight& entry : m_storyLights )
    {
        Light* light = entry.Entity ? entry.Entity->TryGetComponent<Light>() : nullptr;
        if( !light )
        {
            continue;
        }
        float shown = 1.f;
        for( size_t index : entry.Props )
        {
            const float propShown = index < m_storyProps.size() ? std::clamp( m_storyProps[index].Shown, 0.f, 1.f ) : 1.f;
            shown *= propShown * propShown * ( 3.f - 2.f * propShown );
        }
        light->Intensity = entry.Intensity * shown;
    }
    for( StoryParticles& particles : m_storyParticles )
    {
        ParticleSystem* system = particles.Entity ? particles.Entity->TryGetComponent<ParticleSystem>() : nullptr;
        if( !system )
        {
            continue;
        }
        bool on = true;
        for( size_t index : particles.Props )
        {
            on = on && index < m_storyProps.size() && m_storyProps[index].Shown > 0.5f;
        }
        if( particles.On == ( on ? 1 : 0 ) )
        {
            continue;
        }
        particles.On = on ? 1 : 0;
        if( on )
        {
            system->Play();
        }
        else
        {
            // Clear local particles with their prop. Already emitted world particles drift on.
            if( system->SimulationSpace == ParticleSpace::Local )
            {
                system->Restart();
            }
            system->Stop();
        }
    }
}


void VenueShow::DimStoryShowLights()
{
    for( StoryShowLight& entry : m_storyShowLights )
    {
        Light* light = entry.Entity ? entry.Entity->TryGetComponent<Light>() : nullptr;
        if( !light )
        {
            continue;
        }
        // The rig writes the cued level when it cues the light; a value that isn't the one left
        // here last time is a fresh cue.
        if( light->Intensity != entry.Written )
        {
            entry.Cued = light->Intensity;
        }
        float shown = 1.f;
        for( size_t index : entry.Props )
        {
            const float propShown = index < m_storyProps.size() ? std::clamp( m_storyProps[index].Shown, 0.f, 1.f ) : 1.f;
            shown *= propShown * propShown * ( 3.f - 2.f * propShown );
        }
        entry.Written = entry.Cued * shown;
        light->Intensity = entry.Written;
    }
}


void VenueShow::UpdateShotSky()
{
    // A story shot tagged "sky<hour>" is under the procedural sky (clouds and sun) at that hour,
    // whatever the venue has behind it; the venue's own comes back with the next shot.
    const float hour = m_director.ShotSky();
    const EntityHandle& main = m_director.MainCamera();
    if( !main || ( hour < 0.f ) == !m_shotSkyOn )
    {
        return;
    }
    Camera& camera = main->GetComponent<Camera>();
    if( hour >= 0.f )
    {
        m_shotSkyClear = static_cast<int>( camera.ClearType );
        m_shotSkySaved = camera.ProceduralSky;
        camera.ClearType = Moonlight::ClearColorType::Procedural;
        // A low winter sun (due -z at midday, about ten degrees up), so it stands in a window;
        // broken cloud going over.
        camera.ProceduralSky.Time = hour;
        camera.ProceduralSky.Latitude = 62.f;
        camera.ProceduralSky.Month = 10;
        camera.ProceduralSky.CloudCoverage = 0.32f;
        camera.ProceduralSky.WindSpeed = 14.f;
        // Seen from the ground, whatever a story sky over the venue had it seen from (heaven's
        // is a climb over the cloud).
        const Moonlight::ProceduralSkySettings ground;
        camera.ProceduralSky.ViewerAltitude = 0.f;
        camera.ProceduralSky.CloudAltitude = ground.CloudAltitude;
        camera.ProceduralSky.CloudThickness = ground.CloudThickness;
        camera.ProceduralSky.Convection = 0.f;
        camera.ProceduralSky.CloudClearing = 0.f;
        camera.ProceduralSky.CloudHeaps = 0.f;
        camera.ProceduralSky.CloudHeapClearing = 0.f;
        camera.ProceduralSky.HighCloud = 0.f;
        camera.ProceduralSky.NorthOffset = 0.f;
        camera.ProceduralSky.GroundColor = ground.GroundColor;
        camera.ProceduralSky.SceneUnderClouds = false;
    }
    else
    {
        camera.ClearType = static_cast<Moonlight::ClearColorType>( m_shotSkyClear );
        camera.ProceduralSky = m_shotSkySaved;
    }
    m_shotSkyOn = hour >= 0.f;
}


namespace
{
    // The story sky by day (UpdateStorySky): how far the camera sees, and the air's haze (its
    // thickness as a haze scale, how quickly it thins with height, and how much of the far
    // distance it takes).
    constexpr float kDayFar = 4500.f;
    constexpr float kDayHazeScale = 0.022f;
    constexpr float kDayHazeFalloff = 0.004f;
    constexpr float kDayHazeOpacity = 0.97f;
    // A story sky that is climbed through (alt_ flags): a low, shallow layer, so that the climb
    // from the ground to over its tops is a few hundred metres and can be taken slowly.
    constexpr float kClimbCloudBase = 400.f;
    constexpr float kClimbCloudThickness = 600.f;
    // The heaps standing in it (heaps_ flags) top out this far above its base: over the height the
    // climb ends at, so the set comes up among them and they still stand over it at the top.
    constexpr float kClimbHeapHeight = 3400.f;
    // The ground the sky shows far off under it (Moonlight::ProceduralSkySettings::GroundColor):
    // the Earth's own fields and woods, where the sky's grey stood pale as sand beside them.
    const Vector3 kClimbGroundColor( 0.09f, 0.12f, 0.06f );
    // Keep several metres of visibility around the performers even in a dense bank.
    constexpr float kClimbDensity = 0.64f;
    // The gap in it they climb through (clear_ flags), and how far under the stage the set's
    // ground lies under the cloud: the sky's cloud is laid over it, so it shows through the gaps.
    constexpr float kClimbClearingRadius = 380.f;
    constexpr float kClimbGroundBelow = -30.f;
    // And how far off it is all under the cloud whatever its height: the Earth's hills on the
    // horizon are taller than that, and stood black over the cloud. Past anything on the stage.
    constexpr float kClimbGroundBeyond = 900.f;
}


bool VenueShow::StoryTrackAt( const std::vector<StorySkyKey>& inKeys, double inSeconds, float& outValue )
{
    if( inKeys.empty() )
    {
        return false;
    }
    size_t next = 0;
    while( next < inKeys.size() && inKeys[next].At <= inSeconds )
    {
        ++next;
    }
    if( next == 0 || next == inKeys.size() )
    {
        outValue = inKeys[next == 0 ? 0 : next - 1].Hour;
        return true;
    }
    const StorySkyKey& from = inKeys[next - 1];
    const StorySkyKey& to = inKeys[next];
    // A stepped key is not turned to: the one before it holds until it lands.
    outValue = to.Step ? from.Hour : from.Hour + ( to.Hour - from.Hour ) * std::clamp( static_cast<float>( ( inSeconds - from.At ) / std::max( to.At - from.At, 1e-3 ) ), 0.f, 1.f );
    return true;
}


double VenueShow::StoryTrackSum( const std::vector<StorySkyKey>& inKeys, double inFrom, double inTo )
{
    if( inKeys.empty() || inTo <= inFrom )
    {
        return 0.0;
    }
    // The track is straight from key to key (or held, to a stepped one), so its sum over each
    // stretch between two keys is the mean of its ends times the stretch.
    double sum = 0.0;
    double at = inFrom;
    while( at < inTo )
    {
        double until = inTo;
        for( const StorySkyKey& key : inKeys )
        {
            if( key.At > at + 1e-9 )
            {
                until = std::min( until, key.At );
                break;
            }
        }
        float first = 0.f;
        float last = 0.f;
        // (Just inside the stretch at either end: a stepped key is taken as it lands.)
        const double inset = std::min( 1e-6, ( until - at ) * 0.25 );
        StoryTrackAt( inKeys, at + inset, first );
        StoryTrackAt( inKeys, until - inset, last );
        sum += 0.5 * ( static_cast<double>( first ) + static_cast<double>( last ) ) * ( until - at );
        at = until;
    }
    return sum;
}


double VenueShow::StoryTrackSumOf( const std::vector<std::pair<double, float>>& inKeys, double inFrom, double inTo )
{
    std::vector<StorySkyKey> keys;
    keys.reserve( inKeys.size() );
    for( const auto& [at, value] : inKeys )
    {
        StorySkyKey key;
        key.At = at;
        key.Hour = value;
        keys.push_back( key );
    }
    return StoryTrackSum( keys, inFrom, inTo );
}


void VenueShow::UpdateStoryFar( double inSeconds )
{
    // The far_<metres> flags: how far the venue's camera sees, turning from each flag to the
    // next, from the first to land (a void with no walls, a tunnel drawn out to kilometres). The
    // camera has its own far plane back before then, and after a seek to before it.
    const EntityHandle& main = m_director.MainCamera();
    if( !main || m_storyFar.empty() )
    {
        return;
    }
    Camera& camera = main->GetComponent<Camera>();
    float metres = 0.f;
    if( inSeconds < m_storyFar.front().At || !StoryTrackAt( m_storyFar, inSeconds, metres ) || metres <= 0.f )
    {
        if( m_storyFarSaved > 0.f )
        {
            camera.Far = m_storyFarSaved;
            m_storyFarSaved = 0.f;
        }
        return;
    }
    if( m_storyFarSaved <= 0.f )
    {
        m_storyFarSaved = camera.Far;
    }
    camera.Far = std::clamp( metres, 50.f, 100000.f );
}


void VenueShow::UpdateStoryHaze( double inSeconds )
{
    // The haze_<percent> flags: how much of the venue's own haze hangs in the air, turning from
    // each flag to the next, from the first to land (a void has none: the venue's haze thickens
    // quickly below its stage, and would paint out whatever is far under the camera). Before the
    // first, and after a seek to before it, the venue's own. (After the story sky's, which sets
    // the haze for its hour: these are the song's last word on it.)
    if( m_storyHaze.empty() )
    {
        return;
    }
    float percent = 100.f;
    if( inSeconds < m_storyHaze.front().At || !StoryTrackAt( m_storyHaze, inSeconds, percent ) )
    {
        if( m_storyHazeOn )
        {
            m_lights.SetHazeScale( m_plan.HazeScale );
            m_storyHazeOn = false;
        }
        return;
    }
    m_storyHazeOn = true;
    m_lights.SetHazeScale( m_plan.HazeScale * std::clamp( percent / 100.f, 0.f, 4.f ) );
}


void VenueShow::UpdateStorySky( double inSeconds )
{
    // The sky_ flags: from the first to land, the main camera is under the procedural sky (which
    // lights the scene with its sun and moon), at the hour of the latest flag turning steadily to
    // the next one's as that lands. Hours run on past 24 (sky_30 is six the next morning), so a
    // night can turn to day through its dawn and back the way it came. sky_off ends it.
    const EntityHandle& main = m_director.MainCamera();
    if( !main || m_storySky.empty() || m_shotSkyOn )
    {
        return;
    }
    int latest = -1;
    for( size_t i = 0; i < m_storySky.size() && m_storySky[i].At <= inSeconds; ++i )
    {
        latest = static_cast<int>( i );
    }
    const bool on = latest >= 0 && !m_storySky[latest].Off;
    Camera& camera = main->GetComponent<Camera>();
    PostProcess* post = main->HasComponent<PostProcess>() ? &main->GetComponent<PostProcess>() : nullptr;
    if( !on )
    {
        if( m_storySkyOn )
        {
            camera.ClearType = static_cast<Moonlight::ClearColorType>( m_storySkyClear );
            camera.ProceduralSky = m_storySkySaved;
            camera.Far = m_storySkyFar;
            if( post )
            {
                post->FogColor = m_storySkyFog;
                post->FogMaxOpacity = m_storySkyFogOpacity;
                post->FogHeightFalloff = m_storySkyFogFalloff;
            }
            m_lights.SetHazeScale( m_plan.HazeScale );
            m_director.SetDaylight( 0.f );
            m_storySkyOn = false;
        }
        return;
    }
    if( !m_storySkyOn )
    {
        m_storySkyClear = static_cast<int>( camera.ClearType );
        m_storySkySaved = camera.ProceduralSky;
        m_storySkyFar = camera.Far;
        if( post )
        {
            m_storySkyFog = post->FogColor;
            m_storySkyFogOpacity = post->FogMaxOpacity;
            m_storySkyFogFalloff = post->FogHeightFalloff;
        }
        camera.ClearType = Moonlight::ClearColorType::Procedural;
        camera.ProceduralSky.StarBrightness = 2.f;
        camera.ProceduralSky.MoonPhase = 0.5f;
        camera.ProceduralSky.MoonBrightness = m_plan.MoonBrightness;
        camera.ProceduralSky.CloudCoverage = m_plan.CloudCoverage;
        if( !m_storyAltitude.empty() )
        {
            camera.ProceduralSky.CloudAltitude = kClimbCloudBase;
            camera.ProceduralSky.CloudThickness = kClimbCloudThickness;
            camera.ProceduralSky.CloudDensity = kClimbDensity;
        }
        m_storySkyOn = true;
    }
    float altitude = 0.f;
    StoryTrackAt( m_storyAltitude, inSeconds, altitude );
    camera.ProceduralSky.ViewerAltitude = std::max( altitude, 0.f );
    float cover = 0.f;
    if( StoryTrackAt( m_storyCover, inSeconds, cover ) )
    {
        camera.ProceduralSky.CloudCoverage = std::clamp( cover * 0.01f, 0.f, 1.f );
    }
    float towers = 0.f;
    StoryTrackAt( m_storyTowers, inSeconds, towers );
    camera.ProceduralSky.Convection = std::clamp( towers * 0.01f, 0.f, 1.f );
    float clearing = 0.f;
    StoryTrackAt( m_storyClearing, inSeconds, clearing );
    camera.ProceduralSky.CloudClearing = std::clamp( clearing * 0.01f, 0.f, 1.f );
    camera.ProceduralSky.CloudClearingRadius = kClimbClearingRadius;
    float heaps = 0.f;
    StoryTrackAt( m_storyHeaps, inSeconds, heaps );
    camera.ProceduralSky.CloudHeaps = std::clamp( heaps * 0.01f, 0.f, 1.f );
    if( !m_storyAltitude.empty() )
    {
        // A seek should put the set in the same bank of cloud as playing through the climb.
        camera.SetSkyAnimationTime( static_cast<float>( inSeconds ) );
        camera.ProceduralSky.CloudHeapHeight = kClimbHeapHeight;
        // Let the tall banks drift past on both legs of the flight. Clearing
        // whole heaps around the stage pushed their tops down to the horizon.
        camera.ProceduralSky.CloudHeapClearing = 0.f;
        camera.ProceduralSky.GroundColor = kClimbGroundColor;
    }
    float high = 0.f;
    StoryTrackAt( m_storyHigh, inSeconds, high );
    camera.ProceduralSky.HighCloud = std::clamp( high * 0.01f, 0.f, 1.f );
    float north = 0.f;
    StoryTrackAt( m_storyNorth, inSeconds, north );
    camera.ProceduralSky.NorthOffset = north;
    // How finely the clouds are drawn: the latest detail_ flag's, held (the picture's size goes
    // by it, which is not a thing to turn a little every frame), and the standard before any.
    float detail = 100.f;
    for( const StorySkyKey& key : m_storyDetail )
    {
        if( key.At <= inSeconds )
        {
            detail = key.Hour;
        }
    }
    camera.ProceduralSky.CloudQuality = detail * 0.01f;
    camera.ProceduralSky.SceneUnderClouds = !m_storyAltitude.empty();
    camera.ProceduralSky.SceneUnderCloudsBelow = kClimbGroundBelow;
    camera.ProceduralSky.SceneUnderCloudsBeyond = kClimbGroundBeyond;
    const StorySkyKey& from = m_storySky[latest];
    float hour = from.Hour;
    if( latest + 1 < static_cast<int>( m_storySky.size() ) && !m_storySky[latest + 1].Off )
    {
        const StorySkyKey& to = m_storySky[latest + 1];
        const double span = std::max( to.At - from.At, 1e-3 );
        hour += ( to.Hour - from.Hour ) * std::clamp( static_cast<float>( ( inSeconds - from.At ) / span ), 0.f, 1.f );
    }
    hour = std::fmod( hour, 24.f );
    camera.ProceduralSky.Time = hour < 0.f ? hour + 24.f : hour;
    // How much of a day it is, by the sun's height: the haze takes the sky's colour as the sun
    // comes up (the venue's own, a night's, would stand dark against a blue sky).
    const float sun = Moonlight::ComputeSkyCelestial( camera.ProceduralSky ).Sun.y;
    const float dawn = std::clamp( ( sun + 0.12f ) / 0.22f, 0.f, 1.f );
    const float day = std::clamp( ( sun - 0.02f ) / 0.3f, 0.f, 1.f );
    if( post )
    {
        const Vector3 dusk( 0.32f, 0.2f, 0.16f );
        const Vector3 noon( 0.5f, 0.62f, 0.8f );
        const Vector3 lit = dusk + ( noon - dusk ) * day;
        post->FogColor = m_storySkyFog + ( lit - m_storySkyFog ) * dawn;
        // By day the haze is the air itself: thin enough to see the country for a couple of
        // kilometres (from the air too: the venue's own haze thickens quickly below the stage,
        // and hides anything far under it), and thickening until the land is lost in it before
        // it ends.
        post->FogMaxOpacity = m_storySkyFogOpacity + ( kDayHazeOpacity - m_storySkyFogOpacity ) * dawn;
        post->FogHeightFalloff = m_storySkyFogFalloff + ( kDayHazeFalloff - m_storySkyFogFalloff ) * dawn;
    }
    float haze = m_plan.HazeScale + ( kDayHazeScale - m_plan.HazeScale ) * dawn;
    // Fade out ground haze on the way up. The sky renderer integrates cloud to the
    // depth of each performer, including the translucent shells, on both legs of the flight.
    haze *= 1.f - VenueTiming::Smooth( camera.ProceduralSky.ViewerAltitude / 300.f );
    m_lights.SetHazeScale( haze );
    // The camera sees that far as soon as there is light to see by (a night's show stops at the
    // dark), and daylight needs less of the bloom a night's lamps are given.
    camera.Far = m_storySkyFar + ( std::max( kDayFar, m_storySkyFar ) - m_storySkyFar ) * std::clamp( dawn * 4.f, 0.f, 1.f );
    m_director.SetDaylight( day );
}


void VenueShow::UpdateBeats( double inSeconds )
{
    if( m_beatProps.empty() )
    {
        return;
    }
    double beat = 0.0;
    int measureBeat = 0;
    VenueTiming::BeatAt( m_beats, m_bpm, inSeconds, beat, measureBeat );
    for( BeatProp& prop : m_beatProps )
    {
        const VenueBeat* marker = prop.Entity ? prop.Entity->TryGetComponent<VenueBeat>() : nullptr;
        if( !marker )
        {
            continue;
        }
        float amount = 0.f;
        if( marker->Trigger != VenueBeat::Cue::Beat )
        {
            // Out at once on the player's hit (big note, miss) and easing back over half a second;
            // a seek back before the last one leaves it at rest.
            const double at = marker->Trigger == VenueBeat::Cue::Hit ? m_lastHitAt : marker->Trigger == VenueBeat::Cue::Accent ? m_lastAccentAt : m_lastMissAt;
            const double since = inSeconds - at;
            amount = since >= 0.0 && since < 3.0 ? std::exp( -static_cast<float>( since ) * 6.f ) * VenueTiming::Smooth( static_cast<float>( since ) / 0.06f ) : 0.f;
        }
        else
        {
            const double turns = ( beat - marker->Phase ) / std::max( marker->Every, 0.05f );
            const float at = static_cast<float>( turns - std::floor( turns ) );
            if( marker->SyncSequence )
            {
                // The clip contains both anticipation and recovery. Sampling the pulse
                // amplitude here would play the strike backwards on the way out.
                if( Sequence* clip = prop.Entity->TryGetComponent<Sequence>() )
                {
                    clip->Seek( at * clip->GetDuration() );
                }
            }
            if( marker->Sway )
            {
                amount = std::sin( at * 6.2831853f );
            }
            else if( marker->Sharp )
            {
                amount = std::exp( -at * 5.f );
            }
            else
            {
                // Out on the beat and easing back, then gathering for the next over the last of it.
                const float gather = VenueTiming::Smooth( ( at - 0.8f ) / 0.2f );
                amount = std::max( std::exp( -at * 4.f ), gather );
            }
        }
        // Held back by poor playing (Calm: what is left of the move at the worst).
        const float calm = std::clamp( marker->Calm, 0.f, 1.f );
        amount *= calm + ( 1.f - calm ) * m_moodEased;
        prop.Amount = amount;
        Transform& transform = prop.Entity->GetComponent<Transform>();
        transform.SetPosition( prop.Rest + marker->Offset * amount );
        if( marker->Turn.x != 0.f || marker->Turn.y != 0.f || marker->Turn.z != 0.f )
        {
            transform.SetRotation( prop.RestRotation * Quaternion::FromEulerDegrees( marker->Turn * amount ) );
        }
        if( !marker->Param.empty() )
        {
            // The move as a shader graph parameter on what the entity draws (a model's parts are
            // there once it has loaded: set every frame, so a late one catches up).
            const auto set = [&]( Mesh* inMesh ) {
                if( ShaderGraphMaterial* graph = inMesh && inMesh->MeshMaterial ? dynamic_cast<ShaderGraphMaterial*>( inMesh->MeshMaterial.get() ) : nullptr )
                {
                    graph->SetParameter( marker->Param, Vector4( amount ) );
                }
            };
            set( prop.Entity->TryGetComponent<Mesh>() );
            if( Model* model = prop.Entity->TryGetComponent<Model>() )
            {
                for( Model::RenderPart& part : model->GetRenderParts() )
                {
                    set( part.Renderer.get() );
                }
            }
        }
    }
}


float VenueShow::Mood() const
{
    static const float kForced = CommandLine::GetFloat( "--venue-mood", -1.f );
    if( kForced >= 0.f )
    {
        return std::min( kForced, 1.f );
    }
    if( !m_moodPlayed )
    {
        return 0.8f;
    }
    // A miss costs the streak's half at once and about a tenth of the share of notes hit; thirty
    // clean notes in a row win it all back.
    return std::clamp( 0.55f * m_moodHitShare + 0.45f * std::min( 1.f, static_cast<float>( m_moodStreak ) / 30.f ), 0.f, 1.f );
}


void VenueShow::UpdateMoods( float inDeltaTime )
{
    const float mood = Mood();
    const float dt = std::clamp( inDeltaTime, 0.f, 0.25f );
    m_moodEased += ( mood - m_moodEased ) * ( 1.f - std::exp( -dt * 1.5f ) );
    for( MoodProp& prop : m_moodProps )
    {
        const VenueMood* marker = prop.Entity ? prop.Entity->TryGetComponent<VenueMood>() : nullptr;
        if( !marker )
        {
            continue;
        }
        // The first frame, it is where it should be at once; then it follows over its Seconds.
        if( prop.Followed < 0.f )
        {
            prop.Followed = mood;
        }
        else
        {
            prop.Followed += ( mood - prop.Followed ) * ( 1.f - std::exp( -dt / std::max( marker->Seconds, 0.05f ) ) );
        }
        Transform& transform = prop.Entity->GetComponent<Transform>();
        if( marker->Offset.x != 0.f || marker->Offset.y != 0.f || marker->Offset.z != 0.f )
        {
            // A clocked one-shot starts on its authored mark at any mood. Ease the
            // displacement in on the same clock so a seek reproduces the take-off.
            float weight = 1.f - prop.Followed;
            const VenueStory* story = prop.Entity->TryGetComponent<VenueStory>();
            if( story && story->Mode == VenueStory::Motion::Clock )
            {
                const Sequence* sequence = prop.Entity->TryGetComponent<Sequence>();
                if( sequence && !sequence->Loop )
                {
                    weight *= VenueTiming::Smooth( sequence->GetTime() / std::max( marker->Seconds, 0.05f ) );
                }
            }
            transform.SetPosition( prop.Rest + marker->Offset * weight );
        }
        if( marker->Show != VenueMood::Shown::Always )
        {
            // Ordinary shows cross between reactions over a third of a second.
            const bool good = mood >= marker->Threshold;
            const bool visible = good == ( marker->Show == VenueMood::Shown::Good );
            const float previous = prop.Shown;
            prop.Shown = VenueDisplay::StepVisibility( previous, visible, dt, 0.35f, m_montage != nullptr );
            if( previous != prop.Shown )
            {
                FadeVisuals( marker->Visuals.lock(), transform, prop.Scale, previous, prop.Shown );
            }
        }
        if( Sequence* sequence = prop.Entity->TryGetComponent<Sequence>(); sequence && marker->Speed != 1.f )
        {
            sequence->Speed = prop.Speed * ( marker->Speed + ( 1.f - marker->Speed ) * prop.Followed );
        }
    }
}


void VenueShow::BuildSounds( const std::vector<std::pair<std::string, double>>& inLanding )
{
    m_storySounds.clear();
    if( !m_root || !m_scene.IsLoaded() )
    {
        return;
    }
    for( const EntityHandle& entity : m_scene.GetMarkers().Sounds )
    {
        const VenueSound* marker = entity ? entity->TryGetComponent<VenueSound>() : nullptr;
        if( !marker || marker->Flag.empty() || marker->Sound.empty() )
        {
            continue;
        }
        // Only the opening TV belongs to the film's mix. Revisited story
        // beats (including the highway) stay silent under the recording.
        if( m_montage && marker->Flag != "campaign_finale" ) continue;
        // Only a flag that lands this song: one set before it has had its sound.
        const auto landed = std::find_if( inLanding.begin(), inLanding.end(), [marker]( const std::pair<std::string, double>& inFlag ) { return inFlag.first == marker->Flag; } );
        if( landed == inLanding.end() )
        {
            continue;
        }
        StorySound sound;
        sound.Voice = m_kit.Group( "Venue sound", &m_root->GetComponent<Transform>() );
        if( !sound.Voice )
        {
            continue;
        }
        sound.At = ( m_montage ? -FinaleLeadInSeconds() : landed->second ) + std::max( marker->Delay, 0.f );
        // Streamed and 2D, as the ambience is; UpdateSounds starts it once it is open.
        AudioSource& source = sound.Voice->AddComponent<AudioSource>( marker->Sound );
        source.Stream = true;
        source.Loop = false;
        source.Volume = std::clamp( marker->Volume, 0.f, 2.f );
        m_storySounds.push_back( sound );
        if( CommandLine::Has( "--highway-log" ) )
        {
            BRUH_FMT( "Venue: sound %s at %.1f s (flag %s)", marker->Sound.c_str(), sound.At, marker->Flag.c_str() );
        }
    }
}


void VenueShow::UpdateSounds( double inSeconds )
{
    for( StorySound& sound : m_storySounds )
    {
        if( !sound.Voice || !sound.Voice->HasComponent<AudioSource>() )
        {
            continue;
        }
        AudioSource& source = sound.Voice->GetComponent<AudioSource>();
        if( m_montage )
        {
            // The TV hiss is at the head of the clip. A seek back into the
            // room tone must pick it up there, even after reloading the room.
            if( !source.IsLoaded() ) continue;
            const double ms = ( inSeconds - sound.At ) * 1000.0;
            if( ms < 0.0 || ms >= source.GetLength() )
            {
                if( sound.Started ) source.Stop();
                sound.Started = false;
            }
            else if( !sound.Started || std::abs( ms - source.GetPositionMs() ) > 250.0 )
            {
                if( !sound.Started ) source.Play( false, true );
                source.SetPositionMs( static_cast<unsigned int>( ms ) );
                if( !sound.Started ) source.Resume();
                sound.Started = true;
            }
            continue;
        }
        if( sound.Started )
        {
            // Scrubbed back to before it: it can play again.
            if( inSeconds < sound.At - 0.25 )
            {
                source.Stop();
                sound.Started = false;
            }
            continue;
        }
        // (A song picked up well after the moment doesn't play it late.)
        if( inSeconds >= sound.At && inSeconds < sound.At + 1.0 && source.SoundInstance && !source.SoundInstance->HasFailed() && source.IsLoaded() )
        {
            source.Play( false );
            sound.Started = true;
        }
    }
}


void VenueShow::UpdateAims( double inSeconds )
{
    if( !m_root || !m_scene.IsLoaded() )
    {
        return;
    }
    Transform& root = m_root->GetComponent<Transform>();
    uint32_t index = 0;
    for( const EntityHandle& entity : m_scene.GetMarkers().Aims )
    {
        ++index;
        const VenueAim* marker = entity ? entity->TryGetComponent<VenueAim>() : nullptr;
        if( !marker )
        {
            continue;
        }
        Vector3 target = marker->Target;
        if( marker->Wander > 0.f )
        {
            // A slow drift off the point and back, a quicker correction over it and a tremor: three
            // sines to an axis, at rates that never line up, each light out of step with the rest.
            const float time = static_cast<float>( inSeconds ) * 6.2831853f / std::max( marker->Seconds, 0.2f );
            const float phase = static_cast<float>( index ) * 2.4f;
            const auto stray = [time]( float inPhase ) {
                return 0.6f * std::sin( time + inPhase ) + 0.3f * std::sin( time * 2.7f + inPhase * 1.9f ) + 0.1f * std::sin( time * 9.1f + inPhase * 3.1f );
            };
            target += Vector3( stray( phase ), 0.35f * stray( phase + 4.1f ), stray( phase + 1.7f ) * 1.1f ) * marker->Wander;
        }
        entity->GetComponent<Transform>().LookAt( root.TransformPoint( target ) );
    }
}


void VenueShow::BuildFigure( VenueKit& inKit, const Band& inBand, const EntityHandle& inEntity, std::vector<Figure>& outFigures )
{
    const VenueFigure* marker = inEntity ? inEntity->TryGetComponent<VenueFigure>() : nullptr;
    if( !marker ) return;
    Performer::Look look;
    look.ModelPath = marker->Character;
    look.TexturePath = marker->Atlas;
    look.Height = std::clamp( marker->Height, 0.2f, 3.f );
    look.TuckTail = marker->TuckTail;
    // Inherit a band member's look for doubles, keeping the marker's own for a vacant seat.
    if( marker->As != VenueFigure::Dress::Own )
    {
        const int seat = static_cast<int>( marker->As ) - 1;
        // In a hideout the others sit around the room without a stage double.
        if( !inBand.LookOf( seat, look ) && inEntity->HasComponent<HideoutMember>() && seat >= 0 && seat < VenueData::MemberCount )
        {
            const auto& pick = inBand.Picks[seat];
            if( BandRoster::BodyWears( pick.Model, pick.Skin ) )
            {
                look.ModelPath = BandRoster::BodyModel( pick.Model );
                look.TexturePath = BandRoster::SkinTexture( pick.Skin );
                look.Colors = pick.Colors;
                look.Attachments = pick.Attachments;
            }
        }
    }
    auto& figure = outFigures.emplace_back();
    figure.Entity = inEntity;
    figure.Body.Build( inKit, &inEntity->GetComponent<Transform>(), Vector3( 0.f, 0.f, 0.f ), 0.f, look );
}


void VenueShow::UpdateFigures( double inSeconds, float inDeltaTime )
{
    const auto arm = []( const VenueFigure::Arm& inArm ) {
        Performer::Arm out;
        out.Raise = inArm.Raise;
        out.Spread = inArm.Spread;
        out.Elbow = inArm.Elbow;
        out.Reach = inArm.Reach;
        out.Target = inArm.Hand.InternalVector;
        out.Pole = inArm.Pole.InternalVector;
        out.Fingers = inArm.Fingers.InternalVector;
        out.Palm = inArm.Palm.InternalVector;
        out.Grip = inArm.Grip;
        return out;
    };
    const auto leg = []( const VenueFigure::Leg& inLeg ) {
        Performer::Leg out;
        out.Spread = inLeg.Spread;
        out.Toe = inLeg.Toe;
        out.Reach = inLeg.Reach;
        out.Target = inLeg.Foot.InternalVector;
        out.Pole = inLeg.Knee.InternalVector;
        return out;
    };
    // Each figure's pose from its marker, and its body stood in it: where its chest is.
    bool handsOn = false;
    for( Figure& figure : m_figures )
    {
        const VenueFigure* marker = figure.Entity ? figure.Entity->TryGetComponent<VenueFigure>() : nullptr;
        figure.Posed = false;
        if( !marker )
        {
            continue;
        }
        const bool shown = marker->IsEnabled() && VenueDisplay::Active( figure.Entity, m_montage != nullptr )
            && figure.Entity->GetComponent<Transform>().GetWorldScale().y > 0.01f;
        figure.Body.Show( shown );
        if( !shown )
        {
            figure.Rock = 0.f;
            continue;
        }
        // The singer on the hood is a separate, exposed double. Leave the other cast alone.
        if( marker->As != VenueFigure::Dress::Own )
        {
            const glm::quat facing = figure.Entity->GetComponent<Transform>().GetWorldRotation().InternalQuat;
            figure.Body.SetWind( glm::conjugate( facing ) * m_windVelocity.InternalVector, static_cast<float>( inSeconds ), static_cast<float>( marker->As ) );
        }
        Performer::Pose& pose = figure.Pose;
        pose = Performer::Pose();
        pose.Offset = marker->Offset.InternalVector;
        pose.Crouch = marker->Crouch;
        pose.Bow = marker->Bow;
        pose.Lean = marker->Lean;
        pose.Side = marker->Side;
        pose.Turn = marker->Turn;
        pose.Nod = marker->Nod;
        if( figure.Beat >= 0 && figure.Beat < static_cast<int>( m_beatProps.size() ) )
        {
            const BeatProp& beat = m_beatProps[figure.Beat];
            if( const VenueBeat* nodding = beat.Entity ? beat.Entity->TryGetComponent<VenueBeat>() : nullptr )
            {
                pose.Nod += nodding->Nod * beat.Amount;
            }
        }
        pose.HeadTurn = marker->HeadTurn;
        pose.HeadTilt = marker->HeadTilt;
        pose.Mouth = marker->Mouth;
        pose.Seated = marker->Stand == VenueFigure::Stance::Seated;
        pose.Kneeling = marker->Stand == VenueFigure::Stance::Kneeling;
        pose.SeatHeight = marker->SeatHeight;
        pose.Arms = { arm( marker->LeftArm ), arm( marker->RightArm ) };
        pose.Legs = { leg( marker->LeftLeg ), leg( marker->RightLeg ) };
        if( const auto* tape = m_director.CurrentTape(); tape &&
            ( figure.Entity->HasComponent<HideoutMember>() || tape->Bit == FinaleTape::Action::HoodSelfie ||
              tape->Bit == FinaleTape::Action::Doorway ) )
        {
            FinaleTape::Pose( tape->Bit, static_cast<int>( marker->As ) - 1, m_montage->Frame.Progress, pose, m_montage->VocalMouth );
        }
        else if( m_montage && marker->As == VenueFigure::Dress::Vocals && StoryFlagSet( "hood_surf", inSeconds ) )
        {
            // The same double remains on the truck in the cover angle and the chase.
            pose.Mouth = m_montage->VocalMouth.value_or( pose.Mouth );
        }
        figure.Posed = true;
        handsOn = handsOn || ( marker->LeftArm.Reach && marker->LeftArm.OnChest ) || ( marker->RightArm.Reach && marker->RightArm.OnChest );
    }

    // Hands on a chest: each goes to the breastbone of the figure lying under it, and that
    // figure's chest is pushed in as far as the deepest palm on it.
    if( handsOn )
    {
        // The patients are stood first with nothing on them: the breastbone as it sits at rest.
        for( Figure& figure : m_figures )
        {
            if( figure.Posed )
            {
                figure.Body.Stand( figure.Pose );
            }
        }
        for( Figure& figure : m_figures )
        {
            const VenueFigure* marker = figure.Posed ? figure.Entity->TryGetComponent<VenueFigure>() : nullptr;
            if( !marker )
            {
                continue;
            }
            const VenueFigure::Arm* arms[2] = { &marker->LeftArm, &marker->RightArm };
            if( !( arms[0]->Reach && arms[0]->OnChest ) && !( arms[1]->Reach && arms[1]->OnChest ) )
            {
                continue;
            }
            Transform& own = figure.Entity->GetComponent<Transform>();
            const Vector3 from = own.GetWorldPosition();
            Figure* patient = nullptr;
            Vector3 breastbone;
            float nearest = kChestReach * kChestReach;
            for( Figure& other : m_figures )
            {
                if( &other == &figure || !other.Posed )
                {
                    continue;
                }
                const Vector3 chest = other.Entity->GetComponent<Transform>().TransformPoint( Vector3( other.Body.Breastbone() ) );
                const glm::vec3 to = chest.InternalVector - from.InternalVector;
                if( glm::dot( to, to ) < nearest )
                {
                    nearest = glm::dot( to, to );
                    patient = &other;
                    breastbone = chest;
                }
            }
            for( int side = 0; side < 2; ++side )
            {
                if( !( arms[side]->Reach && arms[side]->OnChest ) )
                {
                    continue;
                }
                if( !patient )
                {
                    figure.Pose.Arms[side].Reach = false;
                    continue;
                }
                figure.Pose.Arms[side].Target = own.InverseTransformPoint( breastbone ).InternalVector + arms[side]->Hand.InternalVector;
                // How far under the skin the palm is sent, along the way the chest faces.
                const glm::vec3 push = own.TransformPoint( arms[side]->Hand ).InternalVector - from.InternalVector;
                const glm::vec3 facing = patient->Entity->GetComponent<Transform>().TransformDirection( Vector3( patient->Body.ChestFacing() ) ).InternalVector;
                if( glm::dot( facing, facing ) > 1e-8f )
                {
                    patient->Pose.Press = std::max( patient->Pose.Press, -glm::dot( push, glm::normalize( facing ) ) );
                }
            }
        }
    }

    for( Figure& figure : m_figures )
    {
        if( !figure.Posed )
        {
            continue;
        }
        // The rest of a pressed body feels the push a moment late (the song's own time: a pause
        // holds it).
        const float follow = inDeltaTime > 0.f ? 1.f - std::exp( -inDeltaTime / kRockLag ) : 0.f;
        figure.Rock += ( figure.Pose.Press - figure.Rock ) * follow;
        figure.Pose.Rock = figure.Rock;
        figure.Body.Apply( figure.Pose );
        figure.Body.UpdateFur( inDeltaTime );
    }
}


void VenueShow::CarrySpots( float inDeltaTime )
{
    if( !m_scene.IsLoaded() || !m_root )
    {
        return;
    }
    Transform& root = m_root->GetComponent<Transform>();
    const VenueScene::Markers& markers = m_scene.GetMarkers();
    const glm::quat toVenue = glm::inverse( root.GetWorldRotation().InternalQuat );
    for( int member = 0; member < VenueData::MemberCount; ++member )
    {
        const EntityHandle& entity = markers.SpotMarkers[member];
        if( !entity || !m_band.HasMember( member ) )
        {
            continue;
        }
        Transform& spot = entity->GetComponent<Transform>();
        // Leave the member in place while their carrier is hidden or fading out.
        const VenueSpot* marker = entity->TryGetComponent<VenueSpot>();
        if( !marker || !marker->IsEnabled() || !VenueDisplay::Active( entity, m_montage != nullptr ) || spot.GetWorldScale().y < 0.5f )
        {
            continue;
        }
        const glm::quat turn = toVenue * spot.GetWorldRotation().InternalQuat * glm::inverse( markers.SpotRest[member].InternalQuat );
        // A spot that has never moved is left to the plan (every spot of a venue on the ground).
        const Vector3 feet = root.InverseTransformPoint( spot.GetWorldPosition() );
        if( !m_carried[member] )
        {
            const Vector3 rest = m_plan.SpotOf( member ).Feet;
            const glm::quat still( 1.f, 0.f, 0.f, 0.f );
            if( glm::length( feet.InternalVector - rest.InternalVector ) < 1e-4f && std::fabs( glm::dot( turn, still ) ) > 0.999999f )
            {
                continue;
            }
            m_carried[member] = true;
        }
        m_band.Carry( member, feet, turn, inDeltaTime );
    }
}


double VenueShow::StoryFlagTime( const std::string& inFlag ) const
{
    // The latest entry wins, as the flags set before the song (long ago) come first.
    double at = 0.0;
    for( const auto& [flag, landed] : m_storyLanding )
    {
        if( flag == inFlag )
        {
            at = std::max( landed, 0.0 );
        }
    }
    return at;
}


void VenueShow::UpdateStoryMotion( StoryProp& ioProp, bool inSet, double inSeconds )
{
    // A moment at zero is visible through the count-in. Hold its one-shot at
    // the start until zero, while keeping previous songs' clips at the end.
    if( inSet && ioProp.Mode == VenueStory::Motion::Play && inSeconds < 0.0 && ioProp.WhenSet && Stage().Flags.count( ioProp.Flag ) == 0 )
    {
        inSet = false;
    }
    const bool first = ioProp.Shown < 0.f;
    ioProp.Shown = inSet ? 1.f : 0.f;
    if( ioProp.Mode == VenueStory::Motion::Clock )
    {
        // Held to the song's clock from the flag's landing, whatever the frame rate, a pause or a
        // seek did: where a loop is in its lap is then known to whoever times a shot against it
        // (the camera that waits on a ledge of hell for the band to fall past).
        if( first || inSet != ioProp.Played )
        {
            ioProp.Landed = StoryFlagTime( ioProp.Flag );
        }
        for( const EntityHandle& entity : ioProp.Sequences )
        {
            Sequence* sequence = entity ? entity->TryGetComponent<Sequence>() : nullptr;
            const double duration = sequence ? static_cast<double>( sequence->GetDuration() ) : 0.0;
            if( duration <= 0.0 )
            {
                continue;
            }
            double since = inSet ? std::max( inSeconds - ioProp.Landed, 0.0 ) : 0.0;
            if( ioProp.Rush && !m_storyRush.empty() && since > 0.0 )
            {
                // At the song's rush_ flags: the clip's own seconds are the speed's sum since the
                // flag landed (a loop then speeds up with no jump, and a seek lands where it should).
                since = StoryTrackSum( m_storyRush, ioProp.Landed, inSeconds ) / 100.0;
            }
            sequence->Seek( static_cast<float>( sequence->Loop ? std::fmod( since, duration ) : std::min( since, duration ) ) );
        }
        ioProp.Played = inSet;
        return;
    }
    for( const EntityHandle& entity : ioProp.Sequences )
    {
        Sequence* sequence = entity ? entity->TryGetComponent<Sequence>() : nullptr;
        if( !sequence )
        {
            continue;
        }
        if( ioProp.Mode == VenueStory::Motion::SlowMotion )
        {
            sequence->Speed = inSet ? 1.f : ioProp.Speed;
            continue;
        }
        // Play: once as the flag lands; already landed when the song starts, at its end; a seek
        // back before it, at its start. A seek to after it puts the clip where it would have got
        // to by then, playing on from there (the Earth that sinks away under a climb is as far
        // down as the sky says they are high, wherever the scrubber lands).
        if( inSet && ( first || m_storyRetime ) )
        {
            // A carried flag finished in a previous song. Its clamped time of zero
            // would replay the departure on a pause or seek near the start of this one.
            const float duration = sequence->GetDuration();
            const bool carried = !ioProp.WhenSet || Stage().Flags.count( ioProp.Flag ) > 0;
            const double since = carried ? duration : ( inSeconds - StoryFlagTime( ioProp.Flag ) ) * std::max( sequence->Speed, 0.f );
            sequence->Pause();
            sequence->Seek( static_cast<float>( std::clamp( since, 0.0, static_cast<double>( duration ) ) ) );
            // (Held there while the clock stands still: it plays on when the song does.)
            if( sequence->GetTime() < duration && !m_storyStalled )
            {
                sequence->Play( false );
            }
            if( m_storyJumped && CommandLine::Has( "--highway-log" ) )
            {
                BRUH_FMT( "Venue: story clip on '%s' re-timed to %.1f of %.1f s by a jump to %.1f s", ioProp.Flag.c_str(), sequence->GetTime(), duration, inSeconds );
            }
        }
        else if( inSet && !ioProp.Played )
        {
            sequence->Play( true );
        }
        else if( !inSet && ( ioProp.Played || first ) )
        {
            sequence->Stop();
        }
    }
    ioProp.Played = inSet;
}


void VenueShow::UpdateStoryBand( double inSeconds, float inDeltaTime )
{
    // The band_ flags: the latest pose flag to land holds the band, blended in from the one
    // before it over kBlendSeconds; band_ghost turns them to ghosts over a couple of seconds.
    static const std::pair<const char*, Band::StoryPose> kPoses[] = { { "band_playing", Band::StoryPose::Playing }, { "band_hidden", Band::StoryPose::Hidden },
        { "band_falling", Band::StoryPose::Falling }, { "band_rising", Band::StoryPose::Rising }, { "band_down", Band::StoryPose::Down },
        { "band_floating", Band::StoryPose::Floating }, { "band_aloft", Band::StoryPose::Aloft },
        { "band_reach", Band::StoryPose::Reach }, { "band_shield", Band::StoryPose::Shield }, { "band_struck", Band::StoryPose::Struck },
        { "band_pulled", Band::StoryPose::Pulled }, { "band_adrift", Band::StoryPose::Adrift } };
    constexpr double kBlendSeconds = 2.5;
    (void)inDeltaTime;
    // The poses landed by now, in order.
    std::vector<std::pair<double, Band::StoryPose>> landed;
    double ghostAt = 1e9;
    // A pose cued at the song's start is how the song opens: held from before its first frame
    // (the count-in too), not blended or faded in from the band standing there as themselves.
    // (A minute before, not the -1e9 of a flag from before the song: the poses' sway runs on the
    // seconds held, in floats.)
    constexpr double kOpening = -60.0;
    for( const auto& [flag, cued] : m_storyLanding )
    {
        const double at = cued <= 0.0 ? std::min( cued, kOpening ) : cued;
        if( at > inSeconds )
        {
            continue;
        }
        if( flag == "band_ghost" )
        {
            ghostAt = std::min( ghostAt, at );
        }
        for( const auto& [name, value] : kPoses )
        {
            if( flag == name )
            {
                landed.emplace_back( at, value );
            }
        }
    }
    if( landed.empty() && ghostAt > inSeconds && !m_bandStoried )
    {
        return;
    }
    std::stable_sort( landed.begin(), landed.end(), []( const auto& a, const auto& b ) { return a.first < b.first; } );
    Band::StoryPose to = Band::StoryPose::Playing;
    Band::StoryPose from = Band::StoryPose::Playing;
    double toAt = -1e6;
    double fromAt = -1e6;
    if( !landed.empty() )
    {
        to = landed.back().second;
        toAt = std::max( landed.back().first, -1e6 );
        if( landed.size() >= 2 )
        {
            from = landed[landed.size() - 2].second;
            fromAt = std::max( landed[landed.size() - 2].first, -1e6 );
        }
    }
    const double held = inSeconds - toAt;
    double blendSeconds = kBlendSeconds;
    if( to == Band::StoryPose::Struck )
        blendSeconds = 0.08;
    else if( from == Band::StoryPose::Struck && to == Band::StoryPose::Falling )
        blendSeconds = 0.45;
    const float blend = VenueTiming::Smooth( static_cast<float>( held / blendSeconds ) );
    const float ghost = ghostAt > inSeconds ? 0.f : std::clamp( static_cast<float>( inSeconds - ghostAt ) / 2.f, 0.f, 1.f );
    m_bandStoried = true;
    // band_bird: a fall from then on is the bird; --band-bird-shape <name> picks another shape.
    static const int kBirdShape = std::max( Band::BirdShapeNamed( CommandLine::GetString( "--band-bird-shape" ) ), 0 );
    m_band.SetBird( StoryFlagSet( "band_bird", inSeconds ), kBirdShape, static_cast<float>( inSeconds - StoryFlagTime( "band_bird" ) ) );
    // band_pulled dives them at what pulls (StoryPull), band_stripped tears what they hold and stand beside away toward it,
    // and band_kit_taken the drummer's kit, a piece at a time, the sticks last; band_kit_decays
    // takes the kit as the song uses it up, each piece after its own last note.
    const Vector3 pull = StoryPull();
    const auto since = [this, inSeconds]( const char* inFlag ) { return StoryFlagSet( inFlag, inSeconds ) ? static_cast<float>( inSeconds - StoryFlagTime( inFlag ) ) : -1.f; };
    m_band.SetPull( pull, since( "band_stripped" ), since( "band_kit_taken" ), since( "band_kit_decays" ) );
    m_band.SetStoryState( from, static_cast<float>( toAt - fromAt ), to, static_cast<float>( held ), blend, ghost );
}


void VenueShow::UpdateStoryLens( double inSeconds )
{
    // The lens_<percent> flags: how much of the venue's VenueLens the picture is under, turning
    // from each flag to the next (Director::SetLens). None before the first, and none without a
    // marker to say where the mass is. From the first cross_<percent> flag the hole is traced
    // there (Director::SetHole): how much of the sky its black takes, and red_<percent> how far
    // the outside's light is shifted to the red.
    float percent = 0.f;
    float cross = 0.f;
    float red = 0.f;
    const VenueLens* lens = nullptr;
    Vector3 at;
    Vector3 axis( 0.f, 1.f, 0.f );
    float scale = 1.f;
    if( m_scene.IsLoaded() )
    {
        for( const EntityHandle& entity : m_scene.GetMarkers().Lenses )
        {
            lens = entity ? entity->TryGetComponent<VenueLens>() : nullptr;
            if( lens )
            {
                Transform& transform = entity->GetComponent<Transform>();
                at = transform.GetWorldPosition();
                axis = transform.Up();
                // The marker's own metres grow with whatever it hangs under (the hole's picture).
                const Vector3 worldScale = transform.GetWorldScale();
                scale = std::max( { std::abs( worldScale.x ), std::abs( worldScale.y ), std::abs( worldScale.z ) } );
                break;
            }
        }
    }
    if( !StoryTrackAt( m_storyLens, inSeconds, percent ) || inSeconds < m_storyLens.front().At )
    {
        percent = 0.f;
    }
    bool traced = StoryTrackAt( m_storyCross, inSeconds, cross ) && inSeconds >= m_storyCross.front().At;
    for( const StorySkyKey& key : m_storyCross )
    {
        // (cross_off: no hole from there on, until the next flag brings it back.)
        traced = key.At <= inSeconds ? !key.Off : traced;
    }
    if( !traced )
    {
        cross = 0.f;
    }
    if( !StoryTrackAt( m_storyRed, inSeconds, red ) || inSeconds < m_storyRed.front().At )
    {
        red = 0.f;
    }
    static const float kForced = CommandLine::GetFloat( "--venue-lens", -1.f );
    if( kForced >= 0.f )
    {
        percent = kForced;
    }
    static const float kForcedCross = CommandLine::GetFloat( "--venue-cross", -1.f );
    if( kForcedCross >= 0.f )
    {
        cross = kForcedCross;
        traced = true;
    }
    static const float kForcedRed = CommandLine::GetFloat( "--venue-red", -1.f );
    if( kForcedRed >= 0.f )
    {
        red = kForcedRed;
    }
    Director::LensHole hole;
    if( !lens || ( percent <= 0.01f && !traced ) )
    {
        m_director.SetLens( Vector3(), 0.f, 0.f, Vector3(), 0.f );
        m_director.SetHole( hole );
        return;
    }
    m_director.SetLens( at, std::clamp( lens->Radius, 0.f, 80.f ) * std::clamp( percent, 0.f, 100.f ) / 100.f, std::clamp( lens->Ripple, 0.f, 2.f ), lens->Light, static_cast<float>( inSeconds ) );
    // (A hole's black seen from far off is sqrt(27)/2 of its horizon across.)
    hole.Traced = traced && lens->Shadow > 0.f;
    hole.Cross = std::clamp( cross, 0.f, 100.f ) / 100.f;
    hole.Horizon = std::max( lens->Shadow, 0.f ) * scale / 2.5980762f;
    const Vector3 toward = at - ( VenueLayout::kVenueOrigin + lens->SeenFrom );
    hole.Toward = toward.Normalized();
    hole.Stands = toward.Length();
    hole.Axis = axis;
    hole.DiskInner = std::max( lens->DiskInner, 1.f );
    hole.DiskOuter = lens->DiskOuter;
    hole.DiskHeat = std::max( lens->DiskHeat, 0.f );
    hole.Tint = lens->Light;
    hole.Pole = lens->SkyPole;
    hole.Centre = lens->SkyCentre;
    hole.Stars = std::max( lens->Stars, 0.f );
    hole.MilkyWay = std::max( lens->MilkyWay, 0.f );
    hole.Red = std::clamp( red, 0.f, 100.f ) / 100.f;
    hole.Near = lens->Near;
    m_director.SetHole( hole );
}


void VenueShow::UpdateStoryStretch( double inSeconds )
{
    // The stretch_<percent> flags: the band drawn out toward what pulls at the venue and thinned,
    // a track like the others (Band::SetStretch: stretch_500 is six times their length). None
    // before the first. After UpdateStoryBand, which sets the pull and places the band.
    float percent = 0.f;
    if( !StoryTrackAt( m_storyStretch, inSeconds, percent ) || inSeconds < m_storyStretch.front().At )
    {
        percent = 0.f;
    }
    static const float kForced = CommandLine::GetFloat( "--venue-stretch", -1.f );
    if( kForced >= 0.f )
    {
        percent = kForced;
        // (Held with no story: still toward what pulls at the venue.)
        if( !m_bandStoried )
        {
            m_band.SetPull( StoryPull(), -1.f, -1.f, -1.f );
        }
    }
    // gather_<percent> and split_<millimetres>, tracks of their own: the threads closing on one
    // point ahead of the band, and their colours parted into strands.
    const auto track = [inSeconds]( const std::vector<StorySkyKey>& inKeys, const char* inFlag ) {
        float value = 0.f;
        if( inKeys.empty() || !StoryTrackAt( inKeys, inSeconds, value ) || inSeconds < inKeys.front().At )
        {
            value = 0.f;
        }
        const float forced = CommandLine::GetFloat( inFlag, -1.f );
        return forced >= 0.f ? forced : value;
    };
    const float gather = track( m_storyGather, "--venue-gather" );
    const float split = track( m_storySplit, "--venue-split" );
    // swirl_<degrees>: the threads' way in to that point wound round the line through it.
    const float swirl = track( m_storySwirl, "--venue-swirl" );
    m_band.SetStretch( std::clamp( percent, 0.f, 5000.f ) / 100.f, std::clamp( gather, 0.f, 100.f ) / 100.f, std::clamp( split, 0.f, 1000.f ) / 1000.f, std::clamp( swirl, 0.f, 3600.f ) / 360.f );
}


void VenueShow::UpdateHolds()
{
    // The VenueHold markers on show: each has its member's hand (a later one in the scene takes
    // it from an earlier one). A hidden group disables its holds.
    m_band.ReleaseHolds();
    if( !m_scene.IsLoaded() )
    {
        return;
    }
    for( const EntityHandle& entity : m_scene.GetMarkers().Holds )
    {
        const VenueHold* hold = entity ? entity->TryGetComponent<VenueHold>() : nullptr;
        if( !hold || !hold->IsEnabled() || !VenueDisplay::Active( entity, m_montage != nullptr ) )
        {
            continue;
        }
        Transform& transform = entity->GetComponent<Transform>();
        if( std::abs( transform.GetWorldScale().y ) < 0.5f )
        {
            continue;
        }
        m_band.Hold( static_cast<int>( hold->Member ), static_cast<int>( hold->Hand ), transform.GetWorldPosition(), transform.GetWorldRotation().InternalQuat, hold->Grip, hold->Watch );
    }
}


Vector3 VenueShow::StoryPull()
{
    // What pulls at the venue, in the world: its VenueLens marker (the black hole); with none,
    // a point far overhead.
    if( m_scene.IsLoaded() )
    {
        for( const EntityHandle& entity : m_scene.GetMarkers().Lenses )
        {
            if( entity && entity->HasComponent<VenueLens>() )
            {
                return entity->GetComponent<Transform>().GetWorldPosition();
            }
        }
    }
    return m_root ? m_root->GetComponent<Transform>().TransformPoint( Vector3( 0.f, 400.f, 0.f ) ) : Vector3( 0.f, 400.f, 0.f );
}


double VenueShow::StoryFlagLands( const std::string& inFlag ) const
{
    // (A flag set from before the song is in m_storyLanding long before it: it lands at 0.)
    double at = -1.0;
    for( const auto& [flag, landed] : m_storyLanding )
    {
        if( flag == inFlag )
        {
            at = std::max( landed, 0.0 );
        }
    }
    return at;
}


bool VenueShow::PullOnScreen( Vector3& outScreen )
{
    const EntityHandle& main = m_director.MainCamera();
    if( !IsActive() || !main || !main->HasComponent<Camera>() )
    {
        return false;
    }
    Transform& transform = main->GetComponent<Transform>();
    Camera& camera = main->GetComponent<Camera>();
    // Once the hole is traced (after the first cross_ flag) it is the same way off for every
    // camera, as the sky is (Director::LensHole::Toward); before that, its marker.
    const Director::LensHole& hole = m_director.Hole();
    const Vector3 toward = hole.Traced && hole.Horizon > 0.f ? hole.Toward.Normalized() : ( StoryPull() - transform.GetWorldPosition() ).Normalized();
    const float x = toward.Dot( transform.Right() );
    const float y = toward.Dot( transform.Up() );
    const float z = toward.Dot( transform.Front() );
    // The picture is the middle of what the camera films while the lens bends (LensOverscan).
    const float tanHalf = std::tan( camera.GetFOV() * 3.14159265f / 360.f ) / std::max( m_director.LensOverscan(), 0.1f );
    const float aspect = std::max( camera.GetAspectRatio(), 0.1f );
    // Off to the side or behind: out past the edge on that side.
    const float ahead = std::max( z, 0.05f );
    outScreen = Vector3( std::clamp( x / ( ahead * tanHalf * aspect ), -4.f, 4.f ), std::clamp( y / ( ahead * tanHalf ), -4.f, 4.f ), z );
    return true;
}


void VenueShow::UpdateStoryTaken( double inSeconds )
{
    // The taken_ flags: the house goes a guest at a time, toward what pulls (Crowd::SetTaking).
    if( !m_crowd.Taking() || !m_crowdFloor || m_crowdShown == 0.f || !m_crowdFloor->IsActiveSelf() )
    {
        return;
    }
    Transform& floor = m_crowdFloor->GetComponent<Transform>();
    if( floor.GetScale().x < 0.5f )
    {
        // (crowd_gone has the floor itself on its way out.)
        return;
    }
    const Vector3 pull = floor.InverseTransformPoint( StoryPull() );
    if( m_crowd.NeedsTakingPlan( inSeconds ) )
    {
        // Nobody flies through the band where it stands, or through a camera: the venue's own
        // spots that are on show, and each story shot's move from its first spot to its last.
        std::vector<Crowd::Avoid> avoid;
        for( int member = 0; member < VenueData::MemberCount; ++member )
        {
            if( m_band.HasMember( member ) )
            {
                const Vector3 feet = floor.InverseTransformPoint( m_root->GetComponent<Transform>().TransformPoint( m_band.FeetOf( member ) ) );
                avoid.push_back( { feet + Vector3( 0.f, 0.6f, 0.f ), feet + Vector3( 0.f, 2.4f, 0.f ), 3.2f } );
            }
        }
        const VenuePlan::CameraSpot* before = nullptr;
        for( const VenuePlan::CameraSpot& spot : m_plan.Cameras )
        {
            if( !spot.Shown() )
            {
                continue;
            }
            // ("story/<flag>/..." spots in a row with one flag are one shot's waypoints.)
            const auto shot = []( const std::string& inTag ) { return inTag.rfind( "story/", 0 ) == 0 ? inTag.substr( 0, inTag.find( '/', 6 ) ) : std::string(); };
            const bool joined = before && !shot( spot.Tag ).empty() && shot( spot.Tag ) == shot( before->Tag );
            avoid.push_back( { joined ? before->Eye : spot.Eye, spot.Eye, 2.6f } );
            before = &spot;
        }
        m_crowd.PlanTaking( pull, avoid, inSeconds );
        if( CommandLine::Has( "--highway-log" ) )
        {
            BRUH_FMT( "Venue: the house is taken a guest at a time, %d posed and %d mob round %d things, from %.1f s to %.1f s", static_cast<int>( m_crowd.Size() ), static_cast<int>( m_crowd.MobSize() ),
                static_cast<int>( avoid.size() ), m_storyTaken.front().At, m_storyTaken.back().At );
        }
    }
    m_crowd.Take( pull, inSeconds );
}


void VenueShow::UpdateStoryCrowd( double inSeconds, float inDeltaTime )
{
    UpdateStoryTaken( inSeconds );
    // crowd_gone: the house is taken away (the room it stood in is gone), until crowd_back.
    // Shrunk to nothing over a couple of seconds from the venue's origin, then switched off:
    // nobody is drawn or posed while there is nobody there.
    if( !m_crowdFloor )
    {
        return;
    }
    constexpr float kLeaveSeconds = 2.f;
    const bool gone = StoryFlagSet( "crowd_gone", inSeconds ) && !( StoryFlagSet( "crowd_back", inSeconds ) && StoryFlagTime( "crowd_back" ) >= StoryFlagTime( "crowd_gone" ) );
    const bool jumped = inSeconds < m_crowdSeconds - 0.05 || inSeconds - m_crowdSeconds > 1.0;
    m_crowdSeconds = inSeconds;
    const float previous = m_crowdShown;
    m_crowdShown = VenueDisplay::StepVisibility( previous, !gone, inDeltaTime, kLeaveSeconds, m_montage || jumped );
    if( previous == m_crowdShown && !jumped ) return;
    const float eased = m_crowdShown * m_crowdShown * ( 3.f - 2.f * m_crowdShown );
    m_crowdFloor->GetComponent<Transform>().SetScale( Vector3( eased > 0.f ? eased : 1.f ) );
    const bool off = m_crowdShown <= 0.f;
    if( m_crowdFloor->IsActiveSelf() == off )
    {
        m_crowdFloor->SetActive( !off );
        if( CommandLine::Has( "--highway-log" ) )
        {
            BRUH_FMT( "Venue: crowd switched %s at %.1f s", off ? "off" : "on", inSeconds );
        }
    }
}


std::string VenueShow::StoryCaption( double inSeconds ) const
{
    for( const StoryCaptionLine& line : m_storyCaptions )
    {
        if( inSeconds >= line.From && inSeconds < line.Until )
        {
            return line.Text;
        }
    }
    return std::string();
}


void VenueShow::StartAccent( double inSeconds, int inLevel )
{
    const auto& cues = m_scene.GetMarkers().Accents;
    if( cues.empty() || inSeconds < 0. ) return;
    double beat; int barBeat;
    VenueTiming::BeatAt( m_beats, m_bpm, inSeconds, beat, barBeat );
    // A major hit during an ordinary rally adds the remaining paper while the ball stays in flight.
    const bool upgrade = m_accentPlaying;
    if( upgrade ? inLevel <= m_accentLevel : beat - m_accentBeat < 8. ) return;
    if( !upgrade ) m_accentBeat = beat;
    m_accentLevel = inLevel;
    m_accentPlaying = true;
    for( const auto& e : cues )
    {
        if( !e ) continue;
        auto* cue = e->TryGetComponent<VenueAccent>();
        auto* particles = e->TryGetComponent<ParticleSystem>();
        if( !cue || !particles ) continue;
        const int full = std::clamp( cue->Particles, 0, 512 );
        const int count = inLevel >= 2 ? full : full / 2;
        particles->Burst( count - ( upgrade ? full / 2 : 0 ) );
    }
    if( CommandLine::Has( "--highway-log" ) ) BRUH_FMT( "Venue: scene accent level %d at beat %.2f", inLevel, beat );
}


void VenueShow::SampleAccents( double inBeat )
{
    const bool fullLighting = CommandLine::GetInt( "--stage-lights", GameSettings::GetInstance().StageLighting ) >= 2;
    float progress = 1.f;
    for( const auto& e : m_scene.GetMarkers().Accents )
    {
        if( !e ) continue;
        const auto* cue = e->TryGetComponent<VenueAccent>();
        auto* seq = e->TryGetComponent<Sequence>();
        if( !cue ) continue;
        const float fraction = std::clamp( static_cast<float>( inBeat - m_accentBeat ) / std::clamp( cue->Beats, 1.f, 32.f ), 0.f, 1.f );
        if( seq ) seq->Seek( cue->FullLightingOnly && !fullLighting ? 0.f : fraction * seq->GetDuration() );
        progress = std::min( progress, fraction );
    }
    m_director.SetAccentPhase( progress );
    m_accentPlaying = progress < 1.f;
}


void VenueShow::BigMoment( double inSeconds, int inLevel )
{
    // Not while the last one is still ringing (a peak may still top a lift).
    const double since = inSeconds - m_lastMoment;
    if( since >= 0. && since < ( inLevel >= 2 ? 3.0 : 12.0 ) )
    {
        return;
    }
    m_lastMoment = inSeconds;
    StartAccent( inSeconds, inLevel );
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Venue: big moment (level %d) at %.2f s, hype %.2f", inLevel, inSeconds, m_hype );
    }
    if( inLevel >= 2 )
    {
        // A peak: everything goes off, and the cameras take a hero shot for two measures.
        m_fx.Fire( StageFx::Moment::Peak );
        m_lights.Accent( 1.f );
        if( !m_director.HasPeakShots() || m_scene.GetMarkers().Accents.empty() ) m_director.OnBigMoment( inSeconds, 8.f * 60.f / m_bpm );
        m_director.Kick( 1.f );
        m_crowd.OnCheer( 1.f );
    }
    else
    {
        // A lift: the jets and a hit on the blinders.
        m_fx.Fire( StageFx::Moment::Lift );
        m_lights.Accent( 0.7f );
        m_director.Kick( 0.5f );
        m_crowd.OnCheer( 0.5f );
    }
}


void VenueShow::LogUpdateCost( std::chrono::steady_clock::time_point inStarted )
{
    // --highway-log: what the venue costs on the main thread, every five seconds.
    static const bool kLog = CommandLine::Has( "--highway-log" );
    if( kLog )
    {
        m_updateMs += std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - inStarted ).count();
        if( ++m_updateFrames >= 300 )
        {
            BRUH_FMT( "Venue: update %.2f ms a frame (%s, crowd %d, shot %s, look %s)", m_updateMs / m_updateFrames, StyleName( m_style ), static_cast<int>( m_crowd.Size() ),
                m_director.CurrentShot().c_str(), m_director.CurrentLook().empty() ? "-" : m_director.CurrentLook().c_str() );
            m_updateMs = 0.0;
            m_updateFrames = 0;
        }
    }
}


void VenueShow::OnHit( PadId inPad )
{
    m_lights.OnHit( inPad );
    if( inPad == PadId::Bass ) m_kick = 1.f;
    m_moodPlayed = true;
    m_moodHitShare += ( 1.f - m_moodHitShare ) * 0.1f;
    ++m_moodStreak;
    m_lastHitAt = m_lastSeconds;
    if( inPad == PadId::Bass || inPad == PadId::Crash1 || inPad == PadId::Crash2 || inPad == PadId::China || inPad == PadId::Splash )
    {
        m_lastAccentAt = m_lastSeconds;
    }
}


void VenueShow::OnMiss()
{
    m_lights.OnMiss();
    m_crowd.OnMiss();
    m_moodPlayed = true;
    m_moodHitShare -= m_moodHitShare * 0.1f;
    m_moodStreak = 0;
    m_lastMissAt = m_lastSeconds;
}


void VenueShow::OnStreak( int inCombo )
{
    // Every fifty in a row gets a cheer and a lift; reaching the top multiplier and every
    // hundred set the whole show off (BigMoment keeps them from piling up).
    if( inCombo > 0 && inCombo % 50 == 0 )
    {
        m_crowd.OnCheer( std::min( 1.f, 0.5f + inCombo / 400.f ) );
        // A peak for the player at most every 45 seconds, so a flawless run doesn't wear the
        // confetti out: the hundreds in between are lifts.
        const bool peak = inCombo % 100 == 0 && m_lastSeconds - m_lastPlayerPeak > 45.0;
        if( peak ) m_lastPlayerPeak = m_lastSeconds;
        m_pendingMoment = std::max( m_pendingMoment, peak ? 2 : 1 );
    }
    else if( inCombo == 30 && m_lastSeconds - m_lastPlayerPeak > 45.0 )
    {
        m_lastPlayerPeak = m_lastSeconds;
        m_pendingMoment = std::max( m_pendingMoment, 2 );
    }
}
