#include "TrackList.h"
#include <filesystem>
#include <algorithm>
#include <set>
#include "Core/Assert.h"
#include "CustomTrackDefineTest.h"
#include "JSON.h"
#include "Utils/StringUtils.h"
#include "CLog.h"
#include "Config/GameSettings.h"
#include "Config/PlayerProfile.h"
#include "Global/TrackRadio.h"
#include "CoreGame/Progression.h"
#include "VFS/VFS.h"
#include <cctype>
#include <cstdlib>

DISABLE_OPTIMIZATION;

TrackList::TrackList()
    : ConfigFile( Path( "Assets/TrackDatabase.json" ) )
{
    if( !m_configFile.Data.empty() )
    {
        //Save();
    }

    //Load();
}

void TrackList::OnSave( json& outJson )
{
}

void TrackList::OnLoadConfig( const json& outJson )
{
}

namespace fs = std::filesystem;

bool fileExistsInDirectory( const fs::path& dirPath, const std::string& fileName )
{
    for( const auto& entry : fs::directory_iterator( dirPath ) )
    {
        if( entry.is_regular_file() && entry.path().filename() == fileName )
        {
            return true;
        }
    }
    return false;
}


PadId ConvertLegacyPad( int inPad )
{
    switch( inPad )
    {
    case 0:
        return PadId::Bass;
    case 1:
        return PadId::Snare;
    case 2:
        return PadId::ClosedHiHat;
    default:
        break;
    }
    return PadId::Bass;
}


namespace
{
    // Without the spaces at either end.
    std::string TrimSpaces( const std::string& inText )
    {
        const auto isSpace = []( unsigned char ch ) { return std::isspace( ch ) != 0; };
        const auto first = std::find_if_not( inText.begin(), inText.end(), isSpace );
        const auto last = std::find_if_not( inText.rbegin(), std::string::const_reverse_iterator( first ), isSpace ).base();
        return std::string( first, last );
    }
}


// The main track of a song folder: song.ogg, or for a song made of stems alone the first of
// these that is there (AudioPack then plays the rest beside it). Without one a song has no audio
// at all, since the stems are found beside the main track. FMOD here cannot play Opus, so .opus
// stems need converting to .ogg first. Empty when there is none.
std::string FindMainTrack( const std::string& inTrackDirectory )
{
    for( const char* name : { "song.ogg", "bass.ogg", "rhythm.ogg", "keys.ogg", "vocals.ogg", "guitar.ogg" } )
    {
        if( Path( inTrackDirectory + "/" + name ).Exists )
        {
            return name;
        }
    }
    return {};
}


// inIsVersion: a chart in a song's Versions/ folder, which may leave the art and the audio to its song.
LegacySongMetaData ConvertFromLegacy( const std::string& inTrackDirectory, TrackData& outNewTrack, bool inIsVersion = false )
{
    // bro 💀 https://xkcd.com/927/
    LegacySongMetaData metadata = CustomTrackDefineTest::GetInstance().readSongMetaData( inTrackDirectory + "/song.ini" );

    outNewTrack.m_trackName = metadata.m_name;
    outNewTrack.m_artistName = metadata.m_artist;
    outNewTrack.m_albumName = metadata.m_album;
    outNewTrack.m_genre = metadata.m_genre;
    // A song.ini without a year keeps the track's default instead of throwing.
    char* yearEnd = nullptr;
    const long year = std::strtol( metadata.m_year.c_str(), &yearEnd, 10 );
    if( yearEnd != metadata.m_year.c_str() )
    {
        outNewTrack.m_year = static_cast<int>( year );
    }
    outNewTrack.m_icon = metadata.m_icon;
    // The source tag is song.ini's icon (FilterForSource); without it the song saved an empty DLCSource.
    outNewTrack.m_dlcSource = StringUtils::TrimLeadingSpaces( metadata.m_icon );
    // A song.ini with no song_length leaves the preview at the start (no division by zero).
    if( metadata.m_previewStartTime > 0 && metadata.m_songLength > 0 )
    {
        outNewTrack.m_previewPercent = ( metadata.m_previewStartTime / (float)metadata.m_songLength );
    }
    outNewTrack.m_durationMS = metadata.m_songLength;
    outNewTrack.m_duration = metadata.m_songLength / 1000.f;

    Path albumArtPath( inTrackDirectory + "/album.jpg" );
    if( !albumArtPath.Exists )
    {
        albumArtPath = Path( inTrackDirectory + "/album.png" );
    }
    ME_ASSERT( albumArtPath.Exists || inIsVersion );
    if( albumArtPath.Exists )
    {
        outNewTrack.m_albumArtPath = albumArtPath.GetLocalPathString();
    }
    outNewTrack.m_charter = TrimSpaces( metadata.m_charter );
    outNewTrack.m_chartKind = TrackData::InferChartKind( inTrackDirectory );

    // I don't know how much this differs from chart to chart

    const std::string mainTrack = FindMainTrack( inTrackDirectory );
    if( !mainTrack.empty() )
    {
        outNewTrack.m_trackFileName = mainTrack;
        outNewTrack.m_trackSourcePath = inTrackDirectory + "/" + mainTrack;
    }

    outNewTrack.m_bpm = 110;//(float)inLegacyData.syncTracks[0].value >> 3;
    outNewTrack.m_noteSpeed = 10;//(float)inLegacyData.syncTracks[0].value >> 3;

    outNewTrack.m_bpm = 180.f;

    outNewTrack.Save();
    return metadata;
}

TrackDatabase::TrackDatabase()
{
    Reload();
}


void TrackDatabase::Reload()
{
    m_trackList.Clear();
    m_trackList.m_tracks.clear();
    for( const std::string& folder : SongFolders() )
    {
        LoadSongFolder( folder );
    }
    MarkStandIns();
    m_needsSort = true;
}


void TrackDatabase::MarkStandIns()
{
    const std::vector<bool> superseded = Progression::SupersededStandIns( m_trackList.m_tracks );
    for( size_t i = 0; i < m_trackList.m_tracks.size(); ++i )
    {
        m_trackList.m_tracks[i].m_supersededStandIn = superseded[i];
    }
    m_needsSort = true;
}


std::vector<std::string> TrackDatabase::SongFolders()
{
    // #TODO: Support CHART DLC files (song.ini + notes.chart folders without a TrackData.txt);
    // readSongFile can read them but nothing converts them yet.
    // Listed through the VFS, so a mod's songs (the campaign's stand-ins in Mods/Campaign) are
    // found beside the game's own; each folder is returned as its physical path. A mod's song
    // folder that the game also has is the mod's (the higher mount wins).
    std::vector<std::string> folders;
    const auto songFolder = []( const std::string& inLogical, std::string& outPhysical )
    {
        const Path trackData( inLogical + "/TrackData.txt" );
        if( !trackData.Exists || trackData.FullPath.empty() )
        {
            return false;
        }
        outPhysical = Path( inLogical ).FullPath;
        return !outPhysical.empty();
    };
    std::vector<std::string> entries;
    VFS::Get().Enumerate( "Assets/DLC", false, [&entries]( const std::string& inPath, bool inIsDirectory )
    {
        if( inIsDirectory )
        {
            entries.push_back( inPath );
        }
    } );
    for( const std::string& entry : entries )
    {
        const size_t slash = entry.find_last_of( '/' );
        const std::string name = slash == std::string::npos ? entry : entry.substr( slash + 1 );
        std::string physical;
        if( songFolder( entry, physical ) )
        {
            folders.push_back( physical );
        }
        else if( name == kStoryFolder )
        {
            // Story mode's stand-ins (Tools/Story/make_stub_songs.py): a song folder each.
            std::vector<std::string> songs;
            VFS::Get().Enumerate( entry, false, [&songs]( const std::string& inPath, bool inIsDirectory )
            {
                if( inIsDirectory )
                {
                    songs.push_back( inPath );
                }
            } );
            for( const std::string& song : songs )
            {
                if( songFolder( song, physical ) )
                {
                    folders.push_back( physical );
                }
            }
        }
        else if( name.rfind( '.', 0 ) != 0 )
        {
            // Dot-folders (the DLC page's .catalogue art cache) aren't songs.
            YIKES_FMT( "TrackData.txt doesn't exist for: %s", entry.c_str() );
        }
    }
    return folders;
}


namespace
{
    // A folder's identity, however its path was spelled (relative, doubled separators).
    std::string FolderIdentity( const std::string& inFolder )
    {
        std::error_code error;
        fs::path path = fs::weakly_canonical( fs::path( inFolder ), error );
        if( error )
        {
            path = fs::absolute( fs::path( inFolder ), error ).lexically_normal();
        }
        std::string text = path.generic_string();
        while( text.size() > 1 && text.back() == '/' )
        {
            text.pop_back();
        }
        return text;
    }


    // The ids of a loaded song's versions, in the order VersionFolders gives them.
    std::vector<std::string> LoadedVersionIds( const TrackData& inSong )
    {
        std::vector<std::string> ids;
        for( const auto& version : inSong.m_versions )
        {
            ids.push_back( version->VersionId() );
        }
        return ids;
    }
}


TrackDatabase::RescanResult TrackDatabase::Rescan()
{
    const auto key = []( const std::string& inFolder ) { return FolderIdentity( inFolder ); };

    RescanResult result;
    auto& tracks = m_trackList.m_tracks;

    // Songs whose folder (or its TrackData.txt) is gone. Back to front, so the radio is told of
    // each index before anything after it moves.
    for( int i = static_cast<int>( tracks.size() ) - 1; i >= 0; --i )
    {
        if( !fileExistsInDirectory( fs::path( tracks[i].GetDirectory() ), "TrackData.txt" ) )
        {
            TrackRadio::GetInstance().OnTrackRemoved( i );
            tracks.erase( tracks.begin() + i );
            ++result.Removed;
        }
    }

    // A song whose chart versions came or went (ChartGen placing one while the game runs) is
    // read again in place.
    result.Updated = RefreshVersions();

    // New folders are appended, so every index still held stays good.
    std::set<std::string> known;
    for( const TrackData& track : tracks )
    {
        known.insert( key( track.GetDirectory() ) );
    }
    for( const std::string& folder : SongFolders() )
    {
        if( known.insert( key( folder ) ).second )
        {
            LoadSongFolder( folder );
            ++result.Added;
        }
    }

    if( result.Added > 0 || result.Removed > 0 )
    {
        m_needsSort = true;
    }
    if( result.Added > 0 || result.Removed > 0 || result.Updated > 0 )
    {
        MarkStandIns();
        // A merged folder brings what its old folders had on record.
        ApplyFormerKeys();
    }
    INFO_FMT( "[Library]", "Rescan: %d new, %d gone, %d re-read, %d songs", result.Added, result.Removed, result.Updated, static_cast<int>( tracks.size() ) );
    return result;
}


