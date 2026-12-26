#include "TrackRadioUtils.h"
#include <optick.h>
#include "Global/TrackRadio.h"
#include "CoreGame/TrackList.h"
#include "CoreGame/Progression.h"
#include "CoreGame/GigSession.h"
#include "CoreGame/PracticeSession.h"
#include "Core/CommandLine.h"
#include "Config/GameSettings.h"
#include "Config/PlayerProfile.h"
#include "UI/UIModelUtils.h"
#include "Events/GameEvents.h"
#include <Events/SceneEvents.h>
#include <Cores/UI/RmlUiCore.h>
#include <Engine/Engine.h>
#include "Path.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace
{
    // How long the widget stays on screen after a new track or a hover (the old page used 15 s).
    constexpr float kVisibleSeconds = 15.f;


    std::string FormatTime( float inMilliseconds )
    {
        const int seconds = std::isfinite( inMilliseconds ) ? static_cast<int>( std::max( 0.f, inMilliseconds ) / 1000.f ) : 0;
        return std::to_string( seconds / 60 ) + ":" + ( seconds % 60 < 10 ? "0" : "" ) + std::to_string( seconds % 60 );
    }
}


TrackRadioUtils::TrackRadioUtils( std::string inModel )
    : m_model( std::move( inModel ) )
{
}


void TrackRadioUtils::RegisterEvents( RmlUiCore& inUI )
{
    inUI.ModelEnsure( m_model );
    for( const char* event : { "skip", "seek", "radio_show", "radio_play", "radio_pause" } )
    {
        inUI.ModelRegisterEvent( m_model, event );
    }
}


void TrackRadioUtils::OnUpdate( float dt )
{
    // MenuCore ticks the radio itself; the widget only starts the next song and shows it.
    TrackRadio& radio = TrackRadio::GetInstance();
    if( radio.CanPlayNextTrack() )
    {
        PlayNextRandomTrack();
    }
    if( radio.GetCurrentTrackIndex() != m_displayedTrackIndex )
    {
        m_displayedTrackIndex = radio.GetCurrentTrackIndex();
        Show();
    }
    // A paused radio stays out, so the button to start it again is there to press.
    if( !radio.IsPaused() )
    {
        m_visibleTimer = std::max( 0.f, m_visibleTimer - dt );
    }
    m_seekHold = std::max( 0.f, m_seekHold - dt );
    UpdateModel();
}


bool TrackRadioUtils::HandleEvent( const std::string& inEvent, const json& inArgs )
{
    if( inEvent == "skip" )
    {
        SkipTrack();
    }
    else if( inEvent == "seek" )
    {
        const double value = UIModel::ArgNumber( inArgs, 0, -1.0 );
        // Only a value the user moved counts; the slider also reports the one we set.
        if( value >= 0.0 && std::abs( value - m_pushedProgress ) >= 1.5 )
        {
            SeekToPosition( static_cast<float>( value / 1000.0 ) );
            m_pushedProgress = value;
            m_seekHold = 0.75f;
            Show();
        }
    }
    else if( inEvent == "radio_show" )
    {
        Show();
    }
    else if( inEvent == "radio_play" )
    {
        PlayRadioTrack();
    }
    else if( inEvent == "radio_pause" )
    {
        TogglePause();
    }
    else
    {
        return false;
    }
    return true;
}


void TrackRadioUtils::PlayNextRandomTrack()
{
    TrackRadio& radio = TrackRadio::GetInstance();
    if( radio.IsPlaying() )
    {
        return;
    }

    auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    if( tracks.empty() )
    {
        return;
    }

    // Every song in the library, locked campaign songs too (Play doesn't start those: CanLaunch),
    // but no story stand-ins (Progression::RadioTracks).
    const std::vector<int> pool = Progression::RadioTracks( tracks );
    if( pool.empty() )
    {
        return;
    }
    const int poolCount = static_cast<int>( pool.size() );
    static int lastIndex = -1;
    int randomIndex = -1;
    // --radio-song TEXT: the first song is the first track whose title has TEXT in it (captures).
    static bool firstPick = true;
    if( firstPick && CommandLine::Has( "--radio-song" ) )
    {
        const std::string wanted = CommandLine::GetString( "--radio-song" );
        for( int i = 0; i < static_cast<int>( tracks.size() ) && randomIndex < 0; ++i )
        {
            if( !wanted.empty() && tracks[static_cast<size_t>( i )].m_trackName.find( wanted ) != std::string::npos )
            {
                randomIndex = i;
            }
        }
    }
    firstPick = false;
    if( randomIndex < 0 )
    {
        do
        {
            randomIndex = pool[static_cast<size_t>( m_random( 0, poolCount - 1 ) )];
        } while( poolCount > 1 && randomIndex == lastIndex );
    }
    lastIndex = randomIndex;

    RadioArgs radioArgs;
    radioArgs.CurrentTrack = &tracks[randomIndex];
    radioArgs.UsePreviewMarker = false;
    radioArgs.CurrentTrackIndex = randomIndex;
    radio.Play( radioArgs );
}


