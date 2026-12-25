#include "PlayerProfile.h"
#include "CLog.h"
#include "Core/CommandLine.h"
#include "CoreGame/Practice.h"
#include "Path.h"
#include <algorithm>
#include <chrono>
#include <climits>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

namespace
{
    // The Version a profile says it is. One with none, or with one that isn't a number of 1 or
    // more, is the first format: Version was written from the start but never read before 2.
    int VersionOf( const json& inRoot )
    {
        if( !inRoot.is_object() || !inRoot.contains( "Version" ) || !inRoot["Version"].is_number() )
        {
            return 1;
        }
        const double version = inRoot["Version"].get<double>();
        if( !( version >= 1.0 ) )
        {
            return 1;
        }
        return version >= static_cast<double>( INT_MAX ) ? INT_MAX : static_cast<int>( version );
    }


    // The rule for a version 1 story song (DRU-94): one already banked counts as beaten, whatever
    // its accuracy, so the profile of someone part-way through a set keeps every song it had
    // opened. This is the only place that decides it.
    bool V1BankedCountsAsBeaten( double inBanked )
    {
        return inBanked >= 0.0;
    }


    // 1 -> 2: each story record gains Beaten, a flag per song beside Banked. (Song records gain
    // LastPlayed too; a record without one reads as 0, not known, so there is nothing to write.)
    // A flag already there and true is kept: a migration never takes a beaten song away.
    void MigrateV1ToV2( json& ioRoot )
    {
        if( !ioRoot.contains( "Story" ) || !ioRoot["Story"].is_object() )
        {
            return;
        }
        json& story = ioRoot["Story"];
        for( auto it = story.begin(); it != story.end(); ++it )
        {
            json& entry = it.value();
            if( !entry.is_object() )
            {
                continue;
            }
            const json none = json::array();
            const json& banked = entry.contains( "Banked" ) && entry["Banked"].is_array() ? entry["Banked"] : none;
            const json& had = entry.contains( "Beaten" ) && entry["Beaten"].is_array() ? entry["Beaten"] : none;
            json beaten = json::array();
            for( size_t i = 0; i < std::max( banked.size(), had.size() ); ++i )
            {
                const bool wasBeaten = i < had.size() && had[i].is_boolean() && had[i].get<bool>();
                const bool wasBanked = i < banked.size() && banked[i].is_number() && V1BankedCountsAsBeaten( banked[i].get<double>() );
                beaten.push_back( wasBeaten || wasBanked );
            }
            entry["Beaten"] = beaten;
        }
    }


    // 2 -> 3: MemberLooks, the looks and names the player gave the band (and PlayerLook, their
    // own, which a profile without one reads as unchanged). No version 2 profile has changed any,
    // so every member is the candidate as they came: an empty object. One already
    // there (an older build opened a newer file and saved it without it, then this ran again) is kept.
    void MigrateV2ToV3( json& ioRoot )
    {
        if( !ioRoot.contains( "MemberLooks" ) || !ioRoot["MemberLooks"].is_object() )
        {
            ioRoot["MemberLooks"] = json::object();
        }
    }


    // 3 -> 4: song records gain Versions, each chart's bests for a song with several. A record
    // without it is a song played as one chart, which is what every version 3 record is, so
    // there is nothing to write. The version still moves: an older build then keeps a copy of
    // this file before it saves without the key.
    void MigrateV3ToV4( json& )
    {
    }


    // 4 -> 5: the band fund. A band that has been playing is owed for it: every song on record
    // pays once, by its best accuracy, on top of the pocket money a new band starts with. Older
    // builds drop Funds, so a file that has been through one is paid again from its records (a
    // fund spent or won since is lost with it; nothing older keeps it).
    void MigrateV4ToV5( json& ioRoot )
    {
        if( !ioRoot.is_object() || ioRoot.contains( "Funds" ) )
        {
            return;
        }
        std::int64_t backPay = 0;
        if( ioRoot.contains( "Songs" ) && ioRoot["Songs"].is_object() )
        {
            for( const auto& [key, entry] : ioRoot["Songs"].items() )
            {
                if( !entry.is_object() || entry.value( "Plays", 0 ) <= 0 )
                {
                    continue;
                }
                const double accuracy = entry.contains( "BestAccuracy" ) && entry["BestAccuracy"].is_number() ? entry["BestAccuracy"].get<double>() : 0.0;
                backPay += PlayerProfile::kBackPayPerSong + static_cast<std::int64_t>( std::clamp( accuracy, 0.0, 100.0 ) );
            }
        }
        ioRoot["Funds"] = PlayerProfile::kStartingFunds + backPay;
        ioRoot["FundsEarned"] = backPay;
        if( backPay > 0 )
        {
            json entry = json::object();
            entry["Amount"] = backPay;
            entry["Reason"] = "Back pay for the songs played so far";
            entry["When"] = 0;
            ioRoot["FundsLog"] = json::array( { entry } );
            if( !ioRoot.contains( "Notices" ) || !ioRoot["Notices"].is_array() )
            {
                ioRoot["Notices"] = json::array();
            }
            ioRoot["Notices"].push_back( "The band fund: $" + std::to_string( backPay ) + " back pay for the songs you've played so far." );
        }
    }


