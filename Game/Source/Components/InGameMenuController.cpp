#include "CoreGame/BandSession.h"
#include "Components/InGameMenuController.h"
#include "UI/SettingsRows.h"
#include "Config/GameSettings.h"
#include "Events/GameEvents.h"
#include "UI/UIModelUtils.h"
#include "Midi/MidiDevice.h"
#include "CoreGame/Practice.h"
#include "CoreGame/Calibration.h"
#include "CoreGame/GigSession.h"
#include "CoreGame/PracticeSession.h"
#include "Config/PlayerProfile.h"
#include "Core/CommandLine.h"
#include "Cores/NoteHighwayCore.h"
#include <Cores/UI/RmlUiCore.h>
#include <Engine/Engine.h>
#include <Engine/Input.h>
#include <Engine/PlayerSettings.h>
#include <Engine/World.h>
#include <Events/SceneEvents.h>
#include <RmlUi/Core.h>
#include <algorithm>
#include <cstdlib>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace
{
    // The debug panel's autoplay modes, by debug_autoplay (NoteHighwayCore::GatherHits).
    constexpr const char* kAutoplayLabels[3] = { "OFF", "PERFECT", "SLOPPY" };


    // The menu key. In the editor plain Escape belongs to Havana (it frees the mouse and hands
    // input back to the editor while the song keeps playing), so the menu takes Shift+Escape there.
    // The UI's back signal (a crash on the kit while the menu is up, a gamepad's East) counts too.
    bool MenuKeyPressed( Input& inInput )
    {
        RmlUiCore* ui = GetEngine().RmlUi;
        // A Back that only let go of a grabbed row (the practice panel's SPEED) is spent.
        if( ui != nullptr && ui->WasUiBackConsumed() ) return false;
        if( ui != nullptr && ui->WasUiBackPressed() ) return true;
        // The guitarist's Start (CoreGame/BandSession.h): their frets are busy with the song.
        if( BandSession::GetInstance().HasGuitarist() && BandSession::GetInstance().StartPressed() ) return true;
        if( !inInput.WasKeyPressed( KeyCode::Escape ) ) return false;
#if USING( ME_EDITOR )
        return inInput.IsKeyDown( KeyCode::LeftShift ) || inInput.IsKeyDown( KeyCode::RightShift );
#else
        return true;
#endif
    }


#if USING( ME_EDITOR )
    constexpr const char* kPauseHint = "Shift+Esc \xE2\x80\x94 Pause";
#else
    constexpr const char* kPauseHint = "Esc \xE2\x80\x94 Pause";
#endif


    // The gameplay scene's highway, for song practice's settings and sections.
    NoteHighwayCore* HighwayCore()
    {
        const SharedPtr<World> world = GetEngine().GetWorld().lock();
        return world ? world->GetCore<NoteHighwayCore>() : nullptr;
    }


    std::string ClockText( double inMs )
    {
        const int seconds = static_cast<int>( std::max( 0.0, inMs ) / 1000.0 );
        char text[16];
        std::snprintf( text, sizeof( text ), "%d:%02d", seconds / 60, seconds % 60 );
        return text;
    }
}

InGameMenuController::InGameMenuController()
    : Component( "InGameMenuController" )
{
}


void InGameMenuController::SetPaused( bool inPaused )
{
    if( m_paused == inPaused ) return;
    m_paused = inPaused;
    m_options = false;
    m_practicePanel = false;
    if( m_paused )
    {
        InGamePauseCurrentTrack().Fire();
        m_focusTarget = "resume";
    }
    else
    {
        InGameResumeCurrentTrack().Fire();
        m_focusTarget = nullptr;
        // The practice panel's picks take effect as the song goes on (after the resume's run-up
        // is set, so a new pass's jump to its count-in is the one that counts).
        if( m_practiceSetup || m_pickDirty || m_pickRestart )
        {
            ApplyPracticePicks();
        }
    }
}


void InGameMenuController::LeaveGig()
{
    PracticeSession::ClearRequest();
    GigSession::GetInstance().End();
    LoadSceneEvent load;
    load.Level = "Assets/MainMenu.lvl";
    load.Queue();
}


void InGameMenuController::LeaveSong( bool inCalibration, bool inLesson )
{
    // Out of the song for good (not a Retry or a Restart): a song practice run's request goes
    // with it, or the same song launched from the library next would be practice again, and
    // unrecorded (PracticeSession::Request).
    // Song practice started from a gig (the results' PRACTISE IT, the gig board) goes home.
    const PracticeRequest* request = PracticeSession::CurrentRequest();
    const bool home = request && request->ReturnToHideout;
    PracticeSession::ClearRequest();
    LoadSceneEvent load;
    load.Level = inCalibration || home ? "Assets/MainMenu.lvl" : inLesson ? "Assets/Practice.lvl" : "Assets/TrackList.lvl";
    load.Queue();
}


