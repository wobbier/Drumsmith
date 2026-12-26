#include <Cores/NoteHighwayCore.h>
#include <Components/Transform.h>
#include "Events/GameEvents.h"
#include "CoreGame/TrackList.h"
#include "CoreGame/BeatGrid.h"
#include "Engine/World.h"
#include "Components/NoteTrigger.h"
#include "Core/Assert.h"
#include "Core/CommandLine.h"
#include "Engine/Engine.h"
#include "Editor/PadBindings.h"
#include "Mathf.h"
#include "Cores/SceneCore.h"
#include "Cores/UI/RmlUiCore.h"
#include "Components/Graphics/Mesh.h"
#include "Materials/StandardMaterial.h"
#include "CoreGame/CustomTrackDefineTest.h"
#include "Config/GameSettings.h"
#include "Config/PlayerProfile.h"
#include "CoreGame/Progression.h"
#include "CoreGame/GigSession.h"
#include "CoreGame/Practice.h"
#include "Input/TouchBar.h"
#include "CoreGame/Calibration.h"
#include "CoreGame/ClickTrack.h"
#include "CoreGame/HighwayWreck.h"
#include "CoreGame/BandSession.h"
#include "Components/Camera.h"
#include "Venue/VenueLayout.h"
#include "UI/FinaleCredits.h"
#include "ECS/Core.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include "Utils/GUID.h"
#if USING( ME_DEBUG_PANELS )
#include <imgui.h>
#endif
#include "VFS/VFS.h"

namespace
{
    // Puts inEntity and everything under it on the highway's layer (VenueLayout::kHighwayLayer), the
    // only one its camera draws over a venue. A Model's nodes loaded later take its layer.
    void MarkHighway( const EntityHandle& inEntity )
    {
        if( !inEntity )
        {
            return;
        }
        inEntity->SetLayer( VenueLayout::kHighwayLayer );
        if( Transform* transform = inEntity->TryGetComponent<Transform>() )
        {
            for( Transform* child : transform->GetChildren() )
            {
                if( child )
                {
                    MarkHighway( child->Parent );
                }
            }
        }
    }

    constexpr const char* kModel = "in_game";
    // Lanes left to right, as a kit sits in front of the drummer. The hi-hat's open and closed
    // notes share a column (and either pad hits either), and the kick is a bar across all of them.
    // The hi-hat pedal has no column: its notes are low bars in the hi-hat's.
    constexpr PadId kColumnOrder[] = { PadId::Crash1, PadId::ClosedHiHat, PadId::Splash, PadId::Snare, PadId::HighTom, PadId::MidTom, PadId::FloorTom, PadId::Ride, PadId::Crash2, PadId::China };
    // The widest the lanes may get at the strike bar (world units), and the most room one lane takes.
    constexpr float kMaxHighwayWidth = 8.f;
    constexpr float kMaxLaneSpacing = 1.8f;
    // Tom lanes are this much of a full lane: toms are the plainest notes to read, and slimmer
    // tom columns keep a full kit's highway from sprawling.
    constexpr float kTomLaneScale = 0.7f;
    bool IsTom( PadId inPad )
    {
        return inPad == PadId::HighTom || inPad == PadId::MidTom || inPad == PadId::FloorTom;
    }
    // Width at scale 1 of the unit cube the strike bar (Example.lvl's "Bar") uses. The note models
    // are one unit wide too (Tools/NoteAssets/build.py).
    constexpr float kBarMeshWidth = 1.f;
    // Steering the song clock toward FMOD's position: how long the clock takes to close the gap
    // (a time constant, spread over the frames between mixer updates rather than stepped at
    // each one), and the error past which the clock jumps (a hitch, a seek).
    constexpr double kClockCorrectionSeconds = 0.1;
    constexpr double kClockSnapMs = 120.0;
    // MIDI hits older than this when read are judged as if they arrived this long ago.
    constexpr double kMaxInputAgeMs = 250.0;
    // The note models (Tools/NoteAssets/build.py): one unit wide with their base at y = 0, so a
    // note's scale is its width, and 1 in height and depth is the size they were drawn at.
    constexpr const char* kDrumGemPrefab = "Assets/Prefabs/Notes/DrumGem.prefab";
    constexpr const char* kCymbalPrefab = "Assets/Prefabs/Notes/CymbalGem.prefab";
    constexpr const char* kOpenHiHatPrefab = "Assets/Prefabs/Notes/CymbalRing.prefab";
    constexpr const char* kKickPrefab = "Assets/Prefabs/Notes/KickBar.prefab";
    // Where each model's top is, and how deep its top is front to back (for the technique markings).
    constexpr float kGemTop = 0.25f;
    constexpr float kGemTopDepth = 0.2f;
    constexpr float kCymbalBellTop = 0.18f;
    constexpr float kCymbalBowTop = 0.06f;
    constexpr float kCymbalDepth = 0.5f;
    // Heights above the lane (the highway's surface is at -0.06). The kick lies on the surface
    // (0.03 thick), the drums stand just clear of its top so a kick on their beat passes under
    // them whole, and the cymbals float over both.
    constexpr float kKickBase = -0.055f;
    constexpr float kGemBase = -0.02f;
    constexpr float kCymbalBase = 0.05f;
    // The target pads at the strike line: centre height, thickness, depth front to back.
    constexpr float kTargetPadY = -0.03f;
    constexpr float kTargetPadHeight = 0.05f;
    constexpr float kTargetPadDepth = 0.45f;
    // The strike bar (Example.lvl's "Bar", lit orange by a kick): a thin line across the lanes,
    // lying under the target pads and every note. It's shallower than a pad, so a pad hides it
    // completely and it shows only in the gaps between the pads.
    constexpr float kStrikeBarY = -0.05f;
    constexpr float kStrikeBarHeight = 0.016f;
    constexpr float kStrikeBarDepth = 0.12f;
    static_assert( kStrikeBarY + kStrikeBarHeight * 0.5f < kTargetPadY + kTargetPadHeight * 0.5f, "the strike bar must stay under the target pads" );
    static_assert( kStrikeBarDepth < kTargetPadDepth, "a target pad must cover the strike bar front to back" );
    static_assert( kStrikeBarY + kStrikeBarHeight * 0.5f < kGemBase, "the strike bar must stay under the drum notes" );
    static_assert( kStrikeBarY + kStrikeBarHeight * 0.5f < kKickBase + 0.03f, "the strike bar must stay under the kick (KickBar.obj is 0.03 thick)" );
    static_assert( kStrikeBarY - kStrikeBarHeight * 0.5f >= -0.06f, "the strike bar must stay on the highway's surface (top at -0.06)" );
    // A note's colour is its glow: the models' textures leave only the pale base to the material's
    // own colour (kNoteTrim), and the rest to the emissive colour (the scene has no lights).
    constexpr float kNoteTrim = 0.85f;
    constexpr float kGemGlow = 1.f;
    constexpr float kGhostGlow = 0.6f;
    constexpr float kAccentGlow = 1.3f;
    // Highway pieces (world units): the surface runs this far ahead of the strike bar.
    constexpr float kHighwayLength = 120.f;
    constexpr float kHighwayBehind = 6.f;
    constexpr float kPadFlashSeconds = 0.15f;
    // How brightly a pad lights for a hit that wasn't a Perfect.
    constexpr float kOffFlash = 0.55f;
    // The streak callout: it pops in, holds, then fades.
    constexpr float kCalloutPopSeconds = 0.12f;
    constexpr float kCalloutHoldSeconds = 0.8f;
    constexpr float kCalloutFadeSeconds = 0.4f;
    // A practice loop that has played its passes (PracticeRequest::Passes) fades out over this.
    constexpr float kPracticeEndFadeSeconds = 0.5f;
    // The column flashes red briefly when an earned multiplier breaks.
    constexpr float kStreakRailOffset = 0.29f;
    constexpr float kStreakShakeSeconds = 0.24f;
    constexpr float kStreakBrokeSeconds = 0.45f;
    // How fast the score on screen runs up to the real one (per second, of what is left).
    constexpr float kScoreRollRate = 10.f;
    // The HUD's crowd meter eases to the meter's value over about this long, and its glow beats
    // this many times a second while the meter is in danger.
    constexpr float kCrowdEaseSeconds = 0.18f;
    constexpr float kCrowdPulseHz = 2.2f;
    // The crowd strip's lights: the streak strip's spacing and height over the deck.
    constexpr float kCrowdLightPitch = 0.48f;
    constexpr float kCrowdStripY = 0.035f;
    // The crowd meter trails the judge by the miss window and a chord's width at most; this much
    // further behind and it is waiting on a note it was never told about (CheckCrowdMeter).
    constexpr double kCrowdStallSlackMs = 5.0;
    constexpr const char* kHighwayBoxPrefab = "Assets/Prefabs/Highway/HighwayBox.prefab";
    // A note past the Perfect window but still hittable keeps this much of its base and glow.
    constexpr float kLateDim = 0.4f;
    constexpr float kLateGlow = 0.45f;
    // A missed note's grey.
    constexpr float kMissedGlow = 0.25f;
    // Ghost notes are smaller and dimmer, accents taller and brighter.
    constexpr uint8_t kGhostVelocity = 40;
    constexpr uint8_t kAccentVelocity = 120;


    // Two highways on screen (a guitarist beside the drums): the gap between their boards, and
    // the camera's field of view, a little wider than the scene's so both and their readouts fit
    // a 16:9 screen.
    constexpr float kBandGap = 1.6f;
    constexpr float kBandFov = 36.5f;
    // No wider than this, however many lanes the drums have, and the screen kept clear for the
    // readouts beside each board (vh).
    constexpr float kBandFovMax = 44.f;
    constexpr float kBandHudRoomVh = 36.f;
    // The gameplay camera's distance to the strike line along its view (Example.lvl: 10 up, 16
    // back, tilted 24 degrees), which with its field of view gives the HUD's vh per world unit.
    constexpr float kStrikeDepth = 18.68f;


    // The lane colour pushed away from grey: a note shows its colour as a glow, where a pale
    // colour (the hi-hat's yellow) would read as a dull one.
    Vector3 Vivid( const Vector3& inColor )
    {
        const float luma = inColor.x * 0.3f + inColor.y * 0.59f + inColor.z * 0.11f;
        const auto push = [luma]( float inChannel ) { return std::clamp( luma + ( inChannel - luma ) * 1.5f, 0.f, 1.f ); };
        return Vector3( push( inColor.x ), push( inColor.y ), push( inColor.z ) );
    }


    int Multiplier( int inCombo )
    {
        return std::min( 4, 1 + inCombo / 10 );
    }


    // 1234567 as "1,234,567".
    std::string Grouped( int inValue )
    {
        std::string text = std::to_string( inValue );
        for( int at = static_cast<int>( text.size() ) - 3; at > ( inValue < 0 ? 1 : 0 ); at -= 3 )
        {
            text.insert( static_cast<size_t>( at ), "," );
        }
        return text;
    }
}


NoteHighwayCore::NoteHighwayCore()
    : Base( ComponentFilter().Requires<Transform>().Requires<NoteTrigger>() )
{
    // Sample animated visibility before posing a figure or swapping it for a static double.
    RunsAfter( "SequenceCore" );
}


NoteHighwayCore::~NoteHighwayCore()
{
}


void NoteHighwayCore::Init()
{
}


void NoteHighwayCore::OnAddedToWorld()
{
    m_launchTrackSubscription = EventSubscription::Create<LaunchPlayTrackEvent>( [this]( const LaunchPlayTrackEvent& event ) {
        auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
        if( event.TrackID == Practice::kTrackId )
        {
            // A practice lesson: its chart is the session's, not a library song.
            if( Practice::GetInstance().IsActive() )
            {
                SetupTrack( Practice::GetInstance().Chart(), -1 );
            }
        }
        else if( event.TrackID == Calibration::kTrackId )
        {
            if( Calibration::GetInstance().IsActive() )
            {
                SetupTrack( Calibration::GetInstance().Chart(), -1 );
            }
        }
        else if( event.TrackIndex >= 0 && event.TrackIndex < static_cast<int>( tracks.size() ) )
        {
            SetupTrack( PlayChart( event.TrackIndex, event.Version ), event.TrackIndex );
            m_drumStartPending = event.StartAtDrums && m_drumStartMs > 0.0;
        }
        return true;
    } );
    m_pauseTrackSubscription = EventSubscription::Create<InGamePauseCurrentTrack>( [this]( const InGamePauseCurrentTrack& ) {
        Pause();
    } );
    m_resumeTrackSubscription = EventSubscription::Create<InGameResumeCurrentTrack>( [this]( const InGameResumeCurrentTrack& ) {
        Resume();
    } );
    m_seekTrackSubscription = EventSubscription::Create<InGameSeekTrack>( [this]( const InGameSeekTrack& inEvent ) {
        const double lead = m_credits.Active ? m_venueShow.FinaleLeadInSeconds() * 1000.0 : 0.0;
        ScrubTo( static_cast<double>( inEvent.Fraction ) * ( SongLengthMs() + lead ) - lead );
    } );
    MidiDevice::GetInstance().OpenMidiDevice( GameSettings::GetInstance().PreferredMidiDevice );
    // Every HUD value exists before the document loads, so it never reloads for one.
    ResetScore();
#if USING( ME_DEBUG_PANELS )
    m_venuePanel = DebugPanels::Get().Add( "Venue/Venues", [this]() { DrawVenuePanel(); } );
#endif
}


void NoteHighwayCore::OnRemovedFromWorld()
{
    m_launchTrackSubscription.reset();
    m_pauseTrackSubscription.reset();
    m_resumeTrackSubscription.reset();
    m_seekTrackSubscription.reset();
#if USING( ME_DEBUG_PANELS )
    m_venuePanel.Reset();
    m_venuePanelPick.reset();
    m_venuePanelNext = false;
#endif
}


void NoteHighwayCore::OnStop()
{
    SavePerformance( "partial" );
    m_currentTrackPack.Stop();
    m_nextPack.Stop();
    m_fadingPack.Stop();
    BandSession::GetInstance().SetPlaying( false );
}


void NoteHighwayCore::OnEntityAdded( Entity& NewEntity )
{
}


void NoteHighwayCore::OnEntityRemoved( Entity& InEntity )
{
}


void NoteHighwayCore::OnStart()
{
    m_lanes.clear();

    SceneCore* scene = static_cast<SceneCore*>( GetWorld().GetCore( SceneCore::GetTypeId() ) );
    Transform* root = scene ? scene->GetRootTransform() : nullptr;
    const auto find = [root]( const char* inName ) -> EntityHandle {
        Transform* child = root ? root->GetChildByName( inName ) : nullptr;
        if( !child )
        {
            YIKES( std::string( "NoteHighwayCore: the scene has no '" ) + inName + "' entity" );
            return {};
        }
        return child->Parent;
    };
    // Scene entity names; the map is keyed by the charts' lane names (PadUtils::GetPadId).
    m_lanes["open_hh"] = find( "open_hh" );
    m_lanes["closed_hh"] = find( "closed_hh" );
    m_lanes["snare1"] = find( "Snare1" );
    m_lanes["crash1"] = find( "Crash1" );
    m_lanes["crash2"] = find( "crash2" );
    m_lanes["bass1"] = find( "Bass1" );
    m_lanes["ride1"] = find( "ride1" );
    m_lanes["tom1"] = find( "tom1" );
    m_lanes["tom2"] = find( "tom2" );
    m_lanes["tom3"] = find( "tom3" );
    TrackMover = find( "TrackMover" );
    // Pads the scene predates get a lane entity of their own.
    for( PadId pad : { PadId::HiHatPedal, PadId::Splash, PadId::China } )
    {
        const char* lane = PadUtils::GetPadId( pad );
        Transform* existing = root ? root->GetChildByName( lane ) : nullptr;
        if( existing )
        {
            m_lanes[lane] = existing->Parent;
            continue;
        }
        EntityHandle entity = GetWorld().CreateEntity( lane );
        if( entity )
        {
            entity->AddComponent<Transform>( lane );
            m_lanes[lane] = entity;
        }
    }
    // The whole highway scene is on the highway's layer (no venue is built yet; one that is, an
    // editor preview's, keeps its own).
    if( root )
    {
        for( Transform* child : root->GetChildren() )
        {
            if( child && child->GetName() != "Venue" )
            {
                MarkHighway( child->Parent );
            }
        }
    }
    for( const auto& [name, lane] : m_lanes )
    {
        MarkHighway( lane );
    }

    // --play-track <index> starts a track straight away (a gameplay scene opened on its own).
    // --play-version <id or kind> picks one of its charts ("sheetmusic", "chartgen", "root").
    if( CommandLine::Has( "--play-track" ) && !m_trackData )
    {
        const int index = CommandLine::GetInt( "--play-track", 0 );
        auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
        if( index >= 0 && index < static_cast<int>( tracks.size() ) )
        {
            // --practice-speed <percent> and --practice-sections <first>[-<last>] (indices into the
            // song's sections, from 0) play it as song practice; --practice-passes <n> ends the
            // run after n passes of the loop, --practice-raw-pitch leaves the pitch to follow the speed.
            if( CommandLine::Has( "--practice-speed" ) || CommandLine::Has( "--practice-sections" ) )
            {
                PracticeRequest request;
                request.TrackIndex = index;
                request.SpeedPercent = CommandLine::GetInt( "--practice-speed", 100 );
                const std::string sections = CommandLine::GetString( "--practice-sections" );
                if( !sections.empty() )
                {
                    const size_t dash = sections.find( '-' );
                    request.FirstSection = std::atoi( sections.c_str() );
                    request.LastSection = dash == std::string::npos ? request.FirstSection : std::atoi( sections.c_str() + dash + 1 );
                }
                request.KeepPitch = !CommandLine::Has( "--practice-raw-pitch" );
                request.Passes = CommandLine::GetInt( "--practice-passes", 0 );
                // --practice-setup opens the practice panel before the first pass, as the menus do.
                request.Setup = CommandLine::Has( "--practice-setup" );
                PracticeSession::Request( request );
            }
            SetupTrack( PlayChart( index, CommandLine::GetString( "--play-version" ) ), index );
            m_drumStartPending = CommandLine::Has( "--start-at-drums" ) && m_drumStartMs > 0.0;
        }
    }
    // --practice <lesson index> [--practice-bpm <bpm>] starts a practice lesson the same way.
    if( CommandLine::Has( "--practice" ) && !m_trackData )
    {
        Practice& practice = Practice::GetInstance();
        const int lesson = CommandLine::GetInt( "--practice", 0 );
        const int bpm = lesson >= 0 && lesson < static_cast<int>( practice.Lessons().size() ) ? practice.Lessons()[lesson].Bpm : 80;
        if( practice.Begin( lesson, CommandLine::GetInt( "--practice-bpm", bpm ), 8 ) )
        {
            SetupTrack( practice.Chart(), -1 );
        }
    }
    // --calibrate starts the delay calibration; with --highway-autoplay <ms> every beat of both
    // parts is hit that late, so the results should read that many ms.
    if( CommandLine::Has( "--calibrate" ) && !m_trackData && Calibration::GetInstance().Begin() )
    {
        SetupTrack( Calibration::GetInstance().Chart(), -1 );
    }
}


int NoteHighwayCore::LaneOf( PadId inPad )
{
    return inPad == PadId::OpenHiHat ? static_cast<int>( PadId::ClosedHiHat ) : static_cast<int>( inPad );
}


TrackData& NoteHighwayCore::PlayChart( int inTrackIndex, const std::string& inRequested ) const
{
    const std::string requested = inRequested.empty() ? GigSession::GetInstance().StoryVersion( inTrackIndex ) : inRequested;
    return TrackDatabase::GetInstance().PlayVersion( inTrackIndex, requested );
}


void NoteHighwayCore::CutStoryNotes( TrackData& ioTrackData )
{
    // A story song can stop its chart early (ProgressionStorySong::NotesUntil): from that cue the
    // song has no notes, the highway goes down as it does after any last note, and the venue has
    // the rest of the recording to itself. The chart on disk is not touched (it was just read
    // again), so the song is whole anywhere else it is played.
    VenueShow::StagePreviewStory();
    const VenueRegistry::StoryStage& stage = VenueRegistry::Story();
    if( !stage.Active() || stage.NotesUntil.empty() || ioTrackData.m_noteData.empty() )
    {
        return;
    }
    float first = ioTrackData.m_noteData.front().m_triggerTime;
    float last = first;
    for( const NoteData& note : ioTrackData.m_noteData )
    {
        first = std::min( first, note.m_triggerTime );
        last = std::max( last, note.m_triggerTime );
    }
    const double until = VenueShow::StoryCueTime( ioTrackData.m_venue, stage.NotesUntil, std::max( last + 4.f, ioTrackData.m_duration ), first, last );
    const size_t before = ioTrackData.m_noteData.size();
    ioTrackData.m_noteData.erase( std::remove_if( ioTrackData.m_noteData.begin(), ioTrackData.m_noteData.end(),
        [until]( const NoteData& inNote ) { return static_cast<double>( inNote.m_triggerTime ) > until; } ), ioTrackData.m_noteData.end() );
    // (The drummer's own hands too, where the chart has them written out.)
    std::vector<VenueData::DrumHitData>& hits = ioTrackData.m_venue.m_drumHits;
    hits.erase( std::remove_if( hits.begin(), hits.end(), [until]( const VenueData::DrumHitData& inHit ) { return static_cast<double>( inHit.m_time ) > until; } ), hits.end() );
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: the story stops the chart at %.2f s (%s): %d of %d notes left", until, stage.NotesUntil.c_str(), static_cast<int>( ioTrackData.m_noteData.size() ), static_cast<int>( before ) );
    }
}


void NoteHighwayCore::SetupTrack( TrackData& inTrackData, int inTrackIndex, bool inContinue )
{
    // A hand-off brings the next song's audio, opened during the tail.
    AudioPack preloaded;
    const bool havePreload = inContinue && m_nextTrack == inTrackIndex;
    if( havePreload )
    {
        preloaded = std::move( m_nextPack );
    }
    m_nextPack = AudioPack();
    m_nextTrack = -1;
    m_inShowTail = false;
    ShutdownTrack();
    m_trackData = &inTrackData;
    m_trackIndex = inTrackIndex;
    m_trackVersion = inTrackIndex >= 0 ? inTrackData.VersionId() : std::string();

    // A library song's notes are on disk; a practice lesson's chart (and the calibration's) was
    // built in memory.
    if( !inTrackData.m_practice && !inTrackData.m_calibration )
    {
        inTrackData.LoadNoteData();
        CutStoryNotes( inTrackData );
    }
    m_calibrating = inTrackData.m_calibration;
    m_lastTapMs = m_autoTapsToMs = -1e9;
    BuildNotes();
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: playing %s (track %d), chart '%s' (%s) in %s", inTrackData.m_trackName.c_str(), inTrackIndex, inTrackData.VersionId(), inTrackData.m_chartKind.c_str(), inTrackData.GetDirectory().c_str() );
    }

    const GigSession& session = GigSession::GetInstance();
    // The song is still a normal playable chart in the library. The booked film
    // needs its notes to animate the musicians, but has no playable instruments.
    m_credits.Active = session.IsCreditsSong() && session.CurrentTrack() == inTrackIndex;
    if( m_credits.Active && !CommandLine::Has( "--venue-capture-highway" ) )
    {
        m_venueShow.SetPresentation( VenueShow::Presentation::VenueOnly );
    }
    else
    {
        BuildHighway();
        if( !m_calibrating )
        {
            BuildStreakMeter();
            BuildCrowdMeter();
            BuildBeatLines();
        }
        SetupGuitar();
    }
    // Song practice: a request waiting for this track (PracticeSession::Request). Any other
    // track starting drops the request, so it can't turn a later play into practice.
    // A gig's song is never practice: a request left over from earlier must not swallow it.
    const bool practicable = !inContinue && !inTrackData.m_practice && !inTrackData.m_calibration && !GigSession::GetInstance().IsActive();
    const PracticeRequest* practiceRequest = practicable ? PracticeSession::RequestFor( inTrackIndex, TrackDatabase::FavoriteKey( inTrackData ) ) : nullptr;
    if( practiceRequest )
    {
        BeginPractice( *practiceRequest );
    }
    else
    {
        PracticeSession::ClearRequest();
    }
    m_drumStartPending = false;
    m_drumStartMs = !m_credits.Active && !inContinue && !inTrackData.m_practice && !m_calibrating && !m_songPractice.IsActive()
                    && !m_guitar.IsActive() && !session.IsContinuous() && !session.RetryStartsOver()
                    ? BeatGrid::DrumStart( inTrackData ) * 1000.0 : 0.0;
    // A play: the venue's ambience (a crowd waiting) runs through the load and count-in. A show
    // carries straight on: nobody is waiting.
    m_venueShow.SetAmbienceWanted( !inContinue || m_credits.Active );
    BuildVenue();

    // A silent offline reel can take much longer to draw than the recording lasts. Treat it
    // as a preview so the mixer, results and score callouts never interrupt the final shot.
    if( !m_songPractice.IsActive() && m_venueShow.IsOfflineFinaleCapture() )
    {
        m_credits = {};
        m_currentTrackPack = AudioPack();
        if( !CommandLine::Has( "--venue-capture-highway" ) ) ShutdownGuitar();
        m_songState = SongState::Capture;
        m_songTimeMs = m_venueShow.CaptureSeconds() * 1000.0;
        m_previewRearm = true;
        m_isPaused = false;
        m_lyrics.Clear();
        m_lyricsWarmed = false;
        ResetScore();
        return;
    }

    // (Still opening, it may be: Loading waits for it.)
    m_currentTrackPack = havePreload ? std::move( preloaded ) : AudioPack( inTrackData );
    if( m_songPractice.IsActive() )
    {
        ApplyPracticeSpeed();
    }
    m_metronomeTried = false;
    UpdateMetronome();
    m_continued = inContinue;
    if( inContinue )
    {
        // The show's score, streak and counts run on; this song's own start from here.
        m_songStart = { m_score, m_perfect, m_great, m_good, m_missed };
        m_songMaxCombo = 0;
        m_skippedAhead = false;
        m_usedNoFail = false;
        m_resultNews.clear();
        m_resultBests.clear();
        m_resultUnlocks.clear();
        m_resultGig.clear();
        m_resultFunds.clear();
        m_verdict = 0;
        m_verdictDetail.clear();
        m_verdictNote.clear();
    }
    else
    {
        ResetScore();
    }
    // A story set's song gets its crowd meter, fresh for every song (a show's next one too).
    if( !m_credits.Active )
    {
        BeginPerformance();
        BeginCrowdMeter();
        // (Once the venue knows when the story's flags land, and the crowd meter is armed.)
        PlanWreck();
    }
    m_songState = SongState::Loading;
    // At least kLeadInMs of silence, and enough that a song whose drums come in straight away still
    // gets a full countdown before its first note. A show's next song only waits as long as its
    // first note needs to be read.
    // (The lead-in and the countdown are the player's time: at a practice speed they cover less of the song.)
    m_songTimeMs = inContinue ? -std::max( 0.0, kShowReadMs - m_countInMs ) : -std::max( SongMs( kLeadInMs ), SongMs( kCountdownMs ) - m_countInMs );
    // After Contact the camera leaves the dark TV while the stems are still held. Using
    // the existing negative song clock preserves pause, seek and the first note's timing.
    const double opening = m_songPractice.IsActive() ? 0.0 : m_venueShow.FinaleLeadInSeconds();
    m_songTimeMs = std::min( m_songTimeMs, -opening * 1000.0 );
    m_isPaused = false;
    // The highway fades in for the song's first note (UpdateHighwayRests); a show's next song
    // normally finds it as the last one left it. The TV starts with the whole screen.
    if( !inContinue || opening > 0.0 )
    {
        m_highwayShown = 0.f;
        m_venueShow.SetHighwayShown( 0.f );
    }
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        ui->ModelSetString( kModel, "track_title", inTrackData.m_trackName );
        ui->ModelSetString( kModel, "track_artist", inTrackData.m_artistName );
        ui->ModelSetNumber( kModel, "track_index", inTrackIndex );
        // The results compare the entire show's best streak against all its notes.
        const int previous = m_songStart.Perfect + m_songStart.Great + m_songStart.Good + m_songStart.Missed;
        ui->ModelSetNumber( kModel, "total_notes", previous + m_totalNotes );
        ui->ModelSetNumber( kModel, "practice", inTrackData.m_practice );
    }
    m_lyrics.Clear();
    m_lyricsWarmed = false;
    // A lesson's sticking is its lyric line, whatever the lyrics setting says.
    if( !m_credits.Active && ( GameSettings::GetInstance().LyricsOnHud() || inTrackData.m_practice ) )
    {
        m_lyrics.Build( inTrackData.m_venue.m_lyrics, inTrackData.m_venue.m_vocalPhrases, inTrackData.m_venue.m_vocalNotes );
    }
    m_lyricSung.clear();
    m_lyricRest.clear();
    m_lyricNext.clear();
}