    // 5 -> 6: Event Horizon saves its five songs together in play order. Contact closed
    // the show in v5 and was fourth in the original order. Retire the other slot, keeping
    // the pass and the four surviving bests. The new fifth best starts empty. A four-entry
    // bank already migrated through an older build stays as it is. Library records use
    // song keys, so this never touches a player's plays or bests outside this one booking.
    void MigrateV5ToV6( json& ioRoot )
    {
        if( !ioRoot.contains( "Story" ) || !ioRoot["Story"].contains( "s13-event-horizon" ) )
        {
            return;
        }
        json& record = ioRoot["Story"]["s13-event-horizon"];
        // Progression::StoryPassed also accepts five beaten songs with no explicit pass.
        if( record.contains( "Beaten" ) && record["Beaten"] == json::array( { true, true, true, true, true } ) )
        {
            record["Passed"] = true;
        }
        const int removed = VersionOf( ioRoot ) == 5 ? 3 : 4;
        for( const char* key : { "Beaten", "Banked" } )
        {
            if( !record.contains( key ) || !record[key].is_array() || record[key].size() != 5 )
            {
                continue;
            }
            json& slots = record[key];
            slots.erase( slots.begin() + removed );
        }
    }


    // The migrations, oldest first: kMigrations[n] takes a profile from version n + 1 to n + 2,
    // on the JSON, before anything is read from it. For the next format: raise
    // PlayerProfile::kVersion, write its step above and add it to the end of this list.
    // A step can run twice over one profile: an older build that opens a newer file saves it as
    // its own version without the keys it doesn't know, and the step then derives them again
    // (1 -> 2: every banked song is beaten again). So a step that changes a key older builds
    // keep must be safe to apply twice.
    using Migration = void ( * )( json& ioRoot );
    const Migration kMigrations[] = {
        MigrateV1ToV2,
        MigrateV2ToV3,
        MigrateV3ToV4,
        MigrateV4ToV5,
        MigrateV5ToV6,
    };
    static_assert( std::size( kMigrations ) == static_cast<size_t>( PlayerProfile::kVersion - 1 ), "one migration for each version before PlayerProfile::kVersion" );


    // Brings a profile of inFromVersion (1 or more) up to PlayerProfile::kVersion. A profile
    // already there, or from a newer build, is left as it is.
    void Migrate( json& ioRoot, int inFromVersion )
    {
        // Keep the source version available to migrations that distinguish older set lists.
        for( int version = inFromVersion; version < PlayerProfile::kVersion; ++version )
        {
            kMigrations[version - 1]( ioRoot );
        }
        if( inFromVersion < PlayerProfile::kVersion )
        {
            ioRoot["Version"] = PlayerProfile::kVersion;
        }
    }


    // A time as LastPlayed keeps it. Missing, not a JSON integer (1700000000.0 isn't one) or
    // before the epoch: 0, not known.
    std::int64_t ReadTime( const json& inEntry, const char* inKey )
    {
        if( !inEntry.contains( inKey ) || !inEntry[inKey].is_number_integer() )
        {
            return 0;
        }
        return std::max<std::int64_t>( 0, inEntry[inKey].get<std::int64_t>() );
    }


    // A chart's record as the file keeps it, and back. A key that is missing reads as nothing.
    json ChartJson( const PlayerProfile::ChartRecord& inRecord )
    {
        return {
            { "Plays", inRecord.Plays },
            { "BestScore", inRecord.BestScore },
            { "BestAccuracy", inRecord.BestAccuracy },
            { "BestCombo", inRecord.BestCombo },
            { "FullCombo", inRecord.FullCombo },
            { "LastPlayed", inRecord.LastPlayed },
        };
    }


    void ReadChart( const json& inEntry, PlayerProfile::ChartRecord& outRecord )
    {
        outRecord.Plays = inEntry.value( "Plays", 0 );
        outRecord.BestScore = inEntry.value( "BestScore", 0 );
        outRecord.BestAccuracy = inEntry.value( "BestAccuracy", 0.0 );
        outRecord.BestCombo = inEntry.value( "BestCombo", 0 );
        outRecord.FullCombo = inEntry.value( "FullCombo", false );
        outRecord.LastPlayed = ReadTime( inEntry, "LastPlayed" );
    }


