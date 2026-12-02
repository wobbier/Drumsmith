#include "TrackList.h"
#include <filesystem>
#include <algorithm>
#include "Core/Assert.h"
#include "CustomTrackDefineTest.h"
#include "JSON.h"
#include "Utils/StringUtils.h"
#include "CLog.h"
#include "Config/GameSettings.h"
#include "Global/TrackRadio.h"
#include <cctype>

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


LegacySongMetaData ConvertFromLegacy( const std::string& inTrackDirectory, TrackData& outNewTrack )
{
    // bro 💀 https://xkcd.com/927/
    LegacySongMetaData metadata = CustomTrackDefineTest::GetInstance().readSongMetaData( inTrackDirectory + "/song.ini" );

    outNewTrack.m_trackName = metadata.m_name;
    outNewTrack.m_artistName = metadata.m_artist;
    outNewTrack.m_genre = metadata.m_genre;
    outNewTrack.m_year = std::stoi( metadata.m_year );
    outNewTrack.m_icon = metadata.m_icon;
    if( metadata.m_previewStartTime > 0 )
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
    ME_ASSERT( albumArtPath.Exists );
    outNewTrack.m_albumArtPath = albumArtPath.GetLocalPathString();

    // I don't know how much this differs from chart to chart

    Path songFile( inTrackDirectory + "/song.ogg" );
    if( !songFile.Exists )
    {
        // opus will require some manual converting... as fmod doesn't support this type atm
        //outNewTrack.m_trackFileName = "song.opus";
        //outNewTrack.m_trackSourcePath = inTrackDirectory + "song.opus";
    }
    else
    {
        outNewTrack.m_trackFileName = "song.ogg";
        outNewTrack.m_trackSourcePath = inTrackDirectory + "/song.ogg";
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
    fs::path rootPath = Path( "Assets/DLC" ).FullPath;  // Replace with your directory path
    std::vector<Path> m_drumlessSongs;
    try
    {
        for( const auto& entry : fs::directory_iterator( rootPath ) )
        {
            if( entry.is_directory() )
            {
                // #TODO: Support CHART DLC files
                //bool chartFormat = fileExistsInDirectory( entry.path(), "notes.chart" );
                //if( chartFormat )
                //{
                //    //Path midiPath = Path( std::string( entry.path().u8string() ) );
                //    //    
                //    //if( !CustomTrackDefineTest::GetInstance().ParseMidi( midiPath ) )
                //    //{
                //    //    m_drumlessSongs.push_back( midiPath );
                //    //}
                //    continue;
                //}

                // #TODO: Do we even support OPUS? I would need to convert it for fmod...
                //bool opusFormat = fileExistsInDirectory( entry.path(), "song.opus" );
                //if( opusFormat )
                //{
                //    YIKES( entry.path().u8string().c_str() );
                //    continue;
                //}

                // Check for any Custom DLC from other formats
                //bool exists = fileExistsInDirectory( entry.path(), "song.ini" );
                //if( exists )
                //{
                //    Path chartFilePath = Path( entry.path().u8string() + "/notes.chart" );
                //    Song rbCustomTrack;
                //    if( chartFilePath.Exists )
                //    {
                //        rbCustomTrack = CustomTrackDefineTest::GetInstance().readSongFile( chartFilePath.FullPath );
                //    }
                //    TrackData newTrack = TrackData( Path( chartFilePath.GetDirectoryString() + "/NoteData.txt" ) );
                //
                //    m_trackList.m_tracks.push_back( ConvertFromLegacy( chartFilePath.GetDirectoryString(), rbCustomTrack, newTrack ) );
                //    //newTrack.Save();
                //}
                //else
                {
                    bool exists = fileExistsInDirectory( entry.path(), "TrackData.txt" );
                    if( exists )
                    {
                        LoadSongFolder( entry.path().generic_string() );
                    }
                    else if( entry.path().filename().generic_string() == kStoryFolder )
                    {
                        // Story mode's stand-ins (Tools/Story/make_stub_songs.py): a song folder each.
                        for( const auto& song : fs::directory_iterator( entry.path() ) )
                        {
                            if( song.is_directory() && fileExistsInDirectory( song.path(), "TrackData.txt" ) )
                            {
                                LoadSongFolder( song.path().generic_string() );
                            }
                        }
                    }
                    else if( entry.path().filename().generic_string().rfind( '.', 0 ) != 0 )
                    {
                        // Dot-folders (the DLC page's .catalogue art cache) aren't songs.
                        YIKES_FMT( "TrackData.txt doesn't exist for: %s", entry.path().u8string().c_str() );
                    }
                }
            }
        }
    }
    catch( fs::filesystem_error& e )
    {
        std::cout << e.what() << std::endl;
    }

    for( auto& path : m_drumlessSongs )
    {
        YIKES( path.FullPath.c_str() );
    }

    //for (auto& path : m_trackList.m_tracks)
    //{
    //    path.LoadNoteData();
    //    path.Save();
    //}
}


void TrackDatabase::LoadSongFolder( const std::string& inFolder )
{
    m_trackList.m_tracks.emplace_back( TrackData( Path( inFolder + "/TrackData.txt" ) ) );
    m_trackList.m_tracks.back().Load();

    Path trackPath( m_trackList.m_tracks.back().m_trackSourcePath );
    if( !trackPath.Exists )
    {
        YIKES_FMT( "Song does not exist in directory: %s", m_trackList.m_tracks.back().m_trackFileName.c_str() );
    }
}


bool TrackDatabase::RegisterNewTrack( const std::string& inDirectory )
{
    auto it = std::find_if( m_trackList.m_tracks.begin(), m_trackList.m_tracks.end(),
        [&]( const TrackData& track )
        {
            return track.m_trackSourcePath.rfind( inDirectory ) != std::string::npos;
        } );

    if( it != m_trackList.m_tracks.end() )
    {
        YIKES_FMT( "Track already registered for directory: %s", inDirectory.c_str() );
        return false;
    }

    m_trackList.m_tracks.emplace_back( TrackData( Path( "Assets/DLC/" + inDirectory + "/TrackData.txt" ) ) );
    m_trackList.m_tracks.back().Load();

    Path trackPath( m_trackList.m_tracks.back().m_trackSourcePath );
    if( !trackPath.Exists )
    {
        YIKES_FMT( "Song does not exist in directory: %s", m_trackList.m_tracks.back().m_trackFileName.c_str() );
    }
    m_needsSort = true;
    return true;
}

void TrackDatabase::ExportMidiTrackMetaData( bool inForce )
{
    fs::path rootPath = Path( "Assets/DLC" ).FullPath;
    try
    {
        for( const auto& entry : fs::directory_iterator( rootPath ) )
        {
            if( !entry.is_directory() )
            {
                continue;
            }

            // #TODO: Support MIDI DLC files
            bool midiFormat = fileExistsInDirectory( entry.path(), "notes.mid" );
            if( midiFormat )
            {
                Path midiPath = Path( std::string( entry.path().generic_string() ) );

                // Already converted: re-chart the notes (and beats) only, keeping the metadata a
                // player may have edited (preview marker, art, ...).
                if( fileExistsInDirectory( entry.path(), "TrackData.txt" ) )
                {
                    TrackData existing( Path( midiPath.FullPath + "/TrackData.txt" ) );
                    existing.Load();
                    // A chart edited by hand is the song's source of truth from then on.
                    existing.LoadNoteData();
                    if( existing.m_authored && !inForce )
                    {
                        BRUH_FMT( "Kept %s: edited in the Track Editor", entry.path().filename().string().c_str() );
                        continue;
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
                        BRUH_FMT( "Re-charted %s: %d notes, %d beats", entry.path().filename().string().c_str(), static_cast<int>( existing.m_noteData.size() ), static_cast<int>( existing.m_beats.size() ) );
                    }
                    continue;
                }

                TrackData newTrack = TrackData( Path( midiPath.FullPath + "/NoteData.txt" ) );
                LegacySongMetaData legacyTrack = ConvertFromLegacy( midiPath.FullPath, newTrack );
                if( CustomTrackDefineTest::GetInstance().ParseMidi( midiPath, newTrack, legacyTrack ) )
                {
                    m_trackList.m_tracks.push_back( newTrack );
                    m_trackList.m_tracks.back().Save();
                }
                //LegacySongMetaData metadata = CustomTrackDefineTest::GetInstance().readSongMetaData( midiPath.FullPath + "/song.ini" );
                //
                //json iniMetaData;
                //iniMetaData["TrackName"] = metadata.m_name;
                //
                //File iniOutput( Path( midiPath.FullPath + "/TrackData.txt" ) );
                //iniOutput.Write( iniMetaData.dump( 1, ' ', false, json::error_handler_t::replace ) );

                continue;
            }
        }
    }
    catch( fs::filesystem_error& e )
    {
        std::cout << e.what() << std::endl;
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
        std::sort( sortedTracks.begin(), sortedTracks.end(), [&trackList]( unsigned int& first, unsigned int& second )
            {
                return trackList[first].m_trackName < trackList[second].m_trackName;
            } );
        break;
    case TrackListSort::Artist:
        std::sort( sortedTracks.begin(), sortedTracks.end(), [&trackList]( unsigned int& first, unsigned int& second )
            {
                return trackList[first].m_artistName < trackList[second].m_artistName;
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
    m_needsSort = true;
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
}


std::string TrackDatabase::FavoriteKey( const TrackData& inTrack )
{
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
    if( inJson.contains( "DLCSource" ) )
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
    for( const char* stem : { "crowd.ogg", "drums.ogg", "drums_1.ogg", "drums_2.ogg", "drums_3.ogg", "drums_4.ogg", "guitar.ogg", "vocals.ogg", "rhythm.ogg", "keys.ogg" } )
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
