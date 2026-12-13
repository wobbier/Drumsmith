#include "Components/MainMenuController.h"

#include "Midi/DrumMenuNav.h"
#include <optick.h>
#include "Core/CommandLine.h"
#include "Components/DLCMenuController.h"
#include "Components/SlotMachineController.h"
#include "Components/Hideout/HideoutMarkers.h"
#include "Components/TrackListMenuController.h"

#include <Components/UI/UIDocument.h>
#include <Cores/UI/RmlUiCore.h>
#include <Engine/Engine.h>
#include <Engine/Input.h>
#include "Config/GameSettings.h"
#include "CoreGame/Calibration.h"
#include "CoreGame/TrackList.h"
#include "Events/GameEvents.h"
#include <Events/SceneEvents.h>
#include "Global/TrackRadio.h"
#include "Hideout/Hideout.h"
#include "Config/PlayerProfile.h"
#include "CoreGame/Progression.h"
#include "Engine/World.h"
#include "Midi/MidiDevice.h"
#include "Editor/PadBindings.h"
#include "UI/FrontEndMenu.h"
#include "UI/SettingsRows.h"
#include "Midi/KitBindGate.h"
#include <chrono>
#include <Engine/PlayerSettings.h>
#include "UI/TrackRadioUtils.h"
#include "UI/UIModelUtils.h"
#include "Web/HttpDownload.h"
#include "JSON.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include "Venue/VenueRegistry.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace
{
    constexpr const char* kModel = "main_menu";


    // Seconds on the clock MIDI arrival times use (MidiMessageNew::m_arrival): the bind gate's.
    double KitNow()
    {
        return std::chrono::duration<double>( std::chrono::steady_clock::now().time_since_epoch() ).count();
    }


    double KitSeconds( std::chrono::steady_clock::time_point inTime )
    {
        return std::chrono::duration<double>( inTime.time_since_epoch() ).count();
    }


    // The kit page's rows, as a kit is laid out rather than in PadId order.
    struct KitRow
    {
        PadId Pad;
        const char* Name;
    };
    constexpr KitRow kKitRows[] = {
        { PadId::Bass, "Kick" }, { PadId::Snare, "Snare" }, { PadId::ClosedHiHat, "Hi-hat (closed)" }, { PadId::OpenHiHat, "Hi-hat (open)" },
        { PadId::HiHatPedal, "Hi-hat pedal" }, { PadId::HighTom, "High tom" }, { PadId::MidTom, "Mid tom" }, { PadId::FloorTom, "Floor tom" },
        { PadId::Crash1, "Crash" }, { PadId::Crash2, "Second crash" }, { PadId::Ride, "Ride" }, { PadId::Splash, "Splash" }, { PadId::China, "China" },
    };


    const char* KitName( PadId inPad )
    {
        for( const KitRow& row : kKitRows )
        {
            if( row.Pad == inPad )
            {
                return row.Name;
            }
        }
        return "";
    }


    const char* StrokeName( Articulation inStroke )
    {
        switch( inStroke )
        {
        case Articulation::Rim: return "rim";
        case Articulation::CrossStick: return "cross-stick";
        case Articulation::Bell: return "bell";
        default: return "";
        }
    }
}


MainMenuController::MainMenuController()
    : Component( "MainMenuController" )
    , m_radioUtils( std::make_unique<TrackRadioUtils>( kModel ) )
    , m_hideout( std::make_unique<Hideout>() )
{
}


MainMenuController::~MainMenuController()
{
    // A bind armed as the menu went must not keep the kit off the next page's menus.
    DrumMenuNav::SetBindArmed( false );
    // A check in flight finishes its download first (Web::DownloadFile has no cancel).
    if( m_serverCheck && m_serverCheck->Thread.joinable() )
    {
        m_serverCheck->Thread.join();
    }
}


void MainMenuController::OnSerialize( json& outJson )
{
    outJson["StartInLibrary"] = m_startInLibrary;
}


void MainMenuController::OnDeserialize( const json& inJson )
{
    m_startInLibrary = inJson.value( "StartInLibrary", false );
}


void MainMenuController::SetLibraryOpen( bool inOpen )
{
    OPTICK_EVENT( "MainMenuController::SetLibraryOpen" );
    if( !m_library )
    {
        return;
    }
    m_libraryOpen = inOpen;
    const auto show = []( Entity* inEntity, bool inVisible ) {
        if( inEntity && inEntity->HasComponent<UIDocument>() )
        {
            inEntity->GetComponent<UIDocument>().Visible = inVisible;
        }
    };
    show( Parent ? Parent.Get() : nullptr, !inOpen );
    show( m_library->GetEntity(), inOpen );
    m_hideout->SetLibraryMode( inOpen );
    if( inOpen )
    {
        m_library->Open();
    }
    else
    {
        m_library->Close();
    }
    INFO_FMT( "[Library]", "%s", inOpen ? "open" : "closed" );
}


void MainMenuController::SetStoreOpen( bool inOpen )
{
    if( !m_store || inOpen == m_storeOpen )
    {
        return;
    }
    m_storeOpen = inOpen;
    // The menu's labels go while the laptop's screen has the store; showing its document puts
    // the page on the screen (UISurface), hiding it puts the wallpaper back.
    const auto show = []( Entity* inEntity, bool inVisible ) {
        if( inEntity && inEntity->HasComponent<UIDocument>() )
        {
            inEntity->GetComponent<UIDocument>().Visible = inVisible;
        }
    };
    show( Parent ? Parent.Get() : nullptr, !inOpen );
    show( m_store->Parent.Get(), inOpen );
    if( inOpen )
    {
        m_store->Open();
    }
    else
    {
        m_store->Close();
        m_hideout->Back();
    }
    INFO_FMT( "[Store]", "%s", inOpen ? "open on the laptop" : "closed" );
}


void MainMenuController::SetSlotsOpen( bool inOpen )
{
    if( !m_slots || inOpen == m_slotsOpen )
    {
        return;
    }
    m_slotsOpen = inOpen;
    // As the store on the laptop: the menu's labels go while the cabinet's screen has the game.
    const auto show = []( Entity* inEntity, bool inVisible ) {
        if( inEntity && inEntity->HasComponent<UIDocument>() )
        {
            inEntity->GetComponent<UIDocument>().Visible = inVisible;
        }
    };
    show( Parent ? Parent.Get() : nullptr, !inOpen );
    show( m_slots->Parent.Get(), inOpen );
    if( inOpen )
    {
        m_slots->Open();
    }
    else
    {
        m_slots->Close();
        m_hideout->Back();
    }
}


void MainMenuController::GoToStore()
{
    if( m_store && m_hideout->IsReady() && m_hideout->HasLaptopScreen() )
    {
        SetLibraryOpen( false );
        m_hideout->ChooseKind( static_cast<int>( HideoutStation::Kind::Laptop ) );
        return;
    }
    LoadSceneEvent load;
    load.Level = "Assets/DLC.lvl";
    load.Queue();
}