void TrackDatabase::LoadSongFolder( const std::string& inFolder )
{
    m_trackList.m_tracks.emplace_back( TrackData( Path( inFolder + "/TrackData.txt" ) ) );
    try
    {
        m_trackList.m_tracks.back().Load();
    }
    catch( const std::exception& e )
    {
        // A TrackData.txt that is not JSON (a half-written or hand-broken file) costs that one
        // song, not the library: the game starts without it.
        YIKES_FMT( "Couldn't load the song in %s: %s", inFolder.c_str(), e.what() );
        m_trackList.m_tracks.pop_back();
        return;
    }

    Path trackPath( m_trackList.m_tracks.back().m_trackSourcePath );
    if( !trackPath.Exists )
    {
        YIKES_FMT( "Song does not exist in directory: %s", m_trackList.m_tracks.back().m_trackFileName.c_str() );
    }
}


bool TrackDatabase::RegisterNewTrack( const std::string& inDirectory )
{
    // By folder, not by a piece of the audio path: "X" is not registered because "X (Live)" is.
    const std::string folder = FolderIdentity( Path( "Assets/DLC/" + inDirectory ).FullPath );
    auto it = std::find_if( m_trackList.m_tracks.begin(), m_trackList.m_tracks.end(),
        [&]( const TrackData& track )
        {
            return FolderIdentity( track.GetDirectory() ) == folder;
        } );

    if( it != m_trackList.m_tracks.end() )
    {
        YIKES_FMT( "Track already registered for directory: %s", inDirectory.c_str() );
        return false;
    }

    m_trackList.m_tracks.emplace_back( TrackData( Path( "Assets/DLC/" + inDirectory + "/TrackData.txt" ) ) );
    try
    {
        m_trackList.m_tracks.back().Load();
    }
    catch( const std::exception& e )
    {
        YIKES_FMT( "Couldn't load the song in %s: %s", inDirectory.c_str(), e.what() );
        m_trackList.m_tracks.pop_back();
        return false;
    }

    Path trackPath( m_trackList.m_tracks.back().m_trackSourcePath );
    if( !trackPath.Exists )
    {
        YIKES_FMT( "Song does not exist in directory: %s", m_trackList.m_tracks.back().m_trackFileName.c_str() );
    }
    MarkStandIns();
    ApplyFormerKeys();
    return true;
}


void TrackDatabase::ExportMidiTrackMetaData( bool inForce )
{
    // One chart folder: a song folder, or (inIsVersion) one of its Versions/.
    const auto convertFolder = [this, inForce]( const fs::path& inFolder, bool inIsVersion )
    {
        // #TODO: Support MIDI DLC files
        if( !fileExistsInDirectory( inFolder, "notes.mid" ) )
        {
            return;
        }
        Path midiPath = Path( std::string( inFolder.generic_string() ) );
        const std::string name = inIsVersion
            ? inFolder.parent_path().parent_path().filename().string() + " [" + inFolder.filename().string() + "]"
            : inFolder.filename().string();

        // Already converted: re-chart the notes (and beats) only, keeping the metadata a
        // player may have edited (preview marker, art, ...).
        if( fileExistsInDirectory( inFolder, "TrackData.txt" ) )
        {
            TrackData existing( Path( midiPath.FullPath + "/TrackData.txt" ) );
            existing.Load();
            // A chart edited by hand is the song's source of truth from then on.
            existing.LoadNoteData();
            if( existing.m_authored && !inForce )
            {
                BRUH_FMT( "Kept %s: edited in the Track Editor", name.c_str() );
                return;
            }
            existing.m_authored = false;
            LegacySongMetaData legacy;
            const Path ini( midiPath.FullPath + "/song.ini" );
            if( ini.Exists )
            {
                legacy = CustomTrackDefineTest::GetInstance().readSongMetaData( ini.FullPath );
            }
            if( CustomTrackDefineTest::GetInstance().ParseMidi( midiPath, existing, legacy ) )
            {
                existing.SaveNoteData();
                // A loaded copy picks the new chart up on its next LoadNoteData.
                BRUH_FMT( "Re-charted %s: %d notes, %d beats", name.c_str(), static_cast<int>( existing.m_noteData.size() ), static_cast<int>( existing.m_beats.size() ) );
            }
            return;
        }

        TrackData newTrack = TrackData( Path( midiPath.FullPath + "/NoteData.txt" ) );
        LegacySongMetaData legacyTrack = ConvertFromLegacy( midiPath.FullPath, newTrack, inIsVersion );
        if( CustomTrackDefineTest::GetInstance().ParseMidi( midiPath, newTrack, legacyTrack ) )
        {
            if( inIsVersion )
            {
                // Its song lists it (RefreshVersions below), not the library.
                newTrack.Save();
            }
            else
            {
                m_trackList.m_tracks.push_back( newTrack );
                m_trackList.m_tracks.back().Save();
            }
        }
    };

    // One bad folder (an unreadable song.ini, broken JSON in its TrackData.txt ...) is logged and
    // skipped: the rest of the library still converts.
    const auto convert = [&convertFolder]( const fs::path& inFolder, bool inIsVersion )
    {
        try
        {
            convertFolder( inFolder, inIsVersion );
        }
        catch( const std::exception& e )
        {
            YIKES_FMT( "Couldn't convert %s: %s", inFolder.filename().string().c_str(), e.what() );
        }
    };

    fs::path rootPath = Path( "Assets/DLC" ).FullPath;
    try
    {
        for( const auto& entry : fs::directory_iterator( rootPath ) )
        {
            if( !entry.is_directory() )
            {
                continue;
            }
            convert( entry.path(), false );

            // The song's other charts (Versions/<id>/), each converted as a chart of its own.
            std::error_code error;
            const fs::path versions = entry.path() / TrackData::kVersionsFolder;
            if( fs::is_directory( versions, error ) )
            {
                for( const auto& version : fs::directory_iterator( versions ) )
                {
                    if( version.is_directory() && version.path().filename().generic_string().rfind( '.', 0 ) != 0 )
                    {
                        convert( version.path(), true );
                    }
                }
            }
        }
    }
    catch( const std::exception& e )
    {
        YIKES_FMT( "Custom DLC conversion stopped: %s", e.what() );
    }
    RefreshVersions();
}


int TrackDatabase::RefreshVersions()
{
    int updated = 0;
    auto& tracks = m_trackList.m_tracks;
    for( int i = 0; i < static_cast<int>( tracks.size() ); ++i )
    {
        if( LoadedVersionIds( tracks[i] ) != TrackData::VersionFolders( tracks[i].GetDirectory() ) )
        {
            ReloadTrack( i );
            ++updated;
        }
    }
    return updated;
}


namespace
{
    // Names sort without regard to case, so a lower-case name ("blink-182") files with its letter
    // instead of after every capital.
    bool NameSortsBefore( const std::string& inFirst, const std::string& inSecond )
    {
        return std::lexicographical_compare( inFirst.begin(), inFirst.end(), inSecond.begin(), inSecond.end(), []( char a, char b )
            {
                return std::tolower( static_cast<unsigned char>( a ) ) < std::tolower( static_cast<unsigned char>( b ) );
            } );
    }
}


std::vector<unsigned int>& TrackDatabase::SortTracks( TrackListSort inSortBy, TrackListFilter inFilterBy )
{
    if( inSortBy != m_currentSort || inFilterBy != m_currentFilter )
    {
        m_needsSort = true;
    }
    GatherFilterCounts();
    if( !m_needsSort && !m_pendingInitialSort )
    {
        return m_sortedIndices;
    }

    auto& trackList = m_trackList.m_tracks;
    auto& sortedTracks = m_sortedIndices;
    sortedTracks.clear();
    sortedTracks.reserve( trackList.size() );
    for( int i = 0; i < static_cast<int>( trackList.size() ); ++i )
    {
        if( trackList[i].m_supersededStandIn )
        {
            continue;
        }
        const bool passesFilter = inFilterBy == TrackListFilter::None || FilterForSource( trackList[i].m_dlcSource ) == inFilterBy;

        if( passesFilter )
        {
            sortedTracks.push_back( i );
        }
    }
    m_currentSort = inSortBy;
    m_currentFilter = inFilterBy;
    m_sortedSize = sortedTracks.size();

    switch( inSortBy )
    {
    case TrackListSort::Title:
        std::stable_sort( sortedTracks.begin(), sortedTracks.end(), [&trackList]( unsigned int first, unsigned int second )
            {
                return NameSortsBefore( trackList[first].m_trackName, trackList[second].m_trackName );
            } );
        break;
    case TrackListSort::Artist:
        std::stable_sort( sortedTracks.begin(), sortedTracks.end(), [&trackList]( unsigned int first, unsigned int second )
            {
                return NameSortsBefore( trackList[first].m_artistName, trackList[second].m_artistName );
            } );
        break;
    case TrackListSort::Year:
        std::sort( sortedTracks.begin(), sortedTracks.end(), [&trackList]( unsigned int& first, unsigned int& second )
            {
                return trackList[first].m_year < trackList[second].m_year;
            } );
        break;
    default:
    case TrackListSort::None:
        break;
    }

    m_pendingInitialSort = false;
    m_needsSort = false;

    return m_sortedIndices;
}

std::vector<unsigned int>& TrackDatabase::FilterTracks( TrackListFilter inFilterBy )
{
    return m_sortedIndices;
}

void TrackDatabase::GatherFilterCounts()
{
    m_filterMatches.assign( static_cast<size_t>( TrackListFilter::Count ), 0u );
    for( const TrackData& track : m_trackList.m_tracks )
    {
        if( track.m_supersededStandIn )
        {
            continue;
        }
        ++m_filterMatches[static_cast<size_t>( FilterForSource( track.m_dlcSource ) )];
    }
}


