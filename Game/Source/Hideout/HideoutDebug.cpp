// The hideout's debug menu (F2 in the main menu; Docs/Hideout-and-Progression.md → Debug menu): the
// room, its items, the gigs and lesson steps, campaign songs beaten one by one, song records and
// the record collection, the time of day and the band's name, changed on the spot, so every stage of the journey can be looked at without playing to it. The player's own
// profile is copied aside before the first change (Profile.debug-backup.json beside it) and its
// Restore button puts it back.
#include "Hideout/Hideout.h"
#include "CLog.h"
#include "Config/PlayerProfile.h"
#include "CoreGame/Progression.h"
#include "CoreGame/TrackList.h"
#include "Cores/UI/RmlUiCore.h"
#include "Global/TrackRadio.h"
#include "UI/UIModelUtils.h"
#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>

namespace
{
    // Beside the profile: "Profile.json" keeps its copy in "Profile.debug-backup.json".
    std::string BackupFile()
    {
        const std::string& file = PlayerProfile::GetInstance().File();
        if( file.empty() )
        {
            return std::string();
        }
        const std::filesystem::path path( file );
        return ( path.parent_path() / ( path.stem().string() + ".debug-backup.json" ) ).string();
    }


    bool HasBackup()
    {
        const std::string file = BackupFile();
        std::error_code error;
        return !file.empty() && std::filesystem::exists( file, error );
    }


    // The player's profile, once, before the debug menu changes it.
    void KeepBackup()
    {
        const std::string file = BackupFile();
        if( file.empty() || HasBackup() )
        {
            return;
        }
        std::ofstream out( file, std::ios::binary | std::ios::trunc );
        out << PlayerProfile::GetInstance().ToJson().dump( 1 );
        if( !out )
        {
            YIKES( "Hideout debug: couldn't write " + file );
        }
    }


    const char* kBandNames[] = { "The Rimshots", "Paradiddle Riot", "Lawnmower Money", "Blast Beat Bakery", "Ghost Notes", "Cracked Crash" };


    std::string Percent( double inAccuracy )
    {
        char text[32];
        std::snprintf( text, sizeof( text ), "%.1f%%", inAccuracy );
        return text;
    }


    const char* FormatName( RecordFormat inFormat )
    {
        switch( inFormat )
        {
        case RecordFormat::Tape: return "TAPE";
        case RecordFormat::Vinyl: return "VINYL";
        case RecordFormat::Gold: return "GOLD";
        default: return "not owned";
        }
    }


    const TrackData* FindTrack( const std::vector<TrackData>& inTracks, const std::string& inKey )
    {
        const auto track = std::find_if( inTracks.begin(), inTracks.end(), [&inKey]( const TrackData& inTrack ) { return TrackDatabase::FavoriteKey( inTrack ) == inKey; } );
        return track == inTracks.end() ? nullptr : &*track;
    }


    // The song key of a story set's song in the library ("" when it has no chart).
    std::string StorySongKey( const Progression& inProgression, const ProgressionStorySet& inSet, int inSong, const std::vector<TrackData>& inTracks )
    {
        const std::vector<int> setlist = inProgression.StorySetlist( inSet, inTracks );
        if( inSong < 0 || inSong >= static_cast<int>( setlist.size() ) || setlist[inSong] < 0 || setlist[inSong] >= static_cast<int>( inTracks.size() ) )
        {
            return std::string();
        }
        return TrackDatabase::FavoriteKey( inTracks[static_cast<size_t>( setlist[inSong] )] );
    }


    // A song's record in the profile's JSON (PlayerProfile::ToJson's "Songs"), made when there is
    // none. Only a play writes a record otherwise, and only upward, so the debug menu sets records
    // outright on the JSON and reads the profile back from it.
    json& SongEntry( json& ioRoot, const std::string& inKey )
    {
        json& songs = ioRoot["Songs"];
        if( !songs.is_object() )
        {
            songs = json::object();
        }
        if( !songs.contains( inKey ) || !songs[inKey].is_object() )
        {
            songs[inKey] = { { "Plays", 0 }, { "BestScore", 0 }, { "BestAccuracy", 0.0 }, { "BestCombo", 0 }, { "FullCombo", false }, { "LastPlayed", PlayerProfile::NowUtc() } };
        }
        return songs[inKey];
    }