void MainMenuController::RefreshServers()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    const auto& servers = GameSettings::GetInstance().DLCServers;
    ui->ModelSetListCount( kModel, "servers", static_cast<int>( servers.size() ) );
    for( int i = 0; i < static_cast<int>( servers.size() ); ++i )
    {
        const auto result = std::find_if( m_serverResults.begin(), m_serverResults.end(), [&]( const ServerResult& r ) { return r.Url == servers[i]; } );
        ui->ModelSetItemNumber( kModel, "servers", i, "index", i );
        ui->ModelSetItemString( kModel, "servers", i, "url", servers[i] );
        ui->ModelSetItemNumber( kModel, "servers", i, "state", result != m_serverResults.end() ? result->State : 0 );
        ui->ModelSetItemString( kModel, "servers", i, "status", result != m_serverResults.end() ? result->Message : std::string() );
    }
}


void MainMenuController::QueueServerCheck( const std::string& inServer )
{
    if( inServer.empty() || std::find( m_serverChecks.begin(), m_serverChecks.end(), inServer ) != m_serverChecks.end() || ( m_serverCheck && m_serverCheck->Url == inServer ) )
    {
        return;
    }
    m_serverChecks.push_back( inServer );
    m_serverResults.erase( std::remove_if( m_serverResults.begin(), m_serverResults.end(), [&]( const ServerResult& r ) { return r.Url == inServer; } ), m_serverResults.end() );
    m_serverResults.push_back( { inServer, 1, "Checking..." } );
    RefreshServers();
}


void MainMenuController::PumpServerChecks()
{
    if( m_serverCheck )
    {
        if( !m_serverCheck->Finished )
        {
            return;
        }
        m_serverCheck->Thread.join();
        for( ServerResult& result : m_serverResults )
        {
            if( result.Url == m_serverCheck->Url )
            {
                result.State = m_serverCheck->Works ? 2 : 3;
                result.Message = m_serverCheck->Message;
            }
        }
        m_serverCheck.reset();
        RefreshServers();
    }
    if( m_serverChecks.empty() )
    {
        return;
    }
    m_serverCheck = std::make_unique<ServerCheck>();
    m_serverCheck->Url = m_serverChecks.front();
    m_serverChecks.pop_front();
    ServerCheck* check = m_serverCheck.get();
    check->Thread = std::thread( [check]()
    {
        // A valid server answers <server>/dlc_index.json with the catalogue: a JSON array of
        // songs, each with its folder and files (Assets/DLC/DLCParser.py writes it).
        const Path target( "Assets/DLC/.catalogue/_verify.download" );
        const bool fetched = Web::DownloadFile( check->Url + "/dlc_index.json", target );
        std::string text;
        if( fetched )
        {
            std::ifstream file( target.FullPath, std::ios::binary );
            text.assign( std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() );
        }
        std::error_code error;
        std::filesystem::remove( target.FullPath, error );
        const json index = text.empty() ? json() : json::parse( text, nullptr, false );
        if( !fetched || text.empty() )
        {
            check->Message = "Couldn't reach it";
        }
        else if( !index.is_array() )
        {
            check->Message = "Answers, but has no Drumsmith catalogue";
        }
        else
        {
            int songs = 0;
            for( const json& entry : index )
            {
                songs += entry.is_object() && entry.contains( "FolderPath" ) && entry.contains( "FilesInFolder" ) && entry["FilesInFolder"].is_array() ? 1 : 0;
            }
            check->Works = songs > 0 || index.empty();
            check->Message = check->Works ? "Works: " + std::to_string( songs ) + ( songs == 1 ? " song" : " songs" ) : "Answers, but has no Drumsmith catalogue";
        }
        check->Finished = true;
    } );
}


void MainMenuController::PopulateModel()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    const GameSettings& settings = GameSettings::GetInstance();
    ui->ModelEnsure( kModel );
    for( const char* event : { "open_library", "open_settings", "close_settings", "save_settings", "select_device", "refresh_devices", "convert_dlc", "calibrate", "bind_key", "bind_midi", "kit_clear", "kit_standard", "settings_tab", "settings_enter", "server_add", "server_remove", "server_test", "technique", "crowd_meter", "stage_lighting", "venue", "venue_camera", "venue_style", "venue_pick", "song_venues", "lyrics", "metronome", "menu_focus", "menu_pick", "radio_volume_step", "set_step", "player_step", "set_open", "set_close", "server_open", "kit_open" } )
    {
        ui->ModelRegisterEvent( kModel, event );
    }
    m_radioUtils->RegisterEvents( *ui );
    for( const char* event : Hideout::Events() )
    {
        ui->ModelRegisterEvent( kModel, event );
    }
    Hideout::RegisterModel( *ui, kModel );
    // The menu's tree, read on every load of the menu (and on the debug menu's Reload).
    m_menu.Load();
    GivePanelLabels();
    // --hideout-menu <entry>: the focus on that entry's label, the camera turned to it (captures;
    // an id or a label, any case). Once a session: after that the menu remembers where it was.
    static bool menuAsked = false;
    if( !menuAsked )
    {
        menuAsked = true;
        const std::string path = CommandLine::GetString( "--hideout-menu" );
        if( !path.empty() )
        {
            if( m_menu.OpenPath( path ) )
            {
                m_focusLed = true;
            }
            else
            {
                YIKES( "[Menu] --hideout-menu: no entry " + path );
            }
        }
    }
    ui->ModelSetNumber( kModel, "settings_open", 0 );
    ui->ModelSetNumber( kModel, "settings_tab", 0 );
    // 0: the sections' tabs are the list; 1: the shown section's rows are.
    ui->ModelSetNumber( kModel, "settings_in", 0 );
    // Settings: the choices open under a row ('' none; 'server' with server_at for a song
    // server's TEST / REMOVE), the room's name.
    ui->ModelSetString( kModel, "set_open", "" );
    ui->ModelSetNumber( kModel, "server_at", -1 );
    ui->ModelSetString( kModel, "venue_label", "" );
    // DRUM KIT: the pad whose rows are open (-1 none), the pad row the list lands on, and the
    // armed bind's countdown.
    ui->ModelSetNumber( kModel, "kit_open", -1 );
    ui->ModelSetNumber( kModel, "kit_pad_at", -1 );
    ui->ModelSetNumber( kModel, "kit_wait", 0 );
    ui->ModelSetNumber( kModel, "radio_volume", std::round( settings.RadioVolume * 100.f ) );
    ui->ModelSetNumber( kModel, "audio_delay", settings.AudioLatency );
    ui->ModelSetNumber( kModel, "video_delay", settings.VideoLatency );
    ui->ModelSetNumber( kModel, "highway_speed", std::round( settings.HighwaySpeed * 100.f ) );
    ui->ModelSetNumber( kModel, "technique", settings.TechniqueStrictness );
    ui->ModelSetNumber( kModel, "crowd_meter", settings.CrowdMeterMode );
    ui->ModelSetNumber( kModel, "stage_lighting", settings.StageLighting );
    ui->ModelSetNumber( kModel, "venue", settings.Venue );
    ui->ModelSetNumber( kModel, "venue_camera", settings.VenueCamera );
    ui->ModelSetNumber( kModel, "venue_style", settings.VenueStyle );
    ui->ModelSetNumber( kModel, "song_venues", settings.SongVenues );
    RefreshVenues();
    // A pick the registry no longer has is not in use: the room button shows selected instead.
    ui->ModelSetString( kModel, "venue_id", VenueRegistry::GetInstance().Find( settings.VenueId ) ? settings.VenueId : std::string() );
    ui->ModelSetNumber( kModel, "lyrics", settings.Lyrics );
    ui->ModelSetNumber( kModel, "metronome", settings.Metronome );
    // The text box is for a server to add; the ones already set are the rows above it.
    ui->ModelSetString( kModel, "dlc_url", "" );
    ui->ModelSetString( kModel, "midi_device", settings.PreferredMidiDevice );
    ui->ModelSetString( kModel, "settings_status", "" );
    ui->ModelSetString( kModel, "kit_last", "--" );
    ui->ModelSetString( kModel, "midi_open", "" );
    RefreshDevices();
    RefreshPads();
    RefreshServers();
    m_modelReady = true;
}