TrackListFilter TrackDatabase::FilterForSource( const std::string& inSource )
{
    // song.ini's icon tags, as Rock Band and Clone Hero conversions carry them.
    static const std::pair<const char*, TrackListFilter> kTags[] = {
        { "ds", TrackListFilter::Drumsmith },
        { "rb1", TrackListFilter::RockBand },
        { "rb2", TrackListFilter::RockBand2 },
        { "rb3", TrackListFilter::RockBand3 },
        { "rb3dlc", TrackListFilter::RockBand3 },
        { "rb4", TrackListFilter::RockBand4 },
        { "rbb", TrackListFilter::RockBandBlitz },
        { "lrb", TrackListFilter::LegoRockBand },
        { "gdrb", TrackListFilter::GreenDayRockBand },
        { "gh", TrackListFilter::GuitarHero },
        { "gh1", TrackListFilter::GuitarHero },
        { "gh2", TrackListFilter::GuitarHero2 },
        { "gh3", TrackListFilter::GuitarHero3 },
        { "gh4", TrackListFilter::GuitarHero4 },
        { "ghwt", TrackListFilter::GuitarHeroWorldTour },
        { "ghwtdlc", TrackListFilter::GuitarHeroWorldTourDLC },
        { "gh5", TrackListFilter::GuitarHero5 },
        { "gh5dlc", TrackListFilter::GuitarHero5DLC },
    };
    std::string tag;
    for( char c : inSource )
    {
        if( !std::isspace( static_cast<unsigned char>( c ) ) )
        {
            tag += static_cast<char>( std::tolower( static_cast<unsigned char>( c ) ) );
        }
    }
    for( const auto& [name, filter] : kTags )
    {
        if( tag == name )
        {
            return filter;
        }
    }
    return TrackListFilter::Other;
}


const char* TrackDatabase::SourceBadge( TrackListFilter inFilter )
{
    switch( inFilter )
    {
    case TrackListFilter::Drumsmith: return "DS";
    case TrackListFilter::RockBand: return "RB1";
    case TrackListFilter::RockBand2: return "RB2";
    case TrackListFilter::RockBand3: return "RB3";
    case TrackListFilter::RockBand4: return "RB4";
    case TrackListFilter::RockBandBlitz: return "RBB";
    case TrackListFilter::LegoRockBand: return "LRB";
    case TrackListFilter::GreenDayRockBand: return "GDRB";
    case TrackListFilter::GuitarHero: return "GH";
    case TrackListFilter::GuitarHero2: return "GH2";
    case TrackListFilter::GuitarHero3: return "GH3";
    case TrackListFilter::GuitarHero4: return "GH4";
    case TrackListFilter::GuitarHero5: return "GH5";
    case TrackListFilter::GuitarHero5DLC: return "GH5";
    case TrackListFilter::GuitarHeroWorldTour: return "GHWT";
    case TrackListFilter::GuitarHeroWorldTourDLC: return "GHWT";
    default: return "";
    }
}


bool TrackDatabase::RemoveTrack( int inIndex )
{
    auto& tracks = m_trackList.m_tracks;
    if( inIndex < 0 || inIndex >= static_cast<int>( tracks.size() ) )
    {
        return false;
    }
    // Only ever a song's own folder directly under Assets/DLC, and only one that is a song.
    const std::string folder = FavoriteKey( tracks[inIndex] );
    if( folder.empty() || folder == "." || folder == ".." || folder.find_first_of( "/\\" ) != std::string::npos )
    {
        YIKES_FMT( "RemoveTrack: '%s' isn't a song folder", folder.c_str() );
        return false;
    }
    const fs::path songFolder = fs::path( Path( "Assets/DLC" ).FullPath ) / folder;
    std::error_code error;
    if( !fs::is_directory( songFolder, error ) || !fs::is_regular_file( songFolder / "TrackData.txt", error ) )
    {
        YIKES_FMT( "RemoveTrack: no song at %s", songFolder.generic_string().c_str() );
        return false;
    }
    // The radio lets go of the song before its files go.
    TrackRadio::GetInstance().OnTrackRemoved( inIndex );
    fs::remove_all( songFolder, error );
    if( error )
    {
        YIKES_FMT( "RemoveTrack: couldn't delete %s (%s)", songFolder.generic_string().c_str(), error.message().c_str() );
    }
    SetFavorite( tracks[inIndex], false );
    tracks.erase( tracks.begin() + inIndex );
    MarkStandIns();
    return true;
}


void TrackDatabase::ReloadTrack( int inIndex )
{
    auto& tracks = m_trackList.m_tracks;
    if( inIndex < 0 || inIndex >= static_cast<int>( tracks.size() ) )
    {
        return;
    }
    TrackData& track = tracks[inIndex];
    track.m_noteData.clear();
    track.m_adviceKnown = false;
    track.Load();
    MarkStandIns();
}


std::string TrackDatabase::FavoriteKey( const TrackData& inTrack )
{
    // A version is kept under its song, wherever its own audio sits.
    if( !inTrack.SongKey().empty() )
    {
        return inTrack.SongKey();
    }
    // m_trackSourcePath is "<song folder>/<audio file>" (often with a doubled separator, as the
    // folder keeps its trailing slash); the song folder's name is the key.
    std::string folder = inTrack.m_trackSourcePath;
    const size_t file = folder.find_last_of( "/\\" );
    folder.resize( file == std::string::npos ? 0 : file );
    while( !folder.empty() && ( folder.back() == '/' || folder.back() == '\\' ) )
    {
        folder.pop_back();
    }
    const size_t parent = folder.find_last_of( "/\\" );
    folder = parent == std::string::npos ? folder : folder.substr( parent + 1 );
    return folder.empty() ? inTrack.m_artistName + " - " + inTrack.m_trackName : folder;
}


bool TrackDatabase::IsFavorite( const TrackData& inTrack ) const
{
    return GameSettings::GetInstance().FavoriteTracks.count( FavoriteKey( inTrack ) ) != 0;
}


void TrackDatabase::SetFavorite( const TrackData& inTrack, bool inFavorite )
{
    GameSettings& settings = GameSettings::GetInstance();
    const std::string key = FavoriteKey( inTrack );
    if( inFavorite == ( settings.FavoriteTracks.count( key ) != 0 ) )
    {
        return;
    }
    if( inFavorite )
    {
        settings.FavoriteTracks.insert( key );
    }
    else
    {
        settings.FavoriteTracks.erase( key );
    }
    settings.Save();
}


std::string TrackDatabase::EffectiveVersion( const TrackData& inSong, const std::string& inRequested, const std::string& inPreferredKind )
{
    const auto byKind = [&inSong]( const std::string& inKind ) -> const TrackData* {
        for( int i = 0; i < inSong.ChartCount(); ++i )
        {
            if( inSong.Chart( i ).m_chartKind == inKind )
            {
                return &inSong.Chart( i );
            }
        }
        return nullptr;
    };
    if( !inRequested.empty() )
    {
        if( const TrackData* chart = inSong.FindVersion( inRequested ) )
        {
            return chart->VersionId();
        }
        if( const TrackData* chart = byKind( inRequested ) )
        {
            return chart->VersionId();
        }
        if( inSong.ChartCount() > 1 )
        {
            YIKES_FMT( "%s has no '%s' chart: playing its usual one", FavoriteKey( inSong ).c_str(), inRequested.c_str() );
        }
    }
    if( !inPreferredKind.empty() )
    {
        if( const TrackData* chart = byKind( inPreferredKind ) )
        {
            return chart->VersionId();
        }
    }
    if( !inSong.m_defaultVersion.empty() )
    {
        if( const TrackData* chart = inSong.FindVersion( inSong.m_defaultVersion ) )
        {
            return chart->VersionId();
        }
    }
    // A song that names no default plays its sheet-music chart where it has one: the drums as
    // written, over a charter's game chart. DefaultVersion "root" keeps a song on its own chart.
    if( const TrackData* chart = byKind( "sheetmusic" ) )
    {
        return chart->VersionId();
    }
    return TrackData::kRootVersion;
}


TrackData& TrackDatabase::PlayVersion( int inIndex, const std::string& inRequested )
{
    TrackData& song = m_trackList.m_tracks[inIndex];
    if( song.m_versions.empty() )
    {
        return song;
    }
    TrackData* chart = song.FindVersion( EffectiveVersion( song, inRequested, GameSettings::GetInstance().PreferredChartKind() ) );
    return chart ? *chart : song;
}


std::string TrackDatabase::ChartKindLabel( const std::string& inKind )
{
    if( inKind == "original" )
    {
        return "Original";
    }
    if( inKind == "chartgen" )
    {
        return "ChartGen";
    }
    if( inKind == "sheetmusic" )
    {
        return "Sheet music";
    }
    return inKind;
}


std::string TrackDatabase::ChartLabel( const TrackData& inChart )
{
    const std::string label = ChartKindLabel( inChart.m_chartKind );
    if( inChart.m_chartKind == "original" && !inChart.m_charter.empty() )
    {
        return label + " (" + inChart.m_charter + ")";
    }
    // A charter's chart with generated drums merged in ("X, ChartGen (drums)"): the charter did
    // the rest of it. A sheet-music chart's charter is only that of the chart it was laid on.
    const std::string merged = ", ChartGen (drums)";
    if( inChart.m_chartKind == "chartgen" && inChart.m_charter.size() > merged.size() && inChart.m_charter.compare( inChart.m_charter.size() - merged.size(), merged.size(), merged ) == 0 )
    {
        return label + " drums (" + inChart.m_charter.substr( 0, inChart.m_charter.size() - merged.size() ) + ")";
    }
    return label;
}


bool TrackDatabase::SetDefaultVersion( int inIndex, const std::string& inVersionId )
{
    auto& tracks = m_trackList.m_tracks;
    if( inIndex < 0 || inIndex >= static_cast<int>( tracks.size() ) )
    {
        return false;
    }
    TrackData& song = tracks[inIndex];
    const TrackData* chart = song.FindVersion( inVersionId );
    if( !chart )
    {
        return false;
    }
    // The one key, in the file as it is: TrackData::Save would write the chart too and drop
    // whatever keys this build doesn't know.
    const Path file( song.GetDirectory() + "/TrackData.txt" );
    if( !file.Exists )
    {
        return false;
    }
    json root = json::parse( File( file ).Read(), nullptr, false );
    if( !root.is_object() )
    {
        YIKES_FMT( "SetDefaultVersion: %s isn't readable", file.FullPath.c_str() );
        return false;
    }
    // The key says only what the song wouldn't do without it: the chart it plays with no key
    // (its sheet-music chart, else the root) needs none, and the root is named where it isn't that.
    song.m_defaultVersion.clear();
    if( EffectiveVersion( song, std::string(), std::string() ) != chart->VersionId() )
    {
        root["DefaultVersion"] = chart->VersionId();
        song.m_defaultVersion = chart->VersionId();
    }
    else
    {
        root.erase( "DefaultVersion" );
    }
    File out( file );
    out.Write( root.dump( 1, ' ', false, json::error_handler_t::replace ) );
    return true;
}