void NoteHighwayCore::BuildVenue()
{
    if( TrackMover && m_trackData )
    {
        Transform& mover = TrackMover->GetComponent<Transform>();
        Transform* camera = mover.GetChildByName( "Main Camera" );
        m_venueShow.Build( GetWorld(), *m_trackData, camera ? camera->Parent : EntityHandle() );
    }
}


#if USING( ME_DEBUG_PANELS )
void NoteHighwayCore::DrawVenuePanel()
{
    if( !m_venueShow.IsActive() )
    {
        ImGui::TextDisabled( "No venue is up: play a song with Settings > Venue on." );
        return;
    }
    const std::vector<VenueShow::VenueStop> stops = VenueShow::Stops( m_venuePanelHidden );
    std::string showing = m_venueShow.GetSceneId();
    for( const VenueShow::VenueStop& stop : stops )
    {
        if( m_venueShow.IsShowing( stop ) )
        {
            showing = stop.Label;
        }
    }
    ImGui::Text( "Showing: %s", showing.c_str() );
    if( !m_venueShow.GetPlan().Wind.Velocity.IsZero() )
    {
        const Vector3& wind = m_venueShow.GetWindVelocity();
        ImGui::Text( "Wind %.1f m/s  (X %.1f, Y %.1f, Z %.1f)", wind.Length(), wind.x, wind.y, wind.z );
    }
    if( ImGui::Button( "Next (F7)" ) )
    {
        m_venuePanelNext = true;
    }
    ImGui::SameLine();
    ImGui::Checkbox( "Hidden venues", &m_venuePanelHidden );
    ImGui::SetNextItemWidth( -1.f );
    ImGui::InputTextWithHint( "##VenueFilter", "Filter", m_venuePanelFilter, sizeof( m_venuePanelFilter ) );
    const auto lower = []( std::string inText ) {
        std::transform( inText.begin(), inText.end(), inText.begin(), []( unsigned char inChar ) { return static_cast<char>( std::tolower( inChar ) ); } );
        return inText;
    };
    const std::string filter = lower( m_venuePanelFilter );
    if( ImGui::BeginChild( "##VenueList", ImVec2( 0.f, ImGui::GetTextLineHeightWithSpacing() * 16.f ), ImGuiChildFlags_Border ) )
    {
        bool scenes = false;
        for( size_t i = 0; i < stops.size(); ++i )
        {
            const VenueShow::VenueStop& stop = stops[i];
            if( !filter.empty() && lower( stop.Label ).find( filter ) == std::string::npos && lower( stop.SceneId ).find( filter ) == std::string::npos )
            {
                continue;
            }
            if( !stop.SceneId.empty() && !scenes )
            {
                scenes = true;
                ImGui::SeparatorText( "Scenes" );
            }
            ImGui::PushID( static_cast<int>( i ) );
            const std::string label = stop.Hidden ? stop.Label + "  (hidden)" : stop.Label;
            if( ImGui::Selectable( label.c_str(), m_venueShow.IsShowing( stop ) ) )
            {
                m_venuePanelPick = stop;
            }
            if( !stop.SceneId.empty() && ImGui::IsItemHovered() )
            {
                ImGui::SetTooltip( "%s\n%s", stop.SceneId.c_str(), stop.ScenePath.c_str() );
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
}


void NoteHighwayCore::ApplyVenuePanelPick()
{
    if( m_venuePanelNext )
    {
        m_venuePanelNext = false;
        m_venueSwapTimer = 0.f;
        m_venueShow.NextStyle();
    }
    if( m_venuePanelPick )
    {
        const VenueShow::VenueStop stop = *m_venuePanelPick;
        m_venuePanelPick.reset();
        m_venueSwapTimer = 0.f;
        m_venueShow.ShowStop( stop );
    }
}
#endif


void NoteHighwayCore::BuildNotes( bool inStandIns )
{
    TrackData& inTrackData = *m_trackData;
    // A crash 2, splash or china note whose pad nothing is bound to (no key, no MIDI note) is
    // played on the crash, or dropped where the crash already has a note that millisecond. Decided
    // from the bindings in force now: a rebind takes effect when the notes are next built.
    std::vector<std::pair<uint32_t, PadId>> chartPads;
    chartPads.reserve( inTrackData.m_noteData.size() );
    for( const NoteData& note : inTrackData.m_noteData )
    {
        chartPads.push_back( { static_cast<uint32_t>( std::lround( static_cast<double>( note.m_triggerTime ) * 1000.0 ) ), note.m_editorLane } );
    }
    std::array<bool, PadId::COUNT> bound;
    bound.fill( true );
    if( inStandIns )
    {
        bound = PadMappingStorage::GetInstance().BoundPads();
    }
    const std::vector<PadId> played = PadStandIn::PlayedPads( chartPads, bound );
    const auto playedPad = [&]( const NoteData& inNote ) { return played[&inNote - inTrackData.m_noteData.data()]; };

    for( const NoteData& note : inTrackData.m_noteData )
    {
        const PadId pad = playedPad( note );
        if( pad >= 0 && pad < PadId::COUNT )
        {
            NoteState state;
            state.ChartIndex = static_cast<int>( &note - inTrackData.m_noteData.data() );
            state.TimeMs = static_cast<double>( note.m_triggerTime ) * 1000.0;
            state.Pad = pad;
            state.Technique = note.m_articulation;
            m_laneNotes[LaneOf( pad )].Notes.push_back( state );
        }
    }
    LayoutLanes();

    std::array<size_t, PadId::COUNT> nextInLane{};
    for( auto& laneNotes : m_laneNotes )
    {
        std::sort( laneNotes.Notes.begin(), laneNotes.Notes.end(), []( const NoteState& a, const NoteState& b ) { return a.TimeMs < b.TimeMs; } );
    }

    m_lastNoteMs = 0.0;
    m_firstNoteMs = 1e12;
    m_appliedSpeed = UnitsPerSecond();
    m_totalNotes = 0;
    // Match each NoteState to its chart note, in time order per lane. Gems are spawned later, as
    // the highway reaches them (UpdateWindow).
    std::vector<const NoteData*> ordered;
    for( const NoteData& note : inTrackData.m_noteData )
    {
        const PadId pad = playedPad( note );
        if( pad >= 0 && pad < PadId::COUNT )
        {
            ordered.push_back( &note );
        }
    }
    std::stable_sort( ordered.begin(), ordered.end(), []( const NoteData* a, const NoteData* b ) { return a->m_triggerTime < b->m_triggerTime; } );
    for( const NoteData* it : ordered )
    {
        const PadId pad = playedPad( *it );
        LaneNotes& laneNotes = m_laneNotes[LaneOf( pad )];
        size_t& next = nextInLane[LaneOf( pad )];
        if( next < laneNotes.Notes.size() )
        {
            // A stand-in is drawn as the pad it is played on.
            NoteData source = *it;
            source.m_editorLane = pad;
            source.m_noteName = PadUtils::GetPadId( pad );
            laneNotes.Notes[next++].Source = source;
        }
        m_lastNoteMs = std::max( m_lastNoteMs, static_cast<double>( it->m_triggerTime ) * 1000.0 );
        m_firstNoteMs = std::min( m_firstNoteMs, static_cast<double>( it->m_triggerTime ) * 1000.0 );
        ++m_totalNotes;
    }
    const double startMarkerMs = static_cast<double>( inTrackData.m_startTime ) * 1000.0;
    m_countInMs = startMarkerMs > 0.0 && startMarkerMs < m_firstNoteMs ? startMarkerMs : m_firstNoteMs;
    AssignKickFeet();
}


void NoteHighwayCore::AssignKickFeet()
{
    // Double bass: which half of the highway each kick's bar is drawn on (SpawnNote).
    std::vector<NoteState>& kicks = m_laneNotes[PadId::Bass].Notes;
    std::vector<double> times;
    std::vector<bool> marks;
    for( const NoteState& kick : kicks )
    {
        times.push_back( kick.TimeMs );
        marks.push_back( kick.Source.m_secondPedal );
    }
    const std::vector<KickFoot> feet = KickFeet::Assign( times, marks );
    for( size_t i = 0; i < kicks.size(); ++i )
    {
        kicks[i].Foot = feet[i];
    }
}


void NoteHighwayCore::ClearNotes()
{
    for( auto& lane : m_laneNotes )
    {
        for( NoteState& note : lane.Notes )
        {
            // Out of sight at once (a rebuild puts new gems in their place this frame).
            HideNote( note );
        }
        lane = LaneNotes();
    }
    for( auto ent : GetEntities() )
    {
        ent.MarkForDelete();
    }
}


void NoteHighwayCore::ClearBeatLines()
{
    for( BeatLine& line : m_beatLines )
    {
        if( line.Line )
        {
            line.Line->MarkForDelete();
        }
    }
    m_beatLines.clear();
    m_beatLive = LiveRange();
}


void NoteHighwayCore::BeginPreview( TrackData& inTrackData )
{
    ShutdownTrack();
    m_trackData = &inTrackData;
    m_trackIndex = -1;
    BuildNotes( false );
    BuildHighway();
    BuildBeatLines();
    // The Track Editor has the clock: no crowd noise over the charter's playback.
    m_venueShow.SetAmbienceWanted( false );
    BuildVenue();
    ResetScore();
    m_songState = SongState::Preview;
    m_songTimeMs = 0.0;
    m_previewLastMs = 0.0;
    m_previewRearm = true;
    m_isPaused = false;
    m_lyrics.Clear();
    m_lyricsWarmed = false;
    if( GameSettings::GetInstance().LyricsOnHud() )
    {
        m_lyrics.Build( inTrackData.m_venue.m_lyrics, inTrackData.m_venue.m_vocalPhrases, inTrackData.m_venue.m_vocalNotes );
    }
    m_lyricSung.clear();
    m_lyricRest.clear();
    m_lyricNext.clear();
}


void NoteHighwayCore::EndPreview()
{
    if( m_songState == SongState::Preview )
    {
        ShutdownTrack();
        m_trackData = nullptr;
    }
}


void NoteHighwayCore::SetPreviewTime( double inTimeMs )
{
    if( m_songState == SongState::Preview )
    {
        m_songTimeMs = std::max( 0.0, inTimeMs );
    }
}


void NoteHighwayCore::RefreshPreview( int inParts )
{
    if( m_songState != SongState::Preview || !m_trackData )
    {
        return;
    }
    if( inParts & PreviewNotes )
    {
        ClearNotes();
        BuildNotes( false );
        m_previewRearm = true;
    }
    if( inParts & PreviewBeats )
    {
        ClearBeatLines();
        BuildBeatLines();
    }
    if( inParts & PreviewVenue )
    {
        m_venueShow.Clear();
        BuildVenue();
        m_lyrics.Clear();
        m_lyricsWarmed = false;
        if( GameSettings::GetInstance().LyricsOnHud() )
        {
            m_lyrics.Build( m_trackData->m_venue.m_lyrics, m_trackData->m_venue.m_vocalPhrases, m_trackData->m_venue.m_vocalNotes );
        }
    }
}


void NoteHighwayCore::UpdatePreview( float inDeltaTime )
{
    ApplyPendingTints();
    ApplySpeed();
    // The editor's playhead is the time on the strike bar: no latency offsets, the editor isn't
    // being played. Notes behind it are gone as a clean play leaves them, lighting their pads as
    // they cross while the song plays on (not on a scrub); notes ahead are there again.
    const double now = m_songTimeMs;
    const bool playing = !m_previewRearm && now >= m_previewLastMs && now - m_previewLastMs < 250.0;
    for( size_t lane = 0; lane < m_laneNotes.size(); ++lane )
    {
        LaneNotes& notes = m_laneNotes[lane];
        if( playing )
        {
            // Playing on: only the notes that crossed the bar since last frame change.
            for( ; notes.Cursor < notes.Notes.size() && notes.Notes[notes.Cursor].TimeMs <= now; ++notes.Cursor )
            {
                NoteState& note = notes.Notes[notes.Cursor];
                if( !note.Judged )
                {
                    note.Judged = true;
                    HideNote( note );
                    if( note.TimeMs > m_previewLastMs )
                    {
                        FlashLane( static_cast<int>( lane ) );
                    }
                }
            }
            continue;
        }
        // A scrub (or a fresh build): every note is re-armed from the playhead. Only flags change
        // here; UpdateWindow spawns what is in view.
        notes.Cursor = notes.Notes.size();
        for( size_t i = 0; i < notes.Notes.size(); ++i )
        {
            NoteState& note = notes.Notes[i];
            const bool past = note.TimeMs <= now;
            if( past && !note.Judged )
            {
                HideNote( note );
            }
            note.Judged = past;
            if( !past )
            {
                notes.Cursor = std::min( notes.Cursor, i );
            }
        }
    }
    UpdateWindow( now, !playing );
    m_previewRearm = false;
    m_previewLastMs = now;
    if( TrackMover )
    {
        Transform& mover = TrackMover->GetComponent<Transform>();
        Vector3 position = mover.GetPosition();
        position.z = static_cast<float>( now / 1000.0 ) * m_appliedSpeed;
        mover.SetPosition( position );
    }
    UpdateTargetPads( inDeltaTime );
    m_venueShow.SetPerformance( 0.8f );
    m_venueShow.Update( now, inDeltaTime );
    UpdateHud( inDeltaTime );
}


void NoteHighwayCore::SpawnNote( const NoteData& inNote, NoteState& outState )
{
    const PadId pad = inNote.m_editorLane;
    const bool kick = pad == PadId::Bass;
    const bool pedal = pad == PadId::HiHatPedal;
    const bool plate = PadUtils::IsCymbal( pad );
    const bool ghost = inNote.m_velocity <= kGhostVelocity;
    const bool accent = inNote.m_velocity >= kAccentVelocity;

    const char* prefab = kDrumGemPrefab;
    if( kick || pedal )
    {
        prefab = kKickPrefab;
    }
    else if( plate )
    {
        prefab = pad == PadId::OpenHiHat ? kOpenHiHatPrefab : kCymbalPrefab;
    }
    EntityHandle note = GetWorld().CreateFromPrefab( prefab );
    if( !note )
    {
        return;
    }
    MarkHighway( note );
    outState.Note = note;

    Transform& transform = note->GetComponent<Transform>();
    const Vector3 baseColor = kick ? Vector3( 1.f, 0.49f, 0.f ) : Vivid( PadUtils::GetNoteColor( pad ) );
    const float glow = ghost ? kGhostGlow : accent ? kAccentGlow : kGemGlow;
    const Vector3 color = baseColor * glow;
    Tint( note, Vector3( kNoteTrim, kNoteTrim, kNoteTrim ), color );
    outState.Color = color;
    outState.Late = false;

    const float size = ghost ? 0.7f : 1.f;
    const float tall = ( accent ? 1.35f : 1.f ) * ( ghost ? 0.8f : 1.f );
    Vector3 scale;
    float base = kGemBase;
    const float laneWidth = LaneWidth( pad );
    float width = laneWidth * 0.9f * size;
    // Double bass: the bar fills the half of the highway on its foot's side, and a thin line
    // carries it across the other half.
    float kickSide = 0.f;
    if( kick )
    {
        width = m_highwayWidth;
        if( outState.Foot != KickFoot::Either )
        {
            kickSide = outState.Foot == KickFoot::Right ? 1.f : -1.f;
            width = m_highwayWidth * 0.5f;
        }
        scale = Vector3( width, tall, 1.f );
        base = kKickBase;
    }
    else if( pedal )
    {
        width = laneWidth * 0.5f;
        scale = Vector3( width, 0.8f, 0.6f );
        base = kKickBase;
    }
    else if( plate )
    {
        width = laneWidth * 0.94f * size;
        scale = Vector3( width, tall, size );
        base = kCymbalBase;
    }
    else
    {
        scale = Vector3( width, tall, size );
    }
    const Vector3 position( kickSide * m_highwayWidth * 0.25f, base, static_cast<float>( outState.TimeMs / 1000.0 ) * m_appliedSpeed );
    transform.SetPosition( position );
    transform.SetScale( scale );
    transform.SetName( inNote.m_noteName + std::to_string( (uint8_t)pad ) );
    Transform* lane = nullptr;
    const auto laneEntity = m_lanes.find( inNote.m_noteName );
    if( laneEntity != m_lanes.end() && laneEntity->second )
    {
        lane = &laneEntity->second->GetComponent<Transform>();
        transform.SetParent( *lane );
    }
    else
    {
        YIKES( "NoteHighwayCore: no lane for note '" + inNote.m_noteName + "'" );
    }

    // Technique markings: white pieces on top of the note.
    const float top = base + ( plate ? kCymbalBowTop : kGemTop ) * tall;
    const float depth = ( plate ? kCymbalDepth : kGemTopDepth ) * size;
    const Vector3 white( 0.95f, 0.95f, 0.95f );
    if( kickSide != 0.f )
    {
        AddDecoration( outState, lane, position, Vector3( -kickSide * m_highwayWidth * 0.5f, kKickBase + 0.012f, 0.f ), Vector3( m_highwayWidth * 0.5f, 0.024f, 0.07f ), baseColor );
    }
    switch( inNote.m_articulation )
    {
    case Articulation::Rim:
        // Rimshot (or a cymbal's edge): a white strip along the near edge.
        if( plate )
        {
            AddDecoration( outState, lane, position, Vector3( 0.f, base + 0.045f * tall, -depth * 0.4f ), Vector3( width * 0.55f, 0.025f, depth * 0.12f ), white );
        }
        else
        {
            AddDecoration( outState, lane, position, Vector3( 0.f, top + 0.008f, -depth * 0.32f ), Vector3( width * 0.78f, 0.02f, depth * 0.3f ), white );
        }
        break;
    case Articulation::CrossStick:
        // Cross-stick: a white bar down the left side.
        AddDecoration( outState, lane, position, Vector3( -width * 0.3f, top + 0.008f, 0.f ), Vector3( width * 0.14f, 0.02f, depth ), white );
        break;
    case Articulation::Bell:
        // Bell: a white dot on the cymbal's bell (or the middle of a drum).
        AddDecoration( outState, lane, position, Vector3( 0.f, plate ? base + kCymbalBellTop * tall + 0.005f : top + 0.008f, 0.f ), Vector3( width * 0.18f, 0.02f, plate ? 0.09f * size : depth * 0.6f ), white );
        break;
    default:
        break;
    }

    auto& noteComp = note->AddComponent<NoteTrigger>();
    noteComp.TriggerTime = inNote.m_triggerTime;
    noteComp.TriggerTimeMS = inNote.m_triggerTimeMS;
    noteComp.NoteName = inNote.m_noteName;
    noteComp.EditorLane = pad;
    noteComp.EditorLaneName = PadUtils::GetPadName( pad );
}


void NoteHighwayCore::AddDecoration( NoteState& ioState, Transform* inLane, const Vector3& inGemPosition, const Vector3& inOffset, const Vector3& inScale, const Vector3& inColor )
{
    const Vector3 position( inGemPosition.x + inOffset.x, inOffset.y, inGemPosition.z + inOffset.z );
    EntityHandle piece = SpawnBox( position, inScale, inColor, inColor * 0.8f, inLane );
    if( piece )
    {
        ioState.Decorations.push_back( Decoration{ piece, inOffset, inColor } );
    }
}


void NoteHighwayCore::HideNote( NoteState& ioNote )
{
    // World::Simulate drains deletions before render prep, including during editor scrubs.
    if( ioNote.Note )
    {
        ioNote.Note->MarkForDelete();
        ioNote.Note = EntityHandle();
    }
    for( Decoration& decoration : ioNote.Decorations )
    {
        if( decoration.Piece )
        {
            decoration.Piece->MarkForDelete();
        }
    }
    ioNote.Decorations.clear();
}


void NoteHighwayCore::GreyOut( NoteState& ioNote, float inGlow )
{
    // The note's body shows only what it glows, so a missed one keeps a little.
    const float body = std::max( inGlow, kMissedGlow );
    const Vector3 glow( inGlow, inGlow, inGlow );
    Tint( ioNote.Note, Vector3( 0.2f, 0.2f, 0.2f ), Vector3( body, body, body ) );
    for( Decoration& decoration : ioNote.Decorations )
    {
        Tint( decoration.Piece, Vector3( 0.15f, 0.15f, 0.15f ), glow * 0.75f );
    }
}


void NoteHighwayCore::DimLate( NoteState& ioNote )
{
    // Still its own colour, so it reads as "late" rather than "missed" (grey).
    ioNote.Late = true;
    Tint( ioNote.Note, Vector3( kNoteTrim, kNoteTrim, kNoteTrim ) * kLateDim, ioNote.Color * kLateGlow );
    for( Decoration& decoration : ioNote.Decorations )
    {
        Tint( decoration.Piece, decoration.Color * kLateDim, decoration.Color * 0.08f );
    }
}


void NoteHighwayCore::UpdateWindow( double inTimeMs, bool inRecheck )
{
    // Only what is on the visible highway has entities: the renderer and the ECS visit every
    // entity each frame, seen or not, so a whole song's worth would cost every frame of it.
    // Margins: a gem spawns half a second before the far end (so its colour, which waits for its
    // model to bind, is on before it shows) and goes half a second after the back end.
    constexpr double kMarginMs = 500.0;
    const double msPerUnit = 1000.0 / static_cast<double>( std::max( m_appliedSpeed, 0.01f ) );
    const double fromMs = inTimeMs - static_cast<double>( kHighwayBehind ) * msPerUnit - kMarginMs;
    const double toMs = inTimeMs + static_cast<double>( kHighwayLength ) * msPerUnit + kMarginMs;

    // Moves [Begin, End) to the new range: what left it is despawned, what joined it spawned. The
    // overlap is untouched, unless inRecheck asks for it to be spawned where it has to be.
    const auto reconcile = [inRecheck]( LiveRange& ioLive, size_t inBegin, size_t inEnd, const auto& inSpawn, const auto& inDespawn ) {
        for( size_t i = ioLive.Begin; i < std::min( ioLive.End, inBegin ); ++i )
        {
            inDespawn( i );
        }
        for( size_t i = std::max( ioLive.Begin, inEnd ); i < ioLive.End; ++i )
        {
            inDespawn( i );
        }
        if( inRecheck )
        {
            for( size_t i = inBegin; i < inEnd; ++i )
            {
                inSpawn( i );
            }
        }
        else
        {
            for( size_t i = inBegin; i < std::min( inEnd, ioLive.Begin ); ++i )
            {
                inSpawn( i );
            }
            for( size_t i = std::max( inBegin, ioLive.End ); i < inEnd; ++i )
            {
                inSpawn( i );
            }
        }
        ioLive.Begin = inBegin;
        ioLive.End = inEnd;
    };

    for( LaneNotes& lane : m_laneNotes )
    {
        std::vector<NoteState>& notes = lane.Notes;
        const size_t begin = static_cast<size_t>( std::lower_bound( notes.begin(), notes.end(), fromMs, []( const NoteState& n, double t ) { return n.TimeMs < t; } ) - notes.begin() );
        const size_t end = static_cast<size_t>( std::upper_bound( notes.begin(), notes.end(), toMs, []( double t, const NoteState& n ) { return t < n.TimeMs; } ) - notes.begin() );
        // A hit note stays gone and a missed one keeps its grey gem: only unjudged notes spawn,
        // and the ones a resume is playing again (grey: they have been judged).
        reconcile( lane.Live, begin, std::max( begin, end ),
            [&notes, this]( size_t i ) {
                NoteState& note = notes[i];
                if( ( !note.Judged || note.Passed ) && !note.Note )
                {
                    SpawnNote( note.Source, note );
                    if( note.Judged )
                    {
                        GreyOut( note, 0.3f );
                    }
                }
            },
            [&notes, this]( size_t i ) { HideNote( notes[i] ); } );
    }

    const size_t beatBegin = static_cast<size_t>( std::lower_bound( m_beatLines.begin(), m_beatLines.end(), fromMs, []( const BeatLine& b, double t ) { return b.TimeMs < t; } ) - m_beatLines.begin() );
    const size_t beatEnd = static_cast<size_t>( std::upper_bound( m_beatLines.begin(), m_beatLines.end(), toMs, []( double t, const BeatLine& b ) { return t < b.TimeMs; } ) - m_beatLines.begin() );
    reconcile( m_beatLive, beatBegin, std::max( beatBegin, beatEnd ),
        [this]( size_t i ) {
            if( !m_beatLines[i].Line )
            {
                SpawnBeatLine( m_beatLines[i] );
            }
        },
        [this]( size_t i ) {
            BeatLine& line = m_beatLines[i];
            if( line.Line )
            {
                line.Line->MarkForDelete();
                line.Line = EntityHandle();
            }
        } );
}


std::string NoteHighwayCore::TechniqueName( PadId inPad, Articulation inTechnique )
{
    switch( inTechnique )
    {
    case Articulation::Rim: return PadUtils::IsCymbal( inPad ) ? "EDGE" : "RIMSHOT";
    case Articulation::CrossStick: return "CROSS-STICK";
    case Articulation::Bell: return "BELL";
    default: break;
    }
    if( inPad == PadId::OpenHiHat ) return "OPEN HI-HAT";
    if( inPad == PadId::ClosedHiHat ) return "CLOSED HI-HAT";
    return PadUtils::IsCymbal( inPad ) ? "BOW" : "HEAD";
}


float NoteHighwayCore::LaneWidth( PadId inPad ) const
{
    return IsTom( inPad ) ? m_laneSpacing * kTomLaneScale : m_laneSpacing;
}


bool NoteHighwayCore::ShowsColumn( PadId inPad ) const
{
    const auto hasNotes = [this]( PadId inLanePad ) { return !m_laneNotes[LaneOf( inLanePad )].Notes.empty(); };
    if( IsTom( inPad ) )
    {
        // All three toms or none: a chart that only uses two would otherwise leave the player
        // guessing which drums those two columns are.
        return hasNotes( PadId::HighTom ) || hasNotes( PadId::MidTom ) || hasNotes( PadId::FloorTom );
    }
    if( inPad == PadId::ClosedHiHat && hasNotes( PadId::HiHatPedal ) )
    {
        return true;
    }
    return hasNotes( inPad );
}


void NoteHighwayCore::LayoutLanes()
{
    // Only the columns this chart uses, spread evenly and centred on the kick.
    std::vector<PadId> columns;
    for( PadId pad : kColumnOrder )
    {
        if( ShowsColumn( pad ) )
        {
            columns.push_back( pad );
        }
    }
    const int count = std::max<int>( 1, static_cast<int>( columns.size() ) );
    float units = 0.f;
    for( PadId pad : columns )
    {
        units += IsTom( pad ) ? kTomLaneScale : 1.f;
    }
    // Spacing as if every lane were full width, so the slimmer toms narrow the highway rather than
    // handing their room to the other lanes.
    m_laneSpacing = std::min( kMaxLaneSpacing, kMaxHighwayWidth / static_cast<float>( count ) );
    m_highwayWidth = m_laneSpacing * std::max( units, 1.f );

    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        // At the strike bar the gameplay camera projects one world unit to 9.33vh.
        ui->ModelSetString( kModel, "rail_offset", std::to_string( ( m_highwayWidth * 0.5f + 0.95f ) * 9.33f ) + "vh" );
    }

    const auto place = [this]( const char* inLane, float inX ) {
        const auto lane = m_lanes.find( inLane );
        if( lane != m_lanes.end() && lane->second )
        {
            Transform& transform = lane->second->GetComponent<Transform>();
            Vector3 position = transform.GetPosition();
            position.x = inX;
            transform.SetPosition( position );
            // Notes are sized in world units against LaneWidth; Example.lvl gives some lanes
            // (toms, ride) a half-width scale that the notes would otherwise inherit.
            transform.SetScale( Vector3( 1.f, 1.f, 1.f ) );
        }
    };
    m_columnEdges.clear();
    float edge = -m_highwayWidth * 0.5f;
    m_columnEdges.push_back( edge );
    for( int i = 0; i < static_cast<int>( columns.size() ); ++i )
    {
        const float width = LaneWidth( columns[i] );
        const float x = edge + width * 0.5f;
        edge += width;
        m_columnEdges.push_back( edge );
        place( PadUtils::GetPadId( columns[i] ), x );
        if( columns[i] == PadId::ClosedHiHat )
        {
            place( PadUtils::GetPadId( PadId::OpenHiHat ), x );
            place( PadUtils::GetPadId( PadId::HiHatPedal ), x );
        }
    }
    place( PadUtils::GetPadId( PadId::Bass ), 0.f );
    if( CommandLine::Has( "--highway-log" ) )
    {
        std::string layout;
        for( int i = 0; i < static_cast<int>( columns.size() ); ++i )
        {
            layout += std::string( PadUtils::GetPadName( columns[i] ) ) + " ";
        }
        BRUH_FMT( "Highway: %d lanes (%s), spacing %.2f, width %.2f", count, layout.c_str(), m_laneSpacing, m_highwayWidth );
    }

    // The strike bar spans the lanes, under the pads and notes.
    if( TrackMover )
    {
        if( Transform* bar = TrackMover->GetComponent<Transform>().GetChildByName( "Bar" ) )
        {
            Vector3 position = bar->GetPosition();
            position.y = kStrikeBarY;
            bar->SetPosition( position );
            bar->SetScale( Vector3( m_highwayWidth / kBarMeshWidth, kStrikeBarHeight / kBarMeshWidth, kStrikeBarDepth / kBarMeshWidth ) );
        }
    }
}


void NoteHighwayCore::ShutdownTrack()
{
    SavePerformance( "partial" );
    m_calibrating = false;
    ShutdownGuitar();
    ClearNotes();
    for( EntityHandle& part : m_highwayParts )
    {
        if( part )
        {
            part->MarkForDelete();
        }
    }
    for( BeatLine& line : m_beatLines )
    {
        if( line.Line )
        {
            line.Line->MarkForDelete();
        }
    }
    m_venueShow.Clear();
    m_highwayParts.clear();
    // The strike bar is the scene's: it comes back whole for the next song.
    if( m_barMoved && TrackMover )
    {
        if( Transform* bar = TrackMover->GetComponent<Transform>().GetChildByName( "Bar" ) )
        {
            bar->SetPosition( m_barRest );
            bar->SetRotation( m_barRestRotation );
            if( bar->Parent )
            {
                bar->Parent->SetActive( true );
                if( Mesh* mesh = bar->Parent->TryGetComponent<Mesh>() )
                {
                    if( auto* material = dynamic_cast<StandardMaterial*>( mesh->MeshMaterial.get() ) )
                    {
                        material->SetStretch( 0.f, Vector3(), Vector3() );
                    }
                }
            }
        }
    }
    m_barMoved = false;
    m_wreck.clear();
    m_wreckSurface.clear();
    m_wreckEdges.clear();
    m_wreckCuts.clear();
    m_wreckPadColumn.clear();
    m_wreckScore = m_wreckMeter = 1e9f;
    m_wreckDone = -1.f;
    m_wreckMoving = false;
    m_streakHousing = {};
    m_streakIdleSeconds = 0.f;
    m_streakLights = {};
    m_litStreakLights = m_streakTier = -1;
    m_crowdHousing = {};
    m_crowdMark = {};
    m_crowdLights = {};
    m_crowdLightLooks.fill( -1 );
    m_crowdStripShown = -1;
    m_crowdMarkAt = -1.f;
    m_targetPads.clear();
    m_beatLines.clear();
    m_beatLive = LiveRange();
    m_pendingTints.clear();
    m_currentTrackPack.Stop();
    if( m_credits.Active ) m_venueShow.SetPresentation( VenueShow::Presentation::Both );
    m_credits = {};
    m_songState = SongState::Idle;
    m_drumsAudible = true;
    m_continued = false;
    m_songPractice.End();
    m_practiceStartPending = false;
    m_practiceDone = false;
    m_practiceJumpFrames = 0;
    m_stemsHeld = false;
    m_crowdArmed = false;
    m_meterFailed = false;
    m_failAge = 0.f;
    m_failFading = false;
}


void NoteHighwayCore::StartShowTail()
{
    // The song is over for the score: record it now (banked as any story song), in the
    // background. Its tail plays on while the next song's stems open.
    m_inShowTail = true;
    RecordResult();
    GigSession& gig = GigSession::GetInstance();
    auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    m_nextTrack = gig.NextTrack();
    if( m_nextTrack < 0 )
    {
        // Nothing to play into: the run was recorded and didn't beat the song, so the show stops
        // here (GigSession::NextTrack). No tail: the song fades and its results come up.
        m_inShowTail = false;
        m_currentTrackPack.FadeOut( kShowTailFadeSeconds );
        m_songState = SongState::Finished;
        if( CommandLine::Has( "--highway-log" ) )
        {
            BRUH_FMT( "Highway: show: song %d done at %.0f ms (%.1f%%) and not beaten: the show stops here", gig.SongIndex() + 1, m_songTimeMs, SongAccuracy() );
        }
        return;
    }
    if( m_nextTrack < static_cast<int>( tracks.size() ) )
    {
        m_nextPack = AudioPack( PlayChart( m_nextTrack ) );
    }
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: show: song %d done at %.0f ms (%.1f%%), its tail plays into track %d", gig.SongIndex() + 1, m_songTimeMs, SongAccuracy(), m_nextTrack );
    }
}


void NoteHighwayCore::UpdateShowTail()
{
    // The tail's over when the audio stops (or ran out long ago). A long one is cut short with a
    // fade, the next song starting under it.
    const double lengthMs = static_cast<double>( m_currentTrackPack.GetLength() );
    // The song's outro (ProgressionStorySong::OutroSeconds): the venue has that long after the
    // last note whatever the recording has left.
    const ProgressionStorySong* storySong = GigSession::GetInstance().CurrentStorySong();
    const double outroMs = storySong ? storySong->OutroSeconds * 1000.0 : 0.0;
    if( m_songTimeMs < m_lastNoteMs + outroMs )
    {
        return;
    }
    const bool over = !m_currentTrackPack.IsPlaying() || m_songTimeMs > lengthMs + 2000.0;
    // NotesUntil deliberately gives the rest of the recording to the venue. Contact's
    // fall continues for roughly 90 seconds after the chart stops, well past the usual cap.
    const bool playThrough = storySong && !storySong->NotesUntil.empty();
    const bool tooLong = !playThrough && m_songTimeMs > m_lastNoteMs + std::max( kShowMaxTailMs, outroMs );
    if( !over && !tooLong )
    {
        return;
    }
    if( !over )
    {
        m_currentTrackPack.FadeOut( kShowTailFadeSeconds );
        m_fadingPack = std::move( m_currentTrackPack );
    }
    HandOff();
}


void NoteHighwayCore::HandOff()
{
    GigSession& gig = GigSession::GetInstance();
    auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    const int next = gig.Advance();
    if( next < 0 || next >= static_cast<int>( tracks.size() ) )
    {
        // Nothing to hand to after all: the show ends here.
        m_inShowTail = false;
        m_songState = SongState::Finished;
        return;
    }
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: show: hand-off to song %d of %d, %s (track %d), venue '%s'", gig.SongIndex() + 1, gig.SongCount(), tracks[next].m_trackName.c_str(), next, VenueRegistry::GigVenue().c_str() );
    }
    SetupTrack( PlayChart( next ), next, true );
}


