#include "CoreGame/BandSession.h"
#include "CoreGame/GuitarChart.h"
#include "Components/TrackListMenuController.h"

#include "Midi/DrumMenuNav.h"
#include <optick.h>
#include "Config/GameSettings.h"
#include "Config/PlayerProfile.h"
#include <cstdio>
#include <Cores/UI/RmlUiCore.h>
#include <Engine/Engine.h>
#include <Engine/Input.h>
#include <Events/SceneEvents.h>
#include "CoreGame/TrackList.h"
#include "CoreGame/ChartAdvice.h"
#include "CoreGame/BeatGrid.h"
#include "CoreGame/GigSession.h"
#include "CoreGame/Progression.h"
#include "CoreGame/PracticeSession.h"
#include "Events/GameEvents.h"
#include "Global/TrackRadio.h"
#include "Hideout/Hideout.h"
#include "Core/CommandLine.h"
#include "UI/TrackRadioUtils.h"
#include "UI/MusicLinks.h"
#include <RmlUi/Core/Input.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <chrono>
#include <map>
#include <sstream>

namespace
{
    std::string Category( const TrackData& track, TrackListSort sort )
    {
        if( sort == TrackListSort::Year ) return std::to_string( track.m_year );
        const std::string& name = sort == TrackListSort::Artist ? track.m_artistName : track.m_trackName;
        if( sort == TrackListSort::None || name.empty() ) return "";
        return std::string( 1, static_cast<char>( std::toupper( static_cast<unsigned char>( name.front() ) ) ) );
    }


    std::string Lower( std::string inText )
    {
        for( char& c : inText ) c = static_cast<char>( std::tolower( static_cast<unsigned char>( c ) ) );
        return inText;
    }


    // Every word of the search must appear in the title, artist, album or genre (any case).
    bool MatchesSearch( const TrackData& track, const std::vector<std::string>& words )
    {
        if( words.empty() ) return true;
        const std::string haystack = Lower( track.m_trackName + "\n" + track.m_artistName + "\n" + track.m_albumName + "\n" + track.m_genre );
        for( const std::string& word : words )
            if( haystack.find( word ) == std::string::npos ) return false;
        return true;
    }


    // Dev builds: everything but Retail (and Profile, which is Retail with profilers). They get
    // the filter on the verification marks and are told a locked song still plays for them.
    bool IsDevBuild()
    {
#if USING( ME_RETAIL )
        return false;
#else
        return true;
#endif
    }


    // The list's rows, in dp, as Library.rcss sizes them (.song-library .track-slot): a row and
    // the gap under it, and a heading with its margin.
    constexpr float kRowDp = 80.f;
    constexpr float kHeadingDp = 52.f;
    // Rows kept ready above and below the view.
    constexpr int kOverscanRows = 4;
    // Cover sizes, texels on the longest side: a row's (and the details panel's first), and the
    // details panel's once the selection has settled.
    constexpr int kRowArtSize = 256;
    constexpr int kDetailArtSize = 512;
    // The charts of one song the details panel has chips for (the model's "versions" list).
    constexpr int kChartSlots = 4;


    const char* kIssueFilterNames[] = { "All", "Errors + warnings", "Errors", "Warnings", "Locked" };
}


namespace
{
    // The band's corner of the page (CoreGame/BandSession.h): the ROCK BAND button shows while a
    // guitar controller is plugged in, asks for its Start, and then says who has joined.
    void UpdateBandModel( RmlUiCore& inUi )
    {
        BandSession& band = BandSession::GetInstance();
        if( band.IsListening() )
        {
            band.KeepListening();
        }
        inUi.ModelSetNumber( "song_library", "band_guitar", band.GuitarConnected() || band.HasGuitarist() ? 1 : 0 );
        inUi.ModelSetNumber( "song_library", "band_state", band.SeatState() );
        inUi.ModelSetString( "song_library", "band_label", band.SeatLabel() );
        inUi.ModelSetString( "song_library", "band_difficulty", GuitarCharts::DifficultyName( band.Difficulty() ) );
    }


    // With a guitarist in the band, the details say whether the selected song has anything for
    // them. Asked again only when the song or the band changes (it reads the song's notes.mid).
    void UpdateGuitarDetail( RmlUiCore& inUi, int inTrackIndex )
    {
        static std::string shownFolder;
        static bool shownJoined = false;
        const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
        const bool joined = BandSession::GetInstance().HasGuitarist();
        std::string folder;
        if( inTrackIndex >= 0 && inTrackIndex < static_cast<int>( tracks.size() ) )
        {
            // The chart that will play: a generated one has no guitar part where the original does.
            const TrackData& track = TrackDatabase::GetInstance().PlayVersion( inTrackIndex );
            folder = track.GetDirectory().empty() ? track.m_trackSourcePath : track.GetDirectory();
        }
        if( folder == shownFolder && joined == shownJoined )
        {
            return;
        }
        shownFolder = folder;
        shownJoined = joined;
        inUi.ModelSetString( "song_library", "detail_guitar", !joined || folder.empty() ? "" : GuitarCharts::HasPart( folder ) ? "Guitar part: yes" : "No guitar part: drums only" );
    }
}


TrackListMenuController::TrackListMenuController()
    : Component( "TrackListMenuController" )
{
}


TrackListMenuController::~TrackListMenuController() = default;


Entity* TrackListMenuController::GetEntity() const
{
    return Parent ? Parent.Get() : nullptr;
}


void TrackListMenuController::ShowRoom()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui ) return;
    const bool room = m_hideout && m_hideout->IsReady();
    ui->ModelSetNumber( "song_library", "hideout", room ? 1 : 0 );
    ui->ModelSetNumber( "song_library", "hideout_tier", room ? PlayerProfile::GetInstance().HideoutTier : 0 );
}


void TrackListMenuController::Prepare( Hideout& inHideout )
{
    m_hideout = &inHideout;
    const auto started = std::chrono::steady_clock::now();
    if( !m_modelReady ) PopulateModel();
    // --library-search TEXT: the list searched for TEXT from the start (captures).
    static bool searched = false;
    if( !searched && CommandLine::Has( "--library-search" ) )
    {
        searched = true;
        m_search = CommandLine::GetString( "--library-search" );
        if( RmlUiCore* ui = GetEngine().RmlUi ) ui->ModelSetString( "song_library", "search", m_search );
        PopulateModel();
    }
    ShowRoom();
    // --library-row N: that row of the list hovered from the start (captures).
    const int row = CommandLine::GetInt( "--library-row", -1 );
    if( row >= 0 && !m_listed.empty() )
    {
        SelectTrack( m_listed[static_cast<size_t>( std::min<int>( row, static_cast<int>( m_listed.size() ) - 1 ) )] );
        m_previewTrack = -1;
        RevealRow( RowOf( m_selectedTrack ), false );
    }
    // Captures: --library-sort N sorts the list (0 default, 1 title, 2 artist, 3 year); --library-card
    // opens the selected song's card; --library-options PAGE opens LIST OPTIONS on that page (0 the
    // options, 1 sort, 2 filter, 3 jump to).
    static bool captureFlags = false;
    if( !captureFlags )
    {
        captureFlags = true;
        const int sort = CommandLine::GetInt( "--library-sort", -1 );
        if( sort >= 0 && sort <= 3 )
        {
            auto& database = TrackDatabase::GetInstance();
            database.SortTracks( static_cast<TrackListSort>( sort ), database.m_currentFilter );
            PopulateModel();
        }
        if( CommandLine::Has( "--library-card" ) )
        {
            OpenCard( m_selectedTrack );
        }
        const int page = CommandLine::GetInt( "--library-options", -1 );
        if( page >= 0 )
        {
            OpenOptions();
            SetOptionsPage( page );
        }
    }
    FillShelf();
    INFO_FMT( "[Library]", "%d songs listed in %.0f ms", static_cast<int>( m_listed.size() ),
        std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - started ).count() );
}