    // Song inSong of the set beaten as a run at inAccuracy would beat it: banked and beaten.
    void BeatStorySong( PlayerProfile& ioProfile, const ProgressionStorySet& inSet, int inSong, double inAccuracy )
    {
        PlayerProfile::StoryRecord& record = ioProfile.Story[inSet.Id];
        if( record.Banked.size() <= static_cast<size_t>( inSong ) )
        {
            record.Banked.resize( static_cast<size_t>( inSong ) + 1, -1.0 );
        }
        record.Banked[inSong] = std::max( record.Banked[inSong], inAccuracy );
        record.SetBeaten( inSong );
    }


    // Song inSong of the set not beaten, and the set not passed. A passed set counts every song
    // as beaten (Progression::StorySongBeaten), so its other songs are written down as beaten
    // first: only this one is taken back. Its best stays banked.
    void UnbeatStorySong( PlayerProfile& ioProfile, const ProgressionStorySet& inSet, int inSong )
    {
        const auto found = ioProfile.Story.find( inSet.Id );
        if( found == ioProfile.Story.end() )
        {
            return;
        }
        PlayerProfile::StoryRecord& record = found->second;
        if( record.Passed )
        {
            for( int song = 0; song < static_cast<int>( inSet.Songs.size() ); ++song )
            {
                record.SetBeaten( song );
            }
            record.Passed = false;
        }
        record.SetBeaten( inSong, false );
    }
}


void Hideout::DebugRefresh()
{
    // The campaign and records rows (DebugUpdate shows them).
    m_debugDirty = false;
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    const std::vector<TrackData>& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    const auto& sets = progression.StorySets();
    m_debugRows.clear();
    m_debugSetName = "No story sets";
    if( !sets.empty() )
    {
        if( m_debugSet < 0 || m_debugSet >= static_cast<int>( sets.size() ) )
        {
            // The player's next set: the first open one not passed yet.
            m_debugSet = 0;
            for( int i = 0; i < static_cast<int>( sets.size() ); ++i )
            {
                if( progression.StoryOpen( sets[i], profile ) && !progression.StoryPassed( sets[i], profile ) )
                {
                    m_debugSet = i;
                    break;
                }
            }
        }
        const ProgressionStorySet& set = sets[m_debugSet];
        const char* state = progression.StoryPassed( set, profile ) ? "passed" : progression.StoryOpen( set, profile ) ? "open" : "not booked";
        m_debugSetName = std::to_string( m_debugSet + 1 ) + " of " + std::to_string( sets.size() ) + ": " + set.Name + " (" + state + ", beat at " + Percent( set.PassAccuracy ) + ")";
        const std::vector<int> setlist = progression.StorySetlist( set, tracks );
        for( int song = 0; song < static_cast<int>( set.Songs.size() ); ++song )
        {
            DebugSongRow row;
            const int track = song < static_cast<int>( setlist.size() ) ? setlist[song] : -1;
            row.Key = track >= 0 && track < static_cast<int>( tracks.size() ) ? TrackDatabase::FavoriteKey( tracks[static_cast<size_t>( track )] ) : std::string();
            row.Name = std::to_string( song + 1 ) + ". " + set.Songs[song].Title;
            row.Beaten = Progression::StorySongBeaten( set, song, profile );
            const double best = Progression::StorySongBest( set, song, profile );
            row.State = row.Beaten ? "BEATEN" : progression.StorySongOpen( set, song, profile ) ? "OPEN" : "LOCKED";
            if( best >= 0.0 )
            {
                row.State += ", best " + Percent( best );
            }
            if( row.Key.empty() )
            {
                row.State += ", no chart";
            }
            m_debugRows.push_back( row );
        }
    }

    const std::vector<RecordEntry> collection = progression.Collection( profile, tracks );
    int counts[kRecordFormats] = {};
    const RecordEntry* picked = nullptr;
    for( const RecordEntry& entry : collection )
    {
        ++counts[static_cast<int>( entry.Format )];
        if( entry.Key == m_debugSong )
        {
            picked = &entry;
        }
    }
    m_debugOwnedLine = std::to_string( collection.size() ) + " owned: " + std::to_string( counts[static_cast<int>( RecordFormat::Tape )] ) + " tapes, "
        + std::to_string( counts[static_cast<int>( RecordFormat::Vinyl )] ) + " vinyl, " + std::to_string( counts[static_cast<int>( RecordFormat::Gold )] ) + " gold";

    if( m_debugSong.empty() )
    {
        m_debugSongLine = "No song picked: Pick a campaign song above, or the radio's song.";
        return;
    }
    const TrackData* track = FindTrack( tracks, m_debugSong );
    const std::string title = track ? track->m_trackName : m_debugSong;
    const PlayerProfile::SongRecord* record = profile.FindSong( m_debugSong );
    if( !record )
    {
        m_debugSongLine = title + ": never played";
        return;
    }
    m_debugSongLine = title + ": " + FormatName( picked ? picked->Format : RecordFormat::None ) + ", " + std::to_string( record->Plays ) + ( record->Plays == 1 ? " play" : " plays" ) + ", best "
        + Percent( record->BestAccuracy ) + ( record->FullCombo ? ", full combo" : "" );
}