void NoteHighwayCore::UpdateHighwayRests( float inDeltaTime )
{
    // Every song: the highway comes up just before the drums do, melts away through a long rest and
    // once the last note has gone, and is whole again a full highway's travel before the next note.
    // A practice lesson, song practice and the calibration keep it up.
    float target = 1.f;
    if( m_trackData && !m_trackData->m_practice && !m_trackData->m_calibration && !m_songPractice.IsActive() )
    {
        const double now = VisualTimeMs();
        double previous = -1e12;
        double next = 1e12;
        for( const LaneNotes& lane : m_laneNotes )
        {
            const auto after = std::upper_bound( lane.Notes.begin(), lane.Notes.end(), now, []( double t, const NoteState& n ) { return t < n.TimeMs; } );
            if( after != lane.Notes.end() ) next = std::min( next, after->TimeMs );
            if( after != lane.Notes.begin() ) previous = std::max( previous, std::prev( after )->TimeMs );
        }
        // The guitarist's notes keep it up too.
        if( m_guitar.IsActive() )
        {
            m_guitar.NotesAround( now, previous, next );
        }
        // Before the first note it waits however short the intro is; after the last it goes for good.
        const bool opening = previous < -1e11;
        const bool longRest = opening || next - previous >= kRestMinMs;
        if( longRest && next - now > kRestReturnMs + kRestFadeSeconds * 1000.0 && ( opening || now - previous > kRestLeaveMs ) )
        {
            target = 0.f;
        }
        // A highway coming apart (PlanWreck) stays up while its pieces are on their way.
        if( m_wreckMoving )
        {
            target = 1.f;
        }
    }
    // The debug panel's Highway toggle hides it at once, and brings it back the same way.
    if( m_highwayHidden )
    {
        m_highwayShown = 0.f;
        m_highwayWasHidden = true;
        m_venueShow.SetHighwayShown( 0.f );
        return;
    }
    if( m_highwayWasHidden )
    {
        m_highwayWasHidden = false;
        m_highwayShown = target;
    }
    const float step = std::clamp( inDeltaTime, 0.f, 0.25f ) / kRestFadeSeconds;
    m_highwayShown = target > m_highwayShown ? std::min( target, m_highwayShown + step ) : std::max( target, m_highwayShown - step );
    m_venueShow.SetHighwayShown( m_highwayShown * m_highwayShown * ( 3.f - 2.f * m_highwayShown ) );
}


void NoteHighwayCore::Pause()
{
    MarkPerformance( "pause", m_songTimeMs );
    m_isPaused = true;
    m_currentTrackPack.Pause();
    m_venueShow.SetAmbiencePaused( true );
}


void NoteHighwayCore::Resume()
{
    m_isPaused = false;
    m_venueShow.SetAmbiencePaused( false );
    ResumeWithRunUp();
    MarkPerformance( "resume", m_songTimeMs );
    m_songClockStamp = std::chrono::steady_clock::now();
}


void NoteHighwayCore::ResumeWithRunUp()
{
    const double lengthMs = SongLengthMs();
    if( m_credits.Active || m_songState != SongState::Playing || lengthMs <= 0.0 || m_songTimeMs <= 0.0 )
    {
        // Nothing has played yet (the lead-in), or nothing to rewind. (Stems a practice pass
        // holds for the end of its lead-in stay held: UpdateSongClock lets them go at 0.)
        if( !m_stemsHeld )
        {
            m_currentTrackPack.Resume();
        }
        return;
    }
    const double target = std::max( 0.0, m_songTimeMs - SongMs( kResumeRewindMs ) );
    // Everything on the highway is respawned for the new time. What was judged before the pause
    // stays judged, and comes back grey where the run-up passes it again.
    const double greyFromMs = target - 10000.0;
    for( LaneNotes& lane : m_laneNotes )
    {
        for( size_t i = lane.Live.Begin; i < lane.Live.End; ++i )
        {
            HideNote( lane.Notes[i] );
        }
        lane.Live = LiveRange();
        for( NoteState& note : lane.Notes )
        {
            note.Passed = note.Judged && note.TimeMs >= greyFromMs;
        }
    }
    // AudioPack::Seek leaves the stems held until all have seeked; they start together, fading in.
    m_currentTrackPack.Seek( static_cast<float>( target / lengthMs ), kResumeFadeSeconds );
    m_currentTrackPack.Resume();
    m_songTimeMs = target;
    m_clockErrorMs = 0.0;
    m_lastAudioPositionMs = m_currentTrackPack.GetPositionMs();
    // The drums come back for the run-up even if a miss had muted them.
    SetDrumsAudible( true );
    if( TrackMover )
    {
        Transform& mover = TrackMover->GetComponent<Transform>();
        Vector3 position = mover.GetPosition();
        position.z = static_cast<float>( VisualTimeMs() / 1000.0 ) * m_appliedSpeed;
        mover.SetPosition( position );
    }
    UpdateWindow( VisualTimeMs() );
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: resumed %.0f ms back, at %.0f ms", kResumeRewindMs, target );
    }
}


double NoteHighwayCore::JudgeTimeMs() const
{
    // What the player hears now: the audio reaches their ears AudioLatency after FMOD plays it.
    // The calibration measures against the bare clock: the settings are what it is finding.
    if( m_calibrating )
    {
        return m_songTimeMs;
    }
    // Both delays are the player's time; at a practice speed that much time covers less of the
    // song (SongMs). The pitch shifter that keeps slowed audio in tune holds the sound back too
    // (AudioPack::OutputDelayMs; 0 when it is off).
    return m_songTimeMs - SongMs( static_cast<double>( GameSettings::GetInstance().AudioLatency ) + static_cast<double>( m_currentTrackPack.OutputDelayMs() ) );
}


double NoteHighwayCore::VisualTimeMs() const
{
    // What should be on screen: what they hear, drawn VideoLatency early since the display shows
    // this frame that much later.
    if( m_calibrating )
    {
        return m_songTimeMs;
    }
    return JudgeTimeMs() + SongMs( static_cast<double>( GameSettings::GetInstance().VideoLatency ) );
}


void NoteHighwayCore::Tint( const EntityHandle& inTarget, const Vector3& inColor, const Vector3& inEmissive )
{
    if( !inTarget )
    {
        return;
    }
    Mesh& mesh = inTarget->GetComponent<Mesh>();
    if( mesh.MeshReferece && mesh.MeshMaterial )
    {
        mesh.MeshMaterial->SetDiffuseColor( inColor );
        if( auto* standard = dynamic_cast<StandardMaterial*>( mesh.MeshMaterial.get() ) )
        {
            standard->SetEmissiveColor( inEmissive );
        }
        // A newer colour wins over one still waiting.
        m_pendingTints.erase( std::remove_if( m_pendingTints.begin(), m_pendingTints.end(), [&inTarget]( const PendingTint& t ) { return t.Target == inTarget; } ), m_pendingTints.end() );
        return;
    }
    for( PendingTint& pending : m_pendingTints )
    {
        if( pending.Target == inTarget )
        {
            pending.Color = inColor;
            pending.Emissive = inEmissive;
            return;
        }
    }
    m_pendingTints.push_back( PendingTint{ inTarget, inColor, inEmissive } );
}


void NoteHighwayCore::ApplyPendingTints()
{
    if( m_pendingTints.empty() )
    {
        return;
    }
    std::vector<PendingTint> pending;
    pending.swap( m_pendingTints );
    for( const PendingTint& tint : pending )
    {
        Tint( tint.Target, tint.Color, tint.Emissive );
    }
}


EntityHandle NoteHighwayCore::SpawnBox( const Vector3& inPosition, const Vector3& inScale, const Vector3& inColor, const Vector3& inEmissive, Transform* inParent )
{
    EntityHandle box = GetWorld().CreateFromPrefab( kHighwayBoxPrefab );
    if( !box )
    {
        return box;
    }
    MarkHighway( box );
    Transform& transform = box->GetComponent<Transform>();
    if( inParent )
    {
        transform.SetParent( *inParent );
    }
    transform.SetPosition( inPosition );
    transform.SetScale( inScale );
    Tint( box, inColor, inEmissive );
    return box;
}


void NoteHighwayCore::BuildHighway()
{
    // Everything here rides with the camera: a dark surface, a divider between lanes, and a pad
    // per lane at the strike bar in that lane's colour.
    Transform* mover = TrackMover ? &TrackMover->GetComponent<Transform>() : nullptr;
    if( !mover )
    {
        return;
    }
    const float length = kHighwayLength + kHighwayBehind;
    const float centreZ = kHighwayLength * 0.5f - kHighwayBehind * 0.5f;
    const Vector3 surface( 0.02f, 0.02f, 0.03f );
    const Vector3 surfaceGlow( 0.03f, 0.03f, 0.045f );
    m_wreckSurface.clear();
    m_wreckEdges.clear();
    m_wreckCuts.clear();
    m_wreckPadColumn.clear();
    if( WreckWanted() && VenueRegistry::Story().Has( "hud_decays" ) )
    {
        // A highway that will come apart (HighwayWreck.h) is built in lengths: each column's
        // surface and each rail and divider, short near the bar, one piece for the fogged far end,
        // and one for the stretch behind the bar. Far end first.
        std::vector<std::pair<float, float>> lengths{ { HighwayWreck::kCutReach, kHighwayLength } };
        for( float near = HighwayWreck::kCutReach - HighwayWreck::kCutLength; near > -0.01f; near -= HighwayWreck::kCutLength )
        {
            lengths.emplace_back( near, near + HighwayWreck::kCutLength );
        }
        lengths.emplace_back( -kHighwayBehind, 0.f );
        for( const auto& [near, far] : lengths )
        {
            m_wreckCuts.push_back( near );
        }
        const size_t columns = m_columnEdges.size() > 1 ? m_columnEdges.size() - 1 : 0;
        m_wreckSurface.resize( columns );
        for( size_t c = 0; c < columns; ++c )
        {
            // (The outer columns take the surface's lip past the rails.)
            const float left = m_columnEdges[c] - ( c == 0 ? 0.15f : 0.f );
            const float right = m_columnEdges[c + 1] + ( c + 1 == columns ? 0.15f : 0.f );
            for( const auto& [near, far] : lengths )
            {
                m_wreckSurface[c].push_back( SpawnBox( Vector3( ( left + right ) * 0.5f, -0.08f, ( near + far ) * 0.5f ), Vector3( right - left, 0.04f, far - near ), surface, surfaceGlow, mover ) );
                m_highwayParts.push_back( m_wreckSurface[c].back() );
            }
        }
        m_wreckEdges.resize( m_columnEdges.size() );
        for( size_t i = 0; i < m_columnEdges.size(); ++i )
        {
            const bool edge = i == 0 || i + 1 == m_columnEdges.size();
            const Vector3 grey = Vector3( 1.f, 1.f, 1.f ) * ( edge ? 0.35f : 0.14f );
            for( const auto& [near, far] : lengths )
            {
                m_wreckEdges[i].push_back( SpawnBox( Vector3( m_columnEdges[i], -0.05f, ( near + far ) * 0.5f ), Vector3( edge ? 0.08f : 0.035f, 0.02f, far - near ), grey, grey, mover ) );
                m_highwayParts.push_back( m_wreckEdges[i].back() );
            }
        }
    }
    else
    {
        m_highwayParts.push_back( SpawnBox( Vector3( 0.f, -0.08f, centreZ ), Vector3( m_highwayWidth + 0.3f, 0.04f, length ), surface, surfaceGlow, mover ) );
        // Edge rails and lane dividers.
        for( size_t i = 0; i < m_columnEdges.size(); ++i )
        {
            const float x = m_columnEdges[i];
            const bool edge = i == 0 || i + 1 == m_columnEdges.size();
            const float brightness = edge ? 0.35f : 0.14f;
            m_highwayParts.push_back( SpawnBox( Vector3( x, -0.05f, centreZ ), Vector3( edge ? 0.08f : 0.035f, 0.02f, length ), Vector3( brightness, brightness, brightness ), Vector3( brightness, brightness, brightness ), mover ) );
        }
    }
    // Target pads, dim until their lane is hit.
    int column = -1;
    for( PadId pad : kColumnOrder )
    {
        const int lane = LaneOf( pad );
        const auto entity = m_lanes.find( PadUtils::GetPadId( pad ) );
        if( !ShowsColumn( pad ) )
        {
            continue;
        }
        // (Columns as LayoutLanes lays them out: every one shown.)
        ++column;
        if( entity == m_lanes.end() || !entity->second )
        {
            continue;
        }
        const float x = entity->second->GetComponent<Transform>().GetPosition().x;
        const Vector3 color = PadUtils::GetNoteColor( pad );
        TargetPad target;
        target.Lane = lane;
        target.Color = color;
        target.Pad = SpawnBox( Vector3( x, kTargetPadY, 0.f ), Vector3( LaneWidth( pad ) * 0.86f, kTargetPadHeight, kTargetPadDepth ), color * 0.5f, color * 0.35f, mover );
        m_highwayParts.push_back( target.Pad );
        m_targetPads.push_back( target );
        m_wreckPadColumn.push_back( column );

        // The hi-hat pedal's pad: a small bar just in front of the hi-hat's.
        if( pad == PadId::ClosedHiHat && !m_laneNotes[PadId::HiHatPedal].Notes.empty() )
        {
            TargetPad pedal;
            pedal.Lane = PadId::HiHatPedal;
            pedal.Color = color;
            pedal.Pad = SpawnBox( Vector3( x, -0.035f, -0.5f ), Vector3( m_laneSpacing * 0.5f, 0.04f, 0.22f ), color * 0.5f, color * 0.35f, mover );
            m_highwayParts.push_back( pedal.Pad );
            m_targetPads.push_back( pedal );
            m_wreckPadColumn.push_back( column );
        }
    }
}


void NoteHighwayCore::BuildStreakMeter()
{
    if( !TrackMover )
    {
        return;
    }
    Transform* mover = &TrackMover->GetComponent<Transform>();
    // The strip floats parallel to the deck. Lamp zero sits nearest the strike line.
    const float x = -m_highwayWidth * 0.5f - kStreakRailOffset;
    constexpr float pitch = 0.48f;
    constexpr float baseY = 0.035f;
    const float length = pitch * m_streakLights.size();
    const Vector3 housing( 0.04f, 0.05f, 0.07f );
    m_streakHousing = SpawnBox( Vector3( x, baseY, length * 0.5f ), Vector3( 0.24f, 0.09f, length + 0.05f ), housing, housing, mover );
    m_highwayParts.push_back( m_streakHousing );
    for( size_t i = 0; i < m_streakLights.size(); ++i )
    {
        const float z = ( i + 0.5f ) * pitch;
        m_streakLights[i] = SpawnBox( Vector3( x, baseY + 0.055f, z ), Vector3( 0.18f, 0.035f, pitch * 0.78f ), housing, housing, mover );
        m_highwayParts.push_back( m_streakLights[i] );
    }
}


void NoteHighwayCore::UpdateStreakMeter( bool inBroken, float inDeltaTime )
{
    // (Torn off in a story song, hud_decays: PlanWreck has it from then.)
    if( !m_streakHousing || VisualTimeMs() / 1000.0 >= static_cast<double>( m_wreckScore ) - HighwayWreck::kStrainSeconds )
    {
        return;
    }
    const float restX = -m_highwayWidth * 0.5f - kStreakRailOffset;
    float x = restX;
    if( m_streakShakeRemaining > 0.f )
    {
        const float remaining = m_streakShakeRemaining / kStreakShakeSeconds;
        // Kick out from the board, then settle over two small oscillations.
        x -= 0.095f * remaining * remaining * std::cos( ( 1.f - remaining ) * 12.56637f );
        m_streakShakeRemaining = std::max( 0.f, m_streakShakeRemaining - inDeltaTime );
    }
    if( m_streakHousing->GetComponent<Transform>().GetPosition().x != x )
    {
        const auto movePart = [x]( const EntityHandle& part ) {
            if( !part ) return;
            Transform& transform = part->GetComponent<Transform>();
            Vector3 position = transform.GetPosition();
            position.x = x;
            transform.SetPosition( position );
        };
        movePart( m_streakHousing );
        for( const EntityHandle& light : m_streakLights ) movePart( light );
    }
    const int tier = inBroken ? 0 : Multiplier( m_combo );
    const int lit = tier >= 4 ? 10 : m_combo % 10;
    constexpr float holdSeconds = 2.5f;
    constexpr float fadeSeconds = 0.4f;
    const auto opacityAt = []( float age ) { return 1.f - std::clamp( ( age - holdSeconds ) / fadeSeconds, 0.f, 1.f ); };
    const bool changed = tier != m_streakTier || lit != m_litStreakLights;
    const float previousOpacity = opacityAt( m_streakIdleSeconds );
    m_streakIdleSeconds = changed ? 0.f : m_streakIdleSeconds + inDeltaTime;
    const float opacity = opacityAt( m_streakIdleSeconds );
    if( opacity != previousOpacity )
    {
        const auto fadePart = [opacity]( const EntityHandle& part ) {
            if( !part ) return;
            if( part->IsActiveSelf() != ( opacity > 0.f ) ) part->SetActive( opacity > 0.f );
            Mesh& mesh = part->GetComponent<Mesh>();
            if( auto* material = dynamic_cast<StandardMaterial*>( mesh.MeshMaterial.get() ) )
            {
                material->SetRenderMode( opacity < 1.f ? Moonlight::RenderingMode::Transparent : Moonlight::RenderingMode::Opaque );
                material->SetOpacity( opacity );
            }
        };
        fadePart( m_streakHousing );
        for( const EntityHandle& light : m_streakLights ) fadePart( light );
    }
    if( !changed )
    {
        return;
    }
    const Vector3 palette[] = { { 0.85f, 0.06f, 0.08f }, { 0.82f, 0.92f, 1.f }, { 1.f, 0.82f, 0.25f }, { 1.f, 0.6f, 0.2f }, { 1.f, 0.24f, 0.5f } };
    const Vector3 idle( 0.14f, 0.17f, 0.21f );
    for( int i = 0; i < static_cast<int>( m_streakLights.size() ); ++i )
    {
        if( tier != m_streakTier || ( i < lit ) != ( i < m_litStreakLights ) )
        {
            const Vector3 color = inBroken || i < lit ? palette[tier] : idle;
            Tint( m_streakLights[i], color, color );
        }
    }
    m_litStreakLights = lit;
    m_streakTier = tier;
}


void NoteHighwayCore::BuildCrowdMeter()
{
    if( !TrackMover )
    {
        return;
    }
    Transform* mover = &TrackMover->GetComponent<Transform>();
    // The streak strip's twin on the right rail: the same housing and ten lights, lamp zero
    // nearest the strike line. UpdateCrowdMeter shows it only in a run that has a meter.
    const float x = m_highwayWidth * 0.5f + kStreakRailOffset;
    const float length = kCrowdLightPitch * m_crowdLights.size();
    const Vector3 housing( 0.04f, 0.05f, 0.07f );
    m_crowdHousing = SpawnBox( Vector3( x, kCrowdStripY, length * 0.5f ), Vector3( 0.24f, 0.09f, length + 0.05f ), housing, housing, mover );
    m_highwayParts.push_back( m_crowdHousing );
    for( size_t i = 0; i < m_crowdLights.size(); ++i )
    {
        const float z = ( i + 0.5f ) * kCrowdLightPitch;
        m_crowdLights[i] = SpawnBox( Vector3( x, kCrowdStripY + 0.055f, z ), Vector3( 0.18f, 0.035f, kCrowdLightPitch * 0.78f ), housing, housing, mover );
        m_highwayParts.push_back( m_crowdLights[i] );
    }
    // The danger line: a bright bar across the strip, placed once the tuning is known.
    const Vector3 mark( 0.9f, 0.9f, 0.9f );
    m_crowdMark = SpawnBox( Vector3( x, kCrowdStripY + 0.06f, 0.f ), Vector3( 0.3f, 0.05f, 0.035f ), mark, mark, mover );
    m_highwayParts.push_back( m_crowdMark );
    m_crowdLightLooks.fill( -1 );
    m_crowdStripShown = -1;
    m_crowdMarkAt = -1.f;
}


bool NoteHighwayCore::WreckWanted() const
{
    // A story song that says so, played as a song: never a lesson, the calibration or song practice.
    const VenueRegistry::StoryStage& stage = VenueRegistry::Story();
    if( !m_trackData || m_trackData->m_practice || m_trackData->m_calibration || m_songPractice.IsActive() || !stage.Active() )
    {
        return false;
    }
    return stage.Has( "hud_decays" ) || stage.Has( "meter_taken" );
}