void InGameMenuController::PractiseSong( int inTrackIndex )
{
    // The results' PRACTISE IT on a campaign song that wasn't beaten: out of the gig (a gig's
    // song is never practice, and leaving keeps what was beaten), and the same song again as
    // song practice, with the practice panel open before it starts and the section the run went
    // worst in (NoteHighwayCore::PracticeFocusOfRun) already picked as the loop. Leaving it
    // goes back to the hideout, where the gig was.
    if( inTrackIndex < 0 )
    {
        return;
    }
    PracticeRequest request;
    request.TrackIndex = inTrackIndex;
    request.Setup = true;
    request.ReturnToHideout = true;
    if( const NoteHighwayCore* core = HighwayCore() )
    {
        const PracticeFocus& focus = core->PracticeFocusOfRun();
        if( focus.Section >= 0 )
        {
            request.FirstSection = request.LastSection = focus.Section;
            if( const RmlUiCore* ui = GetEngine().RmlUi )
            {
                request.Reason = ui->ModelGetString( "in_game", "practise_focus" );
            }
        }
    }
    // The chart the run was on (a set's pinned one included), not whichever the library would pick.
    if( const NoteHighwayCore* core = HighwayCore() )
    {
        request.Version = core->TrackVersion();
    }
    GigSession::GetInstance().End();
    PracticeSession::Request( request );
    LoadSceneEvent load;
    load.Level = "Assets/Example.lvl";
    load.Callback = [inTrackIndex, version = request.Version]()
    {
        LaunchPlayTrackEvent play;
        play.TrackIndex = inTrackIndex;
        play.Version = version;
        play.Fire();
    };
    load.Queue();
}


void InGameMenuController::OpenPracticePanel( bool inSetup )
{
    const NoteHighwayCore* core = HighwayCore();
    if( !core || !core->HasNoStakes() )
    {
        return;
    }
    const PracticeSession& practice = core->SongPractice();
    if( !m_pickDirty )
    {
        // What the run is playing now; picks not yet applied (the panel closed without resuming)
        // are kept.
        m_pickSpeed = practice.SpeedPercent();
        m_pickFirst = practice.FirstSection();
        m_pickLast = practice.LastSection();
        m_pickPitch = practice.KeepPitch();
    }
    m_practiceSetup = m_practiceSetup || inSetup;
    m_practicePanel = true;
    m_options = false;
    m_focusTarget = "practice-go";
    FillPracticePanel();
}


void InGameMenuController::FillPracticePanel()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    const NoteHighwayCore* core = HighwayCore();
    if( !ui || !core )
    {
        return;
    }
    const std::vector<PracticeSection>& sections = core->SongPractice().Sections();
    const int count = static_cast<int>( sections.size() );
    ui->ModelSetListCount( "in_game", "practice_sections", count );
    int notes = 0;
    for( int i = 0; i < count; ++i )
    {
        const bool selected = m_pickFirst >= 0 && i >= m_pickFirst && i <= m_pickLast;
        notes += selected ? sections[i].Notes : 0;
        ui->ModelSetItemNumber( "in_game", "practice_sections", i, "index", i );
        ui->ModelSetItemString( "in_game", "practice_sections", i, "name", sections[i].Name );
        // Where it starts (unless its name is already its times: a chart without sections) and its notes.
        const std::string notesText = std::to_string( sections[i].Notes ) + ( sections[i].Notes == 1 ? " note" : " notes" );
        const std::string& name = sections[i].Name;
        const size_t colon = name.find( ':' );
        const bool timeName = !name.empty() && std::isdigit( static_cast<unsigned char>( name[0] ) ) != 0 && colon != std::string::npos && colon <= 2;
        ui->ModelSetItemString( "in_game", "practice_sections", i, "detail", timeName ? notesText : ClockText( sections[i].StartMs ) + ", " + notesText );
        ui->ModelSetItemNumber( "in_game", "practice_sections", i, "selected", selected ? 1 : 0 );
        ui->ModelSetItemNumber( "in_game", "practice_sections", i, "focus", i == m_focusSection ? 1 : 0 );
    }
    std::string loop = "Whole song";
    if( m_pickFirst >= 0 && m_pickFirst < count && m_pickLast >= m_pickFirst && m_pickLast < count )
    {
        loop = m_pickFirst == m_pickLast ? sections[m_pickFirst].Name : sections[m_pickFirst].Name + " to " + sections[m_pickLast].Name;
        loop += ", " + std::to_string( notes ) + ( notes == 1 ? " note" : " notes" );
    }
    ui->ModelSetString( "in_game", "practice_pick_loop", loop );
    ui->ModelSetNumber( "in_game", "practice_pick_first", m_pickFirst );
    ui->ModelSetNumber( "in_game", "practice_pick_speed", m_pickSpeed );
    ui->ModelSetNumber( "in_game", "practice_pick_pitch", m_pickPitch ? 1 : 0 );
}