void Hideout::DebugUpdate( RmlUiCore& inUi, const char* inModel )
{
    inUi.ModelSetNumber( inModel, "debug_open", m_debugOpen ? 1 : 0 );
    if( !m_debugOpen )
    {
        return;
    }
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();

    const auto& tiers = progression.Tiers();
    inUi.ModelSetListCount( inModel, "debug_rooms", static_cast<int>( tiers.size() ) );
    for( int i = 0; i < static_cast<int>( tiers.size() ); ++i )
    {
        std::string name = tiers[i].Name;
        if( name.rfind( "the ", 0 ) == 0 )
        {
            name = name.substr( 4 );
        }
        inUi.ModelSetItemNumber( inModel, "debug_rooms", i, "index", i );
        inUi.ModelSetItemNumber( inModel, "debug_rooms", i, "on", profile.HideoutTier == i ? 1 : 0 );
        inUi.ModelSetItemString( inModel, "debug_rooms", i, "name", name );
    }

    const auto& items = progression.Items();
    inUi.ModelSetListCount( inModel, "debug_items", static_cast<int>( items.size() ) );
    for( int i = 0; i < static_cast<int>( items.size() ); ++i )
    {
        inUi.ModelSetItemNumber( inModel, "debug_items", i, "index", i );
        inUi.ModelSetItemNumber( inModel, "debug_items", i, "on", profile.UnlockedItems.count( "item:" + items[i].Id ) > 0 ? 1 : 0 );
        inUi.ModelSetItemString( inModel, "debug_items", i, "name", items[i].Name );
        inUi.ModelSetItemString( inModel, "debug_items", i, "slot", items[i].Slot );
    }

    const auto& gigs = progression.Gigs();
    inUi.ModelSetListCount( inModel, "debug_gigs", static_cast<int>( gigs.size() ) );
    for( int i = 0; i < static_cast<int>( gigs.size() ); ++i )
    {
        inUi.ModelSetItemNumber( inModel, "debug_gigs", i, "index", i );
        inUi.ModelSetItemNumber( inModel, "debug_gigs", i, "on", profile.CompletedGigs.count( gigs[i].Id ) > 0 ? 1 : 0 );
        inUi.ModelSetItemString( inModel, "debug_gigs", i, "name", gigs[i].Name );
    }

    const auto& story = progression.StorySets();
    inUi.ModelSetListCount( inModel, "debug_story", static_cast<int>( story.size() ) );
    for( int i = 0; i < static_cast<int>( story.size() ); ++i )
    {
        inUi.ModelSetItemNumber( inModel, "debug_story", i, "index", i );
        inUi.ModelSetItemNumber( inModel, "debug_story", i, "on", progression.StoryPassed( story[i], profile ) ? 1 : 0 );
        inUi.ModelSetItemString( inModel, "debug_story", i, "name", std::to_string( i + 1 ) + ". " + story[i].Name );
    }

    const auto& steps = progression.LessonSteps();
    inUi.ModelSetListCount( inModel, "debug_steps", static_cast<int>( steps.size() ) );
    for( int i = 0; i < static_cast<int>( steps.size() ); ++i )
    {
        const auto passed = std::count_if( steps[i].Lessons.begin(), steps[i].Lessons.end(), [&profile]( const std::string& inLesson ) { return profile.LessonPassed( inLesson ); } );
        char count[32];
        std::snprintf( count, sizeof( count ), "%d/%d", static_cast<int>( passed ), static_cast<int>( steps[i].Lessons.size() ) );
        inUi.ModelSetItemNumber( inModel, "debug_steps", i, "index", i );
        inUi.ModelSetItemNumber( inModel, "debug_steps", i, "on", progression.StepDone( steps[i], profile ) ? 1 : 0 );
        inUi.ModelSetItemString( inModel, "debug_steps", i, "name", steps[i].Name );
        inUi.ModelSetItemString( inModel, "debug_steps", i, "count", count );
    }

    const int minutes = static_cast<int>( ClockSeconds() / 60.0 ) % ( 24 * 60 );
    char clock[48];
    std::snprintf( clock, sizeof( clock ), "%s, %02d:%02d on the room's clock", IsDay() ? "Day" : "Night", minutes / 60, minutes % 60 );
    inUi.ModelSetString( inModel, "debug_clock", clock );
    inUi.ModelSetNumber( inModel, "debug_time", static_cast<int>( TimeOverride() ) );
    inUi.ModelSetNumber( inModel, "debug_backup", HasBackup() ? 1 : 0 );
    inUi.ModelSetNumber( inModel, "debug_freelook", m_freeLook ? 1 : 0 );
    inUi.ModelSetString( inModel, "debug_status", m_debugStatus );

    if( m_debugDirty )
    {
        DebugRefresh();
    }
    inUi.ModelSetString( inModel, "debug_cset_name", m_debugSetName );
    inUi.ModelSetListCount( inModel, "debug_csongs", static_cast<int>( m_debugRows.size() ) );
    for( int i = 0; i < static_cast<int>( m_debugRows.size() ); ++i )
    {
        const DebugSongRow& row = m_debugRows[i];
        inUi.ModelSetItemNumber( inModel, "debug_csongs", i, "index", i );
        inUi.ModelSetItemNumber( inModel, "debug_csongs", i, "on", row.Beaten ? 1 : 0 );
        inUi.ModelSetItemNumber( inModel, "debug_csongs", i, "has", row.Key.empty() ? 0 : 1 );
        inUi.ModelSetItemNumber( inModel, "debug_csongs", i, "picked", !row.Key.empty() && row.Key == m_debugSong ? 1 : 0 );
        inUi.ModelSetItemString( inModel, "debug_csongs", i, "name", row.Name );
        inUi.ModelSetItemString( inModel, "debug_csongs", i, "state", row.State );
    }
    inUi.ModelSetString( inModel, "debug_song", m_debugSongLine );
    inUi.ModelSetString( inModel, "debug_owned", m_debugOwnedLine );
}