    // The first version entry of a song already played: what it has so far was its primary
    // chart's, so that chart keeps it rather than starting from nothing.
    void SeedRootVersion( PlayerProfile::SongRecord& ioRecord )
    {
        if( ioRecord.Versions.empty() && ioRecord.Plays > 0 )
        {
            ioRecord.Versions[PlayerProfile::kRootVersion] = static_cast<const PlayerProfile::ChartRecord&>( ioRecord );
        }
    }


    // Banked and Beaten at the same length, the longer one's: a song past the end of either is
    // not banked (-1) and not beaten, so nothing is lost and nothing is gained.
    void PadStoryRecord( PlayerProfile::StoryRecord& ioRecord )
    {
        const size_t songs = std::max( ioRecord.Banked.size(), ioRecord.Beaten.size() );
        ioRecord.Banked.resize( songs, -1.0 );
        ioRecord.Beaten.resize( songs, false );
    }


    // Copies a newer build's profile (inText, read from inFile) beside itself, as
    // <file>.v<version>, or .v<version>.1, .2 and so on when that name holds a different file: a
    // copy is never written over, since an earlier one can hold what a later one has lost. The
    // same file is not copied twice. outCopy is the copy's name (the one tried, when it fails);
    // false, with why, when there is no copy.
    bool KeepNewerFile( const std::string& inFile, int inVersion, const std::string& inText, std::string& outCopy, std::string& outWhy )
    {
        const std::string base = inFile + ".v" + std::to_string( inVersion );
        for( int n = 0;; ++n )
        {
            outCopy = n == 0 ? base : base + "." + std::to_string( n );
            std::error_code error;
            const std::filesystem::file_status status = std::filesystem::status( outCopy, error );
            if( !std::filesystem::exists( status ) )
            {
                // Missing, or not to be looked at: the copy says which.
                std::filesystem::copy_file( inFile, outCopy, std::filesystem::copy_options::none, error );
                outWhy = error.message();
                return !error;
            }
            if( !std::filesystem::is_regular_file( status ) )
            {
                outWhy = "something that isn't a file has that name";
                return false;
            }
            std::ifstream in( outCopy, std::ios::binary );
            std::stringstream text;
            text << in.rdbuf();
            if( in && text.str() == inText )
            {
                return true;
            }
        }
    }
}


bool PlayerProfile::StoryRecord::IsBeaten( int inSong ) const
{
    return inSong >= 0 && inSong < static_cast<int>( Beaten.size() ) && Beaten[inSong];
}


void PlayerProfile::StoryRecord::SetBeaten( int inSong, bool inBeaten )
{
    if( inSong < 0 )
    {
        return;
    }
    if( inSong >= static_cast<int>( Beaten.size() ) )
    {
        if( !inBeaten )
        {
            return;
        }
        Beaten.resize( static_cast<size_t>( inSong ) + 1, false );
    }
    Beaten[inSong] = inBeaten;
}


int PlayerProfile::StoryRecord::BeatenCount() const
{
    return static_cast<int>( std::count( Beaten.begin(), Beaten.end(), true ) );
}


bool PlayerProfile::StoryRecord::AllBeaten( int inSongCount ) const
{
    for( int i = 0; i < inSongCount; ++i )
    {
        if( !IsBeaten( i ) )
        {
            return false;
        }
    }
    return inSongCount > 0;
}


PlayerProfile::PlayerProfile()
    // --profile <file>: another profile for this run (tests and captures, which shouldn't touch the player's).
    : PlayerProfile( CommandLine::Has( "--profile" ) ? CommandLine::GetString( "--profile" ) : Path( "Profile.json" ).FullPath )
{
}


PlayerProfile::PlayerProfile( const std::string& inFile )
    : m_file( inFile )
{
    Load();
}


PlayerProfile::Outcome PlayerProfile::RecordSong( const std::string& inSongKey, const SongResult& inResult )
{
    return RecordSong( inSongKey, inResult, NowUtc() );
}


PlayerProfile::Outcome PlayerProfile::RecordSong( const std::string& inSongKey, const SongResult& inResult, std::int64_t inPlayedAt )
{
    return RecordSongVersion( inSongKey, std::string(), inResult, inPlayedAt );
}


PlayerProfile::Outcome PlayerProfile::RecordSongVersion( const std::string& inSongKey, const std::string& inVersionId, const SongResult& inResult )
{
    return RecordSongVersion( inSongKey, inVersionId, inResult, NowUtc() );
}