bool NoteHighwayCore::MeterTaken() const
{
    return m_wreckMeter < 1e8f && VisualTimeMs() / 1000.0 >= static_cast<double>( m_wreckMeter ) - HighwayWreck::kStrainSeconds;
}


void NoteHighwayCore::PlanWreck()
{
    // When each piece of the highway lets go (HighwayWreck.h): the lanes as nothing more comes
    // down them once hud_decays has landed, the streak strip and the score's readout with it,
    // the crowd meter's strip on meter_taken. The flags land where the venue's story puts them.
    for( WreckPiece& piece : m_wreck )
    {
        // (A plan made again, at a new highway speed, starts from the pieces at rest.)
        if( piece.Entity && piece.Moved )
        {
            Transform& transform = piece.Entity->GetComponent<Transform>();
            transform.SetPosition( piece.Rest );
            transform.SetRotation( piece.RestRotation );
        }
    }
    m_wreck.clear();
    m_wreckScore = m_wreckMeter = 1e9f;
    m_wreckDone = -1.f;
    m_wreckMoving = false;
    m_wreckSpeed = UnitsPerSecond();
    if( !WreckWanted() || !m_venueShow.IsActive() || !TrackMover )
    {
        return;
    }
    const float lands = static_cast<float>( m_venueShow.StoryFlagLands( "hud_decays" ) );
    const float meter = static_cast<float>( m_venueShow.StoryFlagLands( "meter_taken" ) );
    int count = 0;
    const auto add = [this, &count]( const EntityHandle& inEntity, float inAt ) {
        if( !inEntity || inAt >= 1e8f )
        {
            return;
        }
        Transform& transform = inEntity->GetComponent<Transform>();
        WreckPiece piece;
        piece.Entity = inEntity;
        piece.Rest = transform.GetPosition();
        piece.RestRotation = transform.GetRotation();
        piece.LetGo = inAt;
        piece.Seed = HighwayWreck::Seed( count++ );
        m_wreck.push_back( piece );
        m_wreckDone = std::max( m_wreckDone, inAt + HighwayWreck::FlightSeconds( piece.Seed ) );
    };
    if( lands >= 0.f )
    {
        // Each column's last note (the hi-hat's column has the open hi-hat and the pedal too).
        std::vector<PadId> columns;
        for( PadId pad : kColumnOrder )
        {
            if( ShowsColumn( pad ) )
            {
                columns.push_back( pad );
            }
        }
        const auto lastOf = [this]( PadId inPad ) {
            const std::vector<NoteState>& notes = m_laneNotes[LaneOf( inPad )].Notes;
            return notes.empty() ? -1e9f : static_cast<float>( notes.back().TimeMs / 1000.0 );
        };
        std::vector<float> last( columns.size() );
        for( size_t c = 0; c < columns.size(); ++c )
        {
            last[c] = lastOf( columns[c] );
            if( columns[c] == PadId::ClosedHiHat )
            {
                last[c] = std::max( { last[c], lastOf( PadId::OpenHiHat ), lastOf( PadId::HiHatPedal ) } );
            }
        }
        // What has nothing left to play when the flag lands goes first, a column at a time, the
        // cymbals before the drums (as the kit decays: Band::KitGone); the rest crumble behind
        // their last notes.
        const auto rank = []( PadId inPad ) {
            switch( inPad )
            {
            case PadId::Crash2: case PadId::China: case PadId::Splash: return 0;
            case PadId::Ride: return 1;
            case PadId::Crash1: return 2;
            case PadId::ClosedHiHat: return 3;
            case PadId::HighTom: return 4;
            case PadId::MidTom: return 5;
            case PadId::FloorTom: return 6;
            default: return 7;
            }
        };
        std::vector<size_t> idle;
        for( size_t c = 0; c < columns.size(); ++c )
        {
            if( last[c] < lands )
            {
                idle.push_back( c );
            }
        }
        std::stable_sort( idle.begin(), idle.end(), [&]( size_t a, size_t b ) { return rank( columns[a] ) < rank( columns[b] ); } );
        std::vector<float> turn( columns.size(), lands + HighwayWreck::kIdleFirst + HighwayWreck::kIdleApart * static_cast<float>( idle.size() ) );
        for( size_t i = 0; i < idle.size(); ++i )
        {
            turn[idle[i]] = lands + HighwayWreck::kIdleFirst + HighwayWreck::kIdleApart * static_cast<float>( i );
        }
        // Each column's lengths, far end first; the last length (behind the bar) and the pads
        // go once its last note can no longer be hit.
        const float speed = std::max( UnitsPerSecond(), 0.01f );
        const size_t cuts = m_wreckCuts.size();
        std::vector<std::vector<float>> at( columns.size(), std::vector<float>( cuts, 1e9f ) );
        std::vector<float> padAt( columns.size(), 1e9f );
        for( size_t c = 0; c < columns.size(); ++c )
        {
            padAt[c] = std::max( last[c] + HighwayWreck::kAfterLast, turn[c] + HighwayWreck::kCrumbleSeconds );
            for( size_t k = 0; k < cuts; ++k )
            {
                const float share = cuts > 2 ? static_cast<float>( k ) / static_cast<float>( cuts - 2 ) : 1.f;
                at[c][k] = k + 1 == cuts ? padAt[c] : HighwayWreck::LetGoAt( last[c], m_wreckCuts[k], speed, turn[c], share );
            }
        }
        for( size_t c = 0; c < m_wreckSurface.size() && c < columns.size(); ++c )
        {
            for( size_t k = 0; k < m_wreckSurface[c].size() && k < cuts; ++k )
            {
                add( m_wreckSurface[c][k], at[c][k] );
            }
        }
        // A rail goes with its column; a divider once both its columns have gone.
        for( size_t e = 0; e < m_wreckEdges.size(); ++e )
        {
            for( size_t k = 0; k < m_wreckEdges[e].size() && k < cuts; ++k )
            {
                float when = -1e9f;
                if( e > 0 && e - 1 < columns.size() ) when = std::max( when, at[e - 1][k] );
                if( e < columns.size() ) when = std::max( when, at[e][k] );
                add( m_wreckEdges[e][k], when > -1e8f ? when + 0.04f : 1e9f );
            }
        }
        float lastPad = lands;
        for( size_t i = 0; i < m_targetPads.size() && i < m_wreckPadColumn.size(); ++i )
        {
            const int c = m_wreckPadColumn[i];
            if( c >= 0 && c < static_cast<int>( columns.size() ) )
            {
                add( m_targetPads[i].Pad, padAt[c] );
                lastPad = std::max( lastPad, padAt[c] );
            }
        }
        // The strike bar is the last thing left: after the kick's last note and every pad.
        if( Transform* bar = TrackMover->GetComponent<Transform>().GetChildByName( "Bar" ) )
        {
            m_barMoved = true;
            m_barRest = bar->GetPosition();
            m_barRestRotation = bar->GetRotation();
            add( bar->Parent, std::max( lastOf( PadId::Bass ) + HighwayWreck::kAfterLast, lastPad ) + 0.12f );
        }
        // The streak strip and the score's readout go first: nobody is counting any more.
        m_wreckScore = lands + 0.3f;
        add( m_streakHousing, m_wreckScore );
        for( size_t i = 0; i < m_streakLights.size(); ++i )
        {
            add( m_streakLights[i], m_wreckScore + 0.05f * static_cast<float>( i + 1 ) );
        }
        m_wreckDone = std::max( m_wreckDone, m_wreckScore + HighwayWreck::FlightSeconds( 0.5f ) );
        // No beat lines come down the highway after the flag: the grid goes before the lanes do.
        // (Planned before any has been spawned; a new plan at a new speed finds them gone.)
        m_beatLines.erase( std::remove_if( m_beatLines.begin(), m_beatLines.end(), [lands]( const BeatLine& inLine ) { return !inLine.Line && inLine.TimeMs > lands * 1000.0; } ), m_beatLines.end() );
        m_beatLive.End = std::min( m_beatLive.End, m_beatLines.size() );
        m_beatLive.Begin = std::min( m_beatLive.Begin, m_beatLive.End );
    }
    if( meter >= 0.f && HasCrowdMeter() )
    {
        m_wreckMeter = meter + 0.3f;
        const size_t first = m_wreck.size();
        add( m_crowdHousing, m_wreckMeter );
        add( m_crowdMark, m_wreckMeter + 0.08f );
        for( size_t i = 0; i < m_crowdLights.size(); ++i )
        {
            add( m_crowdLights[i], m_wreckMeter + 0.05f * static_cast<float>( i + 1 ) );
        }
        for( size_t i = first; i < m_wreck.size(); ++i )
        {
            m_wreck[i].Meter = true;
        }
    }
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: the highway comes apart: hud_decays %.2f s, meter_taken %.2f s, %d pieces, the last gone at %.2f s", lands, meter, static_cast<int>( m_wreck.size() ), m_wreckDone );
    }
}


void NoteHighwayCore::UpdateWreck()
{
    if( m_wreck.empty() && m_wreckScore >= 1e8f )
    {
        return;
    }
    if( m_wreckSpeed != UnitsPerSecond() )
    {
        // The highway speed changed (the pause options): the lanes empty at another pace.
        PlanWreck();
    }
    if( !TrackMover )
    {
        return;
    }
    Transform& mover = TrackMover->GetComponent<Transform>();
    // Where the pieces go: out from the highway's camera toward where the hole is on the picture
    // (the venue's camera films it; the highway is drawn over that by its own camera), far enough
    // for the camera's fog to have them on the way. With no hole, up the highway.
    Vector3 screen( 0.f, 0.55f, 1.f );
    m_venueShow.PullOnScreen( screen );
    Vector3 target( 0.f, 2.f, HighwayWreck::kReach );
    if( Transform* eye = mover.GetChildByName( "Main Camera" ) )
    {
        if( eye->Parent && eye->Parent->HasComponent<Camera>() )
        {
            Camera& camera = eye->Parent->GetComponent<Camera>();
            const float tanHalf = std::tan( camera.GetFOV() * 3.14159265f / 360.f );
            const float aspect = std::max( camera.GetAspectRatio(), 0.1f );
            const Vector3 way = ( eye->Right() * ( screen.x * tanHalf * aspect ) + eye->Up() * ( screen.y * tanHalf ) + eye->Front() * ( screen.z < 0.f ? 0.3f : 1.f ) ).Normalized();
            target = mover.InverseTransformPoint( eye->GetWorldPosition() + way * HighwayWreck::kReach );
        }
    }
    const Vector3 targetWorld = mover.TransformPoint( target );
    const float now = static_cast<float>( VisualTimeMs() / 1000.0 );
    m_wreckMoving = false;
    for( WreckPiece& piece : m_wreck )
    {
        if( !piece.Entity )
        {
            continue;
        }
        const float since = now - piece.LetGo;
        if( since < -HighwayWreck::kStrainSeconds && !piece.Moved )
        {
            continue;
        }
        // (The crowd meter's strip only shows in a run that still has the meter: not after a
        // skip ahead or no-fail.)
        if( piece.Meter && !HasCrowdMeter() && !m_meterFailed )
        {
            continue;
        }
        const HighwayWreck::Pose pose = HighwayWreck::PoseAt( piece.Rest, piece.RestRotation, target, since, piece.Seed );
        Transform& transform = piece.Entity->GetComponent<Transform>();
        transform.SetPosition( pose.Position );
        transform.SetRotation( pose.Rotation );
        if( piece.Entity->IsActiveSelf() == pose.Gone )
        {
            piece.Entity->SetActive( !pose.Gone );
        }
        if( Mesh* mesh = piece.Entity->TryGetComponent<Mesh>() )
        {
            if( auto* material = dynamic_cast<StandardMaterial*>( mesh->MeshMaterial.get() ) )
            {
                // Whole while it goes (the streak strip may have been faded out when it went),
                // and drawn out toward the hole.
                if( pose.Moved && material->Opacity != 1.f )
                {
                    material->SetRenderMode( Moonlight::RenderingMode::Opaque );
                    material->SetOpacity( 1.f );
                }
                // It heats as it falls, toward the disk's colour, so a dark length still shows
                // against the black. (Its own glow kept from the moment it let go.)
                if( pose.Moved && !piece.Moved )
                {
                    piece.Glow = material->EmissiveColor;
                }
                if( piece.Moved || pose.Moved )
                {
                    const float heat = pose.Moved ? std::clamp( since / HighwayWreck::FlightSeconds( piece.Seed ), 0.f, 1.f ) : 0.f;
                    material->SetEmissiveColor( piece.Glow + HighwayWreck::kHeat * ( heat * ( 2.f - heat ) ) );
                }
                if( pose.Stretch > 0.f || material->Stretch > 0.f )
                {
                    material->SetStretchThin( 0.5f );
                    material->SetStretch( pose.Stretch, mover.TransformPoint( pose.Position ), targetWorld );
                }
            }
        }
        piece.Moved = pose.Moved;
        m_wreckMoving = m_wreckMoving || ( pose.Moved && !pose.Gone );
    }
}


void NoteHighwayCore::BuildBeatLines()
{
    // Beat and measure lines from the chart's tempo map: stored in NoteData.txt by the converter,
    // else read from notes.mid next to the song. Charts with neither get none: TrackData's BPM is
    // a placeholder, and wrong lines read worse than no lines.
    std::vector<BeatData> beats = m_trackData->m_beats;
    std::string source = "NoteData.txt";
    if( beats.empty() )
    {
        // The chart's own folder: a version that plays its song's audio has its own tempo map.
        // (A chart built in memory has no folder; the audio's then.)
        std::string folder = m_trackData->GetDirectory();
        if( folder.empty() )
        {
            const std::string& audio = m_trackData->m_trackSourcePath;
            const size_t slash = audio.find_last_of( '/' );
            folder = slash == std::string::npos ? std::string() : audio.substr( 0, slash );
        }
        const Path midiPath( folder.empty() ? std::string() : folder + "/notes.mid" );
        if( !folder.empty() && midiPath.Exists )
        {
            beats = CustomTrackDefineTest::ReadMidiBeats( midiPath.FullPath, m_lastNoteMs / 1000.0 + 4.0 );
            source = midiPath.GetLocalPathString();
        }
    }

    // Spawned as the highway reaches them (UpdateWindow), which needs them in time order.
    for( const BeatData& beat : beats )
    {
        BeatLine line;
        line.TimeMs = static_cast<double>( beat.m_time ) * 1000.0;
        line.Measure = beat.m_measure;
        m_beatLines.push_back( line );
    }
    std::stable_sort( m_beatLines.begin(), m_beatLines.end(), []( const BeatLine& a, const BeatLine& b ) { return a.TimeMs < b.TimeMs; } );
    m_beatLive = LiveRange();
    if( CommandLine::Has( "--highway-log" ) && !beats.empty() )
    {
        BRUH_FMT( "Highway: %d beat lines from %s", static_cast<int>( m_beatLines.size() ), source.c_str() );
    }
}


void NoteHighwayCore::SpawnBeatLine( BeatLine& ioLine )
{
    // Beat lines sit in song space in the kick's lane, like the notes.
    Transform* parent = nullptr;
    const auto kickLane = m_lanes.find( PadUtils::GetPadId( PadId::Bass ) );
    if( kickLane != m_lanes.end() && kickLane->second )
    {
        parent = &kickLane->second->GetComponent<Transform>();
    }
    const float brightness = ioLine.Measure ? 0.5f : 0.2f;
    const Vector3 grey( brightness, brightness, brightness );
    ioLine.Line = SpawnBox( Vector3( 0.f, -0.045f, static_cast<float>( ioLine.TimeMs / 1000.0 ) * m_appliedSpeed ), Vector3( m_highwayWidth, 0.015f, ioLine.Measure ? 0.09f : 0.045f ), grey, grey, parent );
}


void NoteHighwayCore::FlashLane( int inLane, float inStrength )
{
    if( inLane == PadId::Bass )
    {
        m_kickFlash = std::max( m_kickFlash, inStrength );
        return;
    }
    for( TargetPad& pad : m_targetPads )
    {
        if( pad.Lane == inLane )
        {
            pad.Flash = std::max( pad.Flash, inStrength );
        }
    }
}


void NoteHighwayCore::UpdateTargetPads( float inDeltaTime )
{
    // A hit lights its lane's pad (the strike bar for the kick), which fades back to dim.
    const float step = inDeltaTime / kPadFlashSeconds;
    for( TargetPad& pad : m_targetPads )
    {
        if( pad.Flash > 0.f )
        {
            pad.Flash = std::max( 0.f, pad.Flash - step );
            Tint( pad.Pad, pad.Color * ( 0.5f + pad.Flash * 0.5f ), pad.Color * ( 0.35f + pad.Flash * 1.5f ) );
        }
    }
    if( m_kickFlash > 0.f && TrackMover )
    {
        m_kickFlash = std::max( 0.f, m_kickFlash - step );
        if( Transform* bar = TrackMover->GetComponent<Transform>().GetChildByName( "Bar" ) )
        {
            const Vector3 grey( 0.7f, 0.7f, 0.7f );
            const Vector3 kick( 1.f, 0.49f, 0.f );
            Tint( bar->Parent, grey * ( 1.f - m_kickFlash ) + kick * m_kickFlash, Vector3( 0.25f, 0.25f, 0.25f ) + kick * ( m_kickFlash * 1.4f ) );
        }
    }
}


float NoteHighwayCore::UnitsPerSecond() const
{
    const float chart = m_trackData ? m_trackData->m_noteSpeed : 10.f;
    return chart * std::clamp( GameSettings::GetInstance().HighwaySpeed, 0.5f, 2.f );
}


void NoteHighwayCore::ApplySpeed()
{
    // The speed setting changed (pause options): move every note and beat line to its new place.
    const float speed = UnitsPerSecond();
    if( speed == m_appliedSpeed )
    {
        return;
    }
    m_appliedSpeed = speed;
    // Only what has entities; the window spawns the rest at the new speed.
    for( LaneNotes& lane : m_laneNotes )
    {
        for( size_t i = lane.Live.Begin; i < lane.Live.End; ++i )
        {
            NoteState& note = lane.Notes[i];
            const float z = static_cast<float>( note.TimeMs / 1000.0 ) * speed;
            if( note.Note )
            {
                Transform& transform = note.Note->GetComponent<Transform>();
                Vector3 position = transform.GetPosition();
                position.z = z;
                transform.SetPosition( position );
            }
            for( Decoration& decoration : note.Decorations )
            {
                if( decoration.Piece )
                {
                    Transform& transform = decoration.Piece->GetComponent<Transform>();
                    Vector3 position = transform.GetPosition();
                    position.z = z + decoration.Offset.z;
                    transform.SetPosition( position );
                }
            }
        }
    }
    for( size_t i = m_beatLive.Begin; i < m_beatLive.End; ++i )
    {
        BeatLine& line = m_beatLines[i];
        if( line.Line )
        {
            Transform& transform = line.Line->GetComponent<Transform>();
            Vector3 position = transform.GetPosition();
            position.z = static_cast<float>( line.TimeMs / 1000.0 ) * speed;
            transform.SetPosition( position );
        }
    }
}


void NoteHighwayCore::UpdateSongClock( float inDeltaTime )
{
    m_songClockStamp = std::chrono::steady_clock::now();
    // A long hitch (a load) shouldn't fling the clock; the correction below catches it up.
    const double rawStepMs = std::min( static_cast<double>( inDeltaTime ), 0.1 ) * 1000.0;
    // With vsync on, frames reach the screen a refresh apart, but the measured frame time wobbles
    // around it by a millisecond or two; advancing by it makes everything that rides the clock
    // (the highway, the venue) judder. Steady frames advance by the running average instead; a
    // dropped or late frame by what it took. FMOD's position keeps the sum honest.
    m_frameStepMs = m_frameStepMs <= 0.0 ? rawStepMs : m_frameStepMs + ( rawStepMs - m_frameStepMs ) * 0.05;
    const double stepMs = std::fabs( rawStepMs - m_frameStepMs ) < m_frameStepMs * 0.25 ? m_frameStepMs : rawStepMs;

    switch( m_songState )
    {
    case SongState::Loading:
        if( m_currentTrackPack.IsReady() )
        {
            m_songState = SongState::LeadIn;
            if( m_drumStartPending )
            {
                m_drumStartPending = false;
                m_countInMs = m_firstNoteMs;
                SeekTo( m_drumStartMs, true );
                break;
            }
            // A practice loop goes straight to its count-in.
            if( m_practiceStartPending )
            {
                m_practiceStartPending = false;
                StartPracticePass();
            }
        }
        break;
    case SongState::LeadIn:
        // Frame time is the player's; the song covers SongMs of it (all of it, outside practice).
        m_songTimeMs += SongMs( stepMs );
        if( m_songTimeMs >= 0.0 )
        {
            // A stem added during the lead-in (the metronome, from the pause options) may still
            // be opening: the song waits at its start for it.
            if( !m_currentTrackPack.IsReady() )
            {
                m_songTimeMs = 0.0;
                break;
            }
            if( m_stemsHeld )
            {
                // A practice loop at the top of the song: its stems were started again when the
                // pass began, held by the group's pause (StartPracticePass), and go now.
                m_stemsHeld = false;
                m_currentTrackPack.Resume();
            }
            else
            {
                m_currentTrackPack.Play();
            }
            m_lastAudioPositionMs = 0;
            m_clockErrorMs = 0.0;
            m_songState = SongState::Playing;
        }
        break;
    case SongState::Playing:
    {
        // A seek holds the clock until every stem has got there and they start together.
        m_currentTrackPack.Update();
        if( m_currentTrackPack.IsSeeking() )
        {
            m_lastAudioPositionMs = m_currentTrackPack.GetPositionMs();
            m_clockErrorMs = 0.0;
            break;
        }
        m_songTimeMs += SongMs( stepMs );
        // FMOD's position moves once per mixer block; between moves the clock runs on frame
        // time. Each move measures the gap, and the frames after it close the gap a little at a
        // time, so the clock never steps (a few ms at once is a visible hitch on the highway).
        // Past the end of the recording there is no audio to keep time by (FMOD's position is back
        // at the start by then): the clock runs on frame time alone, through a show's outro
        // (ProgressionStorySong::OutroSeconds).
        const unsigned int audioMs = m_currentTrackPack.GetPositionMs();
        if( !m_currentTrackPack.IsPlaying() )
        {
            m_lastAudioPositionMs = audioMs;
            m_clockErrorMs = 0.0;
        }
        else if( audioMs != m_lastAudioPositionMs )
        {
            m_lastAudioPositionMs = audioMs;
            const double error = static_cast<double>( audioMs ) - m_songTimeMs;
            if( std::fabs( error ) > kClockSnapMs )
            {
                m_songTimeMs = static_cast<double>( audioMs );
                m_clockErrorMs = 0.0;
            }
            else
            {
                m_clockErrorMs = error;
            }
        }
        const double correction = m_clockErrorMs * std::min( 1.0, stepMs / ( kClockCorrectionSeconds * 1000.0 ) );
        m_songTimeMs += correction;
        m_clockErrorMs -= correction;
        break;
    }
    default:
        break;
    }
}


void NoteHighwayCore::AddHits( const std::vector<std::pair<PadId, Articulation>>& inMeanings, double inTimeMs, bool inInputKnowsTechnique, int inVelocity, std::vector<Hit>& outHits )
{
    // One hit per lane. When an input means several pads in a lane (one key or MIDI note bound
    // to open and closed hi-hat), the pad is unknown; likewise the stroke.
    std::array<int, PadId::COUNT> firstInLane;
    firstInLane.fill( -1 );
    for( const auto& [pad, technique] : inMeanings )
    {
        if( pad < 0 || pad >= PadId::COUNT )
        {
            continue;
        }
        const int lane = LaneOf( pad );
        if( firstInLane[lane] < 0 )
        {
            firstInLane[lane] = static_cast<int>( outHits.size() );
            outHits.push_back( Hit{ pad, technique, inTimeMs, true, inInputKnowsTechnique, inInputKnowsTechnique ? "midi" : "keyboard", inVelocity } );
            continue;
        }
        Hit& hit = outHits[firstInLane[lane]];
        hit.PadKnown = hit.PadKnown && hit.Pad == pad;
        hit.TechniqueKnown = hit.TechniqueKnown && hit.Technique == technique;
    }
}


void NoteHighwayCore::GatherHits( std::vector<Hit>& outHits )
{
    PadMappingStorage& storage = PadMappingStorage::GetInstance();
    const double judgeTime = JudgeTimeMs();
    std::vector<std::pair<PadId, Articulation>> meanings;

    // Keyboard: every key pressed this frame, with every pad it's bound to. Keys carry no stroke.
    Input& input = GetEngine().GetInput();
    std::vector<int32_t> keys;
    for( const PadDefinition& pad : storage.mappedPads )
    {
        if( pad.keyboardBinding > 0 && std::find( keys.begin(), keys.end(), pad.keyboardBinding ) == keys.end() && input.WasKeyPressed( static_cast<KeyCode>( pad.keyboardBinding ) ) )
        {
            keys.push_back( pad.keyboardBinding );
        }
    }
    for( int32_t key : keys )
    {
        meanings.clear();
        for( const PadDefinition& pad : storage.mappedPads )
        {
            if( pad.keyboardBinding == key )
            {
                meanings.emplace_back( static_cast<PadId>( pad.padId ), Articulation::Normal );
            }
        }
        AddHits( meanings, judgeTime, false, -1, outHits );
    }

    // MIDI: drained every frame, each note judged at the moment it arrived, as the pads and
    // strokes it's bound to (Docs/MIDI-and-Pads.md).
    std::vector<PadMappingStorage::Resolved> resolved;
    for( const MidiMessageNew& msg : MidiDevice::GetInstance().PumpMessages() )
    {
        if( !msg.IsOnType() )
        {
            continue;
        }
        const double ageMs = std::clamp( std::chrono::duration<double, std::milli>( m_songClockStamp - msg.m_arrival ).count(), 0.0, kMaxInputAgeMs );
        storage.Resolve( msg.m_data1, resolved );
        meanings.clear();
        for( const auto& meaning : resolved )
        {
            meanings.emplace_back( meaning.pad, meaning.articulation );
        }
        AddHits( meanings, judgeTime - SongMs( ageMs ), true, msg.m_data2, outHits );
    }

    // Autoplay (the F8 panel's toggle, or --highway-autoplay [offset ms]): hits every note, with
    // its pad and stroke, at its time plus the offset: a demo, and a way to check judging and
    // scoring without a kit. Sloppy plays like a person: each note early or late by up to 75 ms
    // (mostly within the great window) and about one in twenty-five missed, the same every run.
    // Plain hits as a kit that only sends plain strokes and one hi-hat note would.
    if( m_autoplay > 0 )
    {
        static const double offsetMs = CommandLine::GetFloat( "--highway-autoplay", 0.f );
        // --highway-autoplay-miss <percent>: this share of the notes is never hit, the same ones
        // every run (a run that survives the crowd meter and lands under the pass mark, headless).
        static const uint32_t missPerThousand = static_cast<uint32_t>( std::clamp( CommandLine::GetFloat( "--highway-autoplay-miss", 0.f ), 0.f, 100.f ) * 10.f );
        constexpr double kSloppyMs = 75.0;
        const bool sloppy = m_autoplay == 2;
        // The offset and the jitter are how late a player would be: their time, not the song's.
        const double offsetSongMs = SongMs( offsetMs );
        const double reach = SongMs( sloppy ? kSloppyMs : 0.0 );
        for( int lane = 0; lane < PadId::COUNT; ++lane )
        {
            const LaneNotes& notes = m_laneNotes[lane];
            for( size_t i = notes.Cursor; i < notes.Notes.size() && notes.Notes[i].TimeMs + offsetSongMs - reach <= judgeTime; ++i )
            {
                const NoteState& note = notes.Notes[i];
                if( note.Judged )
                {
                    continue;
                }
                double jitter = 0.0;
                // From the note itself, so a seek or a retry plays it the same way.
                uint32_t h = static_cast<uint32_t>( static_cast<int64_t>( note.TimeMs * 10.0 ) ) * 0x9E3779B1u ^ static_cast<uint32_t>( lane + 1 ) * 0x85EBCA77u;
                h ^= h >> 15;
                h *= 0x2C1B3C6Du;
                h ^= h >> 12;
                if( ( h >> 7 ) % 1000u < missPerThousand )
                {
                    continue;   // never hit: JudgeMisses counts it
                }
                if( sloppy )
                {
                    if( h % 1000u < 40u )
                    {
                        continue;   // never hit: JudgeMisses counts it
                    }
                    // Two uniforms summed: a triangle around on time.
                    const double u = static_cast<double>( ( h >> 10 ) & 1023u ) / 1023.0 + static_cast<double>( ( h >> 20 ) & 1023u ) / 1023.0 - 1.0;
                    jitter = SongMs( u * kSloppyMs );
                }
                const double hitTime = note.TimeMs + offsetSongMs + jitter;
                if( hitTime > judgeTime )
                {
                    continue;
                }
                const PadId pad = m_autoplayPlain && note.Pad == PadId::OpenHiHat ? PadId::ClosedHiHat : note.Pad;
                outHits.push_back( Hit{ pad, m_autoplayPlain ? Articulation::Normal : note.Technique, hitTime, true, true } );
            }
        }
    }
    std::sort( outHits.begin(), outHits.end(), []( const Hit& a, const Hit& b ) { return a.TimeMs < b.TimeMs; } );
}