void MainMenuController::RefreshVenues()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    VenueRegistry& registry = VenueRegistry::GetInstance();
    registry.Reload();
    // Hidden venues (the Template) stay out of the list but still work with --venue.
    std::vector<const VenueEntry*> venues;
    for( const VenueEntry& entry : registry.Get() )
    {
        if( !entry.Hidden )
        {
            venues.push_back( &entry );
        }
    }
    ui->ModelSetListCount( kModel, "venues", static_cast<int>( venues.size() ) );
    for( int i = 0; i < static_cast<int>( venues.size() ); ++i )
    {
        ui->ModelSetItemString( kModel, "venues", i, "id", venues[i]->Id );
        ui->ModelSetItemString( kModel, "venues", i, "name", venues[i]->Name );
        ui->ModelSetItemNumber( kModel, "venues", i, "locked", Progression::GetInstance().VenueOpen( venues[i]->Id, PlayerProfile::GetInstance() ) ? 0 : 1 );
    }
    // Free play only uses venues it has earned (Docs/Hideout-and-Progression.md); the rooms say which aren't yet.
    const Progression& progression = Progression::GetInstance();
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    ui->ModelSetNumber( kModel, "venue_locked_arena", progression.VenueOpen( "Arena", profile ) ? 0 : 1 );
    ui->ModelSetNumber( kModel, "venue_locked_club", progression.VenueOpen( "Club", profile ) ? 0 : 1 );
    ui->ModelSetNumber( kModel, "venue_locked_festival", progression.VenueOpen( "Festival", profile ) ? 0 : 1 );
}


void MainMenuController::RefreshPads()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    const PadMappingStorage& storage = PadMappingStorage::GetInstance();
    Input& input = GetEngine().GetInput();
    const int count = static_cast<int>( std::size( kKitRows ) );
    ui->ModelSetListCount( kModel, "pads", count );
    for( int row = 0; row < count; ++row )
    {
        const PadDefinition& pad = storage.mappedPads[kKitRows[row].Pad];
        const bool armed = m_bindPad == kKitRows[row].Pad;
        std::string key = "Press a key...";
        if( !armed || m_bindKind != 1 )
        {
            key = pad.keyboardBinding > 0 ? std::string( "Key: " ) + input.GetKeyCodeName( static_cast<KeyCode>( pad.keyboardBinding ) ) : std::string( "Key: none" );
        }
        std::string midi = "Hit the pad...";
        if( !armed || m_bindKind != 2 )
        {
            midi = pad.midiBinding > 0 ? "MIDI: " + std::to_string( pad.midiBinding ) : std::string( "MIDI: none" );
        }
        std::string extra;
        for( const MidiNoteBinding& note : pad.extraMidi )
        {
            const char* stroke = StrokeName( note.articulation );
            extra += ( extra.empty() ? "also " : ", " ) + std::to_string( note.note ) + ( *stroke ? std::string( " " ) + stroke : std::string() );
        }
        ui->ModelSetItemNumber( kModel, "pads", row, "id", kKitRows[row].Pad );
        ui->ModelSetItemString( kModel, "pads", row, "name", kKitRows[row].Name );
        ui->ModelSetItemString( kModel, "pads", row, "key", key );
        ui->ModelSetItemString( kModel, "pads", row, "midi", midi );
        ui->ModelSetItemString( kModel, "pads", row, "extra", extra );
        ui->ModelSetItemNumber( kModel, "pads", row, "binding", armed ? m_bindKind : 0 );
    }
}


void MainMenuController::StopBinding()
{
    if( m_bindKind == 2 )
    {
        // The kit is the menus' again, after a quiet moment: the binding hit's tail and any
        // crosstalk right after it are not presses.
        m_kitGate.Disarm();
        DrumMenuNav::SetBindArmed( false );
        DrumMenuNav::Quiet( 800 );
    }
    if( m_bindKind != 0 )
    {
        m_bindKind = 0;
        m_bindPad = -1;
        RefreshPads();
    }
}


void MainMenuController::UpdateKitBinding( float dt )
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    m_bindIgnore = std::max( 0.f, m_bindIgnore - dt );
    PadMappingStorage& storage = PadMappingStorage::GetInstance();

    // The kit's hits are the page's only while a bind from the kit is armed (KitBindGate): the
    // first hit after the arming stroke becomes the pad's note. The rest of the time they are the
    // menus' (DrumMenuNav). The crash is a pad like any other, so an armed bind can't be cancelled
    // from the kit: it times out.
    std::vector<PadMappingStorage::Resolved> resolved;
    for( const MidiMessageNew& message : m_bindKind == 2 ? MidiDevice::GetInstance().PumpMessages() : std::vector<MidiMessageNew>() )
    {
        if( !message.IsOnType() || !m_kitGate.Accepts( KitSeconds( message.m_arrival ) ) )
        {
            continue;
        }
        const int note = message.m_data1;
        if( m_bindKind == 2 && m_bindPad >= 0 && m_bindPad < PadId::COUNT )
        {
            PadDefinition& pad = storage.mappedPads[m_bindPad];
            pad.midiBinding = note;
            // The note is the pad's plain stroke now, not also one of its other strokes.
            pad.extraMidi.erase( std::remove_if( pad.extraMidi.begin(), pad.extraMidi.end(), [note]( const MidiNoteBinding& b ) { return b.note == note; } ), pad.extraMidi.end() );
            m_kitDirty = true;
            const std::string name = KitName( static_cast<PadId>( m_bindPad ) );
            INFO_FMT( "[Settings]", "kit bind: %s is MIDI note %d", name.c_str(), note );
            ui->ModelSetString( kModel, "settings_status", name + " is MIDI note " + std::to_string( note ) + ". Saved when you leave the section." );
            StopBinding();
        }
        storage.Resolve( note, resolved );
        std::string meaning;
        for( const auto& hit : resolved )
        {
            const char* stroke = StrokeName( hit.articulation );
            meaning += ( meaning.empty() ? "" : ", " ) + std::string( KitName( hit.pad ) ) + ( *stroke ? std::string( " (" ) + stroke + ")" : std::string() );
        }
        ui->ModelSetString( kModel, "kit_last", "note " + std::to_string( note ) + ", velocity " + std::to_string( message.m_data2 ) + ": " + ( meaning.empty() ? std::string( "not bound" ) : meaning ) );
    }
    // The time-out after the queue: a hit that came in just before it still binds.
    const double now = KitNow();
    ui->ModelSetNumber( kModel, "kit_wait", m_kitGate.SecondsLeft( now ) );
    if( m_bindKind == 2 && m_kitGate.TimedOut( now ) )
    {
        const std::string name = KitName( static_cast<PadId>( m_bindPad ) );
        INFO_FMT( "[Settings]", "kit bind timed out: %s unchanged", name.c_str() );
        ui->ModelSetString( kModel, "settings_status", "No hit in " + std::to_string( static_cast<int>( KitBindGate::kTimeout ) ) + " seconds: " + name + " is unchanged." );
        StopBinding();
    }

    if( m_bindKind == 1 && m_bindPad >= 0 && m_bindPad < PadId::COUNT )
    {
        Input& input = GetEngine().GetInput();
        for( uint32_t key = static_cast<uint32_t>( KeyCode::A ); key < static_cast<uint32_t>( SDL_NUM_SCANCODES ); ++key )
        {
            const KeyCode code = static_cast<KeyCode>( key );
            if( code == KeyCode::Escape || !input.WasKeyPressed( code ) )
            {
                continue;
            }
            storage.mappedPads[m_bindPad].keyboardBinding = static_cast<int32_t>( key );
            m_kitDirty = true;
            if( code == KeyCode::Space || code == KeyCode::Enter )
            {
                m_bindIgnore = 0.3f;
            }
            ui->ModelSetString( kModel, "settings_status", std::string( KitName( static_cast<PadId>( m_bindPad ) ) ) + " is the " + input.GetKeyCodeName( code ) + " key; save to keep it" );
            StopBinding();
            break;
        }
    }
}