PlayerProfile::Outcome PlayerProfile::RecordSongVersion( const std::string& inSongKey, const std::string& inVersionId, const SongResult& inResult, std::int64_t inPlayedAt )
{
    Outcome outcome;
    if( inSongKey.empty() )
    {
        return outcome;
    }
    SongRecord& record = m_songs[inSongKey];
    // The chart played: the song's record itself for a song kept as one chart.
    ChartRecord* chart = &record;
    // (A song that has chart entries and is played as one chart again, its other charts gone or a
    // merged folder's record folded in: that play is its primary chart's.)
    const std::string version = inVersionId.empty() && !record.Versions.empty() ? std::string( kRootVersion ) : inVersionId;
    if( !version.empty() )
    {
        SeedRootVersion( record );
        chart = &record.Versions[version];
    }
    // A first play is a best in every way, but only a score above nothing is worth calling one.
    outcome.NewBestScore = inResult.Score > chart->BestScore;
    outcome.NewBestAccuracy = inResult.Accuracy > chart->BestAccuracy;
    const bool fullCombo = inResult.TotalNotes > 0 && inResult.Missed == 0 && inResult.MaxCombo >= inResult.TotalNotes;
    outcome.FirstFullCombo = fullCombo && !chart->FullCombo;

    const auto take = [&inResult, fullCombo, inPlayedAt]( ChartRecord& ioRecord ) {
        ++ioRecord.Plays;
        ioRecord.BestScore = std::max( ioRecord.BestScore, inResult.Score );
        ioRecord.BestAccuracy = std::max( ioRecord.BestAccuracy, inResult.Accuracy );
        ioRecord.BestCombo = std::max( ioRecord.BestCombo, inResult.MaxCombo );
        ioRecord.FullCombo = ioRecord.FullCombo || fullCombo;
        if( inPlayedAt > 0 )
        {
            ioRecord.LastPlayed = inPlayedAt;
        }
    };
    take( *chart );
    if( chart != &record )
    {
        take( record );
    }
    RecentSongs.erase( std::remove( RecentSongs.begin(), RecentSongs.end(), inSongKey ), RecentSongs.end() );
    RecentSongs.insert( RecentSongs.begin(), inSongKey );
    if( RecentSongs.size() > kRecentSongs )
    {
        RecentSongs.resize( kRecentSongs );
    }
    Save();
    return outcome;
}


PlayerProfile::Outcome PlayerProfile::RecordLesson( const PracticeLesson& inLesson, int inBpm, double inAccuracy )
{
    Outcome outcome;
    if( inLesson.Id.empty() )
    {
        return outcome;
    }
    LessonRecord& record = m_lessons[inLesson.Id];
    ++record.Plays;
    outcome.NewBestAccuracy = inAccuracy > record.BestAccuracy;
    record.BestAccuracy = std::max( record.BestAccuracy, inAccuracy );
    if( inAccuracy >= inLesson.PassAccuracy )
    {
        record.BestBpm = std::max( record.BestBpm, inBpm );
    }
    if( !record.Passed && inLesson.Passes( inBpm, inAccuracy ) )
    {
        record.Passed = true;
        outcome.LessonPassed = true;
    }
    Save();
    return outcome;
}


const PlayerProfile::SongRecord* PlayerProfile::FindSong( const std::string& inSongKey ) const
{
    const auto it = m_songs.find( inSongKey );
    return it == m_songs.end() ? nullptr : &it->second;
}


const PlayerProfile::ChartRecord* PlayerProfile::FindSongVersion( const std::string& inSongKey, const std::string& inVersionId ) const
{
    const SongRecord* record = FindSong( inSongKey );
    if( !record )
    {
        return nullptr;
    }
    const auto it = record->Versions.find( inVersionId.empty() ? std::string( kRootVersion ) : inVersionId );
    if( it != record->Versions.end() )
    {
        return &it->second;
    }
    // No entries yet: every play so far was the primary chart's.
    const bool root = inVersionId.empty() || inVersionId == kRootVersion;
    return root && record->Versions.empty() && record->Plays > 0 ? record : nullptr;
}