void TrackListMenuController::Open()
{
    OPTICK_EVENT( "TrackListMenuController::Open" );
    m_closeRequested = false;
    ShowRoom();
    if( RmlUiCore* ui = GetEngine().RmlUi ) ui->ModelSetNumber( "song_library", "open", 1 );
    // The list, on the song the page was left on.
    RevealRow( RowOf( m_selectedTrack ), false );
}


void TrackListMenuController::Close()
{
    m_previewTrack = -1;
    m_confirmRemove = -1;
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        ui->ModelSetNumber( "song_library", "open", 0 );
        ui->ModelSetNumber( "song_library", "detail_confirm_remove", 0 );
    }
    // It opens again on the list.
    CloseOptions();
    CloseCard();
}


bool TrackListMenuController::TakeStoreRequest()
{
    const bool requested = m_storeRequested;
    m_storeRequested = false;
    return requested;
}


bool TrackListMenuController::TakeCloseRequest()
{
    const bool requested = m_closeRequested;
    m_closeRequested = false;
    return requested;
}


void TrackListMenuController::UpdateFormats()
{
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    m_formats.assign( tracks.size(), RecordFormat::None );
    std::map<std::string, RecordFormat> owned;
    for( const RecordEntry& entry : Progression::GetInstance().Collection( PlayerProfile::GetInstance(), tracks ) )
    {
        owned[entry.Key] = entry.Format;
    }
    for( size_t i = 0; i < tracks.size(); ++i )
    {
        const auto found = owned.find( TrackDatabase::FavoriteKey( tracks[i] ) );
        if( found != owned.end() )
        {
            m_formats[i] = found->second;
        }
    }
}


void TrackListMenuController::FillShelf()
{
    if( !m_hideout || !m_hideout->IsReady() )
    {
        return;
    }
    std::vector<Hideout::ShelfRecord> records;
    records.reserve( m_listed.size() );
    for( const int track : m_listed )
    {
        Hideout::ShelfRecord record;
        record.Track = track;
        record.Format = track >= 0 && track < static_cast<int>( m_formats.size() ) ? m_formats[static_cast<size_t>( track )] : RecordFormat::None;
        records.push_back( record );
    }
    m_hideout->SetShelf( std::move( records ), m_selectedTrack );
}