void MainMenuController::RefreshDevices()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    MidiDevice& midi = MidiDevice::GetInstance();
    midi.RefreshDevices();
    m_midiGeneration = midi.GetGeneration();
    ui->ModelSetString( kModel, "midi_open", midi.GetOpenDeviceName() );
    const auto& devices = midi.GetDevices();
    ui->ModelSetListCount( kModel, "devices", static_cast<int>( devices.size() ) );
    for( int i = 0; i < static_cast<int>( devices.size() ); ++i )
    {
        ui->ModelSetItemString( kModel, "devices", i, "name", devices[i].Name );
        ui->ModelSetItemNumber( kModel, "devices", i, "index", i );
    }
}


void MainMenuController::ApplySettings( bool inSave )
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    GameSettings& settings = GameSettings::GetInstance();
    const float volume = static_cast<float>( std::clamp( ui->ModelGetNumber( kModel, "radio_volume" ), 0.0, 100.0 ) / 100.0 );
    if( volume != settings.RadioVolume )
    {
        settings.RadioVolume = volume;
        TrackRadio::GetInstance().SetVolume( volume );
        ui->ModelSetString( kModel, "settings_status", "" );
    }
    settings.AudioLatency = static_cast<int>( std::clamp( ui->ModelGetNumber( kModel, "audio_delay" ), 0.0, static_cast<double>( GameSettings::kMaxLatencyMs ) ) );
    settings.VideoLatency = static_cast<int>( std::clamp( ui->ModelGetNumber( kModel, "video_delay" ), 0.0, static_cast<double>( GameSettings::kMaxLatencyMs ) ) );
    settings.HighwaySpeed = static_cast<float>( std::clamp( ui->ModelGetNumber( kModel, "highway_speed" ), 50.0, 200.0 ) / 100.0 );
    settings.PreferredMidiDevice = ui->ModelGetString( kModel, "midi_device" );
    if( inSave )
    {
        // A server typed but not added yet is added: saving shouldn't lose it.
        const std::string typed = GameSettings::CleanServer( ui->ModelGetString( kModel, "dlc_url" ) );
        if( settings.AddDLCServer( typed ) )
        {
            QueueServerCheck( typed );
        }
        ui->ModelSetString( kModel, "dlc_url", "" );
        RefreshServers();
        settings.Save();
        if( m_kitDirty )
        {
            PadMappingStorage::GetInstance().Save();
            m_kitDirty = false;
        }
        ui->ModelSetString( kModel, "settings_status", "Settings saved" );
    }
}


void MainMenuController::OpenSettings( bool inOpen )
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    if( inOpen )
    {
        // Open the player's device so the kit page hears it (a no-op when it already is).
        MidiDevice::GetInstance().OpenMidiDevice( GameSettings::GetInstance().PreferredMidiDevice );
        RefreshDevices();
        RefreshPads();
        ui->ModelSetString( kModel, "settings_status", "" );
        UpdateSettingsLabels( *ui );
    }
    else
    {
        StopBinding();
        ApplySettings( true );
    }
    ui->ModelSetNumber( kModel, "settings_open", inOpen );
    // It opens on the tabs, on the section last shown.
    ui->ModelSetNumber( kModel, "settings_in", 0 );
    ui->ModelSetString( kModel, "set_open", "" );
    ui->ModelSetNumber( kModel, "kit_open", -1 );
    if( !inOpen )
    {
        // Back from the mixer to the room.
        m_hideout->ReturnToOverview();
    }
}