bool PlayerProfile::RekeySongs( const std::vector<SongMove>& inMoves )
{
    bool changed = false;
    const auto fold = []( ChartRecord& ioInto, const ChartRecord& inFrom ) {
        ioInto.Plays += inFrom.Plays;
        ioInto.BestScore = std::max( ioInto.BestScore, inFrom.BestScore );
        ioInto.BestAccuracy = std::max( ioInto.BestAccuracy, inFrom.BestAccuracy );
        ioInto.BestCombo = std::max( ioInto.BestCombo, inFrom.BestCombo );
        ioInto.FullCombo = ioInto.FullCombo || inFrom.FullCombo;
        ioInto.LastPlayed = std::max( ioInto.LastPlayed, inFrom.LastPlayed );
    };
    for( const SongMove& move : inMoves )
    {
        if( move.From.empty() || move.To.empty() || move.From == move.To )
        {
            continue;
        }
        const auto from = m_songs.find( move.From );
        if( move.Records && from != m_songs.end() )
        {
            const ChartRecord moved = from->second;
            m_songs.erase( from );
            SongRecord& into = m_songs[move.To];
            SeedRootVersion( into );
            fold( into.Versions[move.Version.empty() ? std::string( kRootVersion ) : move.Version], moved );
            fold( into, moved );
            changed = true;
        }
        // The song's place among the recents, the first of the two when both are there.
        const auto recent = std::find( RecentSongs.begin(), RecentSongs.end(), move.From );
        if( recent != RecentSongs.end() )
        {
            if( std::find( RecentSongs.begin(), RecentSongs.end(), move.To ) == RecentSongs.end() )
            {
                *recent = move.To;
            }
            else
            {
                const bool fromFirst = recent < std::find( RecentSongs.begin(), RecentSongs.end(), move.To );
                if( fromFirst )
                {
                    RecentSongs.erase( std::find( RecentSongs.begin(), RecentSongs.end(), move.To ) );
                    *std::find( RecentSongs.begin(), RecentSongs.end(), move.From ) = move.To;
                }
                else
                {
                    RecentSongs.erase( recent );
                }
            }
            changed = true;
        }
    }
    return changed;
}


const PlayerProfile::LessonRecord* PlayerProfile::FindLesson( const std::string& inLessonId ) const
{
    const auto it = m_lessons.find( inLessonId );
    return it == m_lessons.end() ? nullptr : &it->second;
}


const PlayerProfile::StoryRecord* PlayerProfile::FindStory( const std::string& inSetId ) const
{
    const auto it = Story.find( inSetId );
    return it == Story.end() ? nullptr : &it->second;
}


int PlayerProfile::FullCombos() const
{
    return static_cast<int>( std::count_if( m_songs.begin(), m_songs.end(), []( const auto& inEntry ) { return inEntry.second.FullCombo; } ) );
}


int PlayerProfile::SongsAtAccuracy( double inAccuracy ) const
{
    return static_cast<int>( std::count_if( m_songs.begin(), m_songs.end(), [inAccuracy]( const auto& inEntry ) { return inEntry.second.BestAccuracy >= inAccuracy; } ) );
}


int PlayerProfile::LessonsPassed() const
{
    return static_cast<int>( std::count_if( m_lessons.begin(), m_lessons.end(), []( const auto& inEntry ) { return inEntry.second.Passed; } ) );
}


bool PlayerProfile::LessonPassed( const std::string& inLessonId ) const
{
    const LessonRecord* record = FindLesson( inLessonId );
    return record && record->Passed;
}


void PlayerProfile::SetLessonPassed( const std::string& inLessonId, bool inPassed )
{
    if( inLessonId.empty() )
    {
        return;
    }
    LessonRecord& record = m_lessons[inLessonId];
    record.Passed = inPassed;
}


std::int64_t PlayerProfile::NowUtc()
{
    // system_clock counts from the Unix epoch, UTC, on every platform (C++20).
    return static_cast<std::int64_t>( std::chrono::duration_cast<std::chrono::seconds>( std::chrono::system_clock::now().time_since_epoch() ).count() );
}