void TrackListMenuController::PopulateModel()
{
    OPTICK_EVENT( "TrackListMenuController::PopulateModel" );
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui ) return;
    const int selectedBefore = m_selectedTrack;
    auto& database = TrackDatabase::GetInstance();
    auto& tracks = database.m_trackList.m_tracks;
    const auto& sorted = database.SortTracks( database.m_currentSort, database.m_currentFilter );
    // The search box and the favorites toggle narrow the sorted, filtered list further.
    std::vector<std::string> words;
    {
        std::istringstream stream( Lower( m_search ) );
        for( std::string word; stream >> word; ) words.push_back( word );
    }
    if( m_verification.size() != tracks.size() ) VerifyTracks();
    if( m_formats.size() != tracks.size() ) UpdateFormats();
    int errorCount = 0;
    int warningCount = 0;
    for( const TrackVerification& verification : m_verification )
    {
        errorCount += verification.Worst() == static_cast<int>( TrackIssue::Level::Error ) ? 1 : 0;
        warningCount += verification.Worst() == static_cast<int>( TrackIssue::Level::Warning ) ? 1 : 0;
    }
    std::vector<unsigned int> indices;
    indices.reserve( sorted.size() );
    unsigned int favoriteCount = 0;
    for( const TrackData& track : tracks ) favoriteCount += database.IsFavorite( track ) ? 1 : 0;
    for( unsigned int index : sorted )
    {
        if( m_favoritesOnly && !database.IsFavorite( tracks[index] ) ) continue;
        if( !MatchesSearch( tracks[index], words ) ) continue;
        const int worst = m_verification[index].Worst();
        if( m_issueFilter == 1 && worst < static_cast<int>( TrackIssue::Level::Warning ) ) continue;
        if( m_issueFilter == 2 && worst != static_cast<int>( TrackIssue::Level::Error ) ) continue;
        if( m_issueFilter == 3 && worst != static_cast<int>( TrackIssue::Level::Warning ) ) continue;
        if( m_issueFilter == 4 && m_locks[index].State != 1 ) continue;
        indices.push_back( index );
    }
    ui->ModelEnsure( "song_library" );
    for( const char* event : { "play", "play_drums", "preview", "select", "sort", "filter", "toggle_filters", "back", "stats", "favorite", "favorites_only", "clear_search", "edit", "remove", "remove_confirm", "remove_cancel", "listen", "issue_filter", "perfect", "band_guitar", "band_difficulty", "practise", "download_songs", "refresh_songs", "chart_pref", "play_version", "default_version", "open_card", "close_card", "open_options", "close_options", "options_go", "options_back", "jump", "list_key" } )
        ui->ModelRegisterEvent( "song_library", event );
    if( !m_modelReady )
    {
        ui->ModelSetNumber( "song_library", "selected", -1 );
        // The kit's lists: the card, LIST OPTIONS and its pages, where each lands when it opens,
        // the list's jumps (the scroll-view's scroll-to) and JUMP TO's headings.
        ui->ModelSetNumber( "song_library", "card_open", 0 );
        ui->ModelSetNumber( "song_library", "card_land", 0 );
        ui->ModelSetNumber( "song_library", "options_open", 0 );
        ui->ModelSetNumber( "song_library", "options_page", 0 );
        ui->ModelSetNumber( "song_library", "options_land", 0 );
        ui->ModelSetNumber( "song_library", "list_scroll_to", -1 );
        ui->ModelSetNumber( "song_library", "heading_count", 0 );
        ui->ModelSetString( "song_library", "heading_name", "" );
        ui->ModelSetListCount( "song_library", "headings", 0 );
        UpdateBandModel( *ui );
        ui->ModelSetString( "song_library", "detail_guitar", "" );
        // Where the list is scrolled to and how tall it is (its <scroll-view> writes them, in dp).
        ui->ModelSetNumber( "song_library", "list_top", 0 );
        ui->ModelSetNumber( "song_library", "list_height", 0 );
        ui->ModelSetString( "song_library", "list_total", "0dp" );
        ui->ModelSetString( "song_library", "detail_art_hi", "" );
        // Every value the document binds exists before it loads, so it never reloads for one.
        for( const char* key : { "detail_title", "detail_artist", "detail_album", "detail_genre", "detail_art" } )
        {
            ui->ModelSetString( "song_library", key, "" );
        }
        ui->ModelSetNumber( "song_library", "detail_year", 0 );
        ui->ModelSetNumber( "song_library", "detail_notes", 0 );
        ui->ModelSetNumber( "song_library", "detail_drum_start", 0 );
        ui->ModelSetNumber( "song_library", "detail_favorite", 0 );
        ui->ModelSetString( "song_library", "search", m_search );
        ui->ModelSetListCount( "song_library", "advice", 0 );
        ui->ModelSetString( "song_library", "detail_badge", "" );
        ui->ModelSetString( "song_library", "detail_best", "" );
        ui->ModelSetNumber( "song_library", "detail_ds_ready", 0 );
        ui->ModelSetNumber( "song_library", "detail_confirm_remove", 0 );
        ui->ModelSetString( "song_library", "refresh_note", "" );
        ui->ModelSetListCount( "song_library", "issues", 0 );
        ui->ModelSetNumber( "song_library", "detail_verify", -1 );
        ui->ModelSetNumber( "song_library", "detail_lock", 0 );
        ui->ModelSetString( "song_library", "detail_lock_text", "" );
        ui->ModelSetNumber( "song_library", "detail_next_up", 0 );
        ui->ModelSetString( "song_library", "detail_record", "" );
        ui->ModelSetString( "song_library", "detail_charts", "" );
        ui->ModelSetString( "song_library", "detail_chart_playing", "" );
        ui->ModelSetListCount( "song_library", "versions", kChartSlots );
        for( int slot = 0; slot < kChartSlots; ++slot )
        {
            ui->ModelSetItemNumber( "song_library", "versions", slot, "slot", slot );
            ui->ModelSetItemString( "song_library", "versions", slot, "label", "" );
            ui->ModelSetItemNumber( "song_library", "versions", slot, "shown", 0 );
            ui->ModelSetItemNumber( "song_library", "versions", slot, "is_default", 0 );
        }
        ui->ModelSetNumber( "song_library", "chart_pref", 0 );
        ui->ModelSetString( "song_library", "chart_pref_name", "" );
        ui->ModelSetNumber( "song_library", "any_versions", 0 );
        ui->ModelSetNumber( "song_library", "hideout", 0 );
        ui->ModelSetNumber( "song_library", "hideout_tier", 0 );
        ui->ModelSetNumber( "song_library", "open", 0 );
        ui->ModelSetNumber( "song_library", "dev", IsDevBuild() ? 1 : 0 );
        // The Track Editor lives in the editor: its button and F4 only show there.
#if USING( ME_EDITOR )
        ui->ModelSetNumber( "song_library", "tools", 1 );
#else
        ui->ModelSetNumber( "song_library", "tools", 0 );
#endif
    }
    ui->ModelSetNumber( "song_library", "favorites_only", m_favoritesOnly );
    ui->ModelSetNumber( "song_library", "favorite_count", favoriteCount );
    // The chart preference only means something once a song has more than one chart.
    const bool anyVersions = std::any_of( tracks.begin(), tracks.end(), []( const TrackData& inTrack ) { return inTrack.ChartCount() > 1; } );
    ui->ModelSetNumber( "song_library", "any_versions", anyVersions ? 1 : 0 );
    ui->ModelSetNumber( "song_library", "chart_pref", GameSettings::GetInstance().ChartPreference );
    ui->ModelSetString( "song_library", "chart_pref_name", GameSettings::ChartPreferenceName( GameSettings::GetInstance().ChartPreference ) );
    ui->ModelSetNumber( "song_library", "issue_filter", m_issueFilter );
    ui->ModelSetString( "song_library", "issue_filter_name", kIssueFilterNames[m_issueFilter] );
    ui->ModelSetNumber( "song_library", "error_count", errorCount );
    ui->ModelSetNumber( "song_library", "warning_count", warningCount );
    ui->ModelSetNumber( "song_library", "sort", static_cast<int>( database.m_currentSort ) );
    ui->ModelSetNumber( "song_library", "filter", static_cast<int>( database.m_currentFilter ) );
    const char* sortNames[] = { "Default", "Title", "Artist", "Year" };
    ui->ModelSetString( "song_library", "sort_name", sortNames[static_cast<int>( database.m_currentSort )] );
    ui->ModelSetString( "song_library", "filter_name", database.m_currentFilter == TrackListFilter::None ? "All songs" : database.GetFilterName( database.m_currentFilter ) );
    const int count = static_cast<int>( std::min<size_t>( indices.size(), 4096 ) );
    // Where the selected song was, so the list can follow it if this moves it.
    const int oldRow = RowOf( m_selectedTrack );
    const float oldTop = oldRow >= 0 ? m_rows[static_cast<size_t>( oldRow )].Top : -1.f;
    m_listed.assign( indices.begin(), indices.begin() + count );
    ui->ModelSetNumber( "song_library", "track_count", count );
    LayOutRows();
    UpdateHeadings();
    UpdateWindow();
    int filterRow = 0;
    ui->ModelSetListCount( "song_library", "filters", 0 );
    for( int i = 0; i < static_cast<int>( TrackListFilter::Count ); ++i )
    {
        const unsigned int matches = i == 0 ? static_cast<unsigned int>( tracks.size() ) : database.m_filterMatches[i];
        if( i != 0 && matches == 0 ) continue;
        ui->ModelSetItemNumber( "song_library", "filters", filterRow, "index", i );
        ui->ModelSetItemString( "song_library", "filters", filterRow, "name", i == 0 ? "All songs" : database.GetFilterName( static_cast<TrackListFilter>( i ) ) );
        ui->ModelSetItemNumber( "song_library", "filters", filterRow++, "count", matches );
    }
    if( count == 0 )
    {
        m_selectedTrack = -1;
        m_previewTrack = -1;
        ui->ModelSetNumber( "song_library", "selected", -1 );
    }
    else if( std::find( indices.begin(), indices.end(), m_selectedTrack ) == indices.end() )
    {
        SelectTrack( static_cast<int>( indices.front() ) );
        m_previewTrack = -1;
    }
    else
    {
        ShowVerification( m_selectedTrack );
    }
    if( m_selectedTrack >= 0 && m_selectedTrack < static_cast<int>( tracks.size() ) )
        ui->ModelSetNumber( "song_library", "detail_favorite", database.IsFavorite( tracks[m_selectedTrack] ) );
    // A selected song that moved (a new sort, a filter, the search) is brought into view, and the
    // list's focus with it: its slot may now hold another song.
    const int newRow = RowOf( m_selectedTrack );
    if( m_modelReady && newRow >= 0 && ( newRow != oldRow || m_rows[static_cast<size_t>( newRow )].Top != oldTop ) )
    {
        RevealRow( newRow, false );
    }
    ShowCurrentHeading();
    // The card's song left the list (a filter, Favorites only, a removal): the card would show
    // and play another song, so it closes.
    if( m_cardOpen && m_selectedTrack != selectedBefore ) CloseCard();
    FillShelf();
    m_modelReady = true;
}


void TrackListMenuController::SelectTrack( int inTrackIndex )
{
    OPTICK_EVENT( "TrackListMenuController::SelectTrack" );
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    if( inTrackIndex < 0 || inTrackIndex >= static_cast<int>( tracks.size() ) || inTrackIndex == m_selectedTrack ) return;
    m_selectedTrack = inTrackIndex;
    m_confirmRemove = -1;
    m_previewTrack = inTrackIndex;
    m_previewDelay = 0.25f;
    const TrackData& track = tracks[inTrackIndex];
    RmlUiCore* ui = GetEngine().RmlUi;
    ui->ModelSetNumber( "song_library", "selected", inTrackIndex );
    ui->ModelSetString( "song_library", "detail_title", track.m_trackName );
    ui->ModelSetString( "song_library", "detail_artist", track.m_artistName );
    ui->ModelSetString( "song_library", "detail_album", track.m_albumName );
    ui->ModelSetString( "song_library", "detail_genre", track.m_genre );
    // The row's own small cover at once (it is loaded already); the sharper one once settled.
    ui->ModelSetString( "song_library", "detail_art", TrackRadioUtils::ArtSource( track, kRowArtSize ) );
    ui->ModelSetString( "song_library", "detail_art_hi", "" );
    ui->ModelSetNumber( "song_library", "detail_year", track.m_year );
    ui->ModelSetNumber( "song_library", "detail_favorite", TrackDatabase::GetInstance().IsFavorite( track ) );
    ui->ModelSetString( "song_library", "detail_badge", TrackDatabase::SourceBadge( TrackDatabase::FilterForSource( track.m_dlcSource ) ) );
    ui->ModelSetNumber( "song_library", "detail_ds_ready", track.m_adviceKnown && track.m_authored );
    ui->ModelSetNumber( "song_library", "detail_confirm_remove", 0 );
    // Its charts, the one that will play and the player's record of it (PlayerProfile).
    ShowCharts( inTrackIndex );
    // What it is on the shelf (the record collection).
    const RecordFormat format = inTrackIndex < static_cast<int>( m_formats.size() ) ? m_formats[static_cast<size_t>( inTrackIndex )] : RecordFormat::None;
    const char* kRecordLines[] = { "Not in your collection yet", "On tape", "On vinyl", "Gold pressing" };
    ui->ModelSetString( "song_library", "detail_record", kRecordLines[static_cast<int>( format )] );
    if( m_hideout && m_hideout->IsReady() ) m_hideout->SelectRecord( inTrackIndex );
    ShowVerification( inTrackIndex );
    // What the chart recommends is read from its notes once the selection has settled (Update).
    ui->ModelSetListCount( "song_library", "advice", 0 );
    m_adviceTrack = inTrackIndex;
    m_adviceDelay = 0.25f;
    ShowCurrentHeading();
}