void NoteHighwayCore::JudgeHit( const Hit& inHit )
{
    if( inHit.Pad < 0 || inHit.Pad >= PadId::COUNT )
    {
        return;
    }
    LaneNotes& lane = m_laneNotes[LaneOf( inHit.Pad )];
    // The closest unjudged note in this lane within the widest window.
    NoteState* best = nullptr;
    double bestOffset = 0.0;
    for( size_t i = lane.Cursor; i < lane.Notes.size(); ++i )
    {
        NoteState& note = lane.Notes[i];
        // In the player's ms: the windows are as wide at a practice speed as at full speed.
        const double offset = PracticeSession::RealOffsetMs( inHit.TimeMs, note.TimeMs, SpeedPercent() );
        if( offset < -kGoodWindowMs )
        {
            break;
        }
        if( note.Judged || offset > kGoodWindowMs )
        {
            continue;
        }
        if( !best || std::fabs( offset ) < std::fabs( bestOffset ) )
        {
            best = &note;
            bestOffset = offset;
        }
    }
    if( !best )
    {
        MarkPerformance( "extra", inHit.TimeMs, nullptr, &inHit );
        return;   // An extra hit: the kit still sounds, nothing is scored
    }

    // Right drum; was it played the way the chart asks (open vs closed hi-hat, rim vs head)?
    const bool padRight = !inHit.PadKnown || inHit.Pad == best->Pad;
    const bool techniqueRight = !inHit.TechniqueKnown || inHit.Technique == best->Technique;
    const int strictness = GameSettings::GetInstance().TechniqueStrictness;
    const bool wrongTechnique = strictness > 0 && !( padRight && techniqueRight );

    best->Judged = true;
    // The pad is the hit's feedback: it lights fully for a Perfect and less for anything else,
    // so a run of good hits needs no word on screen.
    FlashLane( LaneOf( inHit.Pad ), !wrongTechnique && std::fabs( bestOffset ) <= kPerfectWindowMs ? 1.f : kOffFlash );
    m_venueShow.OnHit( inHit.PadKnown ? inHit.Pad : best->Pad );
    if( wrongTechnique && strictness >= 2 )
    {
        ++m_wrongTechnique;
        GreyOut( *best );
        ApplyJudgement( Judgement::Miss, bestOffset );
        MarkPerformance( "techniqueMiss", inHit.TimeMs, best, &inHit, bestOffset );
        FeedCrowdMeter( best->TimeMs, Judgement::Miss );
        m_lastHint = TechniqueName( best->Pad, best->Technique ) + "!";
        return;
    }
    HideNote( *best );
    const double magnitude = std::fabs( bestOffset );
    Judgement judgement = magnitude <= kPerfectWindowMs ? Judgement::Perfect : magnitude <= kGreatWindowMs ? Judgement::Great : Judgement::Good;
    if( wrongTechnique )
    {
        // Lenient: it counts, one grade lower, and says what was wanted.
        ++m_wrongTechnique;
        judgement = judgement == Judgement::Perfect ? Judgement::Great : Judgement::Good;
    }
    ApplyJudgement( judgement, bestOffset );
    const char* grade = judgement == Judgement::Perfect ? "perfect" : judgement == Judgement::Great ? "great" : "good";
    MarkPerformance( grade, inHit.TimeMs, best, &inHit, bestOffset );
    FeedCrowdMeter( best->TimeMs, judgement );
    m_lastHint = wrongTechnique ? TechniqueName( best->Pad, best->Technique ) + "!" : std::string();
}


void NoteHighwayCore::UpdateMetronome()
{
    // A lesson and the calibration are click tracks already. A chart with no beat grid has no
    // beat lines, and nothing to click on.
    // --metronome [seconds]: on whatever the setting says, from that point of the song (with
    // --pause-at, a headless check of switching it on mid-song).
    static const bool kForced = CommandLine::Has( "--metronome" );
    static const double kForcedFromMs = static_cast<double>( CommandLine::GetFloat( "--metronome", 0.f ) ) * 1000.0;
    const bool wanted = GameSettings::GetInstance().Metronome || ( kForced && ( kForcedFromMs <= 0.0 || m_songTimeMs >= kForcedFromMs ) );
    if( !m_trackData || m_trackData->m_practice || m_trackData->m_calibration || m_beatLines.empty() )
    {
        return;
    }
    if( wanted && !m_metronomeTried )
    {
        // Once a song: written from the beat lines, so the clicks are where the lines are.
        m_metronomeTried = true;
        std::vector<ClickTrack::Click> clicks;
        clicks.reserve( m_beatLines.size() );
        for( const BeatLine& line : m_beatLines )
        {
            clicks.push_back( { line.TimeMs / 1000.0, line.Measure } );
        }
        const std::string file = ClickTrack::MetronomeFile( clicks );
        const bool added = !file.empty() && m_currentTrackPack.AddMetronome( file );
        if( CommandLine::Has( "--highway-log" ) )
        {
            BRUH_FMT( "Highway: metronome %s, %d clicks, %s", added ? "added" : "not added", static_cast<int>( clicks.size() ), file.c_str() );
        }
    }
    m_currentTrackPack.SetMetronomeVolume( wanted ? 1.f : 0.f );
}


void NoteHighwayCore::CalibrationHits( const std::vector<Hit>& inHits )
{
    Calibration& calibration = Calibration::GetInstance();
    std::vector<double> taps;
    if( m_autoplay > 0 )
    {
        // Autoplay stands in for the player in both parts: every beat, late by its offset.
        static const double offsetMs = CommandLine::GetFloat( "--highway-autoplay", 0.f );
        for( Calibration::Part part : { Calibration::Part::Watch, Calibration::Part::Listen } )
        {
            for( int beat = 0; beat < Calibration::kPartBeats; ++beat )
            {
                const double time = Calibration::BeatTimeMs( part, beat ) + offsetMs;
                if( time > m_autoTapsToMs && time <= m_songTimeMs )
                {
                    taps.push_back( time );
                }
            }
        }
        m_autoTapsToMs = std::max( m_autoTapsToMs, m_songTimeMs );
    }
    else
    {
        for( const Hit& hit : inHits )
        {
            taps.push_back( hit.TimeMs );
        }
    }
    std::sort( taps.begin(), taps.end() );
    for( double tap : taps )
    {
        // One strike can arrive as several hits (a key or a note bound to pads in several lanes,
        // a pad that double-triggers): only the first counts.
        constexpr double kSameStrikeMs = 80.0;
        if( std::fabs( tap - m_lastTapMs ) < kSameStrikeMs )
        {
            continue;
        }
        m_lastTapMs = tap;
        // The pad lights for every strike, so the player can see it was heard.
        FlashLane( LaneOf( PadId::Snare ) );
        if( !calibration.AddTap( tap ) )
        {
            continue;
        }
        // Watch: the note the hit was for goes, as a hit note does in a song.
        NoteState* best = nullptr;
        double bestGap = 0.0;
        for( LaneNotes& lane : m_laneNotes )
        {
            for( size_t i = lane.Cursor; i < lane.Notes.size(); ++i )
            {
                NoteState& note = lane.Notes[i];
                const double gap = std::fabs( note.TimeMs - tap );
                if( note.TimeMs - tap > Calibration::kReachMs )
                {
                    break;
                }
                if( !note.Judged && gap <= Calibration::kReachMs && ( !best || gap < bestGap ) )
                {
                    best = &note;
                    bestGap = gap;
                }
            }
        }
        if( best )
        {
            best->Judged = true;
            HideNote( *best );
        }
    }
}


void NoteHighwayCore::JudgeMisses( double inJudgeTimeMs )
{
    // The calibration counts nothing as a miss; a note nobody hit goes grey once it is out of reach.
    const double window = SongMs( m_calibrating ? Calibration::kReachMs : static_cast<double>( kGoodWindowMs ) );
    const double perfectWindow = SongMs( kPerfectWindowMs );
    for( LaneNotes& lane : m_laneNotes )
    {
        while( lane.Cursor < lane.Notes.size() )
        {
            NoteState& note = lane.Notes[lane.Cursor];
            if( !note.Judged )
            {
                if( note.TimeMs + window >= inJudgeTimeMs )
                {
                    break;
                }
                note.Judged = true;
                // Missed notes go grey and keep scrolling past.
                GreyOut( note );
                if( !m_calibrating )
                {
                    ApplyJudgement( Judgement::Miss, 0.0 );
                    MarkPerformance( "miss", inJudgeTimeMs, &note );
                    FeedCrowdMeter( note.TimeMs, Judgement::Miss );
                    m_lastHint.clear();
                }
            }
            ++lane.Cursor;
        }
        if( m_calibrating )
        {
            // How late a hit lands is the thing being measured: no dimming to hurry the player.
            continue;
        }
        // What is left at the cursor is still in reach. Once a note is past the Perfect window its
        // gem dims: it has gone by the bar, and a hit now scores less.
        for( size_t i = lane.Cursor; i < lane.Notes.size(); ++i )
        {
            NoteState& note = lane.Notes[i];
            if( note.TimeMs + perfectWindow >= inJudgeTimeMs )
            {
                break;
            }
            if( !note.Judged && !note.Late && note.Note )
            {
                DimLate( note );
            }
        }
    }
}


void NoteHighwayCore::ApplyJudgement( Judgement inJudgement, double inOffsetMs )
{
    // The HUD only speaks up when there is something to fix (a miss, early, late) or to
    // celebrate (the streak callout). A Perfect says nothing: its pad lights, and what is on
    // screen fades on its own.
    if( m_songPractice.IsActive() )
    {
        // Song practice keeps each pass's own tally.
        m_songPractice.Count( inJudgement == Judgement::Perfect ? PracticeSession::Grade::Perfect : inJudgement == Judgement::Great ? PracticeSession::Grade::Great
            : inJudgement == Judgement::Good ? PracticeSession::Grade::Good : PracticeSession::Grade::Miss );
    }
    if( inJudgement == Judgement::Miss && m_noFail )
    {
        // No fail: counted, but the streak, the drums and the crowd carry on.
        ++m_missed;
        m_judgementAge = 0.f;
        m_lastJudgement = "MISS";
        m_lastTiming.clear();
        return;
    }
    if( inJudgement == Judgement::Miss )
    {
        // With no stakes (song practice) a miss costs the streak and nothing else: the drum stems
        // play on, since they are what is being learned, and the crowd doesn't turn.
        if( !HasNoStakes() )
        {
            m_venueShow.OnMiss();
        }
        ++m_missed;
        if( m_combo > 0 )
        {
            m_streakShakeRemaining = kStreakShakeSeconds;
        }
        if( Multiplier( m_combo ) > 1 )
        {
            m_streakBrokeAge = 0.f;
        }
        m_combo = 0;
        m_judgementAge = 0.f;
        m_lastJudgement = "MISS";
        m_lastTiming.clear();
        m_callout.clear();
        if( !HasNoStakes() )
        {
            SetDrumsAudible( false );
        }
        return;
    }

    ++m_combo;
    // A multiplier step, then every fifty in a row (the crowd's cheer, VenueShow::OnStreak).
    if( Multiplier( m_combo ) > Multiplier( m_combo - 1 ) )
    {
        m_callout = "x" + std::to_string( Multiplier( m_combo ) );
        m_calloutAge = 0.f;
    }
    else if( m_combo % 50 == 0 )
    {
        m_callout = std::to_string( m_combo ) + " STREAK";
        m_calloutAge = 0.f;
    }
    m_maxCombo = std::max( m_maxCombo, m_combo );
    m_venueShow.OnStreak( m_combo );
    int points = 0;
    switch( inJudgement )
    {
    case Judgement::Perfect: ++m_perfect; points = 100; break;
    case Judgement::Great: ++m_great; points = 75; break;
    default: ++m_good; points = 50; break;
    }
    // Keep the live streak across songs, but only bank hits from this chart in its record.
    const int hits = m_perfect + m_great + m_good - m_songStart.Perfect - m_songStart.Great - m_songStart.Good;
    m_songMaxCombo = std::max( m_songMaxCombo, std::min( m_combo, hits ) );
    m_score += points * Multiplier( m_combo );
    m_offsetSumMs += inOffsetMs;
    ++m_offsetCount;
    const int offset = static_cast<int>( std::lround( inOffsetMs ) );
    if( inJudgement != Judgement::Perfect )
    {
        // Which way it was off, and by how much. On time but a grade down is the wrong
        // technique: the hint says what was wanted, and there is no timing to show.
        const bool offTime = std::abs( offset ) > static_cast<int>( kPerfectWindowMs );
        m_judgementAge = 0.f;
        m_lastJudgement = !offTime ? std::string() : offset < 0 ? "EARLY" : "LATE";
        m_lastTiming = offTime ? std::to_string( std::abs( offset ) ) + " ms" : std::string();
    }
    SetDrumsAudible( true );
}


void NoteHighwayCore::SetDrumsAudible( bool inAudible )
{
    // The drum stems are the player's part: they drop out on a miss and come back on the next hit.
    if( m_drumsAudible != inAudible )
    {
        m_drumsAudible = inAudible;
        if( CommandLine::Has( "--highway-log" ) )
        {
            BRUH_FMT( "Highway: drums %s at %.0f ms", inAudible ? "back" : "muted", m_songTimeMs );
        }
        m_currentTrackPack.SetDrumVolume( inAudible ? 1.f : 0.f );
    }
}


double NoteHighwayCore::SongLengthMs() const
{
    // The audio's length once it has loaded (AudioPack has no sounds before then).
    const bool loaded = m_songState == SongState::LeadIn || m_songState == SongState::Playing || m_songState == SongState::Failed || m_songState == SongState::Finished;
    return loaded && m_trackData ? static_cast<double>( m_currentTrackPack.GetLength() ) : 0.0;
}


bool NoteHighwayCore::CanRetryAtDrums() const
{
    // The first campaign performance plays the opening in full.
    return m_drumStartMs > 0.0 && ( !GigSession::GetInstance().IsActive() || m_songTimeMs >= m_firstNoteMs );
}


void NoteHighwayCore::SeekTo( double inTimeMs, bool inDrumStart )
{
    if( m_credits.Holding ) return;
    const double lengthMs = SongLengthMs();
    if( !m_trackData || lengthMs <= 0.0 || m_songState == SongState::Idle || m_songState == SongState::Loading || m_songState == SongState::Failed || m_songState == SongState::Finished )
    {
        // (A failed song is winding down to its results: there is nothing left to seek in.)
        return;
    }
    if( m_credits.Active )
    {
        m_skippedAhead = true;
        if( inTimeMs < 0.0 )
        {
            // The basement runs before the recording. Let the usual lead-in restart
            // every stem together at zero, even when scrubbing back from the album.
            m_currentTrackPack.Stop();
            m_stemsHeld = false;
            m_songState = SongState::LeadIn;
            m_songTimeMs = std::max( inTimeMs, -m_venueShow.FinaleLeadInSeconds() * 1000.0 );
            if( CommandLine::Has( "--highway-log" ) ) BRUH_FMT( "Highway: seek to %.0f ms", m_songTimeMs );
            return;
        }
    }
    const double target = std::clamp( inTimeMs, 0.0, std::max( 0.0, lengthMs - 500.0 ) );
    MarkPerformance( "seek", target );
    // Skipping ahead leaves notes unjudged, so the run's result isn't a fair one to keep. Going
    // back (a resume's run-up, a retry of a passage) is fine.
    // A fresh start before the first playable note leaves every judgement intact.
    const bool intro = inDrumStart && m_songState == SongState::LeadIn && target < m_firstNoteMs && !m_guitar.IsActive();
    m_skippedAhead = m_skippedAhead || ( !intro && target > m_songTimeMs + 1000.0 );
    if( m_songState == SongState::LeadIn )
    {
        // (Stems a practice pass was holding for its lead-in are playing already.)
        if( !m_stemsHeld )
        {
            m_currentTrackPack.Play();
        }
        m_stemsHeld = false;
        m_songState = SongState::Playing;
    }
    // AudioPack::Seek leaves the stems paused at the new position.
    m_currentTrackPack.Seek( static_cast<float>( target / lengthMs ) );
    if( !m_isPaused )
    {
        m_currentTrackPack.Resume();
    }
    m_songTimeMs = target;
    m_clockErrorMs = 0.0;
    m_lastAudioPositionMs = m_currentTrackPack.GetPositionMs();
    m_songClockStamp = std::chrono::steady_clock::now();
    if( !m_credits.Active ) RearmNotes();
    if( m_crowdArmed )
    {
        // The notes the seek passed will never be judged: the meter stops waiting for them. Up
        // to the earliest note RearmNotes left open (the judge time less the miss window), no
        // further, or a note skipped here would have its miss refused when it comes. (A seek
        // forward ends the meter's run anyway, HasCrowdMeter; this keeps its state true.)
        m_crowd.SkipTo( JudgeTimeMs() - SongMs( kGoodWindowMs ) );
    }
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: seek to %.0f ms", target );
    }
}


void NoteHighwayCore::ScrubTo( double inTimeMs )
{
    // The debug scrubber and --seek. In song practice a pass is played whole or not at all: the
    // one in hand is dropped, and a jump out of a loop starts the loop over instead.
    const bool running = m_songState == SongState::LeadIn || m_songState == SongState::Playing;
    if( running && !m_practiceDone && m_songPractice.IsLooping() && ( inTimeMs < m_songPractice.RestartMs() || inTimeMs >= m_songPractice.SpanEndMs() ) )
    {
        StartPracticePass();
        return;
    }
    // A campaign song is beaten on one straight pass. Going back would play judged notes again
    // and count them twice, so a scrub either way leaves the run unrecorded, with no meter.
    const GigSession& gig = GigSession::GetInstance();
    if( running && m_trackData && gig.StorySet() && gig.CurrentTrack() == m_trackIndex )
    {
        m_skippedAhead = true;
    }
    SeekTo( inTimeMs );
    if( running && m_songPractice.IsActive() )
    {
        ResetPassScore();
        m_songPractice.BeginPass();
    }
}


void NoteHighwayCore::RearmNotes()
{
    // Notes already past the judge are cleared without counting; the rest are armed again and the
    // window spawns them fresh (hit ones were deleted, missed ones greyed). A practice loop arms
    // only its own notes: the ones around it come back as grey gems that can't be hit.
    const double judgeTime = JudgeTimeMs();
    const double window = SongMs( kGoodWindowMs );
    const bool looping = m_songPractice.IsLooping();
    for( LaneNotes& lane : m_laneNotes )
    {
        for( size_t i = lane.Live.Begin; i < lane.Live.End; ++i )
        {
            HideNote( lane.Notes[i] );
        }
        lane.Live = LiveRange();
        lane.Cursor = lane.Notes.size();
        for( size_t i = 0; i < lane.Notes.size(); ++i )
        {
            NoteState& note = lane.Notes[i];
            const bool outside = looping && !m_songPractice.InSpan( note.TimeMs );
            note.Judged = outside || note.TimeMs + window < judgeTime;
            note.Passed = outside;
            note.Late = false;
            if( !note.Judged )
            {
                lane.Cursor = std::min( lane.Cursor, i );
            }
        }
    }
    if( TrackMover )
    {
        Transform& mover = TrackMover->GetComponent<Transform>();
        Vector3 position = mover.GetPosition();
        position.z = static_cast<float>( VisualTimeMs() / 1000.0 ) * m_appliedSpeed;
        mover.SetPosition( position );
    }
    UpdateWindow( VisualTimeMs() );
    SetDrumsAudible( true );
    m_guitar.Rearm( judgeTime, SongMs( GuitarJudge::kWindowMs ) );
    m_lastJudgement.clear();
    m_lastTiming.clear();
    m_callout.clear();
    m_lastHint.clear();
}


double NoteHighwayCore::Accuracy() const
{
    const int judged = m_perfect + m_great + m_good + m_missed;
    return judged > 0 ? ( m_perfect + m_great * 0.75 + m_good * 0.5 ) * 100.0 / judged : 100.0;
}


double NoteHighwayCore::SongAccuracy() const
{
    const int perfect = m_perfect - m_songStart.Perfect;
    const int great = m_great - m_songStart.Great;
    const int good = m_good - m_songStart.Good;
    const int judged = perfect + great + good + m_missed - m_songStart.Missed;
    return judged > 0 ? ( perfect + great * 0.75 + good * 0.5 ) * 100.0 / judged : 100.0;
}


void NoteHighwayCore::BeginPractice( const PracticeRequest& inRequest )
{
    // The song's loopable stretches: the chart's sections, else even chunks of bars from the
    // beat lines, else of time (PracticeSession::BuildSections). The last runs a second past the
    // last note.
    std::vector<double> noteTimes;
    for( const LaneNotes& lane : m_laneNotes )
    {
        for( const NoteState& note : lane.Notes )
        {
            noteTimes.push_back( note.TimeMs );
        }
    }
    std::sort( noteTimes.begin(), noteTimes.end() );
    std::vector<PracticeBeat> beats;
    beats.reserve( m_beatLines.size() );
    for( const BeatLine& line : m_beatLines )
    {
        beats.push_back( { line.TimeMs, line.Measure } );
    }
    std::vector<std::pair<double, std::string>> marks;
    for( const TimedCueData& section : m_trackData->m_venue.m_sections )
    {
        marks.emplace_back( static_cast<double>( section.m_time ) * 1000.0, section.m_name );
    }
    m_songPractice.Begin( PracticeSession::BuildSections( marks, beats, noteTimes, m_lastNoteMs + 1000.0 ), beats, noteTimes, inRequest );
    m_practiceStartPending = m_songPractice.IsLooping();
    m_practiceDone = false;
    m_passFrames = 0;
    m_passFrameSumMs = m_passFrameMaxMs = 0.0;
    if( CommandLine::Has( "--highway-log" ) )
    {
        const std::vector<PracticeSection>& sections = m_songPractice.Sections();
        BRUH_FMT( "Highway: practice: %d%% speed, %s, %d sections (%d from the chart), loop %s", m_songPractice.SpeedPercent(), m_songPractice.KeepPitch() ? "pitch kept" : "pitch follows",
            static_cast<int>( sections.size() ), static_cast<int>( marks.size() ), m_songPractice.IsLooping() ? m_songPractice.SpanTitle().c_str() : "off" );
        for( size_t i = 0; i < sections.size(); ++i )
        {
            BRUH_FMT( "Highway: practice: section %d '%s' %.0f to %.0f ms, %d notes", static_cast<int>( i ), sections[i].Name.c_str(), sections[i].StartMs, sections[i].EndMs, sections[i].Notes );
        }
    }
}


void NoteHighwayCore::UpdatePracticeTouchBar()
{
    if( !m_songPractice.IsActive() || m_practiceDone || m_practiceStartPending ||
        ( m_songState != SongState::LeadIn && m_songState != SongState::Playing ) ||
        !TouchBar::Begin( "drumsmith.practice", 10 ) ) return;

    const auto& practice = m_songPractice;
    const bool loop = practice.IsLooping();
    const int count = static_cast<int>( practice.Sections().size() );
    const int first = practice.FirstSection();
    const int last = practice.LastSection();
    if( TouchBar::Button( "prev", "Previous", first > 0 ) ) SetPracticeLoop( first - 1, first - 1 );
    TouchBar::Label( "span", loop ? practice.SpanTitle() : "Whole song" );
    if( TouchBar::Button( "next", loop ? "Next" : "Loop first", last + 1 < count ) ) SetPracticeLoop( last + 1, last + 1 );
    if( TouchBar::Button( "all", "All", loop ) ) SetPracticeLoop( -1, -1 );

    const int speed = practice.SpeedPercent();
    if( TouchBar::Button( "slower", "-5%", speed > PracticeSession::kMinSpeedPercent ) ) SetPracticeSpeed( PracticeSession::StepSpeed( speed, -1 ) );
    TouchBar::Label( "speed", std::to_string( speed ) + "%" );
    if( TouchBar::Button( "faster", "+5%", speed < PracticeSession::kMaxSpeedPercent ) ) SetPracticeSpeed( PracticeSession::StepSpeed( speed, 1 ) );
    if( TouchBar::Button( "restart", "Restart" ) )
    {
        if( loop ) StartPracticePass();
        else ScrubTo( 0.0 );
    }
    const double accuracy = practice.LastAccuracy();
    TouchBar::Label( "last", accuracy < 0 ? "Last --" : "Last " + std::to_string( std::lround( accuracy ) ) + "%" );
}


void NoteHighwayCore::ApplyPracticeSpeed()
{
    m_currentTrackPack.SetPlaybackSpeed( static_cast<float>( m_songPractice.Speed() ), m_songPractice.KeepPitch() );
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: practice: stems at %.2f, pitch %s, the shifter holds the sound back %.1f ms", m_currentTrackPack.GetPlaybackSpeed(),
            m_currentTrackPack.IsPitchKept() ? "kept" : "follows the speed", m_currentTrackPack.OutputDelayMs() );
    }
}


void NoteHighwayCore::ResetPassScore()
{
    MarkPerformance( "passStart", m_songPractice.IsLooping() ? m_songPractice.SpanStartMs() : m_songTimeMs );
    // A pass starts clean: nothing of the last one's score, streak or timing carries into it.
    m_score = m_combo = m_maxCombo = m_perfect = m_great = m_good = m_missed = m_wrongTechnique = 0;
    m_guitar.ResetScore();
    m_songStart = Counts();
    m_songMaxCombo = 0;
    m_offsetSumMs = 0.0;
    m_offsetCount = 0;
    m_lastJudgement.clear();
    m_lastTiming.clear();
    m_lastHint.clear();
    m_callout.clear();
    m_judgementAge = 10.f;
    m_calloutAge = 10.f;
    m_streakShakeRemaining = 0.f;
    m_streakBrokeAge = 10.f;
    m_shownScore = 0.0;
}


void NoteHighwayCore::StartPracticePass()
{
    const auto started = std::chrono::steady_clock::now();
    ResetPassScore();
    m_songPractice.BeginPass();
    if( !m_songPractice.IsLooping() )
    {
        return;
    }
    const double lengthMs = SongLengthMs();
    if( lengthMs > 0.0 && m_songPractice.SpanStartMs() > lengthMs - 500.0 )
    {
        // A loop that starts past the end of the recording (a chart longer than its audio) has
        // nowhere to seek to: the loop comes off and the song plays on.
        m_songPractice.SetLoop( -1, -1 );
        SyncPracticeRequest();
        m_songPractice.BeginPass();
        RearmNotes();
        return;
    }
    // Back to the loop's count-in: the run-up plays the song into the loop.
    const double restart = m_songPractice.RestartMs();
    if( restart >= 0.0 )
    {
        if( m_songState == SongState::Playing && !m_currentTrackPack.IsPlaying() )
        {
            // The recording ran out under a loop that goes to the song's end: channels that
            // have ended can't be moved, so the stems are started afresh for the seek to place.
            m_currentTrackPack.Stop();
            m_currentTrackPack.Play();
        }
        SeekTo( restart );
    }
    else
    {
        // The loop opens the song, so its run-up is the silence before it. The stems are
        // stopped and started again now, held by the group's pause, so every stream has the
        // whole run-up to get back to its start; the lead-in lets them go together at 0
        // (UpdateSongClock).
        m_currentTrackPack.Stop();
        m_stemsHeld = m_currentTrackPack.IsReady();
        if( m_stemsHeld )
        {
            m_currentTrackPack.Pause();
            m_currentTrackPack.Play();
        }
        m_songState = SongState::LeadIn;
        m_songTimeMs = restart;
        m_clockErrorMs = 0.0;
        m_lastAudioPositionMs = 0;
        m_songClockStamp = std::chrono::steady_clock::now();
        RearmNotes();
    }
    if( CommandLine::Has( "--highway-log" ) )
    {
        const std::pair<size_t, size_t> notes = m_songPractice.SpanNotes();
        BRUH_FMT( "Highway: practice: pass %d of '%s' from %.0f ms (count-in %.0f ms of song, %.0f ms for the player), loop %.0f to %.0f ms, %d notes; the jump took %.2f ms",
            m_songPractice.PassNumber(), m_songPractice.SpanTitle().c_str(), restart, m_songPractice.CountInMs(), PlayerMs( m_songPractice.CountInMs() ), m_songPractice.SpanStartMs(),
            m_songPractice.SpanEndMs(), static_cast<int>( notes.second - notes.first ), std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - started ).count() );
        m_practiceJumpFrames = 6;
    }
}