json PlayerProfile::ToJson() const
{
    json root;
    root["Version"] = kVersion;
    json songs = json::object();
    for( const auto& [key, record] : m_songs )
    {
        songs[key] = ChartJson( record );
        if( !record.Versions.empty() )
        {
            json versions = json::object();
            for( const auto& [id, chart] : record.Versions )
            {
                versions[id] = ChartJson( chart );
            }
            songs[key]["Versions"] = versions;
        }
    }
    root["Songs"] = songs;
    json lessons = json::object();
    for( const auto& [id, record] : m_lessons )
    {
        lessons[id] = {
            { "Plays", record.Plays },
            { "BestAccuracy", record.BestAccuracy },
            { "BestBpm", record.BestBpm },
            { "Passed", record.Passed },
        };
    }
    root["Lessons"] = lessons;
    root["HideoutTier"] = HideoutTier;
    root["BandName"] = BandName;
    root["CompletedGigs"] = CompletedGigs;
    json story = json::object();
    for( const auto& [id, record] : Story )
    {
        StoryRecord padded = record;
        PadStoryRecord( padded );
        story[id] = {
            { "Banked", padded.Banked },
            { "Beaten", padded.Beaten },
            { "Passed", padded.Passed },
        };
    }
    root["Story"] = story;
    root["BandMembers"] = BandMembers;
    // Only what was changed, as MemberLook keeps it.
    const auto lookJson = []( const MemberLook& inLook ) {
        json entry = json::object();
        if( !inLook.Name.empty() ) entry["Name"] = inLook.Name;
        if( !inLook.Body.empty() ) entry["Body"] = inLook.Body;
        if( !inLook.Skin.empty() ) entry["Skin"] = inLook.Skin;
        if( !inLook.Colors.Hair.empty() ) entry["Hair"] = inLook.Colors.Hair;
        if( !inLook.Colors.Eyes.empty() ) entry["Eyes"] = inLook.Colors.Eyes;
        if( !inLook.Colors.Scarf.empty() ) entry["Scarf"] = inLook.Colors.Scarf;
        if( !inLook.Attachments.empty() ) entry["Attachments"] = inLook.Attachments;
        return entry;
    };
    json looks = json::object();
    for( const auto& [id, look] : MemberLooks )
    {
        if( !look.Empty() )
        {
            looks[id] = lookJson( look );
        }
    }
    root["MemberLooks"] = looks;
    root["PlayerLook"] = lookJson( PlayerLook );
    root["UnlockedItems"] = UnlockedItems;
    root["Notices"] = Notices;
    root["NewItems"] = NewItems;
    root["SeenTier"] = SeenTier;
    root["RecentSongs"] = RecentSongs;
    root["Funds"] = Funds;
    root["FundsEarned"] = FundsEarned;
    json log = json::array();
    for( const FundsEntry& entry : FundsLog )
    {
        log.push_back( { { "Amount", entry.Amount }, { "Reason", entry.Reason }, { "When", entry.When } } );
    }
    root["FundsLog"] = log;
    root["Slots"] = {
        { "Spins", Slots.Spins },
        { "Wagered", Slots.Wagered },
        { "Paid", Slots.Paid },
        { "BiggestWin", Slots.BiggestWin },
        { "BestCombo", Slots.BestCombo },
        { "Solos", Slots.Solos },
        { "Fever", Slots.Fever },
        { "Bet", Slots.Bet },
    };
    return root;
}


void PlayerProfile::FromJson( const json& inRoot )
{
    m_loadedVersion = VersionOf( inRoot );
    if( inRoot.is_object() && m_loadedVersion < kVersion )
    {
        json migrated = inRoot;
        Migrate( migrated, m_loadedVersion );
        Read( migrated );
        return;
    }
    // The current format, or a newer build's: read for the keys this build knows. What it
    // doesn't know isn't kept, so ToJson can't write it back (Load keeps the file for that).
    Read( inRoot );
}