void TrackListMenuController::ShowCharts( int inTrackIndex )
{
    auto& database = TrackDatabase::GetInstance();
    const auto& tracks = database.m_trackList.m_tracks;
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui || inTrackIndex < 0 || inTrackIndex >= static_cast<int>( tracks.size() ) )
    {
        return;
    }
    const TrackData& track = tracks[static_cast<size_t>( inTrackIndex )];
    const TrackData& playing = database.PlayVersion( inTrackIndex );
    const bool several = track.ChartCount() > 1;
    // What the song plays when the player has no preference: the chart "Make default" would leave alone.
    const std::string songDefault = TrackDatabase::EffectiveVersion( track, std::string(), std::string() );
    std::string charts;
    for( int slot = 0; slot < kChartSlots; ++slot )
    {
        const TrackData* chart = several && slot < track.ChartCount() ? &track.Chart( slot ) : nullptr;
        ui->ModelSetItemNumber( "song_library", "versions", slot, "slot", slot );
        ui->ModelSetItemString( "song_library", "versions", slot, "label", chart ? TrackDatabase::ChartKindLabel( chart->m_chartKind ) : std::string() );
        ui->ModelSetItemNumber( "song_library", "versions", slot, "shown", chart ? 1 : 0 );
        ui->ModelSetItemNumber( "song_library", "versions", slot, "is_default", chart && songDefault == chart->VersionId() ? 1 : 0 );
        if( chart )
        {
            charts += ( charts.empty() ? "" : " / " ) + TrackDatabase::ChartLabel( *chart );
        }
    }
    ui->ModelSetString( "song_library", "detail_charts", several ? "Charts: " + charts : std::string() );
    ui->ModelSetString( "song_library", "detail_chart_playing", several ? "Plays: " + TrackDatabase::ChartLabel( playing ) : std::string() );
    ui->ModelSetNumber( "song_library", "detail_notes", playing.m_noteCount );
    if( m_cardOpen )
    {
        // Read the selected version only on opening the card or changing charts, never while scrolling.
        TrackData chart = playing;
        if( chart.m_noteData.empty() )
        {
            chart.LoadNoteData();
        }
        ui->ModelSetNumber( "song_library", "detail_drum_start", BeatGrid::DrumStart( chart ) > 0.0 );
    }
    // The player's best: the song's, or with several charts the one that will play's own.
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const std::string key = TrackDatabase::FavoriteKey( track );
    const PlayerProfile::ChartRecord* record = several ? profile.FindSongVersion( key, playing.VersionId() ) : profile.FindSong( key );
    std::string best;
    if( record )
    {
        char text[112];
        std::snprintf( text, sizeof( text ), "Your best: %d, %.1f%%%s (played %d time%s)", record->BestScore, record->BestAccuracy, record->FullCombo ? ", full combo" : "", record->Plays, record->Plays == 1 ? "" : "s" );
        best = text;
    }
    ui->ModelSetString( "song_library", "detail_best", best );
    UpdateGuitarDetail( *ui, inTrackIndex );
}


void TrackListMenuController::CycleChartPreference()
{
    GameSettings& settings = GameSettings::GetInstance();
    settings.ChartPreference = ( settings.ChartPreference + 1 ) % GameSettings::kChartPreferences;
    settings.Save();
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        ui->ModelSetNumber( "song_library", "chart_pref", settings.ChartPreference );
        ui->ModelSetString( "song_library", "chart_pref_name", GameSettings::ChartPreferenceName( settings.ChartPreference ) );
    }
    ShowCharts( m_selectedTrack );
}


bool TrackListMenuController::PlayChartSlot( int inSlot )
{
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    if( m_selectedTrack < 0 || m_selectedTrack >= static_cast<int>( tracks.size() ) || inSlot < 0 || inSlot >= tracks[static_cast<size_t>( m_selectedTrack )].ChartCount() )
    {
        return false;
    }
    const TrackData& chart = tracks[static_cast<size_t>( m_selectedTrack )].Chart( inSlot );
    INFO_FMT( "[Library]", "dev: playing %s, chart '%s'", chart.m_trackName.c_str(), chart.VersionId() );
    // A test play of one chart: as a gig's launch, so a campaign song not beaten yet starts too.
    return TrackRadioUtils::LaunchTrack( m_selectedTrack, TrackLaunch::Gig, chart.VersionId() );
}


void TrackListMenuController::MakeDefaultChart( int inSlot )
{
    auto& database = TrackDatabase::GetInstance();
    const auto& tracks = database.m_trackList.m_tracks;
    if( m_selectedTrack < 0 || m_selectedTrack >= static_cast<int>( tracks.size() ) || inSlot < 0 || inSlot >= tracks[static_cast<size_t>( m_selectedTrack )].ChartCount() )
    {
        return;
    }
    const std::string version = tracks[static_cast<size_t>( m_selectedTrack )].Chart( inSlot ).VersionId();
    if( database.SetDefaultVersion( m_selectedTrack, version ) )
    {
        INFO_FMT( "[Library]", "dev: %s plays its '%s' chart by default", tracks[static_cast<size_t>( m_selectedTrack )].m_trackName.c_str(), version.c_str() );
    }
    ShowCharts( m_selectedTrack );
}


void TrackListMenuController::MarkPerfect( int inTrackIndex )
{
    // Dev builds: the song's record as a perfect run would leave it (100%, a full combo, one more
    // play; no score, so a real best score stands), and a campaign song beaten, so its record
    // shows on the shelf as a gold pressing without playing it.
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    if( inTrackIndex < 0 || inTrackIndex >= static_cast<int>( tracks.size() ) )
    {
        return;
    }
    const TrackData& track = tracks[static_cast<size_t>( inTrackIndex )];
    PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    PlayerProfile::SongResult result;
    result.Accuracy = 100.0;
    result.MaxCombo = track.m_noteCount;
    result.TotalNotes = track.m_noteCount;
    profile.RecordSong( TrackDatabase::FavoriteKey( track ), result );
    const ProgressionCampaignSong place = progression.CampaignSong( track, profile );
    if( place.InCampaign() && place.Song >= 0 )
    {
        PlayerProfile::StoryRecord& story = profile.Story[place.Set->Id];
        story.SetBeaten( place.Song );
        if( story.Banked.size() <= static_cast<size_t>( place.Song ) )
        {
            story.Banked.resize( static_cast<size_t>( place.Song ) + 1, -1.0 );
        }
        story.Banked[static_cast<size_t>( place.Song )] = 100.0;
    }
    progression.Evaluate( profile );
    profile.Save();
    INFO_FMT( "[Library]", "dev: %s marked perfect", track.m_trackName.c_str() );
    // The shelf's formats and the campaign's locks (VerifyTracks) are worked out again, and the
    // details read again (SelectTrack leaves the track it already has alone).
    m_formats.clear();
    m_verification.clear();
    PopulateModel();
    m_selectedTrack = -1;
    SelectTrack( inTrackIndex );
}