bool Hideout::DebugEvent( const std::string& inEvent, const json& inArgs, RmlUiCore& inUi, const char* inModel )
{
    // The campaign and records rows are worked out again after anything the menu does.
    m_debugDirty = true;
    if( inEvent == "debug_toggle" )
    {
        m_debugOpen = !m_debugOpen;
        return true;
    }
    if( !DebugAllowed() )
    {
        return true;
    }
    PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    const int index = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
    // Every change below is to the profile, which is saved: the player's own is copied aside first
    // (KeepBackup).
    const auto done = [this, &profile]( const std::string& inStatus, bool inReload, bool inEvaluate = false ) {
        profile.Save();
        m_debugStatus = inStatus;
        if( inReload )
        {
            Reload( inEvaluate );
        }
        INFO_FMT( "[Hideout]", "debug: %s", inStatus.c_str() );
        return true;
    };

    if( inEvent == "debug_room" && index >= 0 && index < static_cast<int>( progression.Tiers().size() ) )
    {
        KeepBackup();
        profile.HideoutTier = index;
        profile.SeenTier = index;
        return done( "Room: " + progression.Tiers()[index].Name, true );
    }
    if( inEvent == "debug_move_in" )
    {
        KeepBackup();
        // The room as if just moved into: the way in, and the boxes.
        profile.SeenTier = profile.HideoutTier - 1;
        return done( "Moving into " + ( progression.TierAt( profile.HideoutTier ) ? progression.TierAt( profile.HideoutTier )->Name : std::string( "the room" ) ), true );
    }
    if( inEvent == "debug_item" && index >= 0 && index < static_cast<int>( progression.Items().size() ) )
    {
        KeepBackup();
        const ProgressionItem& item = progression.Items()[index];
        const std::string key = "item:" + item.Id;
        if( profile.UnlockedItems.erase( key ) == 0 )
        {
            profile.UnlockedItems.insert( key );
            // Shown off as a new item would be.
            profile.NewItems = { item.Id };
            return done( "Unlocked " + item.Name, true );
        }
        return done( "Locked " + item.Name, true );
    }
    if( inEvent == "debug_items" )
    {
        KeepBackup();
        for( const ProgressionItem& item : progression.Items() )
        {
            if( index > 0 )
            {
                profile.UnlockedItems.insert( "item:" + item.Id );
            }
            else
            {
                profile.UnlockedItems.erase( "item:" + item.Id );
            }
        }
        return done( index > 0 ? "Every item unlocked" : "Every item locked", true );
    }
    if( inEvent == "debug_gig" && index >= 0 && index < static_cast<int>( progression.Gigs().size() ) )
    {
        KeepBackup();
        const ProgressionGig& gig = progression.Gigs()[index];
        const bool played = profile.CompletedGigs.erase( gig.Id ) == 0;
        if( played )
        {
            profile.CompletedGigs.insert( gig.Id );
        }
        return done( ( played ? "Played " : "Not played: " ) + gig.Name + " (Apply the rules to move up)", false );
    }
    if( inEvent == "debug_story" && index >= 0 && index < static_cast<int>( progression.StorySets().size() ) )
    {
        // Passed: every song beaten at 100%. Not: the set forgotten, its songs and all.
        KeepBackup();
        const ProgressionStorySet& set = progression.StorySets()[index];
        const bool passed = !progression.StoryPassed( set, profile );
        if( passed )
        {
            PlayerProfile::StoryRecord& record = profile.Story[set.Id];
            record.Banked.assign( set.Songs.size(), 100.0 );
            record.Beaten.assign( set.Songs.size(), true );
            record.Passed = true;
        }
        else
        {
            profile.Story.erase( set.Id );
        }
        return done( ( passed ? "Passed " : "Not passed: " ) + set.Name + " (Apply the rules for its rewards and room)", false );
    }
    const std::vector<TrackData>& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    const auto& sets = progression.StorySets();
    if( inEvent == "debug_cset" && !sets.empty() )
    {
        // Steps through the story sets shown in the campaign rows.
        const int count = static_cast<int>( sets.size() );
        const int step = static_cast<int>( UIModel::ArgNumber( inArgs, 0, 1.0 ) );
        m_debugSet = ( ( std::max( m_debugSet, 0 ) + step ) % count + count ) % count;
        m_debugStatus = "Showing story set " + std::to_string( m_debugSet + 1 );
        return true;
    }
    const ProgressionStorySet* shownSet = m_debugSet >= 0 && m_debugSet < static_cast<int>( sets.size() ) ? &sets[m_debugSet] : nullptr;
    const bool fromBoard = inEvent == "debug_gig_complete";
    if( fromBoard || inEvent == "debug_csong" )
    {
        // Beaten as a run at the set's pass mark would beat it (banked, beaten, a record of at
        // least that accuracy, so it is a tape), or not beaten any more.
        const ProgressionStorySet* set = fromBoard ? progression.FindStorySet( UIModel::ArgString( inArgs, 0 ) ) : shownSet;
        const int song = fromBoard ? static_cast<int>( UIModel::ArgNumber( inArgs, 1, -1.0 ) ) : index;
        if( !set || song < 0 || song >= static_cast<int>( set->Songs.size() ) )
        {
            return true;
        }
        const bool beaten = Progression::StorySongBeaten( *set, song, profile );
        if( fromBoard && ( beaten || !progression.StoryOpen( *set, profile ) ) )
        {
            return true;
        }
        KeepBackup();
        const std::string key = StorySongKey( progression, *set, song, tracks );
        const std::string name = set->Songs[song].Title;
        if( beaten )
        {
            UnbeatStorySong( profile, *set, song );
            return done( "Not beaten: " + name + " (its record stays; the set is not passed)", true );
        }
        BeatStorySong( profile, *set, song, set->PassAccuracy );
        if( !key.empty() )
        {
            json root = profile.ToJson();
            json& entry = SongEntry( root, key );
            entry["Plays"] = std::max( 1, entry.value( "Plays", 0 ) );
            entry["BestAccuracy"] = std::max( set->PassAccuracy, entry.value( "BestAccuracy", 0.0 ) );
            profile.FromJson( root );
            m_debugSong = key;
        }
        if( fromBoard )
        {
            const auto unlocks = progression.Evaluate( profile );
            profile.Save();
            if( std::any_of( unlocks.begin(), unlocks.end(), []( const ProgressionUnlock& unlock ) { return unlock.Kind == "tier" || unlock.Kind == "item"; } ) )
            {
                Reload( false );
            }
            FillGigs( inUi, inModel );
            return true;
        }
        const bool all = profile.Story[set->Id].AllBeaten( static_cast<int>( set->Songs.size() ) );
        return done( "Beaten: " + name + ( all ? " (Apply the rules to pass the set)" : "" ), true );
    }
    if( inEvent == "debug_cpick" && shownSet && index >= 0 && index < static_cast<int>( shownSet->Songs.size() ) )
    {
        const std::string key = StorySongKey( progression, *shownSet, index, tracks );
        m_debugSong = key;
        m_debugStatus = key.empty() ? "No chart for " + shownSet->Songs[index].Title : "Picked " + shownSet->Songs[index].Title;
        return true;
    }
    if( inEvent == "debug_radio_pick" )
    {
        const TrackData* playing = TrackRadio::GetInstance().GetCurrentTrack();
        m_debugSong = playing ? TrackDatabase::FavoriteKey( *playing ) : std::string();
        m_debugStatus = playing ? "Picked " + playing->m_trackName + " (the radio's)" : "The radio isn't playing anything";
        return true;
    }
    if( ( inEvent == "debug_plays" || inEvent == "debug_best" || inEvent == "debug_format" ) && m_debugSong.empty() )
    {
        m_debugStatus = "Pick a song first";
        return true;
    }
    if( inEvent == "debug_plays" )
    {
        KeepBackup();
        const int change = static_cast<int>( UIModel::ArgNumber( inArgs, 0, 1.0 ) );
        json root = profile.ToJson();
        json& entry = SongEntry( root, m_debugSong );
        entry["Plays"] = std::max( 0, entry.value( "Plays", 0 ) + change );
        const int plays = entry["Plays"].get<int>();
        profile.FromJson( root );
        return done( "Plays: " + std::to_string( plays ), true );
    }
    if( inEvent == "debug_best" )
    {
        // The best accuracy, set outright (a campaign song's beaten state is the rows' above).
        KeepBackup();
        const double best = std::clamp( UIModel::ArgNumber( inArgs, 0, 0.0 ), 0.0, 100.0 );
        json root = profile.ToJson();
        json& entry = SongEntry( root, m_debugSong );
        entry["Plays"] = std::max( 1, entry.value( "Plays", 0 ) );
        entry["BestAccuracy"] = best;
        profile.FromJson( root );
        return done( "Best accuracy: " + Percent( best ), true );
    }
    if( inEvent == "debug_format" && index >= 0 && index < kRecordFormats )
    {
        // The song on that format, its record set to just reach it (Progression.json's
        // "Collection" rules); a campaign song is beaten too, since only a beaten one is owned.
        // None forgets the song's record.
        KeepBackup();
        const RecordRules& rules = progression.CollectionRules();
        const RecordFormat format = static_cast<RecordFormat>( index );
        json root = profile.ToJson();
        if( format == RecordFormat::None )
        {
            if( root["Songs"].is_object() )
            {
                root["Songs"].erase( m_debugSong );
            }
            profile.FromJson( root );
            return done( "Forgot the song's record", true );
        }
        double accuracy = format == RecordFormat::Gold ? 100.0 : format == RecordFormat::Vinyl ? rules.Vinyl.Accuracy : rules.Tape.Accuracy;
        const ProgressionCampaignSong place = progression.CampaignSong( m_debugSong, tracks, profile );
        if( place.InCampaign() )
        {
            accuracy = std::max( accuracy, place.Set->PassAccuracy );
            BeatStorySong( profile, *place.Set, place.Song, accuracy );
            root = profile.ToJson();
        }
        json& entry = SongEntry( root, m_debugSong );
        entry["Plays"] = std::max( 1, entry.value( "Plays", 0 ) );
        entry["BestAccuracy"] = accuracy;
        entry["FullCombo"] = format == RecordFormat::Gold;
        profile.FromJson( root );
        return done( std::string( "Granted: " ) + FormatName( format ) + " at " + Percent( accuracy ) + ( place.InCampaign() ? " (and beaten)" : "" ), true );
    }
    if( inEvent == "debug_fill" )
    {
        // The collection to N records (-1: every library song): library songs the player doesn't
        // own get records, a few on vinyl and gold, with a spread of plays for the most-played
        // wall; or the latest library records are forgotten. Campaign songs are the rows' above.
        KeepBackup();
        const int target = index < 0 ? INT_MAX : index;
        const RecordRules& rules = progression.CollectionRules();
        const std::vector<RecordEntry> owned = progression.Collection( profile, tracks );
        int count = static_cast<int>( owned.size() );
        json root = profile.ToJson();
        if( count < target )
        {
            std::set<std::string> skip;
            for( const RecordEntry& entry : owned )
            {
                skip.insert( entry.Key );
            }
            const std::vector<ProgressionCampaignSong> places = progression.CampaignSongs( tracks, profile );
            const std::int64_t now = PlayerProfile::NowUtc();
            const int tapeSpread = std::max( 1, static_cast<int>( rules.Vinyl.Accuracy - rules.Tape.Accuracy ) );
            int added = 0;
            for( size_t i = 0; i < tracks.size() && count < target; ++i )
            {
                const TrackData& track = tracks[i];
                if( track.m_practice || track.m_calibration || ( i < places.size() && places[i].InCampaign() ) )
                {
                    continue;
                }
                const std::string key = TrackDatabase::FavoriteKey( track );
                if( !skip.insert( key ).second )
                {
                    continue;
                }
                const int n = added++;
                const bool gold = n % 12 == 11;
                const bool vinyl = !gold && n % 4 == 3;
                json& entry = SongEntry( root, key );
                entry["Plays"] = std::max( entry.value( "Plays", 0 ), 1 + ( n * 7 ) % 15 );
                entry["BestAccuracy"] = gold ? 100.0 : vinyl ? std::min( 99.9, rules.Vinyl.Accuracy + n % 9 ) : rules.Tape.Accuracy + ( n * 7 ) % tapeSpread;
                entry["FullCombo"] = gold;
                entry["LastPlayed"] = now - static_cast<std::int64_t>( n ) * 3600;
                ++count;
            }
        }
        else
        {
            for( auto entry = owned.rbegin(); entry != owned.rend() && count > target; ++entry )
            {
                if( !entry->Campaign && root["Songs"].is_object() )
                {
                    root["Songs"].erase( entry->Key );
                    --count;
                }
            }
        }
        profile.FromJson( root );
        const std::string why = index >= 0 && count < target ? " (no more library songs)" : index >= 0 && count > target ? " (the rest are campaign songs)" : "";
        return done( "Collection: " + std::to_string( count ) + " records" + why, true );
    }
    if( inEvent == "debug_step" && index >= 0 && index < static_cast<int>( progression.LessonSteps().size() ) )
    {
        KeepBackup();
        const ProgressionLessonStep& step = progression.LessonSteps()[index];
        const bool pass = !progression.StepDone( step, profile );
        for( const std::string& lesson : step.Lessons )
        {
            profile.SetLessonPassed( lesson, pass );
        }
        return done( ( pass ? "Passed " : "Unpassed " ) + step.Name + " (Apply the rules for its reward)", false );
    }
    if( inEvent == "debug_time" && index >= 0 && index <= static_cast<int>( TimeOfDay::Night ) )
    {
        TimeOverride() = static_cast<TimeOfDay>( index );
        m_debugStatus = index == 0 ? "Time: the clock's" : index == 1 ? "Time: day" : "Time: night";
        Reload( false );
        return true;
    }
    if( inEvent == "debug_evaluate" )
    {
        KeepBackup();
        const std::vector<ProgressionUnlock> unlocks = progression.Evaluate( profile );
        return done( unlocks.empty() ? "The rules: nothing new" : "The rules: " + std::to_string( unlocks.size() ) + " new things", true );
    }
    if( inEvent == "debug_intro" )
    {
        Choose( -1 );
        ReplayIntro();
        m_debugStatus = m_hasIntro ? "The way in" : "This room has no way in";
        return true;
    }
    if( inEvent == "debug_tour" )
    {
        Choose( -1 );
        Tour( {} );
        m_noticeShown = false;
        m_debugStatus = std::to_string( m_reveals.size() ) + " things on the tour";
        return true;
    }
    if( inEvent == "debug_overlay" )
    {
        m_overlayHidden = !m_overlayHidden;
        return true;
    }
    if( inEvent == "debug_freelook" )
    {
        SetFreeLook( !m_freeLook );
        m_debugStatus = m_freeLook ? "Free look: right-drag to look, WASD to move, Q/E down/up, Shift faster, wheel zooms, Esc leaves" : "Free look off";
        return true;
    }
    if( inEvent == "debug_funds" )
    {
        // The band fund: more of it, or none.
        KeepBackup();
        const std::int64_t amount = static_cast<std::int64_t>( UIModel::ArgNumber( inArgs, 0, 0.0 ) );
        if( amount > 0 )
        {
            BandFunds::Add( profile, amount );
        }
        else
        {
            profile.Funds = 0;
        }
        return done( "The band fund: " + BandFunds::Format( profile.Funds ), false );
    }
    if( inEvent == "debug_name" )
    {
        KeepBackup();
        // Round the names, then none.
        const int count = static_cast<int>( std::size( kBandNames ) );
        int next = 0;
        for( int i = 0; i < count; ++i )
        {
            if( profile.BandName == kBandNames[i] )
            {
                next = i + 1;
            }
        }
        profile.BandName = next < count ? kBandNames[next] : "";
        ApplyBandName();
        return done( profile.BandName.empty() ? "The band has no name" : "The band: " + profile.BandName, false );
    }
    if( inEvent == "debug_hire" )
    {
        KeepBackup();
        // Every seat filled with its audition's first candidate, or (all filled) everyone let go.
        // The looks the player gave them stay in the profile, for when they're back.
        bool all = true;
        for( const ProgressionAudition& audition : progression.Auditions() )
        {
            all = all && profile.BandMembers.count( audition.Seat ) > 0;
        }
        if( all )
        {
            profile.BandMembers.clear();
        }
        for( const ProgressionAudition& audition : progression.Auditions() )
        {
            if( !all && profile.BandMembers.count( audition.Seat ) == 0 && !audition.Candidates.empty() )
            {
                profile.BandMembers[audition.Seat] = audition.Candidates.front().Id;
            }
        }
        LeaveRoster( true );
        RebuildMembers();
        return done( all ? "The band: nobody hired" : "The band: every seat filled", false );
    }
    if( inEvent == "debug_reset" )
    {
        KeepBackup();
        // A new player: nothing done, the basement not moved into yet.
        profile.FromJson( json::object() );
        profile.SeenTier = -1;
        return done( "A new player", true, true );
    }
    if( inEvent == "debug_restore" )
    {
        const std::string file = BackupFile();
        std::ifstream in( file, std::ios::binary );
        const json saved = in ? json::parse( in, nullptr, false ) : json();
        if( !saved.is_object() )
        {
            m_debugStatus = "No profile to put back";
            return true;
        }
        profile.FromJson( saved );
        in.close();
        std::error_code error;
        std::filesystem::remove( file, error );
        return done( "Your own profile is back", true );
    }
    if( inEvent == "debug_reload" )
    {
        m_debugStatus = "Reloaded";
        Reload( false );
        return true;
    }
    return true;
}