void PlayerProfile::Read( const json& inRoot )
{
    m_songs.clear();
    m_lessons.clear();
    CompletedGigs.clear();
    Story.clear();
    BandMembers.clear();
    MemberLooks.clear();
    PlayerLook = MemberLook();
    UnlockedItems.clear();
    Notices.clear();
    NewItems.clear();
    RecentSongs.clear();
    HideoutTier = 0;
    SeenTier = -1;
    BandName.clear();
    Funds = kStartingFunds;
    FundsEarned = 0;
    FundsLog.clear();
    Slots = SlotsRecord();
    if( !inRoot.is_object() )
    {
        return;
    }
    // The band fund. A whole number of 0 or more; anything else is the starting money.
    const auto whole = []( const json& inObject, const char* inKey, std::int64_t inDefault ) {
        if( !inObject.is_object() || !inObject.contains( inKey ) || !inObject[inKey].is_number() )
        {
            return inDefault;
        }
        const double value = inObject[inKey].get<double>();
        return value >= 0.0 && value < 9.0e15 ? static_cast<std::int64_t>( value ) : inDefault;
    };
    Funds = whole( inRoot, "Funds", kStartingFunds );
    FundsEarned = whole( inRoot, "FundsEarned", 0 );
    if( inRoot.contains( "FundsLog" ) && inRoot["FundsLog"].is_array() )
    {
        for( const json& value : inRoot["FundsLog"] )
        {
            if( value.is_object() && value.contains( "Amount" ) && value["Amount"].is_number() && FundsLog.size() < kFundsLog )
            {
                FundsEntry entry;
                entry.Amount = static_cast<std::int64_t>( value["Amount"].get<double>() );
                entry.Reason = value.contains( "Reason" ) && value["Reason"].is_string() ? value["Reason"].get<std::string>() : std::string();
                entry.When = whole( value, "When", 0 );
                FundsLog.push_back( std::move( entry ) );
            }
        }
    }
    if( inRoot.contains( "Slots" ) && inRoot["Slots"].is_object() )
    {
        const json& slots = inRoot["Slots"];
        Slots.Spins = whole( slots, "Spins", 0 );
        Slots.Wagered = whole( slots, "Wagered", 0 );
        Slots.Paid = whole( slots, "Paid", 0 );
        Slots.BiggestWin = whole( slots, "BiggestWin", 0 );
        Slots.BestCombo = static_cast<int>( std::min<std::int64_t>( whole( slots, "BestCombo", 0 ), 1000 ) );
        Slots.Solos = static_cast<int>( std::min<std::int64_t>( whole( slots, "Solos", 0 ), 1000000000 ) );
        Slots.Fever = static_cast<int>( std::min<std::int64_t>( whole( slots, "Fever", 0 ), 1000 ) );
        Slots.Bet = whole( slots, "Bet", 0 );
    }
    if( inRoot.contains( "Songs" ) && inRoot["Songs"].is_object() )
    {
        for( const auto& [key, entry] : inRoot["Songs"].items() )
        {
            if( !entry.is_object() )
            {
                continue;
            }
            SongRecord& record = m_songs[key];
            ReadChart( entry, record );
            if( entry.contains( "Versions" ) && entry["Versions"].is_object() )
            {
                for( const auto& [id, chart] : entry["Versions"].items() )
                {
                    if( chart.is_object() && !id.empty() )
                    {
                        ReadChart( chart, record.Versions[id] );
                    }
                }
            }
        }
    }
    if( inRoot.contains( "Lessons" ) && inRoot["Lessons"].is_object() )
    {
        for( const auto& [id, entry] : inRoot["Lessons"].items() )
        {
            if( !entry.is_object() )
            {
                continue;
            }
            LessonRecord& record = m_lessons[id];
            record.Plays = entry.value( "Plays", 0 );
            record.BestAccuracy = entry.value( "BestAccuracy", 0.0 );
            record.BestBpm = entry.value( "BestBpm", 0 );
            record.Passed = entry.value( "Passed", false );
        }
    }
    HideoutTier = std::max( 0, inRoot.value( "HideoutTier", 0 ) );
    BandName = inRoot.value( "BandName", std::string() );
    const auto readSet = [&inRoot]( const char* inKey, std::set<std::string>& outSet ) {
        if( inRoot.contains( inKey ) && inRoot[inKey].is_array() )
        {
            for( const json& value : inRoot[inKey] )
            {
                if( value.is_string() )
                {
                    outSet.insert( value.get<std::string>() );
                }
            }
        }
    };
    readSet( "CompletedGigs", CompletedGigs );
    if( inRoot.contains( "Story" ) && inRoot["Story"].is_object() )
    {
        for( const auto& [id, entry] : inRoot["Story"].items() )
        {
            if( !entry.is_object() )
            {
                continue;
            }
            StoryRecord& record = Story[id];
            record.Passed = entry.value( "Passed", false );
            if( entry.contains( "Banked" ) && entry["Banked"].is_array() )
            {
                for( const json& value : entry["Banked"] )
                {
                    record.Banked.push_back( value.is_number() ? value.get<double>() : -1.0 );
                }
            }
            if( entry.contains( "Beaten" ) && entry["Beaten"].is_array() )
            {
                for( const json& value : entry["Beaten"] )
                {
                    record.Beaten.push_back( value.is_boolean() && value.get<bool>() );
                }
            }
            // A file changed by hand can have one longer than the other.
            PadStoryRecord( record );
        }
    }
    if( inRoot.contains( "BandMembers" ) && inRoot["BandMembers"].is_object() )
    {
        for( const auto& [seat, member] : inRoot["BandMembers"].items() )
        {
            if( member.is_string() && !member.get<std::string>().empty() )
            {
                BandMembers[seat] = member.get<std::string>();
            }
        }
    }
    // A look as MemberLook keeps it: what isn't a string (or a list of them) reads as unchanged.
    const auto readLook = []( const json& inEntry ) {
        MemberLook look;
        if( !inEntry.is_object() )
        {
            return look;
        }
        const auto text = [&inEntry]( const char* inKey ) {
            return inEntry.contains( inKey ) && inEntry[inKey].is_string() ? inEntry[inKey].get<std::string>() : std::string();
        };
        look.Name = text( "Name" );
        look.Body = text( "Body" );
        look.Skin = text( "Skin" );
        look.Colors = { text( "Hair" ), text( "Eyes" ), text( "Scarf" ) };
        if( inEntry.contains( "Attachments" ) && inEntry["Attachments"].is_array() )
        {
            for( const json& value : inEntry["Attachments"] )
            {
                if( value.is_string() && !value.get<std::string>().empty() )
                {
                    look.Attachments.push_back( value.get<std::string>() );
                }
            }
        }
        return look;
    };
    if( inRoot.contains( "MemberLooks" ) && inRoot["MemberLooks"].is_object() )
    {
        for( const auto& [id, entry] : inRoot["MemberLooks"].items() )
        {
            MemberLook look = readLook( entry );
            if( !id.empty() && !look.Empty() )
            {
                MemberLooks[id] = std::move( look );
            }
        }
    }
    if( inRoot.contains( "PlayerLook" ) )
    {
        PlayerLook = readLook( inRoot["PlayerLook"] );
    }
    readSet( "UnlockedItems", UnlockedItems );
    if( inRoot.contains( "NewItems" ) && inRoot["NewItems"].is_array() )
    {
        for( const json& value : inRoot["NewItems"] )
        {
            if( value.is_string() )
            {
                NewItems.push_back( value.get<std::string>() );
            }
        }
    }
    if( inRoot.contains( "Notices" ) && inRoot["Notices"].is_array() )
    {
        for( const json& value : inRoot["Notices"] )
        {
            if( value.is_string() )
            {
                Notices.push_back( value.get<std::string>() );
            }
        }
    }
    // A profile from before SeenTier: its room has been seen (no moving-in on the next visit).
    SeenTier = inRoot.contains( "SeenTier" ) ? std::max( -1, inRoot.value( "SeenTier", -1 ) ) : HideoutTier;
    if( inRoot.contains( "RecentSongs" ) && inRoot["RecentSongs"].is_array() )
    {
        for( const json& value : inRoot["RecentSongs"] )
        {
            if( value.is_string() && RecentSongs.size() < kRecentSongs )
            {
                RecentSongs.push_back( value.get<std::string>() );
            }
        }
    }
}