std::vector<TrackDatabase::KeyMove> TrackDatabase::FormerKeyMoves( const std::vector<TrackData>& inSongs )
{
    // A former folder that is still a song here (a player who has both the old download and the
    // merged one) keeps what is its own.
    std::set<std::string> live;
    for( const TrackData& song : inSongs )
    {
        live.insert( FavoriteKey( song ) );
    }
    std::vector<KeyMove> moves;
    for( const TrackData& song : inSongs )
    {
        const std::string to = FavoriteKey( song );
        for( int i = 0; i < song.ChartCount(); ++i )
        {
            const TrackData& chart = song.Chart( i );
            for( const std::string& from : chart.m_formerKeys )
            {
                if( live.count( from ) == 0 )
                {
                    moves.push_back( { from, to, chart.VersionId(), true } );
                }
            }
            for( const std::string& from : chart.m_retiredKeys )
            {
                if( live.count( from ) == 0 )
                {
                    moves.push_back( { from, to, chart.VersionId(), false } );
                }
            }
        }
    }
    return moves;
}


void TrackDatabase::ApplyFormerKeys()
{
    const std::vector<KeyMove> moves = FormerKeyMoves( m_trackList.m_tracks );
    if( moves.empty() )
    {
        return;
    }
    std::vector<PlayerProfile::SongMove> songMoves;
    std::vector<std::pair<std::string, std::string>> favorites;
    for( const KeyMove& move : moves )
    {
        songMoves.push_back( { move.From, move.To, move.Version, move.Records } );
        favorites.emplace_back( move.From, move.To );
    }
    PlayerProfile& profile = PlayerProfile::GetInstance();
    if( profile.RekeySongs( songMoves ) )
    {
        INFO_FMT( "[Library]", "Records of merged song folders moved to their songs (%d folders known)", static_cast<int>( moves.size() ) );
        profile.Save();
    }
    GameSettings& settings = GameSettings::GetInstance();
    if( settings.RekeyFavorites( favorites ) )
    {
        settings.Save();
    }
}


std::string TrackDatabase::GetFilterName( TrackListFilter inFilter )
{
    switch( inFilter )
    {
    case TrackListFilter::Drumsmith:
        return "Drumsmith";
    case TrackListFilter::RockBand:
        return "Rock Band";
    case TrackListFilter::RockBand2:
        return "Rock Band 2";
    case TrackListFilter::RockBand3:
        return "Rock Band 3";
    case TrackListFilter::RockBand4:
        return "Rock Band 4";
    case TrackListFilter::RockBandBlitz:
        return "Rock Band: Blitz";
    case TrackListFilter::GuitarHero:
        return "Guitar Hero";
    case TrackListFilter::GuitarHero2:
        return "Guitar Hero 2";
    case TrackListFilter::GuitarHero3:
        return "Guitar Hero 3";
    case TrackListFilter::GuitarHero4:
        return "Guitar Hero 4";
    case TrackListFilter::GuitarHero5:
        return "Guitar Hero 5";
    case TrackListFilter::GuitarHero5DLC:
        return "Guitar Hero 5 DLC";
    case TrackListFilter::GreenDayRockBand:
        return "Rock Band: Green Day";
    case TrackListFilter::GuitarHeroWorldTour:
        return "Guitar Hero: World Tour";
    case TrackListFilter::GuitarHeroWorldTourDLC:
        return "Guitar Hero: World Tour DLC";
    case TrackListFilter::LegoRockBand:
        return "Lego: Rock Band";
    case TrackListFilter::Other:
        return "Other";
    case TrackListFilter::None:
    case TrackListFilter::Count:
    default:
        return "None";
        break;
    }
    return "Other";
}

TrackData::TrackData( const Path& inPath )
{
    if( inPath.IsFile || !inPath.Exists )
    {
        m_directory = inPath.GetDirectoryString();
    }
    else
    {
        m_directory = inPath.FullPath;
    }
}

void TrackData::Save()
{
    {
        json metaData;
        OnSaveTrackData( metaData );
        File metaFile( Path( m_directory + "/TrackData.txt" ) );
        metaFile.Write( metaData.dump( 1, ' ', false, json::error_handler_t::replace ) );
    }

    if( !m_noteData.empty() )
    {
        json metaData;
        OnSaveNoteData( metaData );
        File metaFile( Path( m_directory + "/NoteData.txt" ) );
        metaFile.Write( metaData.dump( 1, ' ', false, json::error_handler_t::replace ) );
    }
}

void TrackData::SaveNoteData()
{
    if( m_noteData.empty() )
    {
        return;
    }
    json noteData;
    OnSaveNoteData( noteData );
    File noteFile( Path( m_directory + "/NoteData.txt" ) );
    noteFile.Write( noteData.dump( 1, ' ', false, json::error_handler_t::replace ) );
}


void TrackData::Load()
{
    {
        Path trackDataFile( m_directory + "/TrackData.txt" );
        if( trackDataFile.Exists )
        {
            File metaFile( trackDataFile );
            json metaData = json::parse( metaFile.Read() );
            OnLoadTrackData( metaData );
        }
    }
    if( m_albumArtFilename.empty() )
    {
        Path possibleAlbumArt = Path( m_directory + "album.png" );
        if( possibleAlbumArt.Exists )
        {
            m_albumArtFilename = possibleAlbumArt.GetFileNameString();
            m_albumArtPath = m_directory + m_albumArtFilename;
        }
        else
        {
            possibleAlbumArt = Path( m_directory + "album.jpg" );
            if( possibleAlbumArt.Exists )
            {
                m_albumArtFilename = possibleAlbumArt.GetFileNameString();
                m_albumArtPath = m_directory + m_albumArtFilename;
            }
        }
    }
    //{
    //    File metaFile( Path( m_directory + "/NoteData.txt" ) );
    //    json metaData = json::parse( metaFile.Read() );
    //    OnLoadConfig( metaData );
    //}
    if( m_chartKind.empty() )
    {
        m_chartKind = InferChartKind( m_directory );
    }
    if( !IsVersion() )
    {
        LoadVersions();
    }
}


std::string TrackData::InferChartKind( const std::string& inDirectory )
{
    // A sheet-music copy of a merged chart carries both markers: the tab's drums are what it plays.
    if( Path( inDirectory + "/score.json" ).Exists )
    {
        return "sheetmusic";
    }
    if( Path( inDirectory + "/chartgen.json" ).Exists || Path( inDirectory + "/drums-merged.json" ).Exists )
    {
        return "chartgen";
    }
    return "original";
}


std::vector<std::string> TrackData::VersionFolders( const std::string& inSongDirectory )
{
    std::vector<std::string> ids;
    std::error_code error;
    const fs::path versions = fs::path( inSongDirectory ) / kVersionsFolder;
    if( !fs::is_directory( versions, error ) )
    {
        return ids;
    }
    for( const auto& entry : fs::directory_iterator( versions, error ) )
    {
        const std::string id = entry.path().filename().generic_string();
        // "root" is the song folder itself; a dot-folder is somebody's scratch space.
        if( id.empty() || id[0] == '.' || id == kRootVersion || !entry.is_directory( error ) )
        {
            continue;
        }
        if( fs::is_regular_file( entry.path() / "TrackData.txt", error ) )
        {
            ids.push_back( id );
        }
    }
    std::sort( ids.begin(), ids.end() );
    return ids;
}


void TrackData::LoadVersions()
{
    m_versions.clear();
    for( const std::string& id : VersionFolders( m_directory ) )
    {
        const fs::path folder = fs::path( m_directory ) / kVersionsFolder / id;
        auto version = std::make_shared<TrackData>();
        version->SetDirectory( folder.generic_string() + "/" );
        version->m_versionId = id;
        version->Load();
        version->AdoptSong( *this, id );
        m_versions.push_back( version );
    }
}


void TrackData::AdoptSong( const TrackData& inSong, const std::string& inVersionId )
{
    m_versionId = inVersionId;
    m_songKey = TrackDatabase::FavoriteKey( inSong );
    m_songDirectory = inSong.GetDirectory();
    // The song is one song whichever chart plays: its name, art, links and venue are the root's.
    m_trackName = inSong.m_trackName;
    m_artistName = inSong.m_artistName;
    m_albumName = inSong.m_albumName;
    m_genre = inSong.m_genre;
    m_year = inSong.m_year;
    m_albumArtPath = inSong.m_albumArtPath;
    m_albumArtFilename = inSong.m_albumArtFilename;
    m_links = inSong.m_links;
    m_venueId = inSong.m_venueId;
    // A chart with no audio of its own (a sheet-music chart of the same recording) plays the
    // song's files; one that brought its own (ChartGen's stems) keeps them, and their length.
    if( m_trackFileName.empty() || !Path( m_trackSourcePath ).Exists )
    {
        m_trackFileName = inSong.m_trackFileName;
        m_trackSourcePath = inSong.m_trackSourcePath;
        m_duration = inSong.m_duration;
        m_durationMS = inSong.m_durationMS;
        m_previewPercent = inSong.m_previewPercent;
    }
}


TrackData* TrackData::FindVersion( const std::string& inId )
{
    return const_cast<TrackData*>( static_cast<const TrackData*>( this )->FindVersion( inId ) );
}


const TrackData* TrackData::FindVersion( const std::string& inId ) const
{
    if( inId.empty() || inId == VersionId() )
    {
        return this;
    }
    for( const auto& version : m_versions )
    {
        if( inId == version->VersionId() )
        {
            return version.get();
        }
    }
    return nullptr;
}