void TrackRadioUtils::SeekToPosition( float inPosition )
{
    TrackRadio::GetInstance().Seek( std::clamp( inPosition, 0.0f, 1.0f ) );
    TrackRadio::GetInstance().Resume();
}


void TrackRadioUtils::SkipTrack()
{
    TrackRadio::GetInstance().Stop();
    PlayNextRandomTrack();
}


void TrackRadioUtils::TogglePause()
{
    TrackRadio& radio = TrackRadio::GetInstance();
    if( radio.IsPaused() )
    {
        radio.Resume();
    }
    else
    {
        radio.Pause();
    }
    Show();
}


void TrackRadioUtils::PlayLatestTrack()
{
    auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    if( tracks.empty() )
    {
        return;
    }
    TrackRadio::GetInstance().Stop();
    RadioArgs radioArgs;
    radioArgs.CurrentTrack = &tracks.back();
    radioArgs.UsePreviewMarker = false;
    radioArgs.CurrentTrackIndex = static_cast<int>( tracks.size() ) - 1;
    TrackRadio::GetInstance().Play( radioArgs );
    Show();
}


bool TrackRadioUtils::PlayRadioTrack()
{
    // LaunchTrack range-checks the index, and refuses a campaign song not beaten yet: the
    // widget keeps playing it and says why (radio_lock_text).
    if( !LaunchTrack( TrackRadio::GetInstance().GetCurrentTrackIndex() ) )
    {
        Show();
        return false;
    }
    return true;
}


bool TrackRadioUtils::CanLaunch( int inTrackIndex )
{
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    if( inTrackIndex < 0 || inTrackIndex >= static_cast<int>( tracks.size() ) )
    {
        return false;
    }
    // A gig in progress plays its own songs, whatever the library would say.
    const GigSession& gig = GigSession::GetInstance();
    if( gig.IsActive() && gig.CurrentTrack() == inTrackIndex )
    {
        return true;
    }
    return Progression::GetInstance().SongPlayable( tracks[static_cast<size_t>( inTrackIndex )], PlayerProfile::GetInstance() );
}


bool TrackRadioUtils::CanPractise( int inTrackIndex )
{
    if( CanLaunch( inTrackIndex ) )
    {
        return true;
    }
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    if( inTrackIndex < 0 || inTrackIndex >= static_cast<int>( tracks.size() ) )
    {
        return false;
    }
    const Progression& progression = Progression::GetInstance();
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    return progression.CampaignNextUp( progression.CampaignSong( tracks[static_cast<size_t>( inTrackIndex )], profile ), profile );
}


bool TrackRadioUtils::LaunchPractice( const PracticeRequest& inRequest )
{
    if( GigSession::GetInstance().IsActive() || !CanPractise( inRequest.TrackIndex ) )
    {
        INFO_FMT( "[Library]", "Track %d can't be practised now", inRequest.TrackIndex );
        return false;
    }
    PracticeRequest request = inRequest;
    request.Setup = true;
    PracticeSession::Request( request );
    if( !LaunchTrack( request.TrackIndex, TrackLaunch::Practice, request.Version ) )
    {
        PracticeSession::ClearRequest();
        return false;
    }
    return true;
}


std::string TrackRadioUtils::LockedLine( const ProgressionCampaignSong& inPlace )
{
    if( !inPlace.InCampaign() )
    {
        return std::string();
    }
    if( GigSession::IsCreditsSong( *inPlace.Set, inPlace.Song ) )
    {
        return "Watch the campaign credits to the end to unlock this song.";
    }
    return "On the radio. Beat it in the campaign to play it: " + inPlace.Set->Name + ", song " + std::to_string( inPlace.Song + 1 ) + ".";
}