void InGameMenuController::ApplyPracticePicks()
{
    if( NoteHighwayCore* core = HighwayCore() )
    {
        core->ApplyPracticeSettings( m_pickSpeed, m_pickFirst, m_pickLast, m_pickPitch, m_pickRestart );
    }
    if( m_practiceSetup )
    {
        // Started: a Retry or a Restart goes straight back in with these settings.
        if( const PracticeRequest* pending = PracticeSession::CurrentRequest() )
        {
            PracticeRequest request = *pending;
            request.Setup = false;
            PracticeSession::AmendRequest( request );
        }
    }
    m_practiceSetup = false;
    m_pickDirty = false;
    m_pickRestart = false;
}


void InGameMenuController::Update( float inDeltaTime )
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui ) return;
    auto& settings = GameSettings::GetInstance();
    if( !m_modelReady )
    {
        ui->ModelEnsure( "in_game" );
        for( const char* event : { "resume", "options", "back", "exit", "save", "audio_delay", "video_delay", "highway_speed", "retry", "retry_drums", "debug_nofail", "debug_autoplay", "debug_guitar_autoplay", "debug_plain", "debug_highway", "debug_empty_meter", "debug_seek", "master_volume", "cal_apply", "metronome", "gig_next", "gig_leave", "practise",
            "finale_continue", "practice_open", "practice_back", "practice_go", "practice_speed", "practice_section", "practice_whole", "practice_restart", "practice_pitch", "practice_setup_again",
            "set_step", "player_step", "set_open", "set_close", "opt_tab", "opt_enter" } )
            ui->ModelRegisterEvent( "in_game", event );
        ui->ModelSetString( "in_game", "status", "" );
        ui->ModelSetNumber( "in_game", "can_retry_drums", 0 );
        // Options: its two sections are tabs (opt_tab: 0 Game, 1 Graphics), the kit's list until
        // one is picked (opt_in), and the row whose choices are open under it ('' none).
        ui->ModelSetString( "in_game", "set_open", "" );
        ui->ModelSetNumber( "in_game", "opt_tab", 0 );
        ui->ModelSetNumber( "in_game", "opt_in", 0 );
        ui->ModelSetString( "in_game", "pause_hint", kPauseHint );
        // The debug panel (F8): no fail, and a scrubber over the song.
        ui->ModelSetNumber( "in_game", "debug", CommandLine::Has( "--debug-panel" ) ? 1 : 0 );
        ui->ModelSetNumber( "in_game", "debug_nofail", CommandLine::Has( "--no-fail" ) ? 1 : 0 );
        // Autoplay: off, perfect, sloppy (--highway-autoplay, --highway-autoplay-sloppy), and
        // plain strokes (--highway-autoplay-plain).
        const int autoplay = CommandLine::Has( "--highway-autoplay" ) ? ( CommandLine::Has( "--highway-autoplay-sloppy" ) ? 2 : 1 ) : 0;
        ui->ModelSetNumber( "in_game", "debug_autoplay", autoplay );
        ui->ModelSetString( "in_game", "debug_autoplay_label", kAutoplayLabels[autoplay] );
        ui->ModelSetNumber( "in_game", "debug_plain", CommandLine::Has( "--highway-autoplay-plain" ) ? 1 : 0 );
        // The guitarist's own autoplay, apart from the drums' (--guitar-autoplay): either part
        // can be played by hand while the other plays itself.
        ui->ModelSetNumber( "in_game", "debug_guitar_autoplay", CommandLine::Has( "--guitar-autoplay" ) ? 1 : 0 );
        // Hides the highway to watch the venue; the song still plays and scores (--hide-highway).
        ui->ModelSetNumber( "in_game", "debug_highway_hidden", CommandLine::Has( "--hide-highway" ) ? 1 : 0 );
        // "Empty the meter": a request NoteHighwayCore takes (and clears) on its next frame.
        ui->ModelSetNumber( "in_game", "debug_empty_meter", 0 );
        // The karaoke line (NoteHighwayCore::UpdateLyrics), registered up front so setting it
        // later doesn't reload the document.
        ui->ModelSetNumber( "in_game", "lyrics_shown", 0 );
        ui->ModelSetString( "in_game", "lyric_sung", "" );
        ui->ModelSetString( "in_game", "lyric_rest", "" );
        ui->ModelSetString( "in_game", "lyric_next", "" );
        // Bind before the first cut, including on songs with no credits.
        ui->ModelSetNumber( "in_game", "album_shown", 0 );
        ui->ModelSetString( "in_game", "album_shade", "0" );
        ui->ModelSetListCount( "in_game", "prints", 0 );
        ui->ModelSetListCount( "in_game", "signatures", 0 );
        ui->ModelSetString( "in_game", "autograph_slide", "translateY(0vh)" );
        ui->ModelSetString( "in_game", "finale_label", "" );
        ui->ModelSetString( "in_game", "finale_role", "" );
        ui->ModelSetString( "in_game", "finale_name", "" );
        ui->ModelSetString( "in_game", "finale_also", "" );
        ui->ModelSetString( "in_game", "finale_alpha", "0" );
        ui->ModelSetString( "in_game", "finale_lift", "translateY(0vh)" );
        for( const char* key : { "finale_active", "finale_shown", "finale_right", "finale_end", "finale_long", "credits_playing", "credits_holding", "credits_continue" } )
            ui->ModelSetNumber( "in_game", key, 0 );
        ui->ModelSetString( "in_game", "midi_notice", "" );
        // Song practice's panel (OpenPracticePanel).
        ui->ModelSetNumber( "in_game", "practice_panel", 0 );
        ui->ModelSetNumber( "in_game", "practice_setup", 0 );
        ui->ModelSetNumber( "in_game", "practice_pick_speed", 100 );
        ui->ModelSetNumber( "in_game", "practice_pick_pitch", 1 );
        ui->ModelSetNumber( "in_game", "practice_pick_first", -1 );
        ui->ModelSetString( "in_game", "practice_pick_loop", "" );
        ui->ModelSetString( "in_game", "practice_reason", "" );
        ui->ModelSetListCount( "in_game", "practice_sections", 0 );
        m_modelReady = true;
    }

    // Focus after the preceding frame has shown the requested panel.
    if( m_focusTarget )
    {
        for( const auto& loaded : ui->GetLoadedDocuments() )
        {
            auto* element = loaded.Document->GetElementById( m_focusTarget );
            if( element && element->IsVisible() )
            {
                element->Focus();
                m_focusTarget = nullptr;
                break;
            }
        }
    }
    // On the results screen Escape leaves for the library instead of pausing.
    const bool credits = ui->ModelGetNumber( "in_game", "credits_playing" ) != 0;
    const bool canContinue = credits && !m_paused && ui->ModelGetNumber( "in_game", "credits_continue" ) != 0;
    const bool finished = !credits && ui->ModelGetNumber( "in_game", "finished" ) != 0;
    // The results open with the way onward focused, so one accept (Enter, a gamepad's South, the
    // snare) carries on: after a campaign song that wasn't beaten, that is PRACTISE IT. Whichever
    // of these the screen is showing, in this order.
    if( !finished && !canContinue )
    {
        m_resultsFocused = false;
    }
    else if( !m_resultsFocused )
    {
        for( const char* id : { "finale-continue", "results-gig-next", "results-practise", "results-continue", "results-lessons", "results-gig-leave", "calibration-apply", "calibration-retry" } )
        {
            for( const auto& loaded : ui->GetLoadedDocuments() )
            {
                auto* element = loaded.Document->GetElementById( id );
                if( !m_resultsFocused && element && element->IsVisible( true ) )
                {
                    m_resultsFocused = element->Focus( true );
                }
            }
        }
    }
    if( credits )
    {
        // The controller and kit send discrete presses. Keyboard auto-repeat can carry
        // a held key across the reveal, so wait for that key to come up first.
        Input& input = GetEngine().GetInput();
        const bool down = input.IsKeyDown( KeyCode::Enter ) || input.IsKeyDown( KeyCode::Space );
        if( canContinue )
        {
            bool accept = input.WasKeyPressed( KeyCode::Enter ) || input.WasKeyPressed( KeyCode::Space );
            for( std::string event; !( event = ui->ModelPollEvent( "in_game" ) ).empty(); )
            {
                if( event == "finale_continue" ) accept = true;
            }
            if( accept && !m_confirmHeld )
            {
                if( CommandLine::Has( "--highway-log" ) ) BRUH( "Finale: returning to hideout" );
                LeaveGig();
                return;
            }
            if( !down ) m_confirmHeld = false;
            return;
        }
        m_confirmHeld = down;
    }
    // The kit was unplugged mid-song (MidiDevice::Poll): pause rather than let the notes go by.
    // It is opened again by itself when it comes back; the pause menu says which.
    const bool unplugged = MidiDevice::GetInstance().IsUnplugged();
    if( unplugged != m_midiUnplugged )
    {
        m_midiUnplugged = unplugged;
        if( unplugged )
        {
            ui->ModelSetString( "in_game", "midi_notice", "Your MIDI device was unplugged. Plug it back in to carry on." );
            if( !credits && !finished && ui->ModelGetNumber( "in_game", "playing" ) != 0 )
            {
                SetPaused( true );
            }
        }
        else
        {
            ui->ModelSetString( "in_game", "midi_notice", m_paused ? "MIDI device reconnected: " + MidiDevice::GetInstance().GetOpenDeviceName() : std::string() );
        }
    }
    else if( !m_paused && !unplugged )
    {
        ui->ModelSetString( "in_game", "midi_notice", "" );
    }
    // A song practice run asked to open on the practice panel (PracticeRequest::Setup): the song
    // holds, paused, until the player starts it.
    if( !m_practiceChecked && !finished )
    {
        const NoteHighwayCore* core = HighwayCore();
        if( core && !core->HasNoStakes() && ui->ModelGetNumber( "in_game", "playing" ) != 0 )
        {
            // A run that isn't song practice: nothing to look for.
            m_practiceChecked = true;
        }
        else if( core && core->HasNoStakes() )
        {
            m_practiceChecked = true;
            const PracticeRequest* request = PracticeSession::CurrentRequest();
            if( request && request->Setup )
            {
                m_focusSection = request->Reason.empty() ? -1 : request->FirstSection;
                ui->ModelSetString( "in_game", "practice_reason", request->Reason );
                SetPaused( true );
                OpenPracticePanel( true );
            }
        }
    }
    const bool menuKey = MenuKeyPressed( GetEngine().GetInput() );
    const bool calibration = ui->ModelGetNumber( "in_game", "calibration" ) != 0;
    const bool gig = GigSession::GetInstance().IsActive() && ui->ModelGetNumber( "in_game", "gig" ) != 0;
    const NoteHighwayCore* current = HighwayCore();
    const bool canRetryDrums = !credits && current && current->CanRetryAtDrums();
    ui->ModelSetNumber( "in_game", "can_retry_drums", canRetryDrums );
    if( finished && menuKey && gig )
    {
        // A gig's results: on to the next song, or home after the last.
        if( !GigSession::GetInstance().LaunchNext() )
        {
            LeaveGig();
        }
    }
    else if( finished && menuKey )
    {
        LeaveSong( calibration, ui->ModelGetNumber( "in_game", "practice" ) != 0 );
    }