void MainMenuController::Update( float dt )
{
    OPTICK_EVENT( "MainMenuController::Update" );
    // Behind the library and the store the radio is their previews: no song of the radio's own
    // starts.
    if( !m_libraryOpen && !m_storeOpen )
    {
        m_radioUtils->OnUpdate( dt );
    }
    if( !m_modelReady )
    {
        PopulateModel();
    }
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    // The room loads once the model is up (its labels are model values).
    if( !m_hideoutTried && Parent )
    {
        m_hideoutTried = true;
        const bool inLibrary = m_startInLibrary && m_library;
        if( std::shared_ptr<World> world = GetEngine().GetWorld().lock() )
        {
            m_hideout->Start( *world, Parent, inLibrary );
        }
        // The list goes up with the room, so opening it later is only a camera move.
        if( m_library )
        {
            m_library->Prepare( *m_hideout );
            SetLibraryOpen( inLibrary );
        }
    }
    // --library-toggle-frames 600,1200,1800: the library opened, closed, opened... on those
    // updates of the menu, as the kit and Back do (profiler captures of the hand-over).
    if( m_library )
    {
        static const std::string kToggles = CommandLine::GetString( "--library-toggle-frames" );
        static int updates = 0;
        ++updates;
        if( !kToggles.empty() && ( "," + kToggles + "," ).find( "," + std::to_string( updates ) + "," ) != std::string::npos )
        {
            INFO_FMT( "[Library]", "--library-toggle-frames: update %d", updates );
            SetLibraryOpen( !m_libraryOpen );
        }
    }
    // The open library has the frame, its Escape included.
    if( m_libraryOpen && m_library )
    {
        m_library->Update( dt );
        if( m_library->TakeStoreRequest() )
        {
            GoToStore();
        }
        else if( m_library->TakeCloseRequest() )
        {
            SetLibraryOpen( false );
        }
        return;
    }
    // The store on the laptop has the input (DLCMenuController reads Back); the room carries
    // on behind it.
    if( m_storeOpen && m_store )
    {
        if( m_store->TakeLibraryRequest() )
        {
            SetStoreOpen( false );
            SetLibraryOpen( true );
            return;
        }
        if( m_store->TakeCloseRequest() )
        {
            SetStoreOpen( false );
            return;
        }
        m_hideout->Update( dt, *ui, kModel );
        return;
    }
    // The slot machine has the input the same way (SlotMachineController reads Back).
    if( m_slotsOpen && m_slots )
    {
        if( m_slots->TakeCloseRequest() )
        {
            SetSlotsOpen( false );
            return;
        }
        m_hideout->Update( dt, *ui, kModel );
        return;
    }
    const bool settingsOpen = ui->ModelGetNumber( kModel, "settings_open" ) != 0;
    // A Back that only let go of a grabbed value row (nav-adjust: the radio's VOLUME) closes nothing.
    const bool back = DrumMenuNav::BackPressed() && !ui->WasUiBackConsumed();
    if( !settingsOpen && back )
    {
        // A panel, a station, the notice... At the overview Back does nothing.
        const bool room = m_hideout->Back();
        INFO_FMT( "[Menu]", "back: %s", room ? "the room's" : "nothing to close" );
    }
    if( settingsOpen && back )
    {
        // Escape first closes a row's open choices, then cancels a pad being bound, then steps
        // out of the section to the tabs, then closes the panel (saving it) onto SETTINGS' label.
        if( !ui->ModelGetString( kModel, "set_open" ).empty() )
        {
            ui->ModelSetString( kModel, "set_open", "" );
        }
        else if( m_bindKind != 0 )
        {
            // A keyboard's Escape or a gamepad's East cancels an armed bind (the kit can't: its
            // hits are the bind's; it times out).
            StopBinding();
            ui->ModelSetString( kModel, "settings_status", "Not bound: cancelled." );
        }
        else if( ui->ModelGetNumber( kModel, "kit_open" ) >= 0 )
        {
            // Out of a pad's rows, back onto its row.
            ui->ModelSetNumber( kModel, "kit_pad_at", ui->ModelGetNumber( kModel, "kit_open" ) );
            ui->ModelSetNumber( kModel, "kit_open", -1 );
        }
        else if( ui->ModelGetNumber( kModel, "settings_in" ) != 0 )
        {
            ui->ModelSetNumber( kModel, "settings_in", 0 );
        }
        else
        {
            OpenSettings( false );
        }
    }
    // A device was plugged in or unplugged (MidiDevice::Poll): list them again.
    if( settingsOpen && MidiDevice::GetInstance().GetGeneration() != m_midiGeneration )
    {
        RefreshDevices();
    }
    for( std::string event; !( event = ui->ModelPollEvent( kModel ) ).empty(); )
    {
        const json args = UIModel::LastEventArgs( *ui, kModel );
        // A pick from a row's open choices closes them: the list is back on that row.
        if( event == "kit_standard" || event == "technique" || event == "lyrics" || event == "venue_style" || event == "venue_pick" || event == "server_test" || event == "server_remove" )
        {
            ui->ModelSetString( kModel, "set_open", "" );
        }
        if( event == "menu_focus" )
        {
            // The keys or the kit moved the focus onto a label: they lead, and the room's camera
            // turns toward its prop.
            const std::string id = UIModel::ArgString( args, 0 );
            if( m_menu.Focus( id ) )
            {
                m_focusLed = true;
            }
            INFO_FMT( "[Menu]", "focus: %s", id.c_str() );
            continue;
        }
        if( event == "menu_pick" )
        {
            // A label picked (clicked, or accepted from the keys or the kit): its entry runs.
            if( const FrontEndMenu::Target* target = m_menu.Pick( UIModel::ArgString( args, 0 ) ) )
            {
                const FrontEndMenu::Target run = *target;
                RunMenuTarget( run, *ui );
                // The library has the frame now; a scene is on its way or the game is quitting:
                // nothing of the room's runs on top of it.
                if( m_libraryOpen || run.Kind == FrontEndMenu::TargetKind::Scene || ( run.Kind == FrontEndMenu::TargetKind::Action && run.Value == "quit" ) )
                {
                    return;
                }
            }
            continue;
        }
        if( event == "station_hover" && UIModel::ArgNumber( args, 0, -1.0 ) >= 0.0 )
        {
            // The pointer is on a label: it leads now, and the camera goes back to the overview.
            m_focusLed = false;
        }
        if( event == "debug_reload" )
        {
            // The hideout reloads its room below; the menu reads its tree again.
            m_menu.Load();
            GivePanelLabels();
        }
        if( m_radioUtils->HandleEvent( event, args ) || m_hideout->HandleEvent( event, args, *ui, kModel ) )
        {
            continue;
        }
        if( event == "open_library" )
        {
            SetLibraryOpen( true );
            return;
        }
        else if( event == "open_settings" )
        {
            OpenSettings( true );
        }
        else if( event == "close_settings" )
        {
            OpenSettings( false );
        }
        else if( event == "save_settings" )
        {
            ApplySettings( true );
        }
        else if( event == "technique" )
        {
            const int strictness = std::clamp( static_cast<int>( UIModel::ArgNumber( args, 0, 1.0 ) ), 0, 2 );
            GameSettings::GetInstance().TechniqueStrictness = strictness;
            ui->ModelSetNumber( kModel, "technique", strictness );
            ui->ModelSetString( kModel, "settings_status", "" );
        }
        else if( event == "crowd_meter" )
        {
            // The campaign's crowd meter (CoreGame/CrowdMeter.h): 0 standard, 1 relaxed.
            const int mode = std::clamp( static_cast<int>( UIModel::ArgNumber( args, 0, 0.0 ) ), 0, 1 );
            GameSettings::GetInstance().CrowdMeterMode = mode;
            ui->ModelSetNumber( kModel, "crowd_meter", mode );
            ui->ModelSetString( kModel, "settings_status", "" );
        }
        else if( event == "stage_lighting" )
        {
            const int lighting = std::clamp( static_cast<int>( UIModel::ArgNumber( args, 0, 2.0 ) ), 0, 2 );
            GameSettings::GetInstance().StageLighting = lighting;
            ui->ModelSetNumber( kModel, "stage_lighting", lighting );
            ui->ModelSetString( kModel, "settings_status", "" );
        }
        else if( event == "venue" )
        {
            const int venue = std::clamp( static_cast<int>( UIModel::ArgNumber( args, 0, 2.0 ) ), 0, 2 );
            GameSettings::GetInstance().Venue = venue;
            ui->ModelSetNumber( kModel, "venue", venue );
            ui->ModelSetString( kModel, "settings_status", "" );
        }
        else if( event == "venue_style" )
        {
            const int style = std::clamp( static_cast<int>( UIModel::ArgNumber( args, 0, 0.0 ) ), 0, 3 );
            // A built-in room replaces a scene venue.
            GameSettings::GetInstance().VenueStyle = style;
            GameSettings::GetInstance().VenueId.clear();
            ui->ModelSetNumber( kModel, "venue_style", style );
            ui->ModelSetString( kModel, "venue_id", "" );
            ui->ModelSetString( kModel, "settings_status", "" );
        }
        else if( event == "venue_pick" )
        {
            // A scene venue from Assets/Venues, by id.
            const std::string id = UIModel::ArgString( args, 0 );
            if( VenueRegistry::GetInstance().Find( id ) )
            {
                GameSettings::GetInstance().VenueId = id;
                ui->ModelSetString( kModel, "venue_id", id );
                ui->ModelSetString( kModel, "settings_status", "" );
            }
        }
        else if( event == "song_venues" )
        {
            const bool on = UIModel::ArgNumber( args, 0, 1.0 ) != 0.0;
            GameSettings::GetInstance().SongVenues = on;
            ui->ModelSetNumber( kModel, "song_venues", on );
            ui->ModelSetString( kModel, "settings_status", "" );
        }
        else if( event == "metronome" )
        {
            const bool metronome = UIModel::ArgNumber( args, 0, 0.0 ) != 0.0;
            GameSettings::GetInstance().Metronome = metronome;
            ui->ModelSetNumber( kModel, "metronome", metronome );
            ui->ModelSetString( kModel, "settings_status", "" );
        }
        else if( event == "lyrics" )
        {
            const int lyrics = std::clamp( static_cast<int>( UIModel::ArgNumber( args, 0, 0.0 ) ), 0, 3 );
            GameSettings::GetInstance().Lyrics = lyrics;
            ui->ModelSetNumber( kModel, "lyrics", lyrics );
            ui->ModelSetString( kModel, "settings_status", "" );
        }
        else if( event == "venue_camera" )
        {
            const int camera = std::clamp( static_cast<int>( UIModel::ArgNumber( args, 0, 0.0 ) ), 0, 1 );
            GameSettings::GetInstance().VenueCamera = camera;
            ui->ModelSetNumber( kModel, "venue_camera", camera );
            ui->ModelSetString( kModel, "settings_status", "" );
        }
        else if( event == "refresh_devices" )
        {
            RefreshDevices();
        }
        else if( event == "select_device" )
        {
            const std::string device = UIModel::ArgString( args, 0 );
            ui->ModelSetString( kModel, "midi_device", device );
            ui->ModelSetString( kModel, "settings_status", "" );
            // Opened at once, so the kit rows below can hear it.
            MidiDevice::GetInstance().OpenMidiDevice( device );
            ui->ModelSetString( kModel, "midi_open", MidiDevice::GetInstance().GetOpenDeviceName() );
        }
        else if( ( event == "bind_key" || event == "bind_midi" ) && m_bindIgnore <= 0.f )
        {
            // A confirm left open (the mouse armed a pad) would take the first Back.
            ui->ModelSetString( kModel, "set_open", "" );
            const int pad = static_cast<int>( UIModel::ArgNumber( args, 0, -1.0 ) );
            const int kind = event == "bind_key" ? 1 : 2;
            if( pad < 0 || pad >= PadId::COUNT || ( pad == m_bindPad && kind == m_bindKind ) )
            {
                StopBinding();
            }
            else
            {
                StopBinding();
                m_bindPad = pad;
                m_bindKind = kind;
                if( kind == 2 )
                {
                    // Hits from before the row was pressed (and the stroke that pressed it: the
                    // gate's settle) aren't the answer; the kit stops navigating until it is over.
                    MidiDevice::GetInstance().PumpMessages();
                    m_kitGate.Arm( KitNow() );
                    DrumMenuNav::SetBindArmed( true );
                    ui->ModelSetString( kModel, "settings_status", std::string( "Hit the pad for " ) + KitName( static_cast<PadId>( pad ) ) + " now." );
                }
                else
                {
                    ui->ModelSetString( kModel, "settings_status", std::string( "Press the key for " ) + KitName( static_cast<PadId>( pad ) ) + " on a keyboard (Escape cancels)." );
                }
                RefreshPads();
            }
        }
        else if( event == "kit_clear" )
        {
            const int pad = static_cast<int>( UIModel::ArgNumber( args, 0, -1.0 ) );
            if( pad >= 0 && pad < PadId::COUNT )
            {
                PadDefinition& definition = PadMappingStorage::GetInstance().mappedPads[pad];
                definition.keyboardBinding = 0;
                definition.midiBinding = 0;
                definition.extraMidi.clear();
                m_kitDirty = true;
                StopBinding();
                RefreshPads();
                ui->ModelSetString( kModel, "settings_status", "" );
            }
        }
        else if( event == "settings_tab" || event == "settings_enter" )
        {
            // A tab focused shows its section; picked (Accept, or a click), its rows become the list.
            const int tab = std::clamp( static_cast<int>( UIModel::ArgNumber( args, 0, 0.0 ) ), 0, 5 );
            if( tab != static_cast<int>( ui->ModelGetNumber( kModel, "settings_tab" ) ) || event == "settings_enter" )
            {
                StopBinding();
                ui->ModelSetNumber( kModel, "settings_tab", tab );
                ui->ModelSetString( kModel, "set_open", "" );
                ui->ModelSetNumber( kModel, "kit_open", -1 );
            }
            if( event == "settings_enter" )
            {
                ui->ModelSetNumber( kModel, "settings_in", 1 );
            }
        }
        else if( event == "server_add" )
        {
            const std::string typed = GameSettings::CleanServer( ui->ModelGetString( kModel, "dlc_url" ) );
            GameSettings& settings = GameSettings::GetInstance();
            if( typed.empty() )
            {
                ui->ModelSetString( kModel, "settings_status", "Type a server's address first" );
            }
            else if( settings.AddDLCServer( typed ) )
            {
                settings.Save();
                ui->ModelSetString( kModel, "dlc_url", "" );
                ui->ModelSetString( kModel, "settings_status", "Added " + typed );
                QueueServerCheck( typed );
            }
            else
            {
                ui->ModelSetString( kModel, "settings_status", typed + " is already in the list" );
            }
            RefreshServers();
        }
        else if( event == "server_remove" || event == "server_test" )
        {
            GameSettings& settings = GameSettings::GetInstance();
            const int index = static_cast<int>( UIModel::ArgNumber( args, 0, -1.0 ) );
            if( index >= 0 && index < static_cast<int>( settings.DLCServers.size() ) )
            {
                const std::string server = settings.DLCServers[index];
                if( event == "server_test" )
                {
                    QueueServerCheck( server );
                }
                else if( settings.RemoveDLCServer( server ) )
                {
                    settings.Save();
                    ui->ModelSetString( kModel, "settings_status", "Removed " + server );
                    RefreshServers();
                }
            }
        }
        else if( event == "kit_standard" )
        {
            PadMappingStorage::GetInstance().ApplyStandardKitMidi();
            m_kitDirty = true;
            StopBinding();
            RefreshPads();
            ui->ModelSetString( kModel, "settings_status", "Standard e-kit notes set; save to keep them" );
        }
        else if( event == "calibrate" )
        {
            // The calibration is a session on the highway (CoreGame/Calibration.h). What the
            // panel holds is saved first: the session's results are written over those.
            if( !Calibration::GetInstance().Begin() )
            {
                ui->ModelSetString( kModel, "settings_status", "Couldn't start the calibration: its click track wasn't written" );
                continue;
            }
            StopBinding();
            ApplySettings( true );
            TrackRadio::GetInstance().Stop();
            LoadSceneEvent load;
            load.Level = "Assets/Example.lvl";
            load.Callback = []()
            {
                LaunchPlayTrackEvent play;
                play.TrackID = Calibration::kTrackId;
                play.TrackIndex = -1;
                play.Fire();
            };
            load.Queue();
            return;
        }
        else if( event == "set_step" )
        {
            // A value row (nav-adjust) of the settings panel: one step of its own size, in range.
            const std::string key = UIModel::ArgString( args, 0 );
            if( const SettingsRows::Range* range = SettingsRows::Find( key ) )
            {
                ui->ModelSetNumber( kModel, key, SettingsRows::Step( *range, ui->ModelGetNumber( kModel, key ), UIModel::ArgNumber( args, 1, 0.0 ) ) );
                ui->ModelSetString( kModel, "settings_status", "" );
            }
        }
        else if( event == "player_step" )
        {
            // An engine player setting's value row (Graphics.RenderScale): applied and saved by the engine.
            const std::string key = UIModel::ArgString( args, 0 );
            const json current = PlayerSettings::Get().GetValue( key );
            if( const SettingsRows::Range* range = SettingsRows::Find( key ); range && current.is_number() )
            {
                PlayerSettings::Get().SetValue( key, SettingsRows::Step( *range, current.get<double>(), UIModel::ArgNumber( args, 1, 0.0 ) ) );
            }
        }
        else if( event == "set_open" )
        {
            // A row whose choices are a list of their own: Accept opens it under the row (again: closes).
            const std::string name = UIModel::ArgString( args, 0 );
            ui->ModelSetString( kModel, "set_open", ui->ModelGetString( kModel, "set_open" ) == name ? std::string() : name );
        }
        else if( event == "set_close" )
        {
            ui->ModelSetString( kModel, "set_open", "" );
        }
        else if( event == "kit_open" )
        {
            ui->ModelSetString( kModel, "set_open", "" );
            // A pad's row: its rows (BIND FROM THE KIT, BIND A KEY, CLEAR) open under it; again, close.
            const int pad = static_cast<int>( UIModel::ArgNumber( args, 0, -1.0 ) );
            StopBinding();
            const bool open = static_cast<int>( ui->ModelGetNumber( kModel, "kit_open" ) ) == pad;
            ui->ModelSetNumber( kModel, "kit_open", open ? -1 : pad );
            ui->ModelSetNumber( kModel, "kit_pad_at", pad );
        }
        else if( event == "server_open" )
        {
            const int index = static_cast<int>( UIModel::ArgNumber( args, 0, -1.0 ) );
            const bool open = ui->ModelGetString( kModel, "set_open" ) == "server" && static_cast<int>( ui->ModelGetNumber( kModel, "server_at" ) ) == index;
            ui->ModelSetString( kModel, "set_open", open ? std::string() : std::string( "server" ) );
            ui->ModelSetNumber( kModel, "server_at", index );
        }
        else if( event == "radio_volume_step" )
        {
            // The RADIO panel's VOLUME row (nav-adjust): 5% a step, heard and saved at once. The settings panel's slider shows the same value.
            GameSettings& settings = GameSettings::GetInstance();
            const double step = UIModel::ArgNumber( args, 0, 0.0 ) < 0.0 ? -5.0 : 5.0;
            const double percent = std::clamp( std::round( settings.RadioVolume * 100.f / 5.0 ) * 5.0 + step, 0.0, 100.0 );
            settings.RadioVolume = static_cast<float>( percent / 100.0 );
            TrackRadio::GetInstance().SetVolume( settings.RadioVolume );
            ui->ModelSetNumber( kModel, "radio_volume", percent );
            // Saved at once too: the scene may change before the panel closes.
            settings.Save();
        }
        else if( event == "convert_dlc" )
        {
            TrackDatabase::GetInstance().ExportMidiTrackMetaData();
            ui->ModelSetString( kModel, "settings_status", "Custom DLC metadata exported" );
        }
    }
    switch( m_hideout->Update( dt, *ui, kModel ) )
    {
    case Hideout::Action::OpenLibrary:
        SetLibraryOpen( true );
        return;
    case Hideout::Action::OpenSettings:
        OpenSettings( true );
        break;
    case Hideout::Action::ShowRadio:
        m_radioUtils->HandleEvent( "radio_show", json::array() );
        break;
    case Hideout::Action::OpenDLC:
        // MenuCore hands over the room's store each frame: a room loaded this very frame (a
        // capture's --hideout-station) has it from the next one.
        m_storeWait = 3;
        break;
    case Hideout::Action::OpenSlots:
        m_slotsWait = 3;
        break;
    case Hideout::Action::Quit:
#if !USING( ME_EDITOR )
        GetEngine().Quit();
#endif
        break;
    case Hideout::Action::None:
        break;
    }
    if( m_storeWait > 0 )
    {
        if( m_store )
        {
            m_storeWait = 0;
            SetStoreOpen( true );
        }
        else if( --m_storeWait == 0 )
        {
            YIKES( "[Store] the laptop has a page but no DLCMenuController; loading the store's scene" );
            LoadSceneEvent load;
            load.Level = "Assets/DLC.lvl";
            load.Queue();
        }
    }
    if( m_slotsWait > 0 )
    {
        if( m_slots )
        {
            m_slotsWait = 0;
            SetSlotsOpen( true );
        }
        else if( --m_slotsWait == 0 )
        {
            YIKES( "[Slots] the machine has a page but no SlotMachineController" );
            m_hideout->ReturnToOverview();
        }
    }
    // The RADIO panel keeps the radio widget in while it is up.
    if( m_hideout->Panel() == "radio" )
    {
        m_radioUtils->KeepShown();
    }
    PumpServerChecks();
    if( settingsOpen )
    {
        ApplySettings( false );
        UpdateKitBinding( dt );
        UpdateSettingsLabels( *ui );
    }
    UpdateMenu( *ui );
}