bool TrackRadioUtils::LaunchTrack( int inTrackIndex, TrackLaunch inHow, const std::string& inVersion, bool inStartAtDrums )
{
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    if( inTrackIndex < 0 || inTrackIndex >= static_cast<int>( tracks.size() ) )
    {
        return false;
    }
    // Practice with no request waiting for the song, or during a gig (whose songs the highway
    // never takes as practice), would be a recorded play: the library's rule then.
    if( inHow == TrackLaunch::Practice && ( GigSession::GetInstance().IsActive() || !PracticeSession::RequestFor( inTrackIndex, TrackDatabase::FavoriteKey( tracks[inTrackIndex] ) ) ) )
    {
        inHow = TrackLaunch::Library;
    }
    if( inHow == TrackLaunch::Library && !CanLaunch( inTrackIndex ) )
    {
        INFO_FMT( "[Library]", "%s is a campaign song not beaten yet: radio only", tracks[inTrackIndex].m_trackName.c_str() );
        return false;
    }
    if( inHow != TrackLaunch::Practice )
    {
        PracticeSession::ClearRequest();
    }
    const std::string trackId = tracks[inTrackIndex].m_trackSourcePath;
    TrackRadio::GetInstance().Stop();
    LoadSceneEvent event;
    event.Level = "Assets/Example.lvl";
    event.Callback = [trackId, inTrackIndex, inVersion, inStartAtDrums]()
    {
        LaunchPlayTrackEvent play;
        play.TrackID = trackId;
        play.TrackIndex = inTrackIndex;
        play.Version = inVersion;
        play.StartAtDrums = inStartAtDrums;
        play.Fire();
    };
    event.Queue();
    return true;
}


void TrackRadioUtils::Show()
{
    m_visibleTimer = kVisibleSeconds;
    // The lock is worked out again as the widget comes up: the profile may have moved on.
    m_lockTrackIndex = -2;
}


void TrackRadioUtils::KeepShown()
{
    m_visibleTimer = std::max( m_visibleTimer, 1.f );
}


std::string TrackRadioUtils::ArtSource( const TrackData& inTrack, int inMaxSize )
{
    if( !inTrack.m_albumArtPath.empty() )
    {
        // A track saved without an art file name points at its folder; a folder is no image.
        const Path art( inTrack.m_albumArtPath );
        if( art.Exists && art.IsFile )
        {
            std::string source = "/" + art.GetLocalPathString();
            // Runtime images are pngs and jpgs.
            const size_t dot = source.find_last_of( '.' );
            std::string extension = dot == std::string::npos ? std::string() : source.substr( dot + 1 );
            std::transform( extension.begin(), extension.end(), extension.begin(), []( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
            if( inMaxSize > 0 && ( extension == "png" || extension == "jpg" || extension == "jpeg" ) )
            {
                source += "#image-" + std::to_string( inMaxSize );
            }
            return source;
        }
    }
    return "img/track-bg.png";
}


void TrackRadioUtils::UpdateModel()
{
    OPTICK_EVENT( "TrackRadioUtils::UpdateModel" );
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    const TrackRadio& radio = TrackRadio::GetInstance();
    const TrackData* track = radio.GetCurrentTrack();
    const float duration = radio.GetTotalLength();
    const float position = radio.GetPositionMS();
    ui->ModelSetNumber( m_model, "radio_available", track != nullptr );
    ui->ModelSetNumber( m_model, "radio_visible", track != nullptr && m_visibleTimer > 0.f );
    ui->ModelSetString( m_model, "radio_title", track ? track->m_trackName : "" );
    ui->ModelSetString( m_model, "radio_artist", track ? track->m_artistName : "" );
    ui->ModelSetString( m_model, "radio_art", track ? ArtSource( *track, 256 ) : "img/track-bg.png" );
    ui->ModelSetString( m_model, "radio_position", FormatTime( position ) );
    ui->ModelSetString( m_model, "radio_duration", FormatTime( duration ) );
    ui->ModelSetNumber( m_model, "radio_paused", radio.IsPaused() ? 1 : 0 );
    // Whether the widget's Play starts it, worked out again only when the song changes.
    const int trackIndex = track ? radio.GetCurrentTrackIndex() : -1;
    if( trackIndex != m_lockTrackIndex || ( track && track->m_trackSourcePath != m_lockTrackPath ) )
    {
        m_lockTrackIndex = trackIndex;
        m_lockTrackPath = track ? track->m_trackSourcePath : std::string();
        m_locked = trackIndex >= 0 && !CanLaunch( trackIndex );
        m_lockText = m_locked ? LockedLine( Progression::GetInstance().CampaignSong( *track, PlayerProfile::GetInstance() ) ) : std::string();
    }
    ui->ModelSetNumber( m_model, "radio_locked", m_locked ? 1 : 0 );
    ui->ModelSetString( m_model, "radio_lock_text", m_lockText );
    if( m_seekHold <= 0.f )
    {
        m_pushedProgress = duration > 0.f ? std::round( std::clamp( position / duration, 0.f, 1.f ) * 1000.f ) : 0.0;
        ui->ModelSetNumber( m_model, "radio_progress", m_pushedProgress );
    }
}