void TrackListMenuController::RefreshSongs( RmlUiCore& inUi )
{
    // Songs copied into Assets/DLC (or deleted from it) while the game runs. A read in flight is
    // of a track index that may move.
    m_previewTrack = -1;
    m_adviceTrack = -1;
    CollectAdvice( true );
    const TrackDatabase::RescanResult result = TrackDatabase::GetInstance().Rescan();
    if( result.Removed > 0 )
    {
        // Indices after a dropped song moved: select whatever is first, as a removal does, and
        // the card (it held an index) closes.
        m_selectedTrack = -1;
        CloseCard();
        m_confirmRemove = -1;
        inUi.ModelSetNumber( "song_library", "detail_confirm_remove", 0 );
    }
    m_verification.clear();
    m_formats.clear();
    PopulateModel();

    std::string note;
    if( result.Added > 0 ) note = std::to_string( result.Added ) + " new";
    if( result.Removed > 0 ) note += ( note.empty() ? "" : ", " ) + std::to_string( result.Removed ) + " gone";
    if( result.Updated > 0 )
    {
        // Songs whose chart versions came or went: the selected one's details may be among them.
        note += ( note.empty() ? "" : ", " ) + std::to_string( result.Updated ) + " with new charts";
        ShowCharts( m_selectedTrack );
    }
    inUi.ModelSetString( "song_library", "refresh_note", note.empty() ? "no new songs" : note );
}


void TrackListMenuController::LayOutRows()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    const auto& database = TrackDatabase::GetInstance();
    const auto& tracks = database.m_trackList.m_tracks;
    m_rows.clear();
    m_rows.reserve( m_listed.size() );
    float top = 0.f;
    std::string previousCategory;
    for( const int index : m_listed )
    {
        ListedRow row;
        row.Track = index;
        row.Top = top;
        const std::string category = Category( tracks[static_cast<size_t>( index )], database.m_currentSort );
        if( category != previousCategory )
        {
            row.Category = category;
            top += kHeadingDp;
        }
        previousCategory = category;
        top += kRowDp;
        m_rows.push_back( std::move( row ) );
    }
    char total[32];
    std::snprintf( total, sizeof( total ), "%.0fdp", top );
    ui->ModelSetString( "song_library", "list_total", total );
    // Every slot is bound again: the list may hold anything at any place now.
    for( int slot = 0; slot < static_cast<int>( m_slotRows.size() ); ++slot )
    {
        BindSlot( slot, -1 );
    }
}


void TrackListMenuController::BindSlot( int inSlot, int inRow )
{
    OPTICK_EVENT( "TrackListMenuController::BindSlot" );
    RmlUiCore* ui = GetEngine().RmlUi;
    m_slotRows[static_cast<size_t>( inSlot )] = inRow;
    if( inRow < 0 )
    {
        ui->ModelSetItemNumber( "song_library", "tracks", inSlot, "index", -1 );
        return;
    }
    auto& database = TrackDatabase::GetInstance();
    const ListedRow& row = m_rows[static_cast<size_t>( inRow )];
    const int index = row.Track;
    const TrackData& track = database.m_trackList.m_tracks[static_cast<size_t>( index )];
    char top[32];
    std::snprintf( top, sizeof( top ), "%.0fdp", row.Top );
    ui->ModelSetItemString( "song_library", "tracks", inSlot, "top", top );
    ui->ModelSetItemString( "song_library", "tracks", inSlot, "category", row.Category );
    ui->ModelSetItemNumber( "song_library", "tracks", inSlot, "index", index );
    ui->ModelSetItemString( "song_library", "tracks", inSlot, "title", track.m_trackName );
    ui->ModelSetItemString( "song_library", "tracks", inSlot, "artist", track.m_artistName );
    ui->ModelSetItemString( "song_library", "tracks", inSlot, "art", TrackRadioUtils::ArtSource( track, kRowArtSize ) );
    ui->ModelSetItemNumber( "song_library", "tracks", inSlot, "year", track.m_year );
    ui->ModelSetItemNumber( "song_library", "tracks", inSlot, "notes", track.m_noteCount );
    ui->ModelSetItemNumber( "song_library", "tracks", inSlot, "charts", track.ChartCount() );
    ui->ModelSetItemNumber( "song_library", "tracks", inSlot, "favorite", database.IsFavorite( track ) );
    ui->ModelSetItemString( "song_library", "tracks", inSlot, "badge", TrackDatabase::SourceBadge( TrackDatabase::FilterForSource( track.m_dlcSource ) ) );
    // The verification marks: the row's colour is its worst issue, the badges count each level.
    const TrackVerification& verification = m_verification[static_cast<size_t>( index )];
    ui->ModelSetItemNumber( "song_library", "tracks", inSlot, "verify", verification.Worst() );
    ui->ModelSetItemNumber( "song_library", "tracks", inSlot, "errors", verification.Count( TrackIssue::Level::Error ) );
    ui->ModelSetItemNumber( "song_library", "tracks", inSlot, "warnings", verification.Count( TrackIssue::Level::Warning ) );
    ui->ModelSetItemNumber( "song_library", "tracks", inSlot, "notes_count", verification.Count( TrackIssue::Level::Note ) );
    ui->ModelSetItemNumber( "song_library", "tracks", inSlot, "lock", m_locks[static_cast<size_t>( index )].State );
    ui->ModelSetItemString( "song_library", "tracks", inSlot, "lock_line", m_locks[static_cast<size_t>( index )].Line );
}


void TrackListMenuController::UpdateWindow()
{
    OPTICK_EVENT( "TrackListMenuController::UpdateWindow" );
    RmlUiCore* ui = GetEngine().RmlUi;
    // Until the page has been laid out its height isn't known: a tall screen's worth.
    // A reveal on its way: the rows around where the view is going (the scroll offset catches up
    // an update or two later).
    const double viewTop = m_anchorTop >= 0.f ? static_cast<double>( m_anchorTop ) : std::max( ui->ModelGetNumber( "song_library", "list_top" ), 0.0 );
    double viewHeight = ui->ModelGetNumber( "song_library", "list_height" );
    if( viewHeight <= 0.0 )
    {
        viewHeight = 1200.0;
    }
    // Enough slots for the view and kOverscanRows either side (the scroll offset read here is
    // a frame old). The pool only grows, so a resize never rebuilds the rows twice.
    const int wanted = std::clamp( static_cast<int>( std::ceil( viewHeight / kRowDp ) ) + 2 * kOverscanRows + 1, 12, 96 );
    if( wanted > static_cast<int>( m_slotRows.size() ) )
    {
        ui->ModelSetListCount( "song_library", "tracks", wanted );
        m_slotRows.assign( static_cast<size_t>( wanted ), -1 );
        for( int slot = 0; slot < wanted; ++slot )
        {
            BindSlot( slot, -1 );
        }
    }
    const int pool = static_cast<int>( m_slotRows.size() );
    const int count = static_cast<int>( m_rows.size() );
    if( count == 0 )
    {
        return;
    }
    // The first row whose end is past the top of the view, then back by the overscan.
    const auto past = std::upper_bound( m_rows.begin(), m_rows.end(), static_cast<float>( viewTop ), []( float inTop, const ListedRow& inRow ) { return inTop < inRow.Top; } );
    int first = std::max( static_cast<int>( past - m_rows.begin() ) - 1 - kOverscanRows, 0 );
    first = std::min( first, std::max( count - pool, 0 ) );
    const int last = std::min( first + pool, count ) - 1;
    for( int row = first; row <= last; ++row )
    {
        const int slot = row % pool;
        if( m_slotRows[static_cast<size_t>( slot )] != row )
        {
            BindSlot( slot, row );
        }
    }
}


void TrackListMenuController::ShowDetailArt( int inTrackIndex )
{
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui || inTrackIndex != m_selectedTrack || inTrackIndex < 0 || inTrackIndex >= static_cast<int>( tracks.size() ) ) return;
    const std::string sharp = TrackRadioUtils::ArtSource( tracks[static_cast<size_t>( inTrackIndex )], kDetailArtSize );
    // A cover the engine can't scale has only the one image.
    ui->ModelSetString( "song_library", "detail_art_hi", sharp.find( "#image-" ) != std::string::npos ? sharp : std::string() );
}