void MainMenuController::UpdateSettingsLabels( RmlUiCore& inUi )
{
    // The Room row's value: a scene venue's name, or the built-in room.
    const GameSettings& settings = GameSettings::GetInstance();
    static const char* kStyles[] = { "Arena", "Club", "Festival", "Random" };
    std::string room = settings.VenueStyle >= 0 && settings.VenueStyle < static_cast<int>( std::size( kStyles ) ) ? kStyles[settings.VenueStyle] : "";
    if( !settings.VenueId.empty() )
    {
        if( const VenueEntry* venue = VenueRegistry::GetInstance().Find( settings.VenueId ) )
        {
            room = venue->Name;
        }
    }
    inUi.ModelSetString( kModel, "venue_label", room );
}


void MainMenuController::GivePanelLabels()
{
    // The station panels are titled as the menu calls them (RECORDS, STATS), not as KindName or a
    // room's label does.
    std::map<int, std::pair<std::string, std::string>> labels;
    for( const FrontEndMenu::Entry& entry : m_menu.Entries() )
    {
        // SETTINGS at the mixer keeps the room's own word: the panel there is the settings'.
        if( entry.Primary.Kind == FrontEndMenu::TargetKind::Station && entry.Primary.Number >= 0 )
        {
            labels.emplace( entry.Primary.Number, std::make_pair( entry.Label, entry.Hint ) );
        }
    }
    m_hideout->SetPanelLabels( std::move( labels ) );
}