void PlayerProfile::Load()
{
    if( m_file.empty() )
    {
        return;
    }
    std::ifstream in( m_file, std::ios::binary );
    if( !in )
    {
        return;
    }
    std::stringstream text;
    text << in.rdbuf();
    const json root = json::parse( text.str(), nullptr, false );
    if( root.is_discarded() )
    {
        YIKES( "PlayerProfile: " + m_file + " isn't valid JSON; starting a new profile (the old file is kept as .bad)" );
        std::error_code error;
        std::filesystem::copy_file( m_file, m_file + ".bad", std::filesystem::copy_options::overwrite_existing, error );
        return;
    }
    FromJson( root );
    if( m_loadedVersion > kVersion )
    {
        // A newer build's profile. Saving writes this build's format, without whatever the newer
        // one added, so the file is copied beside it first; if it can't be, nothing is saved.
        std::string kept;
        std::string why;
        m_saveBlocked = !KeepNewerFile( m_file, m_loadedVersion, text.str(), kept, why );
        if( m_saveBlocked )
        {
            YIKES( "PlayerProfile: " + m_file + " is version " + std::to_string( m_loadedVersion ) + ", newer than this build's " + std::to_string( kVersion ) + ", and couldn't be copied to " + kept + " (" + why + "); nothing will be saved this run" );
        }
        else
        {
            BRUH( "PlayerProfile: " + m_file + " is version " + std::to_string( m_loadedVersion ) + ", newer than this build's " + std::to_string( kVersion ) + "; it is kept as " + kept + " and will be saved as version " + std::to_string( kVersion ) );
        }
    }
}


void PlayerProfile::Save() const
{
    if( m_file.empty() || m_saveBlocked )
    {
        return;
    }
    // Written beside the profile and renamed over it, so a crash mid-write never leaves half a file.
    const std::string temp = m_file + ".tmp";
    {
        std::ofstream out( temp, std::ios::binary | std::ios::trunc );
        if( !out )
        {
            YIKES( "PlayerProfile: couldn't write " + temp );
            return;
        }
        out << ToJson().dump( 1 );
        if( !out )
        {
            YIKES( "PlayerProfile: couldn't write " + temp );
            return;
        }
    }
    std::error_code error;
    std::filesystem::rename( temp, m_file, error );
    if( error )
    {
        YIKES( "PlayerProfile: couldn't replace " + m_file + ": " + error.message() );
    }
}