void TrackListMenuController::VerifyTracks()
{
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    m_verification.clear();
    m_verification.reserve( tracks.size() );
    for( const TrackData& track : tracks ) m_verification.push_back( TrackVerify::Check( track ) );
    // The campaign's songs (every chart of one, its stand-in too): one not beaten yet is radio
    // only until the campaign beats it (Progression::SongPlayable; LaunchTrack refuses it).
    const Progression& progression = Progression::GetInstance();
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const std::vector<ProgressionCampaignSong> places = progression.CampaignSongs( tracks, profile );
    m_locks.assign( tracks.size(), Lock() );
    for( size_t i = 0; i < tracks.size(); ++i )
    {
        const ProgressionCampaignSong& place = places[i];
        if( !place.InCampaign() ) continue;
        Lock& lock = m_locks[i];
        const std::string where = place.Set->Name + ", song " + std::to_string( place.Song + 1 );
        const bool credits = GigSession::IsCreditsSong( *place.Set, place.Song );
        if( progression.SongPlayable( place ) )
        {
            lock.State = 2;
            const char* completed = credits ? " (credits complete)" : " (beaten)";
            lock.Text = "Campaign: " + where + ( place.Beaten ? completed : " (open by --unlock-all)" );
            continue;
        }
        lock.State = 1;
        lock.Line = TrackRadioUtils::LockedLine( place );
        lock.NextUp = progression.CampaignNextUp( place, profile );
        lock.Text = lock.Line;
        if( credits )
        {
            lock.Text += " The credits roll at the end of " + place.Set->Name + ".";
        }
        else if( lock.NextUp )
        {
            lock.Text += " It is your next song in the campaign: practise it here, or play it at the gig.";
        }
        else if( !progression.StoryOpen( *place.Set, profile ) )
        {
            const std::string need = progression.Describe( place.Set->Requires, profile );
            lock.Text += need.empty() ? std::string( " Its set isn't booked yet." ) : " Its set is booked after: " + need + ".";
        }
        else
        {
            lock.Text += " Beat the set's songs before it first.";
        }
    }
}


void TrackListMenuController::ShowVerification( int inTrackIndex )
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui || inTrackIndex < 0 || inTrackIndex >= static_cast<int>( m_verification.size() ) ) return;
    const TrackVerification& verification = m_verification[inTrackIndex];
    ui->ModelSetNumber( "song_library", "detail_verify", verification.Worst() );
    ui->ModelSetListCount( "song_library", "issues", static_cast<int>( verification.m_issues.size() ) );
    for( int i = 0; i < static_cast<int>( verification.m_issues.size() ); ++i )
    {
        ui->ModelSetItemNumber( "song_library", "issues", i, "level", static_cast<int>( verification.m_issues[i].m_level ) );
        ui->ModelSetItemString( "song_library", "issues", i, "text", verification.m_issues[i].m_text );
    }
    ui->ModelSetNumber( "song_library", "detail_lock", m_locks[inTrackIndex].State );
    ui->ModelSetString( "song_library", "detail_lock_text", m_locks[inTrackIndex].Text );
    ui->ModelSetNumber( "song_library", "detail_next_up", m_locks[inTrackIndex].NextUp ? 1 : 0 );
}


void TrackListMenuController::ShowAdvice( int inTrackIndex )
{
    OPTICK_EVENT( "TrackListMenuController::ShowAdvice" );
    auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui || inTrackIndex != m_selectedTrack || inTrackIndex < 0 || inTrackIndex >= static_cast<int>( tracks.size() ) ) return;
    TrackData& track = tracks[inTrackIndex];
    if( !track.m_adviceKnown && track.m_noteData.empty() )
    {
        // Its chart has to be read first: on a worker, into a copy (the library keeps charts
        // unloaded). One at a time; a song pointed at meanwhile is asked for when this one is in.
        if( !m_adviceJob.valid() )
        {
            m_adviceJobTrack = inTrackIndex;
            m_adviceJob = std::async( std::launch::async, [chart = track]() mutable {
                AdviceResult result;
                chart.LoadNoteData();
                result.Advice = ChartAdvice::Build( chart );
                result.Authored = chart.m_authored;
                return result;
            } );
        }
        return;
    }
    const std::vector<std::string>& advice = ChartAdvice::For( track );
    ui->ModelSetListCount( "song_library", "advice", static_cast<int>( advice.size() ) );
    for( int i = 0; i < static_cast<int>( advice.size() ); ++i )
        ui->ModelSetItemString( "song_library", "advice", i, "text", advice[i] );
    ui->ModelSetNumber( "song_library", "detail_ds_ready", tracks[inTrackIndex].m_authored );
}


void TrackListMenuController::CollectAdvice( bool inWait )
{
    if( !m_adviceJob.valid() || ( !inWait && m_adviceJob.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready ) )
    {
        return;
    }
    AdviceResult result = m_adviceJob.get();
    auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    const int read = m_adviceJobTrack;
    m_adviceJobTrack = -1;
    if( read >= 0 && read < static_cast<int>( tracks.size() ) && !tracks[read].m_adviceKnown )
    {
        tracks[read].m_advice = std::move( result.Advice );
        tracks[read].m_authored = result.Authored;
        tracks[read].m_adviceKnown = true;
    }
    // The selected song's, now it is known, or its own read if the player moved on meanwhile.
    if( !inWait && m_adviceTrack < 0 )
    {
        ShowAdvice( m_selectedTrack );
    }
}


void TrackListMenuController::PreviewTrack( int inTrackIndex )
{
    OPTICK_EVENT( "TrackListMenuController::PreviewTrack" );
    auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    if( inTrackIndex < 0 || inTrackIndex >= static_cast<int>( tracks.size() ) ) return;
    RadioArgs args;
    args.CurrentTrack = &tracks[inTrackIndex];
    args.CurrentTrackIndex = inTrackIndex;
    args.UsePreviewMarker = true;
    TrackRadio::GetInstance().Play( args );
}


bool TrackListMenuController::PlayTrack( int inTrackIndex, bool inStartAtDrums )
{
    // A locked song (a campaign song not beaten yet) only plays on the radio: a click on its row
    // plays it there instead.
    if( TrackRadioUtils::LaunchTrack( inTrackIndex, TrackLaunch::Library, {}, inStartAtDrums ) )
    {
        return true;
    }
    m_previewTrack = -1;
    PreviewTrack( inTrackIndex );
    return false;
}


void TrackListMenuController::PractiseTrack( int inTrackIndex )
{
    // Any song the library plays, and the campaign's next one before it is beaten
    // (TrackRadioUtils::CanPractise). Never recorded (PracticeSession); the practice panel opens
    // before the first pass, for the speed and the loop.
    PracticeRequest request;
    request.TrackIndex = inTrackIndex;
    TrackRadioUtils::LaunchPractice( request );
}


void TrackListMenuController::EditTrack( int inTrackIndex )
{
    // Opens the song in the Track Editor (editor builds; nothing listens elsewhere).
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    if( inTrackIndex < 0 || inTrackIndex >= static_cast<int>( tracks.size() ) ) return;
    EditTrackEvent edit;
    edit.FileName = tracks[inTrackIndex].m_trackName;
    edit.Fire();
}


void TrackListMenuController::ToggleFavorite( int inTrackIndex )
{
    auto& database = TrackDatabase::GetInstance();
    const auto& tracks = database.m_trackList.m_tracks;
    if( inTrackIndex < 0 || inTrackIndex >= static_cast<int>( tracks.size() ) ) return;
    database.SetFavorite( tracks[inTrackIndex], !database.IsFavorite( tracks[inTrackIndex] ) );
    PopulateModel();
}