bool MainMenuController::MenuWorks( const FrontEndMenu::Target& inTarget ) const
{
    switch( inTarget.Kind )
    {
    case FrontEndMenu::TargetKind::Station:
        return m_hideout->HasStation( inTarget.Number );
    case FrontEndMenu::TargetKind::Scene:
        return true;
    case FrontEndMenu::TargetKind::Action:
        if( inTarget.Value == "library" )
        {
            return m_library != nullptr;
        }
        if( inTarget.Value == "roster" || inTarget.Value == "band_name" )
        {
            // Their panels are the room's.
            return m_hideout->IsReady();
        }
        return inTarget.Value == "radio" || inTarget.Value == "settings" || inTarget.Value == "quit";
    case FrontEndMenu::TargetKind::None:
        break;
    }
    return false;
}


void MainMenuController::RunMenuTarget( const FrontEndMenu::Target& inTarget, RmlUiCore& inUi )
{
    INFO_FMT( "[Menu]", "pick: target kind %d '%s' %d", static_cast<int>( inTarget.Kind ), inTarget.Value.c_str(), inTarget.Number );
    switch( inTarget.Kind )
    {
    case FrontEndMenu::TargetKind::Station:
        // The camera flies there and the station acts on arrival (the mixer opens the settings).
        m_hideout->ChooseKind( inTarget.Number );
        break;
    case FrontEndMenu::TargetKind::Scene:
    {
        LoadSceneEvent load;
        load.Level = inTarget.Value;
        load.Queue();
        break;
    }
    case FrontEndMenu::TargetKind::Action:
        if( inTarget.Value == "library" )
        {
            SetLibraryOpen( true );
        }
        else if( inTarget.Value == "roster" )
        {
            m_hideout->HandleEvent( "roster_open", json::array(), inUi, kModel );
        }
        else if( inTarget.Value == "band_name" )
        {
            m_hideout->HandleEvent( "band_name_edit", json::array(), inUi, kModel );
        }
        else if( inTarget.Value == "radio" )
        {
            m_radioUtils->HandleEvent( "radio_show", json::array() );
        }
        else if( inTarget.Value == "settings" )
        {
            OpenSettings( true );
        }
        else if( inTarget.Value == "quit" )
        {
#if USING( ME_EDITOR )
            INFO( "[Menu]", "quit (ignored in the editor)" );
#else
            GetEngine().Quit();
#endif
        }
        break;
    case FrontEndMenu::TargetKind::None:
        break;
    }
}