void NoteHighwayCore::EndPracticePass()
{
    MarkPerformance( "passEnd", m_songTimeMs );
    const PracticePass pass = m_songPractice.EndPass();
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: practice: pass %d done at %.0f ms, %d%% speed: perfect %d great %d good %d missed %d, %.1f%%, best combo %d, average timing %.1f ms; %d frames, mean %.2f ms, longest %.2f ms",
            pass.Number, m_songTimeMs, pass.SpeedPercent, pass.Perfect, pass.Great, pass.Good, pass.Missed, pass.Accuracy(), m_maxCombo, m_offsetCount > 0 ? m_offsetSumMs / m_offsetCount : 0.0,
            m_passFrames, m_passFrames > 0 ? m_passFrameSumMs / m_passFrames : 0.0, m_passFrameMaxMs );
    }
    m_passFrames = 0;
    m_passFrameSumMs = m_passFrameMaxMs = 0.0;
    if( m_songPractice.Done() )
    {
        // The passes asked for have been played (PracticeRequest::Passes): the run ends here.
        m_practiceDone = true;
        return;
    }
    StartPracticePass();
}


void NoteHighwayCore::SyncPracticeRequest()
{
    const std::string key = m_trackData ? TrackDatabase::FavoriteKey( *m_trackData ) : std::string();
    if( const PracticeRequest* pending = PracticeSession::RequestFor( m_trackIndex, key ) )
    {
        PracticeRequest request = *pending;
        request.SpeedPercent = m_songPractice.SpeedPercent();
        request.FirstSection = m_songPractice.FirstSection();
        request.LastSection = m_songPractice.LastSection();
        request.KeepPitch = m_songPractice.KeepPitch();
        PracticeSession::Request( request );
        // (Tied to this track again.)
        PracticeSession::RequestFor( m_trackIndex, key );
    }
}


void NoteHighwayCore::SetPracticeSpeed( int inSpeedPercent )
{
    if( !m_songPractice.IsActive() || !m_songPractice.SetSpeed( inSpeedPercent ) )
    {
        return;
    }
    ApplyPracticeSpeed();
    SyncPracticeRequest();
    // A pass is played at one speed: the one in hand is dropped and the loop starts over. (Still
    // loading, the first jump is yet to come and will use the new speed.)
    const bool running = m_songState == SongState::LeadIn || m_songState == SongState::Playing;
    if( m_songPractice.IsLooping() && running && !m_practiceStartPending && !m_practiceDone )
    {
        StartPracticePass();
    }
}


void NoteHighwayCore::SetPracticeLoop( int inFirstSection, int inLastSection )
{
    if( !m_songPractice.IsActive() || !m_songPractice.SetLoop( inFirstSection, inLastSection ) )
    {
        return;
    }
    SyncPracticeRequest();
    const bool running = m_songState == SongState::LeadIn || m_songState == SongState::Playing;
    if( !running || m_practiceDone )
    {
        // Still loading: the first jump goes to wherever the loop now is.
        m_practiceStartPending = m_songState == SongState::Loading && m_songPractice.IsLooping();
        return;
    }
    m_practiceStartPending = false;
    if( m_songPractice.IsLooping() )
    {
        StartPracticePass();
    }
    else
    {
        // The loop is off: the song plays on from here, every note ahead armed, as one pass.
        ResetPassScore();
        m_songPractice.BeginPass();
        RearmNotes();
    }
}


void NoteHighwayCore::SetPracticeKeepPitch( bool inKeepPitch )
{
    if( !m_songPractice.IsActive() || !m_songPractice.SetKeepPitch( inKeepPitch ) )
    {
        return;
    }
    ApplyPracticeSpeed();
    SyncPracticeRequest();
}


void NoteHighwayCore::ApplyPracticeSettings( int inSpeedPercent, int inFirstSection, int inLastSection, bool inKeepPitch, bool inRestartPass )
{
    if( !m_songPractice.IsActive() )
    {
        return;
    }
    const bool speed = m_songPractice.SetSpeed( inSpeedPercent );
    const bool pitch = m_songPractice.SetKeepPitch( inKeepPitch );
    const bool loop = m_songPractice.SetLoop( inFirstSection, inLastSection );
    if( speed || pitch )
    {
        ApplyPracticeSpeed();
    }
    if( speed || pitch || loop )
    {
        SyncPracticeRequest();
    }
    const bool running = m_songState == SongState::LeadIn || m_songState == SongState::Playing;
    if( !running || m_practiceDone )
    {
        // Still loading: the first jump goes to wherever the loop now is, at the new speed.
        if( m_songState == SongState::Loading )
        {
            m_practiceStartPending = m_songPractice.IsLooping();
        }
        return;
    }
    if( m_songPractice.IsLooping() )
    {
        // A pass is played at one speed over one loop: a change (or RESTART LOOP) starts a new
        // one from the count-in.
        if( speed || loop || inRestartPass )
        {
            m_practiceStartPending = false;
            StartPracticePass();
        }
    }
    else if( loop )
    {
        // The loop is off: the song plays on from here, every note ahead armed, as one pass.
        ResetPassScore();
        m_songPractice.BeginPass();
        RearmNotes();
    }
}


std::vector<PracticeSection> NoteHighwayCore::SongSections() const
{
    // As BeginPractice builds them, so an index means the same section in the practice run.
    std::vector<double> noteTimes;
    for( const LaneNotes& lane : m_laneNotes )
    {
        for( const NoteState& note : lane.Notes )
        {
            noteTimes.push_back( note.TimeMs );
        }
    }
    std::sort( noteTimes.begin(), noteTimes.end() );
    std::vector<PracticeBeat> beats;
    beats.reserve( m_beatLines.size() );
    for( const BeatLine& line : m_beatLines )
    {
        beats.push_back( { line.TimeMs, line.Measure } );
    }
    std::vector<std::pair<double, std::string>> marks;
    if( m_trackData )
    {
        for( const TimedCueData& section : m_trackData->m_venue.m_sections )
        {
            marks.emplace_back( static_cast<double>( section.m_time ) * 1000.0, section.m_name );
        }
    }
    return PracticeSession::BuildSections( marks, beats, noteTimes, m_lastNoteMs + 1000.0 );
}


void NoteHighwayCore::FindPracticeFocus()
{
    m_practiceFocusFound = true;
    const std::vector<PracticeSection> sections = SongSections();
    m_practiceFocus = PracticeSession::FocusSection( sections, m_runGrades, m_meterFailed ? m_crowd.FailedAtMs() : -1.0 );
    m_practiceFocusLine.clear();
    if( m_practiceFocus.Section >= 0 && m_practiceFocus.Section < static_cast<int>( sections.size() ) )
    {
        const std::string& name = sections[static_cast<size_t>( m_practiceFocus.Section )].Name;
        char text[160];
        if( m_practiceFocus.WhereFailed )
        {
            std::snprintf( text, sizeof( text ), "%s is where the crowd walked out.", name.c_str() );
        }
        else
        {
            std::snprintf( text, sizeof( text ), "%s was your weakest part (%.1f%%).", name.c_str(), std::max( 0.0, m_practiceFocus.Accuracy ) );
        }
        m_practiceFocusLine = text;
    }
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: practice focus: section %d of %d (%s), %.1f%%, from %d judged notes", m_practiceFocus.Section, static_cast<int>( sections.size() ),
            m_practiceFocus.WhereFailed ? "where the meter emptied" : "worst accuracy", m_practiceFocus.Accuracy, static_cast<int>( m_runGrades.size() ) );
    }
}


void NoteHighwayCore::UpdatePracticeHud( RmlUiCore& inUi )
{
    // Song practice's HUD values. The practice UI reads these; the list of sections and each
    // pass's counts come from SongPractice().
    const bool on = m_songPractice.IsActive();
    const bool running = m_songState == SongState::LeadIn || m_songState == SongState::Playing;
    const auto percent = []( double inAccuracy ) {
        char text[16];
        std::snprintf( text, sizeof( text ), "%.1f%%", inAccuracy );
        return std::string( text );
    };
    std::string last;
    std::string best;
    std::string change;
    std::string history;
    if( on )
    {
        const std::vector<PracticePass>& passes = m_songPractice.History();
        if( m_songPractice.LastAccuracy() >= 0.0 )
        {
            last = percent( m_songPractice.LastAccuracy() );
            best = percent( m_songPractice.BestAccuracy() );
        }
        size_t judged = 0;
        for( const PracticePass& pass : passes )
        {
            judged += pass.Judged() > 0 ? 1 : 0;
        }
        if( judged >= 2 )
        {
            char text[16];
            std::snprintf( text, sizeof( text ), "%+.1f", m_songPractice.LastChange() );
            change = text;
        }
        // The last eight passes, oldest first (a pass with no notes in it has no accuracy).
        for( size_t i = passes.size() > 8 ? passes.size() - 8 : 0; i < passes.size(); ++i )
        {
            history += ( history.empty() ? "" : "  " ) + ( passes[i].Judged() > 0 ? percent( passes[i].Accuracy() ) : std::string( "--" ) );
        }
    }
    inUi.ModelSetNumber( kModel, "song_practice", on );
    inUi.ModelSetNumber( kModel, "song_practice_speed", on ? m_songPractice.SpeedPercent() : 100 );
    inUi.ModelSetString( kModel, "song_practice_loop", on ? m_songPractice.SpanTitle() : std::string() );
    // (Once the run is over, the last pass played; while it runs, the one in hand.)
    const bool over = m_practiceDone || m_songState == SongState::Finished;
    inUi.ModelSetNumber( kModel, "song_practice_pass", !on ? 0 : over ? static_cast<int>( m_songPractice.History().size() ) : m_songPractice.PassNumber() );
    if( on && m_songPractice.IsLooping() )
    {
        // The notes there are to hit are the loop's.
        const std::pair<size_t, size_t> notes = m_songPractice.SpanNotes();
        inUi.ModelSetNumber( kModel, "total_notes", static_cast<double>( notes.second - notes.first ) );
    }
    else if( on )
    {
        inUi.ModelSetNumber( kModel, "total_notes", m_totalNotes );
    }
    inUi.ModelSetNumber( kModel, "song_practice_count_in", on && running && m_songPractice.IsLooping() && JudgeTimeMs() < m_songPractice.SpanStartMs() );
    inUi.ModelSetString( kModel, "song_practice_last", last );
    inUi.ModelSetString( kModel, "song_practice_best", best );
    inUi.ModelSetString( kModel, "song_practice_change", change );
    inUi.ModelSetString( kModel, "song_practice_history", history );
    // Said plainly when the slowed audio isn't pitch-corrected.
    inUi.ModelSetString( kModel, "song_practice_pitch", on && m_songPractice.SpeedPercent() < 100 && !m_currentTrackPack.IsPitchKept() ? "Slowed audio plays lower" : "" );
}


bool NoteHighwayCore::RunIsRecorded() const
{
    if( !m_trackData || m_trackData->m_calibration || HasNoStakes() )
    {
        return false;
    }
    // (Autoplay counts: it is a development tool, and a run it played is a run.)
    return !( m_noFail || m_usedNoFail || m_skippedAhead );
}


bool NoteHighwayCore::HasCrowdMeter() const
{
    const GigSession& gig = GigSession::GetInstance();
    CrowdMeterRun run;
    run.StorySong = m_trackData && gig.StorySet() && gig.CurrentTrack() == m_trackIndex;
    run.NoStakes = HasNoStakes();
    run.Lesson = m_trackData && m_trackData->m_practice;
    run.Calibration = m_calibrating || ( m_trackData && m_trackData->m_calibration );
    run.NoFail = m_noFail || m_usedNoFail;
    run.SkippedAhead = m_skippedAhead;
    // (Armed: the meter was given this song's notes when it was set up.)
    return m_crowdArmed && CrowdMeter::RunsIn( run );
}


void NoteHighwayCore::BeginCrowdMeter()
{
    m_crowdArmed = false;
    m_meterFailed = false;
    m_failAge = 0.f;
    m_failFading = false;
    m_failedAtPercent = 0.0;
    m_crowdDanger = false;
    m_crowdPulse = 0.f;
    m_runGrades.clear();
    m_practiceFocus = PracticeFocus();
    m_practiceFocusFound = false;
    m_practiceFocusLine.clear();
    const GigSession& gig = GigSession::GetInstance();
    const ProgressionStorySet* set = gig.StorySet();
    if( !set || !m_trackData || gig.CurrentTrack() != m_trackIndex || m_trackData->m_practice || m_trackData->m_calibration || HasNoStakes() )
    {
        return;
    }
    // Every note the highway will judge, once each (a chord is several equal times). The meter
    // starts afresh for each song, a continuous show's too: each song is beaten on its own, so
    // none inherits the last one's crowd.
    std::vector<double> times;
    times.reserve( static_cast<size_t>( std::max( m_totalNotes, 0 ) ) );
    for( const LaneNotes& lane : m_laneNotes )
    {
        for( const NoteState& note : lane.Notes )
        {
            times.push_back( note.TimeMs );
        }
    }
    m_crowd.Begin( set->Meter, times, GameSettings::GetInstance().CrowdMeterRelaxed() );
    m_crowdArmed = true;
    m_crowdShown = static_cast<float>( m_crowd.Value() );
    if( CommandLine::Has( "--highway-log" ) )
    {
        const CrowdMeterTuning& tuning = m_crowd.Tuning();
        BRUH_FMT( "Highway: crowd meter: set '%s', %s, starts at %.2f, danger at %.2f, a full meter empties in %.1f s, grace until %.0f ms, %d notes",
            set->Id.c_str(), m_crowd.Relaxed() ? "relaxed" : "standard", tuning.Start, tuning.Danger, tuning.DrainSeconds( m_crowd.Relaxed() ), m_crowd.GraceEndMs(), static_cast<int>( times.size() ) );
    }
}


void NoteHighwayCore::FeedCrowdMeter( double inNoteTimeMs, Judgement inJudgement )
{
    // Once per chart note, as it is judged (JudgeHit, JudgeMisses), with the note's own time.
    if( inJudgement == Judgement::None || m_songState == SongState::Failed || !HasCrowdMeter() )
    {
        return;
    }
    m_crowd.Judge( inNoteTimeMs, inJudgement == Judgement::Perfect ? CrowdMeter::Judgement::Perfect : inJudgement == Judgement::Great ? CrowdMeter::Judgement::Great
        : inJudgement == Judgement::Good ? CrowdMeter::Judgement::Good : CrowdMeter::Judgement::Miss );
    // (Kept for the section to practise if the run isn't beaten: FindPracticeFocus.)
    m_runGrades.emplace_back( inNoteTimeMs, inJudgement == Judgement::Perfect ? PracticeSession::Grade::Perfect : inJudgement == Judgement::Great ? PracticeSession::Grade::Great
        : inJudgement == Judgement::Good ? PracticeSession::Grade::Good : PracticeSession::Grade::Miss );
}


void NoteHighwayCore::CheckCrowdMeter( double inJudgeTimeMs )
{
    if( m_songState == SongState::Failed || !HasCrowdMeter() )
    {
        return;
    }
    // JudgeMisses has just judged every note further behind the judge than the miss window, so
    // the meter can't be waiting on a moment older than that and a chord's width. If it is, a
    // note was judged without the meter being told (or never judged): it would hold the meter
    // still for the rest of the song, so it is let go, loudly in a debug build.
    const double window = SongMs( static_cast<double>( kGoodWindowMs ) );
    const double waitingAt = m_crowd.WaitingAtMs();
    const bool stalled = waitingAt >= 0.0 && inJudgeTimeMs - waitingAt > window + CrowdMeter::kChordMs + kCrowdStallSlackMs;
    ME_ASSERT_MSG( !stalled, "The crowd meter is waiting on a note the highway never reported to it" );
    if( stalled )
    {
        m_crowd.SkipTo( inJudgeTimeMs - window );
    }
    // (Once its strip has been taken by the story, meter_taken, the crowd is gone: nothing can fail.)
    if( m_crowd.Failed() && ( m_songState == SongState::LeadIn || m_songState == SongState::Playing ) && !MeterTaken() )
    {
        FailSong();
    }
}


void NoteHighwayCore::FailSong()
{
    // The crowd meter emptied. The run is over and is recorded now, as failed, so leaving
    // during the wind-down changes nothing. From here nothing is judged (Update): the music
    // winds down (UpdateFailed) and the results come up.
    m_meterFailed = true;
    m_failAge = 0.f;
    m_failFading = false;
    const double lengthMs = SongLengthMs();
    const double endMs = lengthMs > 0.0 ? lengthMs : m_lastNoteMs;
    m_failedAtPercent = endMs > 0.0 ? std::clamp( m_crowd.FailedAtMs() * 100.0 / endMs, 0.0, 100.0 ) : 0.0;
    // A continuous show stops here: nothing was opened for a hand-off yet (the tail only starts
    // once every note is judged, and a meter that lasted that long has not failed).
    m_inShowTail = false;
    m_songState = SongState::Failed;
    m_lastJudgement.clear();
    m_lastTiming.clear();
    m_lastHint.clear();
    m_callout.clear();
    // The room takes it as the worst of misses: the crowd and the lights drop.
    m_venueShow.SetPerformance( 0.f );
    m_venueShow.OnMiss();
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: FAILED: the crowd meter emptied at %.0f ms (%.0f%% of the song), judged %d of %d, missed %d", m_crowd.FailedAtMs(), m_failedAtPercent,
            m_perfect + m_great + m_good + m_missed - ( m_songStart.Perfect + m_songStart.Great + m_songStart.Good + m_songStart.Missed ), m_totalNotes, m_missed - m_songStart.Missed );
    }
    RecordResult();
}


void NoteHighwayCore::UpdateFailed( float inDeltaTime )
{
    // Hits are thrown away: nothing is judged once the song has failed.
    MidiDevice::GetInstance().PumpMessages();
    ApplyPendingTints();
    const float step = std::clamp( inDeltaTime, 0.f, 0.1f );
    m_failAge += step;
    // A tape stopping: the speed sags, fastest at first, and the pitch goes down with it (nothing
    // keeps it: the pitch shifter is song practice's, and is left out here). Partway in it fades.
    const float progress = std::clamp( m_failAge / kFailWindDownSeconds, 0.f, 1.f );
    const float speed = 1.f + ( kFailEndSpeed - 1.f ) * ( 1.f - ( 1.f - progress ) * ( 1.f - progress ) );
    m_currentTrackPack.SetPlaybackSpeed( speed, false );
    if( !m_failFading && m_failAge >= kFailFadeAfterSeconds )
    {
        m_failFading = true;
        m_currentTrackPack.FadeOut( std::max( 0.05f, kFailWindDownSeconds - m_failAge ) );
    }
    // The highway and the venue slow down with the music (the clock runs on frame time alone:
    // FMOD's position isn't steered to while the speed changes under it).
    m_songTimeMs += static_cast<double>( step ) * 1000.0 * static_cast<double>( speed );
    if( TrackMover && m_trackData )
    {
        Transform& mover = TrackMover->GetComponent<Transform>();
        Vector3 position = mover.GetPosition();
        position.z = static_cast<float>( VisualTimeMs() / 1000.0 ) * m_appliedSpeed;
        mover.SetPosition( position );
        UpdateWindow( VisualTimeMs() );
    }
    UpdateTargetPads( inDeltaTime );
    m_venueShow.SetPerformance( 0.f );
    m_venueShow.Update( VisualTimeMs(), inDeltaTime * speed );
    if( m_failAge >= kFailWindDownSeconds )
    {
        // Over: the stems stop (at full speed again, should anything start this pack once more)
        // and the results open.
        m_currentTrackPack.Stop();
        m_currentTrackPack.SetPlaybackSpeed( 1.f, false );
        m_songState = SongState::Finished;
        if( CommandLine::Has( "--highway-log" ) )
        {
            BRUH_FMT( "Highway: finished (failed), score %d, perfect %d great %d good %d missed %d, best combo %d", m_score, m_perfect, m_great, m_good, m_missed, m_maxCombo );
        }
    }
    UpdateHud( inDeltaTime );
}


void NoteHighwayCore::UpdateCrowdMeter( RmlUiCore& inUi, float inDeltaTime )
{
    // The crowd meter's strip (BuildCrowdMeter). It shows only in a run that has a meter
    // (HasCrowdMeter); a failed song keeps it, dark, through its wind-down. Being highway parts,
    // its lights come and go with the highway through its rests.
    const bool running = m_songState == SongState::Loading || m_songState == SongState::LeadIn || m_songState == SongState::Playing || m_songState == SongState::Failed;
    const bool shown = running && ( m_meterFailed || HasCrowdMeter() );
    inUi.ModelSetNumber( kModel, "song_failed", m_songState == SongState::Failed );
    // (Once the story has taken the strip, PlanWreck's pieces show it till they're gone.)
    if( m_crowdHousing && m_crowdStripShown != static_cast<int>( shown ) && !MeterTaken() )
    {
        m_crowdStripShown = shown;
        m_crowdHousing->SetActive( shown );
        if( m_crowdMark ) m_crowdMark->SetActive( shown );
        for( const EntityHandle& light : m_crowdLights )
        {
            if( light ) light->SetActive( shown );
        }
    }
    if( !shown )
    {
        m_crowdDanger = false;
        m_crowdPulse = 0.f;
        return;
    }
    // The fill eases to the value, so a hit or a miss reads as movement and not as a flicker.
    const float value = static_cast<float>( m_crowd.Value() );
    m_crowdShown += ( value - m_crowdShown ) * std::clamp( inDeltaTime / kCrowdEaseSeconds, 0.f, 1.f );
    if( std::fabs( value - m_crowdShown ) < 0.001f )
    {
        m_crowdShown = value;
    }
    // Danger holds until the meter is clear of the mark (CrowdMeter::ShowsDanger), and the lit
    // lights beat while it lasts. The grace shows quietly: the meter is there and can't drain yet.
    m_crowdDanger = m_crowd.ShowsDanger( m_crowdDanger );
    m_crowdPulse = m_crowdDanger ? m_crowdPulse + inDeltaTime : 0.f;
    if( !m_crowdHousing )
    {
        return;
    }
    const float length = kCrowdLightPitch * m_crowdLights.size();
    const float markAt = static_cast<float>( std::clamp( m_crowd.Tuning().Danger, 0.0, 1.0 ) ) * length;
    if( m_crowdMark && markAt != m_crowdMarkAt )
    {
        m_crowdMarkAt = markAt;
        Transform& transform = m_crowdMark->GetComponent<Transform>();
        Vector3 position = transform.GetPosition();
        position.z = markAt;
        transform.SetPosition( position );
    }
    // A light's look is its mode, how much of it is lit (in eighths, so the eased value still reads
    // as one moving edge) and the beat's phase; only a light whose look changed is tinted again.
    enum Mode { Play, Grace, Danger, Failed };
    constexpr int kSteps = 8;
    const Mode mode = m_meterFailed ? Failed : m_crowdDanger ? Danger : m_crowd.InGrace( JudgeTimeMs() ) ? Grace : Play;
    const int beat = mode == Danger ? static_cast<int>( std::lround( ( 0.5f + 0.5f * std::sin( m_crowdPulse * kCrowdPulseHz * 6.2831853f ) ) * 15.f ) ) : 0;
    const float glow = 0.6f + 0.4f * ( beat / 15.f );
    const Vector3 idle = mode == Failed ? Vector3( 0.3f, 0.04f, 0.05f ) : Vector3( 0.14f, 0.17f, 0.21f );
    const Vector3 lit = mode == Danger ? Vector3( 1.f, 0.2f, 0.2f ) : mode == Grace ? Vector3( 0.4f, 0.47f, 0.53f ) : Vector3( 0.37f, 0.88f, 0.54f );
    const float fill = std::clamp( m_crowdShown, 0.f, 1.f ) * m_crowdLights.size();
    for( int i = 0; i < static_cast<int>( m_crowdLights.size() ); ++i )
    {
        const int level = mode == Failed ? 0 : static_cast<int>( std::lround( std::clamp( fill - i, 0.f, 1.f ) * kSteps ) );
        const int look = ( mode << 16 ) | ( level << 8 ) | ( level > 0 ? beat : 0 );
        if( look == m_crowdLightLooks[i] )
        {
            continue;
        }
        m_crowdLightLooks[i] = look;
        const float amount = static_cast<float>( level ) / kSteps;
        const Vector3 color = idle + ( lit - idle ) * amount;
        Tint( m_crowdLights[i], color, mode == Danger ? idle + ( lit * ( glow * 1.4f ) - idle ) * amount : color );
    }
}


void NoteHighwayCore::BeginPerformance()
{
    if( m_calibrating || PlayerProfile::GetInstance().File().empty() )
    {
        return;
    }
    const TrackData& track = *m_trackData;
    const GameSettings& settings = GameSettings::GetInstance();
    const GigSession& gig = GigSession::GetInstance();
    const char* mode = track.m_practice ? "lesson" : m_songPractice.IsActive() ? "practice" : gig.IsStory() ? "story" : gig.IsActive() ? "gig" : "freePlay";
    json& header = m_performanceHeader;
    header = { { "version", 1 }, { "startedUtc", PlayerProfile::NowUtc() }, { "track", TrackDatabase::FavoriteKey( track ) }, { "chart", track.VersionId() },
        { "title", track.m_trackName }, { "artist", track.m_artistName }, { "mode", mode }, { "bpm", track.m_bpm },
        { "audioLatencyMs", settings.AudioLatency }, { "videoLatencyMs", settings.VideoLatency }, { "techniqueStrictness", settings.TechniqueStrictness },
        { "noteColumns", { "songMs", "pad", "technique", "velocity", "secondPedal" } } };
    if( track.m_practice && Practice::GetInstance().CurrentLesson() )
    {
        header["lessonId"] = Practice::GetInstance().CurrentLesson()->Id;
    }
    header["usedAutoplay"] = false;
    // Keep the played chart with the take. A later edit or DLC removal cannot change its meaning.
    json& notes = header["notes"] = json::array();
    for( const NoteData& note : track.m_noteData )
    {
        notes.push_back( { static_cast<double>( note.m_triggerTime ) * 1000.0, static_cast<int>( note.m_editorLane ),
            static_cast<int>( note.m_articulation ), note.m_velocity, note.m_secondPedal } );
    }
    json& bars = header["measureStartsMs"] = json::array();
    for( const BeatLine& beat : m_beatLines )
    {
        if( beat.Measure )
        {
            bars.push_back( beat.TimeMs );
        }
    }
    json& sections = header["sections"] = json::array();
    for( const auto& section : track.m_venue.m_sections )
    {
        sections.push_back( { static_cast<double>( section.m_time ) * 1000.0, section.m_name } );
    }
    m_performanceEvents.reserve( track.m_noteData.size() );
}


void NoteHighwayCore::MarkPerformance( const char* inKind, double inSongMs, const NoteState* inNote, const Hit* inHit, double inOffsetMs )
{
    if( !m_performanceHeader.is_null() )
    {
        m_performanceEvents.push_back( { inKind, inNote ? inNote->ChartIndex : -1, inHit ? *inHit : Hit{}, inSongMs, inOffsetMs,
            SpeedPercent(), m_score - m_songStart.Score, m_combo } );
    }
}