void TrackData::OnSaveTrackData( json& outJson )
{
    outJson["Title"] = m_trackName;
    outJson["Artist"] = m_artistName;
    outJson["Album"] = m_albumName;
    outJson["Genre"] = m_genre;
    outJson["Year"] = m_year;
    outJson["Icon"] = m_icon;
    outJson["AlbumArtFileName"] = Path( m_albumArtPath ).GetFileNameString();
    outJson["DLCSource"] = m_dlcSource;
    //m_albumArtPath = m_configFile.FilePath.GetDirectoryString() + "/Album.png";
    //m_trackSourcePath = m_configFile.FilePath.GetDirectoryString() + "/Track.mp3";
    outJson["NoteSpeed"] = m_noteSpeed;
    outJson["Duration"] = m_duration;
    outJson["BPM"] = m_bpm;
    outJson["TrackFileName"] = m_trackFileName;
    outJson["PreviewPercent"] = m_previewPercent;
    if( m_startTime > 0.f )
    {
        outJson["StartTime"] = m_startTime;
    }
    if( !m_links.empty() )
    {
        outJson["Links"] = m_links;
    }
    if( !m_venueId.empty() )
    {
        outJson["Venue"] = m_venueId;
    }
    outJson["NoteCount"] = m_noteCount;
    if( !m_chartKind.empty() )
    {
        outJson["ChartKind"] = m_chartKind;
    }
    if( !m_charter.empty() )
    {
        outJson["Charter"] = m_charter;
    }
    if( !m_defaultVersion.empty() )
    {
        outJson["DefaultVersion"] = m_defaultVersion;
    }
    if( !m_formerKeys.empty() )
    {
        outJson["FormerKeys"] = m_formerKeys;
    }
    if( !m_retiredKeys.empty() )
    {
        outJson["RetiredKeys"] = m_retiredKeys;
    }
}


namespace
{
    // Keys of the reduced charts in NoteData.txt, by ChartDifficulty.
    const char* const kReducedNoteKeys[TrackData::kReducedDifficulties] = { "EasyNotes", "MediumNotes", "HardNotes" };
    const char* const kAssistKeys[static_cast<int>( TrackData::AssistSample::Count )] = { "Kick", "Snare", "HiHat" };


    // A pad's saved name ("snare1") back to its id; Invalid for a name no pad has.
    PadId PadFromSavedName( const std::string& inName )
    {
        for( int pad = 0; pad < PadId::COUNT; ++pad )
        {
            if( inName == PadUtils::GetPadId( static_cast<PadId>( pad ) ) )
            {
                return static_cast<PadId>( pad );
            }
        }
        return PadId::Invalid;
    }


    // A reduced chart as compact rows: [time, pad] plus the velocity when it isn't 100 or the
    // stroke isn't normal, plus the stroke when it isn't normal. A third of the bytes of
    // Expert's objects, and these lists hold about twice its notes.
    void SaveReducedNotes( std::vector<NoteData>& ioNotes, json& outRows )
    {
        // Sorted and de-duplicated as Expert's notes are (one note per pad per millisecond).
        for( NoteData& note : ioNotes )
        {
            note.m_triggerTimeMS = static_cast<uint32_t>( std::max( 0.f, note.m_triggerTime ) * 1000.f );
        }
        std::stable_sort( ioNotes.begin(), ioNotes.end(), []( const NoteData& a, const NoteData& b ) {
            return a.m_triggerTimeMS != b.m_triggerTimeMS ? a.m_triggerTimeMS < b.m_triggerTimeMS : a.m_editorLane < b.m_editorLane;
        } );
        ioNotes.erase( std::unique( ioNotes.begin(), ioNotes.end(), []( const NoteData& a, const NoteData& b ) {
            return a.m_triggerTimeMS == b.m_triggerTimeMS && a.m_editorLane == b.m_editorLane;
        } ), ioNotes.end() );
        outRows = json::array();
        for( NoteData& note : ioNotes )
        {
            if( note.m_editorLane < 0 || note.m_editorLane >= PadId::COUNT )
            {
                continue;
            }
            json row = json::array( { note.m_triggerTime, PadUtils::GetPadId( note.m_editorLane ) } );
            if( note.m_velocity != 100 || note.m_articulation != Articulation::Normal )
            {
                row.push_back( note.m_velocity );
            }
            if( note.m_articulation != Articulation::Normal )
            {
                row.push_back( PadUtils::GetArticulationName( note.m_articulation ) );
            }
            outRows.push_back( std::move( row ) );
        }
    }


    void LoadReducedNotes( const json& inRows, std::vector<NoteData>& outNotes )
    {
        outNotes.clear();
        if( !inRows.is_array() )
        {
            return;
        }
        outNotes.reserve( inRows.size() );
        for( const json& row : inRows )
        {
            if( !row.is_array() || row.size() < 2 || !row[0].is_number() || !row[1].is_string() )
            {
                continue;
            }
            NoteData note;
            note.m_editorLane = PadFromSavedName( row[1].get<std::string>() );
            if( note.m_editorLane == PadId::Invalid )
            {
                continue;
            }
            note.m_noteName = PadUtils::GetPadId( note.m_editorLane );
            note.m_triggerTime = row[0].get<float>();
            note.m_triggerTimeMS = static_cast<uint32_t>( std::max( 0.f, note.m_triggerTime ) * 1000.f );
            if( row.size() >= 3 && row[2].is_number() )
            {
                note.m_velocity = static_cast<uint8_t>( std::clamp( row[2].get<int>(), 0, 127 ) );
            }
            if( row.size() >= 4 && row[3].is_string() )
            {
                note.m_articulation = PadUtils::GetArticulation( row[3].get<std::string>() );
            }
            outNotes.push_back( note );
        }
    }
}


const char* ChartDifficulties::Name( ChartDifficulty inDifficulty )
{
    switch( inDifficulty )
    {
    case ChartDifficulty::Easy: return "Easy";
    case ChartDifficulty::Medium: return "Medium";
    case ChartDifficulty::Hard: return "Hard";
    case ChartDifficulty::Expert: return "Expert";
    default: return "";
    }
}