void TrackListMenuController::Update( float inDeltaTime )
{
    OPTICK_EVENT( "TrackListMenuController::Update" );
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui || !m_modelReady ) return;
    if( m_hideout && m_hideout->IsReady() ) m_hideout->UpdateLibrary( inDeltaTime );
    UpdateBandModel( *ui );
    UpdateGuitarDetail( *ui, m_selectedTrack );
    if( DrumMenuNav::BackPressed() )
    {
        Back( *ui );
    }
    // A fresh card or options list stops marking where it lands once the focus has landed there.
    if( m_cardLand > 0 && --m_cardLand == 0 ) ui->ModelSetNumber( "song_library", "card_land", 0 );
    if( m_optionsLand > 0 && --m_optionsLand == 0 ) ui->ModelSetNumber( "song_library", "options_land", 0 );
    if( m_anchorFrames > 0 )
    {
        // The view has got where the reveal sent it (or could not: the end of the list).
        const double listTop = ui->ModelGetNumber( "song_library", "list_top" );
        if( --m_anchorFrames == 0 || std::fabs( listTop - m_anchorTop ) < 1.0 )
        {
            m_anchorFrames = 0;
            m_anchorTop = -1.f;
        }
    }
#if USING( ME_EDITOR )
    // F4 pulls up the Track Editor on the selected song.
    if( GetEngine().GetInput().WasKeyPressed( KeyCode::F4 ) ) EditTrack( m_selectedTrack );
#endif
    // The search box binds two-way and changes with every key; refilter when its text moves.
    if( const std::string search = ui->ModelGetString( "song_library", "search" ); search != m_search )
    {
        m_search = search;
        PopulateModel();
    }
    for( std::string event; !( event = ui->ModelPollEvent( "song_library" ) ).empty(); )
    {
        const json arguments = json::parse( ui->ModelLastEventArgs( "song_library" ), nullptr, false );
        const int index = arguments.is_array() && !arguments.empty() && arguments[0].is_number() ? arguments[0].get<int>() : -1;
        if( event == "play" || event == "play_drums" )
        {
            // Refused (a locked song) the page stays.
            if( PlayTrack( index, event == "play_drums" ) ) return;
        }
        else if( event == "practise" ) { PractiseTrack( index ); return; }
        else if( event == "back" ) m_closeRequested = true;
        else if( event == "download_songs" ) { m_storeRequested = true; return; }
        else if( event == "refresh_songs" ) RefreshSongs( *ui );
        else if( event == "band_guitar" ) BandSession::GetInstance().ClickSeat();
        else if( event == "band_difficulty" ) BandSession::GetInstance().CycleDifficulty();
        else if( event == "select" )
        {
            // The card stays on the song it was opened for while the pointer crosses the rows.
            if( !m_cardOpen ) SelectTrack( index );
        }
        else if( event == "open_card" ) OpenCard( index );
        else if( event == "close_card" ) CloseCard();
        else if( event == "open_options" ) OpenOptions();
        else if( event == "close_options" ) CloseOptions();
        else if( event == "options_go" ) SetOptionsPage( index );
        else if( event == "options_back" )
        {
            if( m_optionsPage != 0 ) SetOptionsPage( 0 );
            else CloseOptions();
        }
        else if( event == "jump" ) JumpToRow( index );
        else if( event == "list_key" && !m_cardOpen && !m_optionsOpen )
        {
            // Left/Right on a row (hi-hat / floor tom on the kit): the previous / next heading.
            const int step = index == Rml::Input::KI_LEFT ? -1 : index == Rml::Input::KI_RIGHT ? 1 : 0;
            const int row = RowOf( m_selectedTrack );
            const int target = step != 0 && row >= 0 ? LibraryListNav::StepHeading( m_headings, row, step ) : row;
            if( target != row && target >= 0 )
            {
                SelectTrack( m_rows[static_cast<size_t>( target )].Track );
                RevealRow( target, true );
            }
        }
        else if( event == "preview" ) { m_previewTrack = -1; PreviewTrack( index ); }
        else if( event == "toggle_filters" )
        {
            // The footer's button (the mouse's way in).
            if( m_optionsOpen ) CloseOptions();
            else OpenOptions();
        }
        else if( event == "sort" && index >= 0 && index <= 3 )
        {
            auto& database = TrackDatabase::GetInstance();
            database.SortTracks( static_cast<TrackListSort>( index ), database.m_currentFilter );
            PopulateModel();
            INFO_FMT( "[Library]", "sorted by %d", index );
            // Back up to LIST OPTIONS, where JUMP TO now has this sort's headings.
            SetOptionsPage( 0 );
        }
        else if( event == "filter" && index >= 0 && index < static_cast<int>( TrackListFilter::Count ) )
        {
            auto& database = TrackDatabase::GetInstance();
            database.SortTracks( database.m_currentSort, static_cast<TrackListFilter>( index ) );
            PopulateModel();
            SetOptionsPage( 0 );
        }
        else if( event == "favorite" )
        {
            ToggleFavorite( index );
            INFO_FMT( "[Library]", "favourite toggled on track %d", index );
        }
        else if( event == "favorites_only" )
        {
            m_favoritesOnly = !m_favoritesOnly;
            PopulateModel();
            // A toggle: the page it was on stays (FILTER, or none from the search row).
        }
        else if( event == "issue_filter" && IsDevBuild() )
        {
            // Around the filters; a click on one by number picks it.
            m_issueFilter = index >= 0 && index <= 4 ? index : ( m_issueFilter + 1 ) % 5;
            PopulateModel();
        }
        else if( event == "clear_search" )
        {
            m_search.clear();
            ui->ModelSetString( "song_library", "search", "" );
            PopulateModel();
        }
        else if( event == "edit" ) EditTrack( m_selectedTrack );
        else if( event == "perfect" && IsDevBuild() ) MarkPerfect( m_selectedTrack );
        else if( event == "chart_pref" ) CycleChartPreference();
        else if( event == "play_version" && IsDevBuild() )
        {
            if( PlayChartSlot( index ) ) return;
        }
        else if( event == "default_version" && IsDevBuild() ) MakeDefaultChart( index );
        else if( event == "listen" && index >= 0 && index < static_cast<int>( MusicLinks::Service::Count ) )
        {
            // Out to the real thing: the song on a streaming service, in the player's browser.
            const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
            if( m_selectedTrack >= 0 && m_selectedTrack < static_cast<int>( tracks.size() ) )
            {
                const TrackData& track = tracks[m_selectedTrack];
                MusicLinks::Open( static_cast<MusicLinks::Service>( index ), track.m_artistName, track.m_trackName, track.m_links );
            }
        }
        else if( event == "remove" )
        {
            // Asked once; the details panel then offers the yes that deletes the files.
            m_confirmRemove = m_selectedTrack;
            ui->ModelSetNumber( "song_library", "detail_confirm_remove", m_confirmRemove >= 0 );
        }
        else if( event == "remove_cancel" )
        {
            m_confirmRemove = -1;
            ui->ModelSetNumber( "song_library", "detail_confirm_remove", 0 );
        }
        else if( event == "remove_confirm" && m_confirmRemove >= 0 && m_confirmRemove == m_selectedTrack )
        {
            m_confirmRemove = -1;
            m_previewTrack = -1;
            m_adviceTrack = -1;
            // A read in flight is of a track index that is about to move.
            CollectAdvice( true );
            if( TrackDatabase::GetInstance().RemoveTrack( m_selectedTrack ) )
            {
                // Every index after it moved: list again, and select whatever is first.
                m_selectedTrack = -1;
                m_verification.clear();
                m_formats.clear();
                PopulateModel();
                // The song is gone: back to the list, on whatever is selected now.
                CloseCard();
            }
            ui->ModelSetNumber( "song_library", "detail_confirm_remove", 0 );
        }
        else if( event == "stats" ) { LoadSceneEvent scene; scene.Level = "Assets/TrackStats.lvl"; scene.Queue(); return; }
    }
    // The rows in view follow the scroll.
    UpdateWindow();
    CollectAdvice( false );
    if( m_adviceTrack >= 0 && ( m_adviceDelay -= inDeltaTime ) <= 0.f )
    {
        ShowDetailArt( m_adviceTrack );
        ShowAdvice( m_adviceTrack );
        m_adviceTrack = -1;
    }
    if( m_previewTrack >= 0 && ( m_previewDelay -= inDeltaTime ) <= 0.f )
    {
        PreviewTrack( m_previewTrack );
        m_previewTrack = -1;
    }
}