void NoteHighwayCore::SavePerformance( const char* inOutcome )
{
    if( m_performanceHeader.is_null() )
    {
        return;
    }
    json header = std::move( m_performanceHeader );
    std::vector<PerformanceEvent> events;
    events.swap( m_performanceEvents );
    if( events.empty() && std::string_view( inOutcome ) == "partial" )
    {
        return;
    }
    namespace fs = std::filesystem;
    const fs::path root = CommandLine::Has( "--profile" ) ? fs::path( PlayerProfile::GetInstance().File() ).parent_path() : fs::path( VFS::Get().GetUserRoot() );
    const fs::path directory = root / "PerformanceHistory";
    const auto file = directory / ( std::to_string( header["startedUtc"].get<int64_t>() ) + "-" + std::to_string( EngineGUID::Generate() ) + ".jsonl" );
    fs::path temp = file;
    temp += ".tmp";
    std::error_code error;
    fs::create_directories( directory, error );
    std::ofstream out( temp, std::ios::binary );
    if( !out )
    {
        YIKES( "Could not create performance history file " + temp.string() );
        return;
    }
    header["outcome"] = inOutcome;
    header["endSongMs"] = m_songTimeMs;
    header["usedNoFail"] = m_usedNoFail;
    header["skippedAhead"] = m_skippedAhead;
    header["endedUtc"] = PlayerProfile::NowUtc();
    header["score"] = m_score - m_songStart.Score;
    header["maxCombo"] = m_songMaxCombo;
    out << header.dump( -1, ' ', false, json::error_handler_t::replace ) << '\n';
    for( const PerformanceEvent& event : events )
    {
        json row = { { "kind", event.Kind }, { "songMs", event.SongMs }, { "speedPercent", event.Speed },
            { "score", event.Score }, { "combo", event.Combo } };
        if( event.ChartIndex >= 0 )
        {
            row["note"] = event.ChartIndex;
        }
        if( event.Input.Pad != PadId::Invalid )
        {
            row["input"] = event.Input.Source;
            row["lane"] = LaneOf( event.Input.Pad );
            if( event.Input.PadKnown )
                row["pad"] = static_cast<int>( event.Input.Pad );
            if( event.Input.TechniqueKnown )
                row["technique"] = static_cast<int>( event.Input.Technique );
            if( event.Input.Velocity >= 0 )
                row["velocity"] = event.Input.Velocity;
            if( event.ChartIndex >= 0 )
                row["offsetMs"] = event.OffsetMs;
        }
        out << row.dump() << '\n';
    }
    out.close();
    if( out )
        fs::rename( temp, file, error );
    if( !out || error )
    {
        YIKES( "Could not finish performance history file " + file.string() );
        fs::remove( temp, error );
    }
}


void NoteHighwayCore::RecordResult()
{
    SavePerformance( m_meterFailed ? "failed" : "completed" );
    m_resultNews.clear();
    m_resultBests.clear();
    m_resultUnlocks.clear();
    m_resultGig.clear();
    m_resultFunds.clear();
    m_verdict = 0;
    m_verdictDetail.clear();
    m_verdictNote.clear();
    if( HasNoStakes() )
    {
        // Song practice: nothing reaches the profile, a gig or the story bank. The results say
        // so, and how the passes went.
        m_resultNews = "Practice: no progression earned.";
        if( const PracticePass* best = m_songPractice.BestPass() )
        {
            char summary[128];
            const int passes = static_cast<int>( m_songPractice.History().size() );
            if( passes > 1 )
            {
                std::snprintf( summary, sizeof( summary ), "Best of %d passes: %.1f%% at %d%% speed", passes, best->Accuracy(), best->SpeedPercent );
            }
            else
            {
                std::snprintf( summary, sizeof( summary ), "%.1f%% at %d%% speed", best->Accuracy(), best->SpeedPercent );
            }
            m_resultBests = summary;
        }
        return;
    }
    if( !RunIsRecorded() )
    {
        return;
    }
    PlayerProfile& profile = PlayerProfile::GetInstance();
    // What the run pays into the band fund (CoreGame/BandFunds.h), added up as it is judged.
    const FundsRules& fundsRules = Progression::GetInstance().Funds();
    std::int64_t pay = 0;
    std::string payReason;
    // (A continuous show's counts run on from song to song: this song's are what it added.)
    const int perfect = m_perfect - m_songStart.Perfect;
    const int great = m_great - m_songStart.Great;
    const int good = m_good - m_songStart.Good;
    // A run the crowd meter cut short answers for the whole chart: the notes it never reached
    // count as missed (GigSession::ChartAccuracy), so dying a third of the way in can't post
    // the accuracy of that third as a best.
    const double accuracy = m_meterFailed ? GigSession::ChartAccuracy( perfect, great, good, m_totalNotes ) : SongAccuracy();
    char text[128];
    if( m_trackData->m_practice )
    {
        const Practice& practice = Practice::GetInstance();
        const PracticeLesson* lesson = practice.CurrentLesson();
        if( !lesson )
        {
            return;
        }
        const PlayerProfile::Outcome outcome = profile.RecordLesson( *lesson, practice.Tempo(), accuracy );
        const PlayerProfile::LessonRecord* record = profile.FindLesson( lesson->Id );
        pay = BandFunds::LessonPayout( fundsRules, accuracy, outcome.LessonPassed );
        payReason = "Lesson: " + lesson->Name;
        if( outcome.LessonPassed )
        {
            m_resultNews = "Lesson passed!";
        }
        else if( record && !record->Passed )
        {
            std::snprintf( text, sizeof( text ), "To pass: %.0f%% at %d BPM or faster", lesson->PassAccuracy, lesson->PassTempo() );
            m_resultNews = text;
        }
        if( record )
        {
            if( record->BestBpm > 0 )
            {
                std::snprintf( text, sizeof( text ), "Best %.1f%%, fastest clean tempo %d BPM", record->BestAccuracy, record->BestBpm );
            }
            else
            {
                std::snprintf( text, sizeof( text ), "Best %.1f%%", record->BestAccuracy );
            }
            m_resultBests = text;
        }
    }
    else
    {
        const std::string key = TrackDatabase::FavoriteKey( *m_trackData );
        PlayerProfile::SongResult result;
        // A failed run may raise the best accuracy (over the whole chart, so never by much) but
        // not the best score or combo.
        result.Score = m_meterFailed ? 0 : m_score - m_songStart.Score;
        result.Accuracy = accuracy;
        result.MaxCombo = m_meterFailed ? 0 : m_songMaxCombo;
        // (A failed run's unplayed notes are misses too: it can never be a full combo.)
        result.Missed = m_meterFailed ? std::max( 1, m_totalNotes - ( perfect + great + good ) ) : m_missed - m_songStart.Missed;
        result.TotalNotes = m_totalNotes;
        // A song with several charts keeps each chart's bests (and news) apart; one chart alone
        // is the song's record.
        const int index = m_trackIndex;
        const auto& library = TrackDatabase::GetInstance().m_trackList.m_tracks;
        const bool severalCharts = m_trackData->IsVersion() || ( index >= 0 && index < static_cast<int>( library.size() ) && library[index].ChartCount() > 1 );
        const std::string version = severalCharts ? std::string( m_trackData->VersionId() ) : std::string();
        const PlayerProfile::ChartRecord* before = severalCharts ? profile.FindSongVersion( key, version ) : profile.FindSong( key );
        const bool firstPlay = !before || before->Plays == 0;
        // A failed run counts as a play and may raise the best accuracy, but it is never news.
        const PlayerProfile::Outcome outcome = profile.RecordSongVersion( key, version, result );
        if( !m_meterFailed && outcome.FirstFullCombo )
        {
            m_resultNews = "Full combo!";
        }
        else if( !m_meterFailed && outcome.NewBestScore && !firstPlay )
        {
            m_resultNews = "New best score!";
        }
        else if( !m_meterFailed && outcome.NewBestAccuracy && !firstPlay )
        {
            m_resultNews = "New best accuracy!";
        }
        if( const PlayerProfile::SongRecord* record = profile.FindSong( key ) )
        {
            std::snprintf( text, sizeof( text ), "Best %d, %.1f%%, played %d time%s", record->BestScore, record->BestAccuracy, record->Plays, record->Plays == 1 ? "" : "s" );
            m_resultBests = text;
        }
        // A gig's song: the set's tally, and the gig completed when its last song passes it. A
        // story set's song is banked as it lands, so leaving now keeps it: its best accuracy
        // whatever the run, beaten only by a run that beat it (GigSession::SongBeaten).
        GigSession& gig = GigSession::GetInstance();
        const bool gigSong = gig.IsActive() && gig.CurrentTrack() == m_trackIndex;
        const ProgressionStorySet* storySet = gigSong ? gig.StorySet() : nullptr;
        const bool wasBeaten = gigSong && gig.CurrentBeaten();
        GigSongRun run;
        run.Accuracy = accuracy;
        // (A meter that emptied in a state that doesn't fail the song still fails the run.)
        run.MeterFailed = m_meterFailed || ( HasCrowdMeter() && m_crowd.Failed() );
        const bool setDone = gig.IsActive() && gig.RecordSong( m_trackIndex, run );
        {
            FundsSongRun paid;
            paid.NotesHit = perfect + great + good;
            paid.Accuracy = accuracy;
            paid.Failed = run.MeterFailed;
            paid.FullCombo = !run.MeterFailed && result.Missed == 0 && result.TotalNotes > 0;
            paid.Gig = gigSong;
            paid.FirstBeaten = storySet && !wasBeaten && GigSession::Verdict( run, *storySet ) == GigVerdict::Beaten;
            pay = BandFunds::SongPayout( fundsRules, paid );
            payReason = m_trackData->m_trackName;
        }
        if( gig.IsStory() && !gig.IsOneSitting() )
        {
            gig.Bank( profile );
            profile.Save();
        }
        if( storySet )
        {
            // A campaign song's verdict (GigSession::Verdict), and what follows from it.
            const GigVerdict verdict = GigSession::Verdict( run, *storySet );
            m_verdict = static_cast<int>( verdict );
            char detail[192];
            if( verdict == GigVerdict::Failed )
            {
                std::snprintf( detail, sizeof( detail ), "The crowd walked out %.0f%% of the way through the song. Last the whole song and reach %.0f%% to beat it.", m_failedAtPercent, storySet->PassAccuracy );
            }
            else if( verdict == GigVerdict::NotEnough )
            {
                std::snprintf( detail, sizeof( detail ), "%.1f%% against a pass mark of %.0f%%. Reach the mark to beat the song.", accuracy, storySet->PassAccuracy );
            }
            else
            {
                std::snprintf( detail, sizeof( detail ), "%.1f%% against a pass mark of %.0f%%.", accuracy, storySet->PassAccuracy );
            }
            m_verdictDetail = detail;
            const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
            const int next = gig.NextTrack();
            if( verdict != GigVerdict::Beaten && gig.SittingOver() )
            {
                m_verdictNote = "This set is played in one sitting, so the run ends here. It starts again from the first song.";
            }
            else if( verdict != GigVerdict::Beaten && gig.IsContinuous() && !gig.CanGoOn() )
            {
                m_verdictNote = "The show stops here until this song is beaten.";
            }
            else if( verdict == GigVerdict::Beaten && !wasBeaten && gig.CanGoOn() && next >= 0 && next < static_cast<int>( tracks.size() ) )
            {
                // What beating it opened: the next song of the set.
                m_verdictNote = "Next up: " + tracks[next].m_trackName;
            }
        }
        if( setDone )
        {
            if( gig.Passed() )
            {
                gig.Complete( profile );
                pay += storySet ? fundsRules.SetPassed : fundsRules.GigPassed;
                payReason = gig.GigName();
                if( storySet )
                {
                    std::snprintf( text, sizeof( text ), "%s played! Every song in the set is beaten.", gig.GigName().c_str() );
                }
                else
                {
                    std::snprintf( text, sizeof( text ), "%s played! The set averaged %.0f%% (%.0f%% needed).", gig.GigName().c_str(), gig.AverageAccuracy(), gig.PassAccuracy() );
                }
            }
            else
            {
                std::snprintf( text, sizeof( text ), "Not this time: the set averaged %.0f%%, %.0f%% needed. Retry a song to raise it.", gig.AverageAccuracy(), gig.PassAccuracy() );
            }
            m_resultGig = text;
            profile.Save();
        }
    }
    if( pay > 0 )
    {
        BandFunds::Earn( profile, pay, payReason );
        profile.Save();
        m_resultFunds = "The band fund: +" + BandFunds::Format( pay ) + " (" + BandFunds::Format( profile.Funds ) + ")";
    }
    // What it opened: a new room, items, lessons, venues. The hideout shows them again (Notices).
    const std::vector<ProgressionUnlock> unlocks = Progression::GetInstance().Evaluate( profile );
    for( const ProgressionUnlock& unlock : unlocks )
    {
        m_resultUnlocks += ( m_resultUnlocks.empty() ? "" : "\n" ) + unlock.Text;
    }
    if( !unlocks.empty() )
    {
        profile.Save();
    }
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: recorded the result: '%s' / '%s', %d unlocks", m_resultNews.c_str(), m_resultBests.c_str(), static_cast<int>( unlocks.size() ) );
        BRUH_FMT( "Highway: %s", m_resultFunds.empty() ? "the band fund: nothing paid" : m_resultFunds.c_str() );
        if( m_verdict != 0 )
        {
            static const char* const kVerdicts[] = { "none", "BEATEN", "NOT ENOUGH", "FAILED" };
            BRUH_FMT( "Highway: verdict %s, %.1f%% recorded: '%s' / '%s' / '%s'", kVerdicts[std::clamp( m_verdict, 0, 3 )], accuracy, m_verdictDetail.c_str(), m_verdictNote.c_str(), m_resultGig.c_str() );
        }
        for( const ProgressionUnlock& unlock : unlocks )
        {
            BRUH_FMT( "Highway: unlocked %s:%s (%s)", unlock.Kind.c_str(), unlock.Id.c_str(), unlock.Text.c_str() );
        }
    }
}


void NoteHighwayCore::SetupGuitar()
{
    // A library song with a guitar part, a guitarist in the band, and a gameplay scene to put the
    // highway in. Lessons and the calibration are the drummer's alone.
    m_guitarAudible = true;
    m_vhPerUnit = 9.33f;
    if( !m_trackData || m_trackData->m_practice || m_trackData->m_calibration || !TrackMover || !BandSession::GetInstance().HasGuitarist() )
    {
        return;
    }
    Transform& mover = TrackMover->GetComponent<Transform>();
    const std::string folder = m_trackData->GetDirectory().empty() ? m_trackData->m_trackSourcePath : m_trackData->GetDirectory();
    // The drums stay where they are; the guitar's board stands to their right.
    const float centre = m_highwayWidth * 0.5f + kBandGap + GuitarHighway::kWidth * 0.5f;
    if( !m_guitar.Setup( GetWorld(), mover, folder, BandSession::GetInstance().Difficulty(), centre ) )
    {
        if( CommandLine::Has( "--highway-log" ) )
        {
            BRUH_FMT( "Highway: no guitar part in %s", folder.c_str() );
        }
        return;
    }
    // The same beat lines as the drums' board.
    {
        std::vector<std::pair<double, bool>> beats;
        beats.reserve( m_beatLines.size() );
        for( const BeatLine& line : m_beatLines )
        {
            beats.emplace_back( line.TimeMs, line.Measure );
        }
        m_guitar.SetBeats( beats );
    }
    // The song runs to the guitar's last note too.
    m_lastNoteMs = std::max( m_lastNoteMs, m_guitar.EndMs() );
    // The camera slides to the middle of the pair and widens to take both in.
    const float middle = ( centre + GuitarHighway::kWidth * 0.5f - m_highwayWidth * 0.5f ) * 0.5f;
    if( Transform* cameraTransform = mover.GetChildByName( "Main Camera" ) )
    {
        if( cameraTransform->Parent && cameraTransform->Parent->HasComponent<Camera>() )
        {
            Camera& camera = cameraTransform->Parent->GetComponent<Camera>();
            if( !m_cameraMoved )
            {
                m_cameraHome = cameraTransform->GetPosition();
                m_cameraHomeFov = camera.GetFOV();
                m_cameraMoved = true;
            }
            cameraTransform->SetPosition( Vector3( m_cameraHome.x + middle, m_cameraHome.y, m_cameraHome.z ) );
            // Wide enough for the pair with room for a readout either side: a seven-lane drum
            // board needs more than a four-lane one. Sized for a 16:9 screen (88.9vh to its edge).
            const float pairHalf = ( m_highwayWidth + kBandGap + GuitarHighway::kWidth ) * 0.5f;
            const float wantedVhPerUnit = ( 88.9f - kBandHudRoomVh ) / pairHalf;
            const float fov = std::clamp( Mathf::Degrees( 2.f * std::atan( 100.f / ( 2.f * kStrikeDepth * wantedVhPerUnit ) ) ), kBandFov, kBandFovMax );
            camera.SetFOV( fov );
            m_vhPerUnit = 100.f / ( 2.f * kStrikeDepth * std::tan( Mathf::Radians( fov * 0.5f ) ) );
        }
    }
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        // The drummer's readouts follow their highway to its new place on screen, and the
        // guitarist's stand outside the guitar's right rail.
        ui->ModelSetString( kModel, "rail_offset", std::to_string( ( m_highwayWidth * 0.5f + 0.95f ) * m_vhPerUnit ) + "vh" );
        ui->ModelSetString( kModel, "hud_shift", "translateX(" + std::to_string( -middle * m_vhPerUnit ) + "vh)" );
        ui->ModelSetString( kModel, "guitar_offset", std::to_string( ( centre + GuitarHighway::kWidth * 0.5f + 0.95f - middle ) * m_vhPerUnit ) + "vh" );
    }
    if( CommandLine::Has( "--highway-log" ) )
    {
        BRUH_FMT( "Highway: guitar on %s, %d notes, first at %.0f ms", GuitarCharts::DifficultyName( m_guitar.Difficulty() ), static_cast<int>( m_guitar.Chart().Notes.size() ), m_guitar.FirstNoteMs() );
    }
}


void NoteHighwayCore::ShutdownGuitar()
{
    m_guitar.Clear();
    BandSession::GetInstance().SetPlaying( false );
    if( m_cameraMoved && TrackMover )
    {
        if( Transform* cameraTransform = TrackMover->GetComponent<Transform>().GetChildByName( "Main Camera" ) )
        {
            cameraTransform->SetPosition( m_cameraHome );
            if( cameraTransform->Parent && cameraTransform->Parent->HasComponent<Camera>() )
            {
                cameraTransform->Parent->GetComponent<Camera>().SetFOV( m_cameraHomeFov );
            }
        }
    }
    m_cameraMoved = false;
    m_vhPerUnit = 9.33f;
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        ui->ModelSetString( kModel, "hud_shift", "translateX(0vh)" );
        ui->ModelSetString( kModel, "guitar_offset", "0vh" );
    }
}


void NoteHighwayCore::UpdateGuitar( double inJudgeTimeMs )
{
    if( !m_guitar.IsActive() )
    {
        return;
    }
    BandSession& band = BandSession::GetInstance();
    band.SetPlaying( true );
    // The guitar's own autoplay (the debug panel's toggle, --guitar-autoplay), apart from the
    // drums': either part can be played by hand while the other plays itself.
    m_guitar.JudgeFrame( inJudgeTimeMs, SongMs( GuitarJudge::kWindowMs ), band.HeldFrets(), band.Strummed(), m_guitarAutoplay );
    // The guitar stem is the guitarist's part: it drops out on a miss and comes back on a hit.
    if( m_guitar.Audible() != m_guitarAudible )
    {
        m_guitarAudible = m_guitar.Audible();
        m_currentTrackPack.SetGuitarVolume( m_guitarAudible ? 1.f : 0.f );
    }
}


void NoteHighwayCore::UpdateGuitarHud( RmlUiCore& inUi )
{
    const GuitarJudge& judge = m_guitar.Judge();
    const bool active = m_guitar.IsActive();
    inUi.ModelSetNumber( kModel, "guitar", active ? 1 : 0 );
    // A guitarist joined but this song has nothing for them: the HUD says so over the count-in.
    inUi.ModelSetNumber( kModel, "guitar_missing", !active && m_trackData && !m_trackData->m_practice && !m_trackData->m_calibration && BandSession::GetInstance().HasGuitarist() ? 1 : 0 );
    inUi.ModelSetString( kModel, "guitar_score", Grouped( judge.Score() ) );
    inUi.ModelSetNumber( kModel, "guitar_streak", judge.Streak() );
    inUi.ModelSetNumber( kModel, "guitar_multiplier", GuitarJudge::Multiplier( judge.Streak() ) );
    inUi.ModelSetNumber( kModel, "guitar_hits", judge.Hits() );
    inUi.ModelSetNumber( kModel, "guitar_missed", judge.Misses() );
    inUi.ModelSetNumber( kModel, "guitar_total", judge.Total() );
    inUi.ModelSetNumber( kModel, "guitar_best_streak", judge.BestStreak() );
    char accuracy[16];
    std::snprintf( accuracy, sizeof( accuracy ), "%.1f%%", judge.Accuracy() );
    inUi.ModelSetString( kModel, "guitar_accuracy", accuracy );
    inUi.ModelSetString( kModel, "guitar_difficulty", active ? GuitarCharts::DifficultyName( m_guitar.Difficulty() ) : "" );
}


void NoteHighwayCore::ResetScore()
{
    m_score = m_combo = m_maxCombo = m_perfect = m_great = m_good = m_missed = m_wrongTechnique = 0;
    m_guitar.ResetScore();
    m_songStart = Counts();
    m_songMaxCombo = 0;
    m_offsetSumMs = 0.0;
    m_offsetCount = 0;
    m_skippedAhead = false;
    m_usedNoFail = false;
    m_lastJudgement.clear();
    m_resultNews.clear();
    m_resultBests.clear();
    m_resultUnlocks.clear();
    m_resultGig.clear();
    m_resultFunds.clear();
    m_verdict = 0;
    m_verdictDetail.clear();
    m_verdictNote.clear();
    m_lastHint.clear();
    m_lastTiming.clear();
    m_judgementAge = 10.f;
    m_callout.clear();
    m_calloutAge = 10.f;
    m_streakShakeRemaining = 0.f;
    m_streakBrokeAge = 10.f;
    m_shownScore = 0.0;
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        ui->ModelEnsure( kModel );
        ui->ModelSetNumber( kModel, "playing", 0 );
        ui->ModelSetNumber( kModel, "finished", 0 );
        ui->ModelSetNumber( kModel, "countdown", 0 );
        ui->ModelSetNumber( kModel, "countdown_intro", 0 );
        ui->ModelSetNumber( kModel, "track_index", m_trackIndex );
        ui->ModelSetNumber( kModel, "total_notes", m_totalNotes );
        ui->ModelSetNumber( kModel, "song_progress", 0 );
        ui->ModelSetNumber( kModel, "practice", 0 );
        if( !m_trackData ) ui->ModelSetString( kModel, "rail_offset", "0vh" );
        if( !m_guitar.IsActive() )
        {
            ui->ModelSetString( kModel, "hud_shift", "translateX(0vh)" );
            ui->ModelSetString( kModel, "guitar_offset", "0vh" );
        }
        m_storyCaption.clear();
        for( const char* key : { "track_title", "track_artist", "judgement", "timing", "hint", "accuracy", "judgement_opacity", "callout", "callout_opacity", "callout_transform", "score_text", "song_clock", "avg_timing", "story_caption" } )
        {
            ui->ModelSetString( kModel, key, "" );
        }
    }
    UpdateHud( 0.f );
}


void NoteHighwayCore::UpdateLyrics( RmlUiCore& inUi )
{
    // The karaoke line: what's been sung of it, the rest, and the next line under it. Set only
    // when they change.
    if( !m_lyricsWarmed )
    {
        // The HUD's fonts get this song's characters before it plays (RmlUiCore::WarmText). An
        // accent or a curly quote the UI has not drawn yet rebuilds the lyric line's glyph
        // textures on the frame it first shows: several milliseconds, mid-song.
        m_lyricsWarmed = true;
        std::string text;
        for( const Lyrics::Line& line : m_lyrics.Lines() )
        {
            text += line.Text;
        }
        if( m_trackData )
        {
            text += m_trackData->m_trackName;
            text += m_trackData->m_artistName;
        }
        text += m_venueShow.FinaleText();
        inUi.WarmText( text );
    }
    std::string sung;
    std::string rest;
    std::string next;
    if( !m_lyrics.Empty() && m_songState != SongState::Idle && m_songState != SongState::Finished )
    {
        const Lyrics::View view = m_lyrics.At( VisualTimeMs() / 1000.0 );
        const auto& lines = m_lyrics.Lines();
        if( view.Current >= 0 )
        {
            sung = lines[view.Current].Text.substr( 0, view.Sung );
            rest = lines[view.Current].Text.substr( view.Sung );
        }
        if( view.Next >= 0 )
        {
            next = lines[view.Next].Text;
        }
        // The text goes into the document: keep markup characters out of it.
        for( std::string* text : { &sung, &rest, &next } )
        {
            text->erase( std::remove_if( text->begin(), text->end(), []( char c ) { return c == '<' || c == '>' || c == '&'; } ), text->end() );
        }
    }
    if( sung != m_lyricSung || rest != m_lyricRest || next != m_lyricNext )
    {
        m_lyricSung = sung;
        m_lyricRest = rest;
        m_lyricNext = next;
        inUi.ModelSetString( kModel, "lyric_sung", sung );
        inUi.ModelSetString( kModel, "lyric_rest", rest );
        inUi.ModelSetString( kModel, "lyric_next", next );
        inUi.ModelSetNumber( kModel, "lyrics_shown", !sung.empty() || !rest.empty() || !next.empty() );
    }
}