#if USING( ME_EDITOR )
    else if( GetEngine().GetInput().WasKeyPressed( KeyCode::F4 ) )
    {
        // F4 pulls up the Track Editor on the song being played.
        EditTrackEvent edit;
        edit.FileName = ui->ModelGetString( "in_game", "track_title" );
        edit.Fire();
    }
#endif
    else if( GetEngine().GetInput().WasKeyPressed( KeyCode::F8 ) )
    {
        ui->ModelSetNumber( "in_game", "debug", ui->ModelGetNumber( "in_game", "debug" ) == 0 );
    }
    else if( menuKey )
    {
        if( m_options && !ui->ModelGetString( "in_game", "set_open" ).empty() )
        {
            // A row's open choices close first, back onto the row.
            ui->ModelSetString( "in_game", "set_open", "" );
        }
        else if( m_options && ui->ModelGetNumber( "in_game", "opt_in" ) != 0 )
        {
            // Then out of the section, back onto its tab.
            ui->ModelSetNumber( "in_game", "opt_in", 0 );
        }
        else if( m_options )
        {
            settings.Save();
            m_options = false;
            m_focusTarget = "options";
        }
        else if( m_practicePanel )
        {
            // Back to the pause menu, as BACK: the picks are dropped.
            m_practicePanel = false;
            m_pickDirty = m_pickRestart = false;
            m_focusTarget = "practice-open";
        }
        else SetPaused( !m_paused );
    }
    for( std::string event; !( event = ui->ModelPollEvent( "in_game" ) ).empty(); )
    {
        if( event == "practice_setup_again" )
        {
            // The results of a practice run: the same song again, opening on the practice panel.
            if( const PracticeRequest* pending = PracticeSession::CurrentRequest() )
            {
                PracticeRequest request = *pending;
                request.Setup = true;
                request.Reason.clear();
                PracticeSession::AmendRequest( request );
            }
            event = "retry";
        }
        if( event == "resume" ) SetPaused( false );
        else if( event == "practice_open" && m_paused ) OpenPracticePanel( false );
        else if( event == "practice_back" )
        {
            // A cancel: what was picked and not started is dropped (the panel reopens on what
            // the run is playing).
            m_practicePanel = false;
            m_pickDirty = m_pickRestart = false;
            m_focusTarget = "practice-open";
        }
        else if( event == "practice_go" ) SetPaused( false );
        else if( event == "practice_restart" )
        {
            m_pickRestart = true;
            SetPaused( false );
        }
        else if( event == "practice_speed" )
        {
            const int steps = static_cast<int>( UIModel::ArgNumber( UIModel::LastEventArgs( *ui, "in_game" ), 0 ) );
            const int speed = PracticeSession::StepSpeed( m_pickSpeed, steps );
            m_pickDirty = m_pickDirty || speed != m_pickSpeed;
            m_pickSpeed = speed;
            FillPracticePanel();
        }
        else if( event == "practice_section" )
        {
            const int picked = static_cast<int>( UIModel::ArgNumber( UIModel::LastEventArgs( *ui, "in_game" ), 0, -1.0 ) );
            const std::pair<int, int> loop = PracticeSession::PickSection( m_pickFirst, m_pickLast, picked );
            m_pickDirty = m_pickDirty || loop.first != m_pickFirst || loop.second != m_pickLast;
            m_pickFirst = loop.first;
            m_pickLast = loop.second;
            FillPracticePanel();
        }
        else if( event == "practice_whole" )
        {
            m_pickDirty = m_pickDirty || m_pickFirst >= 0;
            m_pickFirst = m_pickLast = -1;
            FillPracticePanel();
        }
        else if( event == "practice_pitch" )
        {
            m_pickPitch = !m_pickPitch;
            m_pickDirty = true;
            FillPracticePanel();
        }
        else if( event == "options" )
        {
            m_options = true;
            ui->ModelSetString( "in_game", "set_open", "" );
            ui->ModelSetNumber( "in_game", "opt_in", 0 );
            m_focusTarget = ui->ModelGetNumber( "in_game", "opt_tab" ) != 0 ? "pause-tab-graphics" : "pause-tab-game";
        }
        else if( event == "back" )
        {
            settings.Save();
            m_options = false;
            ui->ModelSetString( "in_game", "set_open", "" );
            m_focusTarget = "options";
        }
        else if( event == "save" )
        {
            settings.Save();
            ui->ModelSetString( "in_game", "status", "Settings saved" );
        }
        else if( event == "retry" && gig && GigSession::GetInstance().RetryStartsOver() )
        {
            // A OneSitting set is played from its first song or not at all: Restart mid-song and
            // Retry on the results start the run again, so no one song can be replayed until it
            // goes well. Nothing of the run in hand is kept.
            GigSession& session = GigSession::GetInstance();
            if( !session.StartOver( PlayerProfile::GetInstance() ) || !session.LaunchCurrent() )
            {
                LeaveGig();
            }
        }
        else if( event == "retry" || ( event == "retry_drums" && canRetryDrums ) )
        {
            // (A song practice run keeps its request: Retry and Restart practise again.)
            const int trackIndex = static_cast<int>( ui->ModelGetNumber( "in_game", "track_index" ) );
            LoadSceneEvent load;
            load.Level = "Assets/Example.lvl";
            // A practice lesson has no library index: its chart is still the session's.
            const bool practice = ui->ModelGetNumber( "in_game", "practice" ) != 0;
            // The calibration starts over: a new session, with none of this one's hits.
            if( calibration && !Calibration::GetInstance().Begin() )
            {
                continue;
            }
            // The same chart again, whichever of the song's was up.
            const std::string version = current ? current->TrackVersion() : std::string();
            const bool startAtDrums = event == "retry_drums";
            load.Callback = [trackIndex, practice, calibration, version, startAtDrums]()
            {
                LaunchPlayTrackEvent play;
                play.TrackIndex = trackIndex;
                play.Version = version;
                play.StartAtDrums = startAtDrums;
                if( calibration )
                {
                    play.TrackID = Calibration::kTrackId;
                }
                else if( practice )
                {
                    play.TrackID = Practice::kTrackId;
                }
                play.Fire();
            };
            load.Queue();
        }
        else if( event == "gig_next" )
        {
            if( !GigSession::GetInstance().LaunchNext() )
            {
                LeaveGig();
            }
        }
        else if( event == "gig_leave" || ( event == "exit" && ( gig || credits ) ) )
        {
            // Leaving mid-set abandons the gig.
            LeaveGig();
        }
        else if( event == "exit" )
        {
            // The pause menu's Exit and the results' Continue.
            LeaveSong( calibration, ui->ModelGetNumber( "in_game", "practice" ) != 0 );
        }
        else if( event == "practise" )
        {
            PractiseSong( static_cast<int>( ui->ModelGetNumber( "in_game", "track_index" ) ) );
        }
        else if( event == "cal_apply" )
        {
            // The calibration's results become the two delay settings, and that's the session done.
            if( Calibration::GetInstance().Apply( settings ) )
            {
                settings.Save();
            }
            PracticeSession::ClearRequest();
            LoadSceneEvent load;
            load.Level = "Assets/MainMenu.lvl";
            load.Queue();
        }
        else if( event == "debug_nofail" )
        {
            ui->ModelSetNumber( "in_game", "debug_nofail", ui->ModelGetNumber( "in_game", "debug_nofail" ) == 0 );
        }
        else if( event == "debug_autoplay" )
        {
            const int autoplay = ( static_cast<int>( ui->ModelGetNumber( "in_game", "debug_autoplay" ) ) + 1 ) % 3;
            ui->ModelSetNumber( "in_game", "debug_autoplay", autoplay );
            ui->ModelSetString( "in_game", "debug_autoplay_label", kAutoplayLabels[autoplay] );
        }
        else if( event == "debug_guitar_autoplay" )
        {
            ui->ModelSetNumber( "in_game", "debug_guitar_autoplay", ui->ModelGetNumber( "in_game", "debug_guitar_autoplay" ) == 0 );
        }
        else if( event == "debug_plain" )
        {
            ui->ModelSetNumber( "in_game", "debug_plain", ui->ModelGetNumber( "in_game", "debug_plain" ) == 0 );
        }
        else if( event == "debug_highway" )
        {
            ui->ModelSetNumber( "in_game", "debug_highway_hidden", ui->ModelGetNumber( "in_game", "debug_highway_hidden" ) == 0 );
        }
        else if( event == "debug_empty_meter" )
        {
            ui->ModelSetNumber( "in_game", "debug_empty_meter", 1 );
        }
        else if( event == "debug_seek" )
        {
            // The slider also reports the value the HUD moves it to; only a real drag seeks.
            const double value = UIModel::ArgNumber( UIModel::LastEventArgs( *ui, "in_game" ), 0 );
            if( value >= 0.0 && std::fabs( value - ui->ModelGetNumber( "in_game", "song_progress" ) ) > 2.0 )
            {
                InGameSeekTrack seek;
                seek.Fraction = static_cast<float>( std::clamp( value, 0.0, 1000.0 ) / 1000.0 );
                seek.Fire();
            }
        }
        else if( event == "set_step" || event == "player_step" )
        {
            // A value row (nav-adjust) of Options: one step of its own size, in range
            // (UI/SettingsRows.h); the volume and the render scale are the engine's player settings.
            const json args = UIModel::LastEventArgs( *ui, "in_game" );
            const std::string key = UIModel::ArgString( args, 0 );
            const double delta = UIModel::ArgNumber( args, 1, 0.0 );
            const SettingsRows::Range* range = SettingsRows::Find( key );
            if( range == nullptr ) continue;
            if( key == "master_volume" || event == "player_step" )
            {
                const std::string setting = key == "master_volume" ? std::string( "Audio.Master" ) : key;
                const double scale = key == "master_volume" ? 100.0 : 1.0;
                const json current = PlayerSettings::Get().GetValue( setting );
                const double now = ( current.is_number() ? current.get<double>() : 1.0 ) * scale;
                PlayerSettings::Get().SetValue( setting, SettingsRows::Step( *range, now, delta ) / scale );
            }
            else if( key == "highway_speed" )
            {
                settings.HighwaySpeed = static_cast<float>( SettingsRows::Step( *range, std::round( settings.HighwaySpeed * 100.f ), delta ) / 100.0 );
            }
            else if( key == "audio_delay" || key == "video_delay" )
            {
                int& value = key == "audio_delay" ? settings.AudioLatency : settings.VideoLatency;
                value = static_cast<int>( SettingsRows::Step( *range, value, delta ) );
            }
            ui->ModelSetString( "in_game", "status", "" );
        }
        else if( event == "opt_tab" || event == "opt_enter" )
        {
            // A tab focused shows its section; picked (Accept, or a click), its rows are the list.
            const int tab = UIModel::ArgNumber( UIModel::LastEventArgs( *ui, "in_game" ), 0, 0.0 ) != 0.0 ? 1 : 0;
            if( tab != static_cast<int>( ui->ModelGetNumber( "in_game", "opt_tab" ) ) || event == "opt_enter" )
            {
                ui->ModelSetNumber( "in_game", "opt_tab", tab );
                ui->ModelSetString( "in_game", "set_open", "" );
            }
            if( event == "opt_enter" )
            {
                ui->ModelSetNumber( "in_game", "opt_in", 1 );
            }
        }
        else if( event == "set_open" )
        {
            const std::string name = UIModel::ArgString( UIModel::LastEventArgs( *ui, "in_game" ), 0 );
            ui->ModelSetString( "in_game", "set_open", ui->ModelGetString( "in_game", "set_open" ) == name ? std::string() : name );
        }
        else if( event == "set_close" )
        {
            ui->ModelSetString( "in_game", "set_open", "" );
        }
        else if( event == "master_volume" )
        {
            // The engine's player settings own it: applied to the master bus, saved once it settles.
            const double percent = UIModel::ArgNumber( UIModel::LastEventArgs( *ui, "in_game" ), 0 );
            if( percent >= 0.0 )
                PlayerSettings::Get().SetValue( "Audio.Master", std::clamp( percent, 0.0, 100.0 ) / 100.0 );
        }
        else if( event == "metronome" )
        {
            // NoteHighwayCore::UpdateMetronome picks it up: mid-song, the click joins on resume.
            // The row flips it; its Off and On chips say which (0 or 1).
            const double want = UIModel::ArgNumber( UIModel::LastEventArgs( *ui, "in_game" ), 0, -1.0 );
            settings.Metronome = want < 0.0 ? !settings.Metronome : want != 0.0;
            ui->ModelSetString( "in_game", "status", "" );
        }
        else if( event == "highway_speed" )
        {
            const json args = json::parse( ui->ModelLastEventArgs( "in_game" ), nullptr, false );
            if( args.is_array() && !args.empty() )
            {
                const double percent = args[0].is_number() ? args[0].get<double>() : std::atof( args[0].is_string() ? args[0].get<std::string>().c_str() : "100" );
                settings.HighwaySpeed = static_cast<float>( std::clamp( percent, 50.0, 200.0 ) / 100.0 );
            }
        }
        else if( event == "audio_delay" || event == "video_delay" )
        {
            const json args = json::parse( ui->ModelLastEventArgs( "in_game" ), nullptr, false );
            if( !args.is_array() || args.empty() ) continue;
            const int value = std::clamp( args[0].is_number() ? args[0].get<int>() :
                std::atoi( args[0].is_string() ? args[0].get<std::string>().c_str() : "0" ), 0, GameSettings::kMaxLatencyMs );
            if( event == "audio_delay" ) settings.AudioLatency = value;
            else settings.VideoLatency = value;
            ui->ModelSetString( "in_game", "status", "" );
        }
    }
    ui->ModelSetNumber( "in_game", "paused", m_paused );
    ui->ModelSetNumber( "in_game", "options", m_options );
    ui->ModelSetNumber( "in_game", "practice_panel", m_practicePanel );
    ui->ModelSetNumber( "in_game", "practice_setup", m_practiceSetup );
    ui->ModelSetNumber( "in_game", "audio_delay", settings.AudioLatency );
    ui->ModelSetNumber( "in_game", "video_delay", settings.VideoLatency );
    ui->ModelSetNumber( "in_game", "metronome", settings.Metronome );
    const json master = PlayerSettings::Get().GetValue( "Audio.Master" );
    ui->ModelSetNumber( "in_game", "master_volume", std::round( ( master.is_number() ? master.get<double>() : 1.0 ) * 100.0 ) );
    ui->ModelSetNumber( "in_game", "highway_speed", std::round( settings.HighwaySpeed * 100.f ) );
}