bool ChartDifficulties::Parse( const std::string& inName, ChartDifficulty& outDifficulty )
{
    std::string lower = inName;
    std::transform( lower.begin(), lower.end(), lower.begin(), []( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
    for( int difficulty = 0; difficulty < static_cast<int>( ChartDifficulty::Count ); ++difficulty )
    {
        std::string name = Name( static_cast<ChartDifficulty>( difficulty ) );
        std::transform( name.begin(), name.end(), name.begin(), []( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
        if( lower == name )
        {
            outDifficulty = static_cast<ChartDifficulty>( difficulty );
            return true;
        }
    }
    return false;
}


bool TrackData::HasDifficulty( ChartDifficulty inDifficulty ) const
{
    const int index = static_cast<int>( inDifficulty );
    if( inDifficulty == ChartDifficulty::Expert )
    {
        return !m_noteData.empty();
    }
    return index >= 0 && index < kReducedDifficulties && !m_reducedNotes[index].empty();
}


const std::vector<NoteData>& TrackData::NotesFor( ChartDifficulty inDifficulty ) const
{
    const int index = static_cast<int>( inDifficulty );
    if( index >= 0 && index < kReducedDifficulties && !m_reducedNotes[index].empty() )
    {
        return m_reducedNotes[index];
    }
    return m_noteData;
}


void TrackData::OnSaveNoteData( json& outJson )
{
    // The millisecond stamp follows the time (notes placed in the editor used to keep a stale 0,
    // and the de-duplication below then merged them).
    for( NoteData& note : m_noteData )
    {
        note.m_triggerTimeMS = static_cast<uint32_t>( std::max( 0.f, note.m_triggerTime ) * 1000.f );
    }
    std::sort( m_noteData.begin(), m_noteData.end(), []( NoteData& first, NoteData& second )
        {
            if( first.m_triggerTimeMS != second.m_triggerTimeMS )
            {
                return first.m_triggerTimeMS < second.m_triggerTimeMS;
            }
            return first.m_editorLane < second.m_editorLane;
        } );
    //m_noteData.erase( std::unique( m_noteData.begin(), m_noteData.end() ), m_noteData.end() );
    m_noteData.erase( std::unique( m_noteData.begin(), m_noteData.end(),
        []( const NoteData& first, const NoteData& second )
        {
            return first.m_triggerTimeMS == second.m_triggerTimeMS &&
                first.m_editorLane == second.m_editorLane;
        } ),
        m_noteData.end() );
    json& noteData = outJson["Notes"];
    for( NoteData& note : m_noteData )
    {
        json noteEntry;
        noteEntry["EditorLane"] = note.m_editorLane;
        noteEntry["NoteName"] = note.m_noteName;
        noteEntry["TriggerTime"] = note.m_triggerTime;
        noteEntry["TriggerTimeMS"] = (uint32_t)( note.m_triggerTime * 1000.f );
        if( note.m_articulation != Articulation::Normal )
        {
            noteEntry["Articulation"] = PadUtils::GetArticulationName( note.m_articulation );
        }
        if( note.m_velocity != 100 )
        {
            noteEntry["Velocity"] = note.m_velocity;
        }
        if( note.m_secondPedal )
        {
            noteEntry["SecondPedal"] = true;
        }

        noteData.push_back( noteEntry );
    }
    if( !m_beats.empty() )
    {
        json& beats = outJson["Beats"];
        for( const BeatData& beat : m_beats )
        {
            beats.push_back( json::array( { beat.m_time, beat.m_measure ? 1 : 0 } ) );
        }
    }
    if( !m_venue.IsEmpty() )
    {
        m_venue.Save( outJson["Venue"] );
    }
    const auto savePhrases = [&outJson]( const char* inKey, std::vector<VenueData::SpanData>& inSpans ) {
        if( inSpans.empty() )
        {
            return;
        }
        std::stable_sort( inSpans.begin(), inSpans.end(), []( const VenueData::SpanData& a, const VenueData::SpanData& b ) { return a.m_start < b.m_start; } );
        json& rows = outJson[inKey];
        for( const VenueData::SpanData& span : inSpans )
        {
            rows.push_back( json::array( { span.m_start, span.m_end } ) );
        }
    };
    savePhrases( "StarPower", m_starPower );
    savePhrases( "DrumFills", m_drumFills );
    savePhrases( "DrumSolos", m_drumSolos );
    savePhrases( "BigRockEndings", m_bigRockEndings );
    savePhrases( "DrumRolls", m_drumRolls );
    savePhrases( "DrumDoubleRolls", m_drumDoubleRolls );
    for( int difficulty = 0; difficulty < kReducedDifficulties; ++difficulty )
    {
        if( !m_reducedNotes[difficulty].empty() )
        {
            SaveReducedNotes( m_reducedNotes[difficulty], outJson[kReducedNoteKeys[difficulty]] );
        }
    }
    for( int sample = 0; sample < static_cast<int>( AssistSample::Count ); ++sample )
    {
        if( !m_practiceAssist[sample].empty() )
        {
            std::sort( m_practiceAssist[sample].begin(), m_practiceAssist[sample].end() );
            outJson["PracticeAssist"][kAssistKeys[sample]] = m_practiceAssist[sample];
        }
    }
    if( m_authored )
    {
        outJson["Authored"] = true;
    }
}

void TrackData::OnLoadTrackData( const json& inJson )
{
    if( inJson.contains( "SongName" ) )
    {
        m_trackName = StringUtils::TrimLeadingSpaces( inJson["SongName"] );
    }
    if( inJson.contains( "Title" ) )
    {
        m_trackName = StringUtils::TrimLeadingSpaces( inJson["Title"] );
    }
    if( inJson.contains( "SongArtist" ) )
    {
        m_artistName = StringUtils::TrimLeadingSpaces( inJson["SongArtist"] );
    }
    if( inJson.contains( "Artist" ) )
    {
        m_artistName = StringUtils::TrimLeadingSpaces( inJson["Artist"] );
    }
    if( inJson.contains( "AlbumName" ) )
    {
        m_albumName = StringUtils::TrimLeadingSpaces( inJson["AlbumName"] );
    }

    if( inJson.contains( "Album" ) )
    {
        m_albumName = StringUtils::TrimLeadingSpaces( inJson["Album"] );
    }
    if( inJson.contains( "Genre" ) )
    {
        m_genre = StringUtils::TrimLeadingSpaces( inJson["Genre"] );
    }
    if( inJson.contains( "Year" ) )
    {
        m_year = inJson["Year"];
    }
    if( inJson.contains( "Icon" ) )
    {
        m_icon = StringUtils::TrimLeadingSpaces( inJson["Icon"] );
        m_dlcSource = m_icon;
    }
    if( inJson.contains( "NoteCount" ) )
    {
        m_noteCount = inJson["NoteCount"];
    }
    // An empty DLCSource (older conversions saved one) keeps the Icon's tag.
    if( inJson.contains( "DLCSource" ) && inJson["DLCSource"].is_string() && !inJson["DLCSource"].get<std::string>().empty() )
    {
        m_dlcSource = inJson["DLCSource"];
    }
    if( inJson.contains( "AlbumArtFileName" ) )
    {
        m_albumArtFilename = inJson["AlbumArtFileName"];
    }
    m_albumArtPath = m_directory + m_albumArtFilename;
    if( inJson.contains( "TrackFileName" ) )
    {
        m_trackFileName = inJson["TrackFileName"];
        m_trackSourcePath = m_directory + "/" + std::string( inJson["TrackFileName"] );
    }
    else
    {
        m_trackFileName = "Track.mp3";
        m_trackSourcePath = m_directory + "/" + m_trackFileName;
    }
    // A folder converted before stems-only songs got a main track names none (or one that is not
    // there): find it now, as a fresh conversion would, rather than play nothing.
    if( m_trackFileName.empty() || !Path( m_trackSourcePath ).Exists )
    {
        const std::string mainTrack = FindMainTrack( m_directory );
        if( !mainTrack.empty() )
        {
            m_trackFileName = mainTrack;
            m_trackSourcePath = m_directory + "/" + mainTrack;
        }
    }

    m_links.clear();
    if( inJson.contains( "Links" ) && inJson["Links"].is_object() )
    {
        for( const auto& [service, link] : inJson["Links"].items() )
        {
            if( link.is_string() )
            {
                m_links[service] = link.get<std::string>();
            }
        }
    }
    m_venueId = inJson.contains( "Venue" ) && inJson["Venue"].is_string() ? inJson["Venue"].get<std::string>() : std::string();
    m_startTime = inJson.contains( "StartTime" ) && inJson["StartTime"].is_number() ? std::max( 0.f, inJson["StartTime"].get<float>() ) : 0.f;
    if( inJson.contains( "PreviewPercent" ) )
    {
        m_previewPercent = inJson["PreviewPercent"];
    }

    if( inJson.contains( "NoteSpeed" ) )
    {
        m_noteSpeed = inJson["NoteSpeed"];
    }
    if( inJson.contains( "Duration" ) )
    {
        m_duration = inJson["Duration"];
    }
    if( inJson.contains( "BPM" ) )
    {
        m_bpm = inJson["BPM"];
    }

    const auto text = [&inJson]( const char* inKey ) {
        return inJson.contains( inKey ) && inJson[inKey].is_string() ? TrimSpaces( inJson[inKey].get<std::string>() ) : std::string();
    };
    const auto list = [&inJson]( const char* inKey ) {
        std::vector<std::string> values;
        if( inJson.contains( inKey ) && inJson[inKey].is_array() )
        {
            for( const json& value : inJson[inKey] )
            {
                if( value.is_string() && !value.get<std::string>().empty() )
                {
                    values.push_back( value.get<std::string>() );
                }
            }
        }
        return values;
    };
    m_chartKind = text( "ChartKind" );
    m_charter = text( "Charter" );
    m_defaultVersion = text( "DefaultVersion" );
    m_formerKeys = list( "FormerKeys" );
    m_retiredKeys = list( "RetiredKeys" );
    // A name with a space after it sorts and matches as another name.
    m_trackName = TrimSpaces( m_trackName );
    m_artistName = TrimSpaces( m_artistName );
}

void TrackData::OnLoadNoteData( const json& inJson )
{
    if( inJson.contains( "Notes" ) )
    {
        const json& noteData = inJson["Notes"];
        m_noteData.clear();
        m_noteData.reserve( noteData.size() );
        for( const json& note : noteData )
        {
            NoteData noteEntry;
            noteEntry.m_editorLane = PadUtils::GetNewPadId( note["NoteName"] );
            noteEntry.m_noteName = PadUtils::GetPadId( noteEntry.m_editorLane );
            noteEntry.m_triggerTime = note["TriggerTime"];
            if( note.contains( "TriggerTimeMS" ) )
                noteEntry.m_triggerTimeMS = note["TriggerTimeMS"];
            if( note.contains( "Articulation" ) && note["Articulation"].is_string() )
                noteEntry.m_articulation = PadUtils::GetArticulation( note["Articulation"].get<std::string>() );
            if( note.contains( "Velocity" ) && note["Velocity"].is_number() )
                noteEntry.m_velocity = static_cast<uint8_t>( std::clamp( note["Velocity"].get<int>(), 0, 127 ) );
            if( note.contains( "SecondPedal" ) && note["SecondPedal"].is_boolean() )
                noteEntry.m_secondPedal = note["SecondPedal"].get<bool>();

            m_noteData.push_back( noteEntry );
        }
    }
    m_beats.clear();
    if( inJson.contains( "Beats" ) && inJson["Beats"].is_array() )
    {
        for( const json& beat : inJson["Beats"] )
        {
            if( beat.is_array() && beat.size() >= 2 && beat[0].is_number() )
            {
                m_beats.push_back( BeatData{ beat[0].get<float>(), beat[1].get<int>() != 0 } );
            }
        }
    }
    m_venue.Clear();
    if( inJson.contains( "Venue" ) && inJson["Venue"].is_object() )
    {
        m_venue.Load( inJson["Venue"] );
    }
    const auto loadPhrases = [&inJson]( const char* inKey, std::vector<VenueData::SpanData>& outSpans ) {
        outSpans.clear();
        if( !inJson.contains( inKey ) || !inJson[inKey].is_array() )
        {
            return;
        }
        for( const json& row : inJson[inKey] )
        {
            if( row.is_array() && row.size() >= 2 && row[0].is_number() && row[1].is_number() )
            {
                outSpans.push_back( VenueData::SpanData{ row[0].get<float>(), row[1].get<float>(), 0 } );
            }
        }
    };
    loadPhrases( "StarPower", m_starPower );
    loadPhrases( "DrumFills", m_drumFills );
    loadPhrases( "DrumSolos", m_drumSolos );
    loadPhrases( "BigRockEndings", m_bigRockEndings );
    loadPhrases( "DrumRolls", m_drumRolls );
    loadPhrases( "DrumDoubleRolls", m_drumDoubleRolls );
    // Files from before the reduced charts were imported have none: those songs are Expert only.
    for( int difficulty = 0; difficulty < kReducedDifficulties; ++difficulty )
    {
        m_reducedNotes[difficulty].clear();
        if( inJson.contains( kReducedNoteKeys[difficulty] ) )
        {
            LoadReducedNotes( inJson[kReducedNoteKeys[difficulty]], m_reducedNotes[difficulty] );
        }
    }
    for( int sample = 0; sample < static_cast<int>( AssistSample::Count ); ++sample )
    {
        m_practiceAssist[sample].clear();
        if( inJson.contains( "PracticeAssist" ) && inJson["PracticeAssist"].is_object() && inJson["PracticeAssist"].contains( kAssistKeys[sample] )
            && inJson["PracticeAssist"][kAssistKeys[sample]].is_array() )
        {
            for( const json& time : inJson["PracticeAssist"][kAssistKeys[sample]] )
            {
                if( time.is_number() ) m_practiceAssist[sample].push_back( time.get<float>() );
            }
        }
    }
    m_authored = inJson.contains( "Authored" ) && inJson["Authored"].is_boolean() && inJson["Authored"].get<bool>();
}


namespace
{
    void SaveCues( const std::vector<TimedCueData>& inCues, json& outJson )
    {
        outJson = json::array();
        for( const TimedCueData& cue : inCues )
        {
            outJson.push_back( json::array( { cue.m_time, cue.m_name } ) );
        }
    }


    void LoadCues( const json& inJson, const char* inKey, std::vector<TimedCueData>& outCues )
    {
        if( !inJson.contains( inKey ) || !inJson[inKey].is_array() )
        {
            return;
        }
        for( const json& cue : inJson[inKey] )
        {
            if( cue.is_array() && cue.size() >= 2 && cue[0].is_number() && cue[1].is_string() )
            {
                outCues.push_back( TimedCueData{ cue[0].get<float>(), cue[1].get<std::string>() } );
            }
        }
    }
}


void VenueData::Save( json& outJson ) const
{
    // Compact rows: [time, value] per event, so a chart's few hundred cues stay readable.
    outJson = json::object();
    if( !m_lighting.empty() ) SaveCues( m_lighting, outJson["Lighting"] );
    if( !m_sections.empty() ) SaveCues( m_sections, outJson["Sections"] );
    if( !m_story.empty() ) SaveCues( m_story, outJson["Story"] );
    if( !m_crowd.empty() ) SaveCues( m_crowd, outJson["Crowd"] );
    if( !m_keyframes.empty() )
    {
        json& keyframes = outJson["Keyframes"];
        for( const KeyframeData& keyframe : m_keyframes )
        {
            keyframes.push_back( json::array( { keyframe.m_time, static_cast<int>( keyframe.m_step ) } ) );
        }
    }
    if( !m_fog.empty() )
    {
        json& fog = outJson["Fog"];
        for( const FogData& change : m_fog )
        {
            fog.push_back( json::array( { change.m_time, change.m_on ? 1 : 0 } ) );
        }
    }
    if( !m_bonusFx.empty() )
    {
        outJson["BonusFx"] = m_bonusFx;
    }
    if( !m_spotlights.empty() )
    {
        json& spotlights = outJson["Spotlights"];
        for( const SpotlightData& spot : m_spotlights )
        {
            spotlights.push_back( json::array( { spot.m_start, spot.m_end, spot.m_slot } ) );
        }
    }
    if( !m_cameras.empty() ) SaveCues( m_cameras, outJson["Cameras"] );
    if( !m_mvCameras.empty() ) SaveCues( m_mvCameras, outJson["MvCameras"] );
    if( !m_postFx.empty() ) SaveCues( m_postFx, outJson["PostFx"] );
    if( !m_mvPostFx.empty() ) SaveCues( m_mvPostFx, outJson["MvPostFx"] );
    const auto saveSpans = []( const std::vector<SpanData>& inSpans, json& outRows, bool inMember ) {
        outRows = json::array();
        for( const SpanData& span : inSpans )
        {
            outRows.push_back( inMember ? json::array( { span.m_start, span.m_end, span.m_member } ) : json::array( { span.m_start, span.m_end } ) );
        }
    };
    if( !m_singalong.empty() ) saveSpans( m_singalong, outJson["Singalong"], true );
    if( !m_vocalNotes.empty() ) saveSpans( m_vocalNotes, outJson["VocalNotes"], false );
    for( int member = 0; member < MemberCount; ++member )
    {
        if( !m_bandStates[member].empty() )
        {
            SaveCues( m_bandStates[member], outJson["Band"][MemberName( member )] );
        }
    }
    if( !m_drumHits.empty() )
    {
        // [time, limb, piece, soft]
        json& hits = outJson["DrumHits"];
        for( const DrumHitData& hit : m_drumHits )
        {
            hits.push_back( json::array( { hit.m_time, static_cast<int>( hit.m_limb ), static_cast<int>( hit.m_piece ), hit.m_soft ? 1 : 0 } ) );
        }
    }
    if( !m_hiHatOpen.empty() ) saveSpans( m_hiHatOpen, outJson["HiHatOpen"], false );
    if( !m_guitarStrums.empty() ) outJson["GuitarStrums"] = m_guitarStrums;
    if( !m_bassStrums.empty() ) outJson["BassStrums"] = m_bassStrums;
    if( !m_keysStrums.empty() ) outJson["KeysStrums"] = m_keysStrums;
    if( !m_guitarFrets.empty() ) saveSpans( m_guitarFrets, outJson["GuitarFrets"], true );
    if( !m_bassFrets.empty() ) saveSpans( m_bassFrets, outJson["BassFrets"], true );
    if( !m_guitarSolos.empty() ) saveSpans( m_guitarSolos, outJson["GuitarSolos"], false );
    if( !m_guitarOpenNotes.empty() ) saveSpans( m_guitarOpenNotes, outJson["GuitarOpenNotes"], false );
    if( !m_bassOpenNotes.empty() ) saveSpans( m_bassOpenNotes, outJson["BassOpenNotes"], false );
    // Keys rows are [start, end, key].
    if( !m_keysLeftHand.empty() ) saveSpans( m_keysLeftHand, outJson["KeysLeftHand"], true );
    if( !m_keysRightHand.empty() ) saveSpans( m_keysRightHand, outJson["KeysRightHand"], true );
    if( !m_lyrics.empty() ) SaveCues( m_lyrics, outJson["Lyrics"] );
    if( !m_vocalPhrases.empty() ) saveSpans( m_vocalPhrases, outJson["VocalPhrases"], false );
    if( !m_vocalPercussion.empty() ) outJson["VocalPercussion"] = m_vocalPercussion;
    if( !m_vocalCues.empty() ) SaveCues( m_vocalCues, outJson["VocalCues"] );
    for( int part = 0; part < kHarmonyParts; ++part )
    {
        const std::string name = "Harmony" + std::to_string( part + 1 );
        if( !m_harmonyNotes[part].empty() ) saveSpans( m_harmonyNotes[part], outJson[name + "Notes"], false );
        if( !m_harmonyLyrics[part].empty() ) SaveCues( m_harmonyLyrics[part], outJson[name + "Lyrics"] );
    }
    if( !m_guitarMaps.empty() ) SaveCues( m_guitarMaps, outJson["GuitarMaps"] );
    if( !m_bassMaps.empty() ) SaveCues( m_bassMaps, outJson["BassMaps"] );
    if( !m_songEvents.empty() ) SaveCues( m_songEvents, outJson["SongEvents"] );
}


const char* VenueData::MemberName( int inMember )
{
    switch( inMember )
    {
    case Drums: return "drums";
    case Guitar: return "guitar";
    case Bass: return "bass";
    case Vocals: return "vocals";
    case Keys: return "keys";
    default: return "";
    }
}


void VenueData::Load( const json& inJson )
{
    LoadCues( inJson, "Lighting", m_lighting );
    LoadCues( inJson, "Sections", m_sections );
    LoadCues( inJson, "Story", m_story );
    LoadCues( inJson, "Crowd", m_crowd );
    const auto rows = [&inJson]( const char* inKey ) -> const json* {
        return inJson.contains( inKey ) && inJson[inKey].is_array() ? &inJson[inKey] : nullptr;
    };
    if( const json* keyframes = rows( "Keyframes" ) )
    {
        for( const json& row : *keyframes )
        {
            if( row.is_array() && row.size() >= 2 && row[0].is_number() && row[1].is_number() )
            {
                m_keyframes.push_back( KeyframeData{ row[0].get<float>(), static_cast<Keyframe>( std::clamp( row[1].get<int>(), 0, 2 ) ) } );
            }
        }
    }
    if( const json* fog = rows( "Fog" ) )
    {
        for( const json& row : *fog )
        {
            if( row.is_array() && row.size() >= 2 && row[0].is_number() && row[1].is_number() )
            {
                m_fog.push_back( FogData{ row[0].get<float>(), row[1].get<int>() != 0 } );
            }
        }
    }
    if( const json* bonus = rows( "BonusFx" ) )
    {
        for( const json& time : *bonus )
        {
            if( time.is_number() )
            {
                m_bonusFx.push_back( time.get<float>() );
            }
        }
    }
    if( const json* spotlights = rows( "Spotlights" ) )
    {
        for( const json& row : *spotlights )
        {
            if( row.is_array() && row.size() >= 3 && row[0].is_number() && row[1].is_number() && row[2].is_number() )
            {
                m_spotlights.push_back( SpotlightData{ row[0].get<float>(), row[1].get<float>(), std::clamp( row[2].get<int>(), 0, 4 ) } );
            }
        }
    }
    LoadCues( inJson, "Cameras", m_cameras );
    LoadCues( inJson, "MvCameras", m_mvCameras );
    LoadCues( inJson, "PostFx", m_postFx );
    LoadCues( inJson, "MvPostFx", m_mvPostFx );
    const auto loadSpans = [&rows]( const char* inKey, std::vector<SpanData>& outSpans ) {
        if( const json* spans = rows( inKey ) )
        {
            for( const json& row : *spans )
            {
                if( row.is_array() && row.size() >= 2 && row[0].is_number() && row[1].is_number() )
                {
                    const int member = row.size() >= 3 && row[2].is_number() ? std::clamp( row[2].get<int>(), 0, MemberCount - 1 ) : 0;
                    outSpans.push_back( SpanData{ row[0].get<float>(), row[1].get<float>(), member } );
                }
            }
        }
    };
    loadSpans( "Singalong", m_singalong );
    loadSpans( "VocalNotes", m_vocalNotes );
    loadSpans( "GuitarSolos", m_guitarSolos );
    loadSpans( "HiHatOpen", m_hiHatOpen );
    if( inJson.contains( "Band" ) && inJson["Band"].is_object() )
    {
        for( int member = 0; member < MemberCount; ++member )
        {
            LoadCues( inJson["Band"], MemberName( member ), m_bandStates[member] );
        }
    }
    if( const json* hits = rows( "DrumHits" ) )
    {
        for( const json& row : *hits )
        {
            if( row.is_array() && row.size() >= 3 && row[0].is_number() && row[1].is_number() && row[2].is_number() )
            {
                DrumHitData hit;
                hit.m_time = row[0].get<float>();
                hit.m_limb = static_cast<Limb>( std::clamp( row[1].get<int>(), 0, 3 ) );
                hit.m_piece = static_cast<DrumPiece>( std::clamp( row[2].get<int>(), 0, static_cast<int>( DrumPiece::HiHatPedal ) ) );
                hit.m_soft = row.size() >= 4 && row[3].is_number() && row[3].get<int>() != 0;
                m_drumHits.push_back( hit );
            }
        }
    }
    const auto loadTimes = [&rows]( const char* inKey, std::vector<float>& outTimes ) {
        if( const json* times = rows( inKey ) )
        {
            for( const json& time : *times )
            {
                if( time.is_number() ) outTimes.push_back( time.get<float>() );
            }
        }
    };
    loadTimes( "GuitarStrums", m_guitarStrums );
    loadTimes( "BassStrums", m_bassStrums );
    loadTimes( "KeysStrums", m_keysStrums );
    // Fret rows are [time, time, position]: a span of no length, the position as its member.
    const auto loadFrets = [&rows]( const char* inKey, std::vector<SpanData>& outFrets ) {
        if( const json* frets = rows( inKey ) )
        {
            for( const json& row : *frets )
            {
                if( row.is_array() && row.size() >= 3 && row[0].is_number() && row[2].is_number() )
                {
                    outFrets.push_back( SpanData{ row[0].get<float>(), row[0].get<float>(), std::clamp( row[2].get<int>(), 0, 19 ) } );
                }
            }
        }
    };
    loadFrets( "GuitarFrets", m_guitarFrets );
    loadFrets( "BassFrets", m_bassFrets );
    loadSpans( "GuitarOpenNotes", m_guitarOpenNotes );
    loadSpans( "BassOpenNotes", m_bassOpenNotes );
    for( SpanData& open : m_guitarOpenNotes ) open.m_member = Guitar;
    for( SpanData& open : m_bassOpenNotes ) open.m_member = Bass;
    const auto loadKeys = [&rows]( const char* inKey, std::vector<SpanData>& outKeys ) {
        if( const json* keys = rows( inKey ) )
        {
            for( const json& row : *keys )
            {
                if( row.is_array() && row.size() >= 3 && row[0].is_number() && row[1].is_number() && row[2].is_number() )
                {
                    outKeys.push_back( SpanData{ row[0].get<float>(), row[1].get<float>(), std::clamp( row[2].get<int>(), 0, kKeysRange - 1 ) } );
                }
            }
        }
    };
    loadKeys( "KeysLeftHand", m_keysLeftHand );
    loadKeys( "KeysRightHand", m_keysRightHand );
    LoadCues( inJson, "SongEvents", m_songEvents );
    LoadCues( inJson, "Lyrics", m_lyrics );
    loadSpans( "VocalPhrases", m_vocalPhrases );
    loadTimes( "VocalPercussion", m_vocalPercussion );
    LoadCues( inJson, "VocalCues", m_vocalCues );
    for( int part = 0; part < kHarmonyParts; ++part )
    {
        const std::string name = "Harmony" + std::to_string( part + 1 );
        loadSpans( ( name + "Notes" ).c_str(), m_harmonyNotes[part] );
        LoadCues( inJson, ( name + "Lyrics" ).c_str(), m_harmonyLyrics[part] );
    }
    LoadCues( inJson, "GuitarMaps", m_guitarMaps );
    LoadCues( inJson, "BassMaps", m_bassMaps );
}

void TrackData::LoadNoteData()
{
    // #TODO: Temp, might be a custom format charted file
    Path noteDataFile( m_directory + "/NoteData.txt" );
    if( !noteDataFile.Exists )
    {
        return;
    }

    File metaFile( noteDataFile );
    json Root = json::parse( metaFile.Read() );

    ME_ASSERT_MSG( !Root.empty(), "Trying to read an empty track file." );

    OnLoadNoteData( Root );
}


int TrackVerification::Count( TrackIssue::Level inLevel ) const
{
    return static_cast<int>( std::count_if( m_issues.begin(), m_issues.end(), [inLevel]( const TrackIssue& inIssue ) { return inIssue.m_level == inLevel; } ) );
}


bool TrackVerification::Has( const std::string& inCode ) const
{
    return std::any_of( m_issues.begin(), m_issues.end(), [&inCode]( const TrackIssue& inIssue ) { return inIssue.m_code == inCode; } );
}


int TrackVerification::Worst() const
{
    int worst = -1;
    for( const TrackIssue& issue : m_issues ) worst = std::max( worst, static_cast<int>( issue.m_level ) );
    return worst;
}


namespace
{
    std::string VerifyLower( std::string inText )
    {
        for( char& c : inText ) c = static_cast<char>( std::tolower( static_cast<unsigned char>( c ) ) );
        return inText;
    }


    std::string VerifyExtension( const std::string& inFileName )
    {
        const size_t dot = inFileName.find_last_of( '.' );
        return dot == std::string::npos ? std::string() : VerifyLower( inFileName.substr( dot + 1 ) );
    }


    std::string VerifyBaseName( const std::string& inFileName )
    {
        return VerifyLower( inFileName.substr( 0, inFileName.find_last_of( '.' ) ) );
    }


    bool VerifyIsAudio( const std::string& inFileName )
    {
        const std::string extension = VerifyExtension( inFileName );
        return extension == "ogg" || extension == "opus" || extension == "mp3" || extension == "wav" || extension == "flac";
    }
}


bool TrackVerify::IsMetronomeFile( const std::string& inFileName )
{
    if( !VerifyIsAudio( inFileName ) ) return false;
    const std::string name = VerifyBaseName( inFileName );
    for( const char* word : { "click", "metronome", "countin", "count-in", "count_in", "count in" } )
    {
        if( name.find( word ) != std::string::npos ) return true;
    }
    return false;
}


bool TrackVerify::IsPlayedStem( const std::string& inFileName )
{
    // AudioPack's list: these names, as .ogg only.
    const std::string name = VerifyLower( inFileName );
    for( const char* stem : { "crowd.ogg", "drums.ogg", "drums_1.ogg", "drums_2.ogg", "drums_3.ogg", "drums_4.ogg", "guitar.ogg", "vocals.ogg", "rhythm.ogg", "keys.ogg", "bass.ogg" } )
    {
        if( name == stem ) return true;
    }
    return false;
}


TrackVerification TrackVerify::Check( const TrackData& inTrack, const std::vector<std::string>& inFiles )
{
    TrackVerification result;
    const auto add = [&result]( TrackIssue::Level inLevel, const char* inCode, const std::string& inText )
    {
        result.m_issues.push_back( { inLevel, inCode, inText } );
    };
    const auto hasFile = [&inFiles]( const std::string& inName )
    {
        const std::string name = VerifyLower( inName );
        return !name.empty() && std::any_of( inFiles.begin(), inFiles.end(), [&name]( const std::string& inFile ) { return VerifyLower( inFile ) == name; } );
    };

    // The chart.
    if( inTrack.m_noteCount <= 0 )
    {
        add( TrackIssue::Level::Error, "no-notes", "The chart has no notes" );
    }
    else if( inTrack.m_duration > 1.f && inTrack.m_noteCount / inTrack.m_duration < 0.25f )
    {
        add( TrackIssue::Level::Warning, "few-notes", "Very few notes for its length (" + std::to_string( inTrack.m_noteCount ) + "): the chart may be unfinished" );
    }
    if( !hasFile( "NoteData.txt" ) )
    {
        add( TrackIssue::Level::Error, "no-note-file", "NoteData.txt is missing" );
    }

    // The audio.
    int playedStems = 0;
    bool drumStems = false;
    for( const std::string& file : inFiles )
    {
        if( !IsPlayedStem( file ) ) continue;
        ++playedStems;
        drumStems = drumStems || VerifyLower( file ).rfind( "drums", 0 ) == 0;
    }
    const bool hasSong = hasFile( inTrack.m_trackFileName );
    if( inTrack.m_trackFileName.empty() )
    {
        add( playedStems > 0 ? TrackIssue::Level::Warning : TrackIssue::Level::Error, "no-audio-name", "No audio file is named (TrackFileName)" );
    }
    else if( !hasSong )
    {
        add( playedStems > 0 ? TrackIssue::Level::Warning : TrackIssue::Level::Error, "audio-missing",
            "Audio file \"" + inTrack.m_trackFileName + "\" is missing" + ( playedStems > 0 ? " (only its stems will play)" : ": the song is silent" ) );
    }
    // A song file named for a title with "click" in it is not a click track.
    const std::string title = VerifyLower( inTrack.m_trackName );
    const auto namedForTitle = [&title]( const std::string& inFile )
    {
        return !title.empty() && VerifyBaseName( inFile ).find( title ) != std::string::npos;
    };
    for( const std::string& file : inFiles )
    {
        if( !IsMetronomeFile( file ) || namedForTitle( file ) ) continue;
        const bool isSong = VerifyLower( file ) == VerifyLower( inTrack.m_trackFileName );
        if( isSong || IsPlayedStem( file ) )
        {
            add( TrackIssue::Level::Error, "metronome-stem", "Stem \"" + file + "\" is a metronome and plays with the song" );
        }
        else
        {
            add( TrackIssue::Level::Warning, "metronome-file", "Metronome file \"" + file + "\" is in the folder (not played)" );
        }
    }
    for( const std::string& file : inFiles )
    {
        // Stems the pack would play if they were .ogg.
        if( VerifyIsAudio( file ) && !IsPlayedStem( file ) && IsPlayedStem( VerifyBaseName( file ) + ".ogg" ) )
        {
            add( TrackIssue::Level::Warning, "stem-format", "Stem \"" + file + "\" isn't .ogg and won't play" );
        }
    }
    if( !drumStems && ( hasSong || playedStems > 0 ) )
    {
        add( TrackIssue::Level::Note, "no-drum-stems", "No separate drum stems: the drums can't be muted" );
    }
    if( inTrack.m_duration <= 1.f )
    {
        add( TrackIssue::Level::Warning, "no-duration", "The song's length is unknown" );
    }

    // The metadata.
    if( inTrack.m_trackName.empty() ) add( TrackIssue::Level::Error, "no-title", "No title" );
    if( inTrack.m_artistName.empty() ) add( TrackIssue::Level::Warning, "no-artist", "No artist" );
    if( inTrack.m_year <= 0 ) add( TrackIssue::Level::Warning, "no-year", "No year" );
    if( inTrack.m_albumArtFilename.empty() ) add( TrackIssue::Level::Warning, "no-art", "No album art" );
    else if( !hasFile( inTrack.m_albumArtFilename ) ) add( TrackIssue::Level::Warning, "art-missing", "Album art \"" + inTrack.m_albumArtFilename + "\" is missing" );
    if( inTrack.m_bpm <= 0 ) add( TrackIssue::Level::Warning, "no-bpm", "No tempo (BPM)" );
    if( inTrack.m_albumName.empty() ) add( TrackIssue::Level::Note, "no-album", "No album" );
    if( inTrack.m_genre.empty() ) add( TrackIssue::Level::Note, "no-genre", "No genre" );
    if( inTrack.m_dlcSource.empty() ) add( TrackIssue::Level::Note, "no-source", "No source tag (DLCSource)" );

    std::stable_sort( result.m_issues.begin(), result.m_issues.end(), []( const TrackIssue& inA, const TrackIssue& inB ) { return inA.m_level > inB.m_level; } );
    return result;
}


TrackVerification TrackVerify::Check( const TrackData& inTrack )
{
    std::vector<std::string> files;
    std::error_code error;
    for( std::filesystem::directory_iterator it( inTrack.GetDirectory(), error ), end; !error && it != end; it.increment( error ) )
    {
        if( it->is_regular_file( error ) ) files.push_back( it->path().filename().generic_string() );
    }
    return Check( inTrack, files );
}