void NoteHighwayCore::UpdateHud( float inDeltaTime )
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    m_judgementAge += inDeltaTime;
    char accuracyText[16];
    std::snprintf( accuracyText, sizeof( accuracyText ), "%.1f%%", Accuracy() );
    // The judgement holds for a moment, then fades.
    const float opacity = std::clamp( 1.f - ( m_judgementAge - 0.35f ) / 0.3f, 0.f, 1.f );
    // The callout lands oversized and settles, holds, then fades.
    m_calloutAge += inDeltaTime;
    const float calloutPop = std::clamp( m_calloutAge / kCalloutPopSeconds, 0.f, 1.f );
    const float calloutScale = 1.f + 0.7f * ( 1.f - calloutPop ) * ( 1.f - calloutPop );
    const float calloutOpacity = m_callout.empty() ? 0.f : std::clamp( 1.f - ( m_calloutAge - kCalloutPopSeconds - kCalloutHoldSeconds ) / kCalloutFadeSeconds, 0.f, 1.f );

    ui->ModelSetNumber( kModel, "playing", m_songState != SongState::Idle );
    ui->ModelSetNumber( kModel, "credits_playing", m_credits.Active );
    ui->ModelSetNumber( kModel, "credits_holding", m_credits.Holding );
    ui->ModelSetNumber( kModel, "credits_continue", m_credits.CanContinue() );
    // The debug panel's scrubber and clock.
    {
        const double lengthMs = SongLengthMs();
        const double lead = m_credits.Active ? m_venueShow.FinaleLeadInSeconds() * 1000.0 : 0.0;
        const double nowMs = std::max( -lead, m_songTimeMs );
        ui->ModelSetNumber( kModel, "song_progress", lengthMs > 0.0 ? std::round( std::min( 1.0, ( nowMs + lead ) / ( lengthMs + lead ) ) * 1000.0 ) : 0.0 );
        const auto clock = []( double inMs ) {
            const int seconds = static_cast<int>( inMs / 1000.0 );
            char text[16];
            std::snprintf( text, sizeof( text ), "%d:%02d", seconds / 60, seconds % 60 );
            return std::string( text );
        };
        ui->ModelSetString( kModel, "song_clock", ( nowMs < 0.0 ? "-" : "" ) + clock( std::abs( nowMs ) ) + " / " + clock( lengthMs ) );
    }
    ui->ModelSetNumber( kModel, "finished", m_songState == SongState::Finished );
    UpdateLyrics( *ui );
    // A story moment's line on screen (Satan's call upstairs), set only when it changes.
    {
        const std::string caption = m_songState == SongState::Idle ? std::string() : m_venueShow.StoryCaption( VisualTimeMs() / 1000.0 );
        if( caption != m_storyCaption )
        {
            m_storyCaption = caption;
            ui->ModelSetString( kModel, "story_caption", caption );
        }
    }
    // Read the frame actually directed, including any late scenery or venue preview offset.
    // Rml text nodes keep custom names as text. Seek and pause need no separate animation clock.
    const bool capture = m_songState == SongState::Capture;
    FinaleCredits::Update( *ui, m_venueShow.FinaleFrame(), m_songState == SongState::Playing || m_songState == SongState::LeadIn || capture, m_venueShow.DevelopedAlbum(),
        ( capture ? m_songTimeMs : VisualTimeMs() ) / 1000.0, m_lastNoteMs / 1000.0, PlayerProfile::GetInstance().BandName );
    // The story has switched the picture off (tv_off): the HUD goes dark with it.
    ui->ModelSetNumber( kModel, "picture_off", m_songState != SongState::Idle && m_venueShow.PictureOff( VisualTimeMs() / 1000.0 ) );
    // The title card shows over the lead-in; the count runs down to the first note, not the
    // song's start, so a long intro doesn't end the countdown long before there's anything to hit.
    // A show's hand-off has neither. A direct finale start also leaves the TV clear.
    const bool counting = !m_credits.Active && !m_continued && ( m_songState == SongState::Loading || m_songState == SongState::LeadIn || m_songState == SongState::Playing );
    // (In the player's seconds. A practice loop counts in to its own first note, every pass, and
    // shows the title card only before the first.)
    const double toFirstNoteMs = PlayerMs( ( m_songPractice.IsLooping() ? m_songPractice.FirstSpanNoteMs() : m_countInMs ) - m_songTimeMs );
    ui->ModelSetNumber( kModel, "countdown", counting && toFirstNoteMs > 0.0 && toFirstNoteMs <= kCountdownMs ? std::ceil( toFirstNoteMs / 1000.0 ) : 0.0 );
    const bool title = !m_continued && ( m_songState == SongState::Loading || m_songState == SongState::LeadIn )
        && m_songPractice.History().empty() && ( m_songPractice.IsActive() || m_venueShow.FinaleLeadInSeconds() <= 0.0 );
    ui->ModelSetNumber( kModel, "countdown_intro", title );
    UpdatePracticeHud( *ui );
    ui->ModelSetNumber( kModel, "score", m_score );
    ui->ModelSetNumber( kModel, "combo", m_combo );
    ui->ModelSetNumber( kModel, "multiplier", Multiplier( m_combo ) );
    ui->ModelSetNumber( kModel, "max_combo", m_maxCombo );
    ui->ModelSetNumber( kModel, "hits_perfect", m_perfect );
    ui->ModelSetNumber( kModel, "hits_great", m_great );
    ui->ModelSetNumber( kModel, "hits_good", m_good );
    ui->ModelSetNumber( kModel, "hits_missed", m_missed );
    ui->ModelSetString( kModel, "accuracy", accuracyText );
    ui->ModelSetString( kModel, "judgement", m_lastJudgement );
    ui->ModelSetString( kModel, "timing", m_lastTiming );
    ui->ModelSetString( kModel, "hint", m_lastHint );
    ui->ModelSetNumber( kModel, "wrong_technique", m_wrongTechnique );
    // Whether the player sits ahead of the beat or behind it, over every note they hit.
    std::string averageTiming = "--";
    if( m_offsetCount > 0 )
    {
        const int average = static_cast<int>( std::lround( m_offsetSumMs / m_offsetCount ) );
        averageTiming = average == 0 ? std::string( "On the beat" ) : std::to_string( std::abs( average ) ) + ( average < 0 ? " ms early" : " ms late" );
    }
    ui->ModelSetString( kModel, "avg_timing", averageTiming );
    ui->ModelSetString( kModel, "result_news", m_resultNews );
    ui->ModelSetString( kModel, "result_bests", m_resultBests );
    ui->ModelSetString( kModel, "result_unlocks", m_resultUnlocks );
    ui->ModelSetString( kModel, "result_funds", m_resultFunds );
    // A gig in progress (CoreGame/GigSession.h): which song of the set, and what comes after.
    {
        const GigSession& gig = GigSession::GetInstance();
        const bool inGig = gig.IsActive() && m_trackData && !m_trackData->m_practice && !m_trackData->m_calibration && !HasNoStakes();
        ui->ModelSetNumber( kModel, "gig", inGig ? 1 : 0 );
        ui->ModelSetString( kModel, "gig_name", inGig ? gig.GigName() : std::string() );
        ui->ModelSetString( kModel, "gig_progress", inGig ? "Song " + std::to_string( gig.SongIndex() + 1 ) + " of " + std::to_string( gig.SongCount() ) : std::string() );
        // NEXT SONG only when the player may go on (a story song has to be beaten first).
        ui->ModelSetNumber( kModel, "gig_next", inGig && gig.CanGoOn() ? 1 : 0 );
        ui->ModelSetString( kModel, "gig_result", m_resultGig );
        // A campaign song's verdict on the results (GigVerdict; 0: none, a run that isn't one or
        // wasn't recorded), its lines, and whether PRACTISE IT is offered (an unbeaten run).
        static const char* const kVerdicts[] = { "", "BEATEN", "NOT ENOUGH", "FAILED" };
        ui->ModelSetNumber( kModel, "verdict", m_verdict );
        ui->ModelSetString( kModel, "verdict_text", kVerdicts[std::clamp( m_verdict, 0, 3 )] );
        ui->ModelSetString( kModel, "verdict_detail", m_verdictDetail );
        ui->ModelSetString( kModel, "verdict_note", m_verdictNote );
        const bool canPractise = inGig && m_trackIndex >= 0 && ( m_verdict == static_cast<int>( GigVerdict::NotEnough ) || m_verdict == static_cast<int>( GigVerdict::Failed ) );
        ui->ModelSetNumber( kModel, "can_practise", canPractise );
        // Where PRACTISE IT will start: worked out once, when the results first offer it.
        if( canPractise && !m_practiceFocusFound )
        {
            FindPracticeFocus();
        }
        ui->ModelSetString( kModel, "practise_focus", canPractise ? m_practiceFocusLine : std::string() );
        // A OneSitting set is played from the top: its Restart and Retry start the run again.
        const bool startsOver = inGig && gig.RetryStartsOver();
        ui->ModelSetString( kModel, "retry_label", startsOver ? "START THE RUN AGAIN" : "RETRY" );
        ui->ModelSetString( kModel, "restart_label", startsOver ? "START THE RUN AGAIN" : "RESTART" );
    }
    UpdateCrowdMeter( *ui, m_isPaused ? 0.f : inDeltaTime );
    // The delay calibration: what to do now, how far along, and what it found.
    ui->ModelSetNumber( kModel, "calibration", m_calibrating );
    if( m_calibrating )
    {
        const Calibration& calibration = Calibration::GetInstance();
        const Calibration::Part part = Calibration::PartAt( m_songTimeMs );
        const bool watch = part == Calibration::Part::Watch;
        const Calibration::Result video = calibration.ResultOf( Calibration::Part::Watch );
        const Calibration::Result audio = calibration.ResultOf( Calibration::Part::Listen );
        ui->ModelSetString( kModel, "cal_prompt", watch ? "WATCH" : "LISTEN" );
        ui->ModelSetString( kModel, "cal_detail", watch ? "Hit as each note crosses the line. This part is silent." : "Hit on every click. There is nothing to watch." );
        ui->ModelSetString( kModel, "cal_progress", std::to_string( calibration.Measured( part ) ) + " / " + std::to_string( Calibration::kMeasuredBeats ) );
        ui->ModelSetString( kModel, "cal_video", Calibration::ValueText( video ) );
        ui->ModelSetString( kModel, "cal_video_note", Calibration::Remark( video ) );
        ui->ModelSetString( kModel, "cal_audio", Calibration::ValueText( audio ) );
        ui->ModelSetString( kModel, "cal_audio_note", Calibration::Remark( audio ) );
        ui->ModelSetNumber( kModel, "cal_can_apply", video.Valid() || audio.Valid() );
    }
    else
    {
        for( const char* key : { "cal_prompt", "cal_detail", "cal_progress", "cal_video", "cal_video_note", "cal_audio", "cal_audio_note" } )
        {
            ui->ModelSetString( kModel, key, "" );
        }
        ui->ModelSetNumber( kModel, "cal_can_apply", 0 );
    }
    ui->ModelSetString( kModel, "judgement_opacity", std::to_string( opacity ) );
    // The score's readout is torn off with the streak strip in a story song (hud_decays,
    // PlanWreck): it shows once more, shakes, and falls toward where the hole is on the picture,
    // spinning and shrinking; no callout shows after it.
    std::string scoreTransform = "translate(0vh, 0vh)";
    bool scoreTaking = false;
    float hudOpacity = calloutOpacity;
    const float scoreSince = static_cast<float>( VisualTimeMs() / 1000.0 ) - m_wreckScore;
    if( m_wreckScore < 1e8f && m_songState != SongState::Idle && scoreSince >= -HighwayWreck::kStrainSeconds )
    {
        m_callout.clear();
        const float flight = HighwayWreck::FlightSeconds( 0.5f );
        if( scoreSince < flight )
        {
            scoreTaking = true;
            hudOpacity = 1.f;
            char text[160];
            if( scoreSince < 0.f )
            {
                const float s = 1.f + scoreSince / HighwayWreck::kStrainSeconds;
                const float t = scoreSince * 61.f;
                std::snprintf( text, sizeof( text ), "translate(%.2fvh, %.2fvh) rotate(%.2fdeg)", 0.5f * s * s * std::sin( t ), 0.4f * s * s * std::sin( t * 1.13f + 1.f ), 3.f * s * s * std::sin( t * 0.87f + 2.f ) );
            }
            else
            {
                // From the readout (left of the highway, low on the screen) to the hole's place on
                // the screen, in vh (the screen is 100vh tall and, at 16:9, 178vh wide).
                Vector3 screen( 0.f, 0.55f, 1.f );
                m_venueShow.PullOnScreen( screen );
                const float u = scoreSince / flight;
                const float f = std::pow( u, 1.5f );
                const float fromX = -( m_highwayWidth * 0.5f + 0.95f ) * m_vhPerUnit - 12.f;
                const float dx = ( std::clamp( screen.x, -1.6f, 1.6f ) * 89.f - fromX ) * f;
                const float dy = -( ( std::clamp( screen.y, -1.6f, 1.6f ) + 1.f ) * 50.f - 23.f ) * f;
                std::snprintf( text, sizeof( text ), "translate(%.2fvh, %.2fvh) rotate(%.1fdeg) scale(%.3f)", dx, dy, 260.f * ( u + u * u ), std::max( 0.05f, 1.f - 0.92f * f ) );
                hudOpacity = 1.f - std::clamp( ( u - 0.6f ) / 0.4f, 0.f, 1.f );
            }
            scoreTransform = text;
        }
    }
    ui->ModelSetNumber( kModel, "hud_taking", scoreTaking );
    ui->ModelSetString( kModel, "score_transform", scoreTransform );
    ui->ModelSetString( kModel, "callout", calloutOpacity > 0.f ? m_callout : std::string() );
    ui->ModelSetString( kModel, "callout_opacity", std::to_string( hudOpacity ) );
    ui->ModelSetString( kModel, "callout_transform", "scale(" + std::to_string( calloutScale ) + ")" );

    // Keep the rolling score current between milestone readouts.
    m_streakBrokeAge += inDeltaTime;
    m_shownScore += ( m_score - m_shownScore ) * std::min( 1.0, static_cast<double>( inDeltaTime * kScoreRollRate ) );
    if( std::fabs( m_score - m_shownScore ) < 1.0 || m_songState == SongState::Finished )
    {
        m_shownScore = m_score;
    }
    ui->ModelSetString( kModel, "score_text", Grouped( static_cast<int>( std::lround( m_shownScore ) ) ) );
    UpdateGuitarHud( *ui );
    UpdateStreakMeter( m_streakBrokeAge < kStreakBrokeSeconds, m_isPaused ? 0.f : inDeltaTime );
}


void NoteHighwayCore::UpdateCredits( float inDeltaTime )
{
    // Leave the kit available for menu navigation. No judgement, crowd meter,
    // stem ducking, performance log, song payout or results screen for the film.
    MidiDevice::GetInstance().PumpMessages();
    if( m_credits.Holding )
    {
        const bool visible = m_credits.CanContinue();
        m_credits.Hold( inDeltaTime );
        if( !visible && m_credits.CanContinue() && CommandLine::Has( "--highway-log" ) )
            BRUH( "Finale: Continue ready" );
        UpdateHud( inDeltaTime );
        return;
    }
    UpdateSongClock( inDeltaTime );
    const bool playing = m_songState == SongState::Playing;
    // Keep the same developer transports as the show. Any jump disqualifies
    // the watch, including one into the final seconds of the album.
    static const float seek = CommandLine::GetFloat( "--seek", -1.f );
    static const float skip = CommandLine::GetFloat( "--show-skip", -1.f );
    if( playing && seek >= 0.f && !m_seekedFromCommandLine )
    {
        m_seekedFromCommandLine = true;
        SeekTo( seek * 1000.0 );
    }
    if( playing && skip >= 0.f && !m_skippedAhead && m_songTimeMs > 3000.0 && m_songTimeMs < m_lastNoteMs - skip * 1000.0 - 1000.0 )
        SeekTo( m_lastNoteMs - skip * 1000.0 );

    m_venueShow.SetPerformance( 0.8f );
    m_venueShow.Update( VisualTimeMs(), inDeltaTime );
    GigSession& gig = GigSession::GetInstance();
    const auto* song = gig.CurrentStorySong();
    const double endMs = m_lastNoteMs + ( song ? song->OutroSeconds * 1000.0 : 0.0 );
    if( playing && m_credits.Finish( m_songTimeMs, m_trackData->m_duration * 1000.0, endMs,
                                   SongLengthMs(), m_currentTrackPack.IsPlaying() ) )
    {
        m_currentTrackPack.Stop();
        const auto* lastCard = m_venueShow.FinaleFrame().Picture;
        const bool watched = lastCard && lastCard->End && !m_skippedAhead
            && !CommandLine::Has( "--venue-time" ) && !CommandLine::Has( "--venue-capture-from" )
            && gig.CurrentTrack() == m_trackIndex && gig.IsCreditsSong();
        // Save at the end of playback, even if the game is closed on the photograph.
        if( watched )
        {
            auto& profile = PlayerProfile::GetInstance();
            auto& rules = Progression::GetInstance();
            if( gig.FinishCredits( profile ) )
                BandFunds::Earn( profile, rules.Funds().SetPassed, gig.GigName() );
            if( gig.Passed() )
            {
                rules.Evaluate( profile );
                profile.Save();
            }
        }
        if( CommandLine::Has( "--highway-log" ) )
            BRUH_FMT( "Finale: holding album at %.3f s, set completed: %d", m_songTimeMs / 1000.0, watched && gig.Passed() );
    }
    UpdateHud( inDeltaTime );
}


void NoteHighwayCore::Update( const UpdateContext& context )
{
#if USING( ME_DEBUG_PANELS )
    // Paused or previewing too: the panel is how a venue is looked at.
    ApplyVenuePanelPick();
#endif
    if( m_songState == SongState::Preview )
    {
        // The Track Editor drives: it has the clock, and the MIDI queue for recording.
        UpdatePreview( context.GetDeltaTime() );
        return;
    }
    if( m_songState == SongState::Capture )
    {
        MidiDevice::GetInstance().PumpMessages();
        if( !m_isPaused )
        {
            m_songTimeMs = m_venueShow.CaptureSeconds() * 1000.0;
            m_guitar.UpdateVisuals( m_songTimeMs, m_appliedSpeed, context.GetDeltaTime() );
            UpdatePreview( context.GetDeltaTime() );
        }
        return;
    }
    // The guitar is only "playing" (and kept out of the menus) on a frame that judges it.
    BandSession::GetInstance().SetPlaying( false );
    std::vector<Hit> hits;
    // --pause-at <seconds>: pause there for a second, then resume (headless checks of the resume).
    static const float kPauseAt = CommandLine::GetFloat( "--pause-at", -1.f );
    static int pauseAtStage = 0;
    static float pausedFor = 0.f;
    if( kPauseAt >= 0.f && pauseAtStage == 0 && m_songState == SongState::Playing && m_songTimeMs >= kPauseAt * 1000.0 )
    {
        pauseAtStage = 1;
        pausedFor = 0.f;
        Pause();
    }
    else if( pauseAtStage == 1 && ( pausedFor += context.GetDeltaTime() ) >= 1.f )
    {
        pauseAtStage = 2;
        Resume();
    }
    if( !m_isPaused ) UpdatePracticeTouchBar();
    if( m_isPaused || m_songState == SongState::Idle || m_songState == SongState::Finished )
    {
        // Keep the MIDI queue empty so nothing stale is judged on resume.
        MidiDevice::GetInstance().PumpMessages();
        // Switched on in the pause options: its stem is in place before the resume's seek.
        UpdateMetronome();
        UpdateHud( context.GetDeltaTime() );
        return;
    }

    if( m_credits.Active )
    {
        UpdateCredits( context.GetDeltaTime() );
        return;
    }
    // No fail and autoplay are the debug panel's toggles (InGameMenuController; --no-fail and
    // --highway-autoplay start them on).
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        m_noFail = ui->ModelGetNumber( kModel, "debug_nofail" ) != 0;
        m_autoplay = static_cast<int>( ui->ModelGetNumber( kModel, "debug_autoplay" ) );
        m_autoplayPlain = ui->ModelGetNumber( kModel, "debug_plain" ) != 0;
        m_guitarAutoplay = ui->ModelGetNumber( kModel, "debug_guitar_autoplay" ) != 0;
        m_highwayHidden = ui->ModelGetNumber( kModel, "debug_highway_hidden" ) != 0;
        // The panel's "Empty the meter": a crowd meter run fails on the spot (nothing in a run
        // without one).
        if( ui->ModelGetNumber( kModel, "debug_empty_meter" ) != 0 )
        {
            ui->ModelSetNumber( kModel, "debug_empty_meter", 0 );
            const bool emptied = HasCrowdMeter() && ( m_songState == SongState::LeadIn || m_songState == SongState::Playing ) && m_crowd.Empty( JudgeTimeMs() );
            BRUH_FMT( "Highway: debug: %s", emptied ? "crowd meter emptied" : "no crowd meter to empty in this run" );
            if( emptied )
            {
                FailSong();
            }
        }
    }
    else
    {
        m_highwayHidden = CommandLine::Has( "--hide-highway" );
        static const int kAutoplay = CommandLine::Has( "--highway-autoplay" ) ? ( CommandLine::Has( "--highway-autoplay-sloppy" ) ? 2 : 1 ) : 0;
        m_autoplay = kAutoplay;
        m_autoplayPlain = CommandLine::Has( "--highway-autoplay-plain" );
        m_guitarAutoplay = CommandLine::Has( "--guitar-autoplay" );
    }
    if( m_songState == SongState::Failed )
    {
        // The crowd meter emptied: nothing more is judged, the music winds down, then the results.
        UpdateFailed( context.GetDeltaTime() );
        return;
    }
    ApplyPendingTints();
    ApplySpeed();
    UpdateMetronome();
    UpdateSongClock( context.GetDeltaTime() );
    // No-fail marks the run from the first note it could touch (the earliest a hit or a miss
    // can be judged), for good: RunIsRecorded, HasCrowdMeter.
    if( m_songState != SongState::Loading && !m_calibrating && JudgeTimeMs() >= m_firstNoteMs - SongMs( static_cast<double>( kGoodWindowMs ) ) )
    {
        m_usedNoFail = m_usedNoFail || m_noFail;
        if( m_autoplay > 0 && !m_performanceHeader.is_null() )
        {
            m_performanceHeader["usedAutoplay"] = true;
        }
    }
    // --seek <seconds>: jump there once the song starts (the debug scrubber, from the command line).
    static const float kSeekTo = CommandLine::GetFloat( "--seek", -1.f );
    if( kSeekTo >= 0.f && !m_seekedFromCommandLine && m_songState == SongState::Playing )
    {
        m_seekedFromCommandLine = true;
        ScrubTo( kSeekTo * 1000.0 );
    }
    // --show-skip <seconds>: in a continuous show, each song jumps to that long before its last
    // note once it starts (headless checks of every hand-off; the songs aren't recorded).
    static const float kShowSkip = CommandLine::GetFloat( "--show-skip", -1.f );
    // (A handed-off song plays its first moments, to see its opening shot.)
    if( kShowSkip >= 0.f && m_songState == SongState::Playing && GigSession::GetInstance().IsContinuous() && m_songTimeMs > ( m_continued ? 3000.0 : 0.0 )
        && m_songTimeMs < m_lastNoteMs - kShowSkip * 1000.0 - 1000.0 )
    {
        SeekTo( m_lastNoteMs - kShowSkip * 1000.0 );
    }
    GatherHits( hits );
    if( m_calibrating )
    {
        CalibrationHits( hits );
    }
    else
    {
        for( const Hit& hit : hits )
        {
            JudgeHit( hit );
        }
    }
    double judgeTime = JudgeTimeMs();
    JudgeMisses( judgeTime );
    UpdateGuitar( judgeTime );
    // The crowd meter has every judgement of this frame: has it emptied?
    CheckCrowdMeter( judgeTime );
    if( m_songState == SongState::Failed )
    {
        UpdateHud( context.GetDeltaTime() );
        return;
    }
    // Song practice: at the loop's end the pass is closed and the next starts from its count-in.
    if( m_songState == SongState::Playing && m_songPractice.ShouldWrap( judgeTime, kGoodWindowMs ) )
    {
        EndPracticePass();
        judgeTime = JudgeTimeMs();
    }

    // The highway is a direct read of the clock: a note crosses the bar when it should be hit.
    if( TrackMover && m_trackData )
    {
        Transform& mover = TrackMover->GetComponent<Transform>();
        Vector3 position = mover.GetPosition();
        position.z = static_cast<float>( VisualTimeMs() / 1000.0 ) * m_appliedSpeed;
        mover.SetPosition( position );
    }
    if( m_trackData )
    {
        UpdateWindow( VisualTimeMs() );
        m_guitar.UpdateVisuals( VisualTimeMs(), m_appliedSpeed, context.GetDeltaTime() );
    }

    UpdateTargetPads( context.GetDeltaTime() );
    // F7 swaps the room under the highway mid-song (--venue-swap-every <seconds> does it on a
    // timer, for headless captures).
    static const float kSwapEvery = CommandLine::GetFloat( "--venue-swap-every", 0.f );
    m_venueSwapTimer += context.GetDeltaTime();
    if( GetEngine().GetInput().WasKeyPressed( KeyCode::F7 ) || ( kSwapEvery > 0.f && m_venueSwapTimer >= kSwapEvery ) )
    {
        m_venueSwapTimer = 0.f;
        m_venueShow.NextStyle();
    }
    // The crowd reads the player's streak: a long one gets them going.
    m_venueShow.SetPerformance( 0.25f + 0.75f * std::min( 1.f, static_cast<float>( m_combo ) / 80.f ) );
    m_venueShow.Update( VisualTimeMs(), context.GetDeltaTime() );

    UpdateHighwayRests( context.GetDeltaTime() );
    // A continuous show's song plays its tail into the next one instead of finishing.
    const double lastWindowMs = m_lastNoteMs + SongMs( kGoodWindowMs );
    if( m_songState == SongState::Playing && judgeTime > lastWindowMs && !m_inShowTail && !HasNoStakes() && GigSession::GetInstance().IsContinuous()
        && GigSession::GetInstance().CurrentTrack() == m_trackIndex && !GigSession::GetInstance().IsLastSong() )
    {
        StartShowTail();
    }
    if( m_inShowTail )
    {
        UpdateShowTail();
    }
    // Done once every note has passed and the audio has stopped (or ran out long ago). A
    // practice loop is done when it has played the passes it was asked for.
    else if( m_songState == SongState::Playing && ( m_practiceDone || judgeTime > lastWindowMs ) )
    {
        const double lengthMs = static_cast<double>( m_currentTrackPack.GetLength() );
        // A last song or a standalone story booking goes straight to results,
        // bypassing UpdateShowTail. Give its closing shot the same minimum tail.
        const GigSession& gig = GigSession::GetInstance();
        const auto* song = !HasNoStakes() && gig.CurrentTrack() == m_trackIndex ? gig.CurrentStorySong() : nullptr;
        const bool inOutro = song && song->OutroSeconds > 0.0 && m_songTimeMs < m_lastNoteMs + song->OutroSeconds * 1000.0;
        if( m_practiceDone || ( !inOutro && ( !m_currentTrackPack.IsPlaying() || m_songTimeMs > lengthMs + 2000.0 ) ) )
        {
            // A practice loop that runs to the song's end, on a recording that stops before the
            // loop's own end comes round: the pass is over all the same, and the next one starts.
            if( m_songPractice.IsLooping() && !m_practiceDone )
            {
                EndPracticePass();
            }
            if( !m_songPractice.IsLooping() || m_practiceDone )
            {
                if( m_practiceDone )
                {
                    m_currentTrackPack.FadeOut( kPracticeEndFadeSeconds );
                }
                else if( m_songPractice.IsActive() )
                {
                    // Practice with no loop: the song was the pass.
                    m_songPractice.EndPass();
                }
                m_songState = SongState::Finished;
                RecordResult();
                if( CommandLine::Has( "--highway-log" ) )
                {
                    BRUH_FMT( "Highway: finished, score %d, perfect %d great %d good %d missed %d, best combo %d", m_score, m_perfect, m_great, m_good, m_missed, m_maxCombo );
                }
            }
        }
    }
    UpdateHud( context.GetDeltaTime() );
    UpdateWreck();

    // --highway-log: once a second, the clock against FMOD and the score, to check sync by hand.
    static const bool logClock = CommandLine::Has( "--highway-log" );
    static double nextLogMs = 0.0;
    if( logClock && m_songTimeMs < nextLogMs - 1500.0 )
    {
        // The clock went back (a seek, a practice loop): the lines carry on from there.
        nextLogMs = 0.0;
    }
    if( logClock && m_practiceJumpFrames > 0 )
    {
        // The frames after a practice pass's jump back: a hitch there would show as a long one.
        --m_practiceJumpFrames;
        BRUH_FMT( "Highway: practice: frame %d after the jump took %.2f ms", 6 - m_practiceJumpFrames, context.GetDeltaTime() * 1000.f );
    }
    else if( logClock && m_songPractice.IsActive() )
    {
        ++m_passFrames;
        m_passFrameSumMs += static_cast<double>( context.GetDeltaTime() ) * 1000.0;
        m_passFrameMaxMs = std::max( m_passFrameMaxMs, static_cast<double>( context.GetDeltaTime() ) * 1000.0 );
    }
    if( logClock && m_songTimeMs >= nextLogMs )
    {
        nextLogMs = std::floor( m_songTimeMs / 1000.0 ) * 1000.0 + 1000.0;
        BRUH_FMT( "Highway: song %.1f ms, audio %u ms (stems %u ms apart, metronome %s), judged %d (missed %d) of %d, first note %.0f ms, %d gems and %d beat lines live",
            m_songTimeMs, m_currentTrackPack.GetPositionMs(), m_currentTrackPack.StemSpreadMs(), !m_currentTrackPack.HasMetronome() ? "none" : m_currentTrackPack.IsMetronomePlaying() ? "playing" : "not playing", m_perfect + m_great + m_good + m_missed, m_missed, m_totalNotes, m_firstNoteMs,
            static_cast<int>( GetEntities().size() ), static_cast<int>( m_beatLive.End - m_beatLive.Begin ) );
        if( HasCrowdMeter() )
        {
            BRUH_FMT( "Highway: crowd %.3f%s%s, waiting at %.0f ms", m_crowd.Value(), m_crowdDanger ? " DANGER" : "", m_crowd.InGrace( JudgeTimeMs() ) ? " (grace)" : "", m_crowd.WaitingAtMs() );
        }
    }
}


#if USING( ME_EDITOR )

void NoteHighwayCore::OnEditorInspect()
{
}

#endif