void TrackListMenuController::OpenCard( int inTrackIndex )
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui || inTrackIndex < 0 || RowOf( inTrackIndex ) < 0 )
    {
        return;
    }
    SelectTrack( inTrackIndex );
    m_cardOpen = true;
    ShowCharts( inTrackIndex );
    INFO_FMT( "[Library]", "card: %s", TrackDatabase::GetInstance().m_trackList.m_tracks[static_cast<size_t>( inTrackIndex )].m_trackName.c_str() );
    m_cardLand = 3;
    ui->ModelSetNumber( "song_library", "card_open", 1 );
    ui->ModelSetNumber( "song_library", "card_land", 1 );
}


void TrackListMenuController::CloseCard()
{
    m_cardOpen = false;
    m_cardLand = 0;
    m_confirmRemove = -1;
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        ui->ModelSetNumber( "song_library", "card_open", 0 );
        ui->ModelSetNumber( "song_library", "card_land", 0 );
        ui->ModelSetNumber( "song_library", "detail_confirm_remove", 0 );
    }
}


void TrackListMenuController::OpenOptions()
{
    m_optionsOpen = true;
    m_optionsLand = 3;
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        ui->ModelSetNumber( "song_library", "options_open", 1 );
        ui->ModelSetNumber( "song_library", "options_land", 1 );
    }
    SetOptionsPage( 0 );
}


void TrackListMenuController::CloseOptions()
{
    m_optionsOpen = false;
    m_optionsLand = 0;
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        ui->ModelSetNumber( "song_library", "options_open", 0 );
        ui->ModelSetNumber( "song_library", "options_land", 0 );
    }
    SetOptionsPage( 0 );
}


void TrackListMenuController::SetOptionsPage( int inPage )
{
    // 0 the options, 1 SORT, 2 FILTER, 3 JUMP TO (only with headings to jump to).
    m_optionsPage = inPage >= 0 && inPage <= 3 && ( inPage != 3 || !m_headings.empty() ) ? inPage : 0;
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        ui->ModelSetNumber( "song_library", "options_page", m_optionsPage );
    }
}


void TrackListMenuController::Back( RmlUiCore& inUi )
{
    LibraryListNav::BackState state;
    state.OptionsOpen = m_optionsOpen;
    state.OptionsPage = m_optionsPage;
    state.ConfirmRemove = m_confirmRemove >= 0;
    state.CardOpen = m_cardOpen;
    state.HasSearch = !m_search.empty();
    const LibraryListNav::BackStep step = LibraryListNav::Back( state );
    const char* kSteps[] = { "options page", "options", "remove confirm", "card", "search", "close" };
    INFO_FMT( "[Library]", "back: %s", kSteps[static_cast<int>( step )] );
    switch( step )
    {
    case LibraryListNav::BackStep::OptionsPage:
        SetOptionsPage( 0 );
        break;
    case LibraryListNav::BackStep::Options:
        CloseOptions();
        break;
    case LibraryListNav::BackStep::ConfirmRemove:
        m_confirmRemove = -1;
        inUi.ModelSetNumber( "song_library", "detail_confirm_remove", 0 );
        break;
    case LibraryListNav::BackStep::Card:
        CloseCard();
        break;
    case LibraryListNav::BackStep::Search:
        m_search.clear();
        inUi.ModelSetString( "song_library", "search", "" );
        PopulateModel();
        break;
    case LibraryListNav::BackStep::Close:
        m_closeRequested = true;
        break;
    }
}


int TrackListMenuController::RowOf( int inTrackIndex ) const
{
    if( inTrackIndex < 0 )
    {
        return -1;
    }
    for( int row = 0; row < static_cast<int>( m_rows.size() ); ++row )
    {
        if( m_rows[static_cast<size_t>( row )].Track == inTrackIndex )
        {
            return row;
        }
    }
    return -1;
}


void TrackListMenuController::UpdateHeadings()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    std::vector<std::string> categories;
    categories.reserve( m_rows.size() );
    for( const ListedRow& row : m_rows )
    {
        categories.push_back( row.Category );
    }
    m_headings = LibraryListNav::Headings( categories );
    const int count = static_cast<int>( m_headings.size() );
    ui->ModelSetNumber( "song_library", "heading_count", count );
    ui->ModelSetListCount( "song_library", "headings", count );
    for( int index = 0; index < count; ++index )
    {
        const LibraryListNav::Heading& heading = m_headings[static_cast<size_t>( index )];
        ui->ModelSetItemString( "song_library", "headings", index, "name", heading.Name );
        ui->ModelSetItemNumber( "song_library", "headings", index, "row", heading.FirstRow );
        ui->ModelSetItemNumber( "song_library", "headings", index, "count", heading.Rows );
        ui->ModelSetItemNumber( "song_library", "headings", index, "current", 0 );
    }
    if( m_optionsPage == 3 && m_headings.empty() )
    {
        SetOptionsPage( 0 );
    }
}


void TrackListMenuController::ShowCurrentHeading()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    const int current = LibraryListNav::HeadingOf( m_headings, RowOf( m_selectedTrack ) );
    for( int index = 0; index < static_cast<int>( m_headings.size() ); ++index )
    {
        ui->ModelSetItemNumber( "song_library", "headings", index, "current", index == current ? 1 : 0 );
    }
    ui->ModelSetString( "song_library", "heading_name", current >= 0 ? m_headings[static_cast<size_t>( current )].Name : std::string() );
}


void TrackListMenuController::JumpToRow( int inRow )
{
    if( inRow < 0 || inRow >= static_cast<int>( m_rows.size() ) )
    {
        return;
    }
    // JUMP TO acts and goes back to the list, on the heading's first song.
    CloseOptions();
    CloseCard();
    SelectTrack( m_rows[static_cast<size_t>( inRow )].Track );
    RevealRow( inRow, true );
    INFO_FMT( "[Library]", "jump to row %d: %s", inRow, m_rows[static_cast<size_t>( inRow )].Category.c_str() );
}


void TrackListMenuController::RevealRow( int inRow, bool inJump )
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui || inRow < 0 || inRow >= static_cast<int>( m_rows.size() ) )
    {
        return;
    }
    const ListedRow& row = m_rows[static_cast<size_t>( inRow )];
    const float viewTop = static_cast<float>( std::max( ui->ModelGetNumber( "song_library", "list_top" ), 0.0 ) );
    float viewHeight = static_cast<float>( ui->ModelGetNumber( "song_library", "list_height" ) );
    if( viewHeight <= 0.f )
    {
        viewHeight = 600.f;
    }
    const float rowEnd = row.Top + ( row.Category.empty() ? 0.f : kHeadingDp ) + kRowDp;
    float target = row.Top;
    if( !inJump )
    {
        // In view already: the view stays, only the focus is put right. Else a third of the way down.
        const bool inView = row.Top >= viewTop && rowEnd <= viewTop + viewHeight;
        target = inView ? viewTop : std::max( row.Top - viewHeight / 3.f, 0.f );
    }
    m_anchorTop = target;
    m_anchorFrames = 8;
    ui->ModelSetNumber( "song_library", "list_scroll_to", target );
    UpdateWindow();
}