void MainMenuController::UpdateMenuView()
{
    Hideout::MenuView view;
    view.Shown = m_menuShown;
    const std::vector<int>& rows = m_menu.Rows();
    for( int row = 0; row < static_cast<int>( rows.size() ); ++row )
    {
        const FrontEndMenu::Entry& entry = *m_menu.RowEntry( row );
        view.Tags.push_back( { entry.Label, entry.Id, entry.Prop } );
    }
    if( const FrontEndMenu::Entry* on = m_menu.RowEntry( m_menu.Row() ) )
    {
        view.Focus = on->Id;
    }
    view.Lean = m_focusLed;
    m_hideout->SetMenuView( std::move( view ) );
}


void MainMenuController::UpdateMenu( RmlUiCore& inUi )
{
    OPTICK_EVENT( "MainMenuController::UpdateMenu" );
    const bool room = m_hideout->IsReady();
    m_menu.Refresh( [this]( const FrontEndMenu::Target& inTarget ) { return MenuWorks( inTarget ); }, !room );
    const bool settingsOpen = inUi.ModelGetNumber( kModel, "settings_open" ) != 0;
    // Over the room only at its overview (not while a station, a panel, the notice or the way
    // in has the screen); without a room whenever the settings panel is closed.
    const bool shown = !settingsOpen && ( !room || m_hideout->AtOverview() );
    inUi.ModelSetNumber( kModel, "menu_shown", shown ? 1 : 0 );
    m_menuShown = shown && room;
    UpdateMenuView();
    // --hideout-pick <entry>: that label picked once the menu is up, as Accept on it would
    // (captures); --settings-tab <n> then shows that section of the settings panel, rows as the list.
    static bool pickAsked = false;
    if( shown && !pickAsked )
    {
        pickAsked = true;
        const std::string pick = CommandLine::GetString( "--hideout-pick" );
        if( !pick.empty() && m_menu.OpenPath( pick ) )
        {
            if( const FrontEndMenu::Target* target = m_menu.Pick( FrontEndMenu::Remembered().Entry ) )
            {
                const FrontEndMenu::Target run = *target;
                RunMenuTarget( run, inUi );
            }
        }
    }
    static bool tabAsked = false;
    if( settingsOpen && !tabAsked )
    {
        tabAsked = true;
        const int tab = CommandLine::GetInt( "--settings-tab", -1 );
        if( tab >= 0 )
        {
            inUi.ModelSetNumber( kModel, "settings_tab", std::clamp( tab, 0, 5 ) );
            inUi.ModelSetNumber( kModel, "settings_in", 1 );
        }
    }
    // The hint is the focused label's, while the keys or the kit lead (or with no room).
    inUi.ModelSetString( kModel, "menu_hint", m_focusLed || !room ? m_menu.Hint() : std::string() );
    // The pads' legend shows while a kit is plugged in.
    inUi.ModelSetNumber( kModel, "menu_kit", MidiDevice::GetInstance().GetOpenDeviceName().empty() ? 0 : 1 );
    // The plain list, for when no room loads (the room's labels are Hideout::UpdateLabels').
    const std::vector<int>& rows = m_menu.Rows();
    inUi.ModelSetListCount( kModel, "menu_entries", static_cast<int>( rows.size() ) );
    for( int row = 0; row < static_cast<int>( rows.size() ); ++row )
    {
        const FrontEndMenu::Entry& entry = *m_menu.RowEntry( row );
        inUi.ModelSetItemNumber( kModel, "menu_entries", row, "index", row );
        inUi.ModelSetItemString( kModel, "menu_entries", row, "id", entry.Id );
        inUi.ModelSetItemString( kModel, "menu_entries", row, "label", entry.Label );
        inUi.ModelSetItemNumber( kModel, "menu_entries", row, "on", row == m_menu.Row() ? 1 : 0 );
        // The words' five colours, in turn.
        inUi.ModelSetItemNumber( kModel, "menu_entries", row, "colour", row % 5 );
    }
}
