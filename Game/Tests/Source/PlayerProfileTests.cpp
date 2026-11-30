#include <doctest/doctest.h>
#include "Config/PlayerProfile.h"
#include "CoreGame/Practice.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    // A profile as version 1 wrote it (no Beaten, no LastPlayed): a set part-way through, a set
    // passed, a OneSitting set passed (it banks nothing) and a set opened but not played.
    const char* const kVersion1Profile = R"({
 "Version": 1,
 "Songs": {
  "Band - Song A": { "Plays": 3, "BestScore": 4200, "BestAccuracy": 88.5, "BestCombo": 120, "FullCombo": false },
  "Band - Song B": { "Plays": 1, "BestScore": 900, "BestAccuracy": 61.0, "BestCombo": 40, "FullCombo": true }
 },
 "Lessons": {
  "single-paradiddle": { "Plays": 2, "BestAccuracy": 93.0, "BestBpm": 80, "Passed": true }
 },
 "HideoutTier": 1,
 "BandName": "The Fixtures",
 "CompletedGigs": [ "backyard-party" ],
 "Story": {
  "set-part": { "Banked": [ 82.5, -1.0, 0.0, 64.0, -1.0 ], "Passed": false },
  "set-passed": { "Banked": [ 90.0, 91.0, 92.0, 93.0, 94.0 ], "Passed": true },
  "set-sitting": { "Banked": [], "Passed": true },
  "set-low": { "Banked": [ 20.0, 21.0, 22.0, 23.0, 24.0 ], "Passed": false },
  "set-opened": { "Banked": [ -1.0, -1.0, -1.0, -1.0, -1.0 ], "Passed": false }
 },
 "BandMembers": { "bass": "candidate-b" },
 "UnlockedItems": [ "item:practice-pad" ],
 "Notices": [],
 "NewItems": [],
 "SeenTier": 1,
 "RecentSongs": [ "Band - Song B", "Band - Song A" ]
})";


    // A file of the test's own in the temp folder, removed (with what a profile leaves beside it)
    // when the test ends.
    struct TempProfile
    {
        explicit TempProfile( const char* inName )
            : File( ( std::filesystem::temp_directory_path() / inName ).string() )
        {
            Remove();
        }

        ~TempProfile()
        {
            Remove();
        }

        // The file and what a profile can leave beside it: .tmp, .bad, and the copies of a newer
        // build's file the tests below make (kVersion + 1 with two more, kVersion + 5).
        void Remove() const
        {
            const std::string next = ".v" + std::to_string( PlayerProfile::kVersion + 1 );
            const std::string beyond = ".v" + std::to_string( PlayerProfile::kVersion + 5 );
            std::error_code error;
            for( const std::string& suffix : { std::string(), std::string( ".tmp" ), std::string( ".bad" ), next, next + ".1", next + ".2", beyond, beyond + ".1" } )
            {
                std::filesystem::remove_all( File + suffix, error );
            }
        }

        void Write( const std::string& inText ) const
        {
            std::ofstream( File, std::ios::binary | std::ios::trunc ) << inText;
        }

        std::string Text( const char* inSuffix = "" ) const
        {
            std::ifstream in( File + inSuffix, std::ios::binary );
            std::stringstream text;
            text << in.rdbuf();
            return text.str();
        }

        std::string File;
    };


    std::vector<bool> Flags( const PlayerProfile& inProfile, const char* inSet )
    {
        const PlayerProfile::StoryRecord* record = inProfile.FindStory( inSet );
        return record ? record->Beaten : std::vector<bool>();
    }


    PlayerProfile::SongResult Result( int inScore, double inAccuracy, int inMaxCombo, int inMissed, int inTotal )
    {
        PlayerProfile::SongResult result;
        result.Score = inScore;
        result.Accuracy = inAccuracy;
        result.MaxCombo = inMaxCombo;
        result.Missed = inMissed;
        result.TotalNotes = inTotal;
        return result;
    }


    PracticeLesson Lesson()
    {
        PracticeLesson lesson;
        lesson.Id = "single-paradiddle";
        lesson.Bpm = 60;
        lesson.PassBpm = 80;
        lesson.PassAccuracy = 90.0;
        return lesson;
    }
}


TEST_CASE( "Profile: each song best is kept on its own, and a full combo stays" )
{
    PlayerProfile profile( "" );
    PlayerProfile::Outcome first = profile.RecordSong( "Song A", Result( 1000, 80.0, 50, 3, 100 ) );
    CHECK( first.NewBestScore );
    CHECK_FALSE( first.FirstFullCombo );

    // Higher accuracy, lower score: only the accuracy best moves.
    PlayerProfile::Outcome second = profile.RecordSong( "Song A", Result( 900, 85.0, 40, 2, 100 ) );
    CHECK_FALSE( second.NewBestScore );
    CHECK( second.NewBestAccuracy );

    PlayerProfile::Outcome full = profile.RecordSong( "Song A", Result( 1500, 99.0, 100, 0, 100 ) );
    CHECK( full.FirstFullCombo );
    profile.RecordSong( "Song A", Result( 10, 5.0, 1, 99, 100 ) );

    const PlayerProfile::SongRecord* record = profile.FindSong( "Song A" );
    REQUIRE( record );
    CHECK( record->Plays == 4 );
    CHECK( record->BestScore == 1500 );
    CHECK( record->BestAccuracy == doctest::Approx( 99.0 ) );
    CHECK( record->BestCombo == 100 );
    CHECK( record->FullCombo );
    CHECK( profile.FindSong( "Song B" ) == nullptr );
    CHECK_FALSE( profile.RecordSong( "", Result( 1, 1.0, 1, 0, 1 ) ).NewBestScore );
}


TEST_CASE( "Profile: a lesson passes at its tempo and accuracy, once" )
{
    PlayerProfile profile( "" );
    const PracticeLesson lesson = Lesson();
    CHECK( lesson.PassTempo() == 80 );

    // Clean but too slow, then fast but sloppy: neither passes.
    CHECK_FALSE( profile.RecordLesson( lesson, 70, 98.0 ).LessonPassed );
    CHECK_FALSE( profile.RecordLesson( lesson, 90, 85.0 ).LessonPassed );
    const PlayerProfile::LessonRecord* record = profile.FindLesson( lesson.Id );
    REQUIRE( record );
    CHECK_FALSE( record->Passed );
    CHECK( record->BestBpm == 70 );

    CHECK( profile.RecordLesson( lesson, 84, 92.0 ).LessonPassed );
    CHECK_FALSE( profile.RecordLesson( lesson, 100, 95.0 ).LessonPassed );
    record = profile.FindLesson( lesson.Id );
    CHECK( record->Passed );
    CHECK( record->BestBpm == 100 );
    CHECK( record->Plays == 4 );

    // PassBpm 0 means the lesson's own starting tempo.
    PracticeLesson easy = lesson;
    easy.PassBpm = 0;
    CHECK( easy.Passes( 60, 90.0 ) );
    CHECK_FALSE( easy.Passes( 59, 100.0 ) );
}


TEST_CASE( "Profile: it round-trips through its file, and a broken file starts fresh" )
{
    const std::filesystem::path file = std::filesystem::temp_directory_path() / "drumsmith_profile_test.json";
    std::filesystem::remove( file );
    {
        PlayerProfile profile( file.string() );
        profile.RecordSong( "Song A", Result( 1234, 91.5, 77, 0, 77 ) );
        profile.RecordLesson( Lesson(), 80, 95.0 );
        profile.HideoutTier = 2;
        profile.CompletedGigs.insert( "backyard-party" );
        profile.UnlockedItems.insert( "practice-pad" );
        profile.Save();
    }
    {
        PlayerProfile profile( file.string() );
        const PlayerProfile::SongRecord* song = profile.FindSong( "Song A" );
        REQUIRE( song );
        CHECK( song->BestScore == 1234 );
        CHECK( song->BestAccuracy == doctest::Approx( 91.5 ) );
        CHECK( song->FullCombo );
        const PlayerProfile::LessonRecord* lesson = profile.FindLesson( "single-paradiddle" );
        REQUIRE( lesson );
        CHECK( lesson->Passed );
        CHECK( lesson->BestBpm == 80 );
        CHECK( profile.HideoutTier == 2 );
        CHECK( profile.CompletedGigs.count( "backyard-party" ) == 1 );
        CHECK( profile.UnlockedItems.count( "practice-pad" ) == 1 );
    }
    {
        std::ofstream( file, std::ios::trunc ) << "{ not json";
    }
    {
        PlayerProfile profile( file.string() );
        CHECK( profile.Songs().empty() );
        CHECK( std::filesystem::exists( file.string() + ".bad" ) );
    }
    std::filesystem::remove( file );
    std::filesystem::remove( file.string() + ".bad" );
}


TEST_CASE( "Profile: the recent songs are the latest first, each once, and SeenTier round-trips" )
{
    PlayerProfile profile( "" );
    for( const char* song : { "A", "B", "C", "A" } )
    {
        profile.RecordSong( song, Result( 10, 50.0, 1, 1, 2 ) );
    }
    REQUIRE( profile.RecentSongs.size() == 3 );
    CHECK( profile.RecentSongs[0] == "A" );
    CHECK( profile.RecentSongs[1] == "C" );
    CHECK( profile.RecentSongs[2] == "B" );
    for( int i = 0; i < 20; ++i )
    {
        profile.RecordSong( "Song " + std::to_string( i ), Result( 10, 50.0, 1, 1, 2 ) );
    }
    CHECK( profile.RecentSongs.size() == PlayerProfile::kRecentSongs );
    CHECK( profile.RecentSongs[0] == "Song 19" );

    // A new profile hasn't seen a room; one from before SeenTier existed has seen its own.
    PlayerProfile fresh( "" );
    CHECK( fresh.SeenTier == -1 );
    PlayerProfile old( "" );
    old.FromJson( json::parse( R"({ "HideoutTier": 1 })" ) );
    CHECK( old.SeenTier == 1 );
    old.SeenTier = 0;
    PlayerProfile copy( "" );
    copy.FromJson( old.ToJson() );
    CHECK( copy.SeenTier == 0 );
    CHECK( copy.RecentSongs.empty() );
}


TEST_CASE( "Profile: a lesson can be marked passed and unpassed without playing it" )
{
    PlayerProfile profile( "" );
    profile.SetLessonPassed( "flam", true );
    CHECK( profile.LessonPassed( "flam" ) );
    CHECK( profile.LessonsPassed() == 1 );
    profile.SetLessonPassed( "flam", false );
    CHECK_FALSE( profile.LessonPassed( "flam" ) );
    profile.SetLessonPassed( "", true );
    CHECK( profile.LessonsPassed() == 0 );
}


TEST_CASE( "Profile: a version 1 profile loads as version 2 with its banked songs beaten" )
{
    PlayerProfile profile( "" );
    CHECK( profile.LoadedVersion() == PlayerProfile::kVersion );
    profile.FromJson( json::parse( kVersion1Profile ) );
    CHECK( profile.LoadedVersion() == 1 );

    // Banked at any accuracy (0 too) is beaten; not banked is not. The set's length is kept.
    CHECK( Flags( profile, "set-part" ) == std::vector<bool>{ true, false, true, true, false } );
    CHECK( Flags( profile, "set-passed" ) == std::vector<bool>{ true, true, true, true, true } );
    CHECK( Flags( profile, "set-low" ) == std::vector<bool>{ true, true, true, true, true } );
    CHECK( Flags( profile, "set-opened" ) == std::vector<bool>{ false, false, false, false, false } );
    // A OneSitting set banked nothing, so there is nothing to mark.
    CHECK( Flags( profile, "set-sitting" ).empty() );

    // Banked and Passed are as they were: beaten songs alone don't pass a set here.
    const PlayerProfile::StoryRecord* part = profile.FindStory( "set-part" );
    REQUIRE( part );
    CHECK( part->Banked == std::vector<double>{ 82.5, -1.0, 0.0, 64.0, -1.0 } );
    CHECK_FALSE( part->Passed );
    CHECK( part->BeatenCount() == 3 );
    CHECK( profile.FindStory( "set-passed" )->Passed );
    CHECK( profile.FindStory( "set-passed" )->AllBeaten( 5 ) );
    CHECK( profile.FindStory( "set-sitting" )->Passed );
    CHECK_FALSE( profile.FindStory( "set-low" )->Passed );
    CHECK( profile.FindStory( "set-low" )->AllBeaten( 5 ) );
    CHECK( profile.FindStory( "set-none" ) == nullptr );

    // The rest of the record comes through, and an old song's last play is not known.
    const PlayerProfile::SongRecord* song = profile.FindSong( "Band - Song A" );
    REQUIRE( song );
    CHECK( song->Plays == 3 );
    CHECK( song->BestScore == 4200 );
    CHECK( song->BestAccuracy == doctest::Approx( 88.5 ) );
    CHECK( song->LastPlayed == 0 );
    CHECK( profile.FindSong( "Band - Song B" )->FullCombo );
    CHECK( profile.LessonPassed( "single-paradiddle" ) );
    CHECK( profile.HideoutTier == 1 );
    CHECK( profile.SeenTier == 1 );
    CHECK( profile.BandName == "The Fixtures" );
    CHECK( profile.CompletedGigs.count( "backyard-party" ) == 1 );
    CHECK( profile.BandMembers["bass"] == "candidate-b" );
    CHECK( profile.UnlockedItems.count( "item:practice-pad" ) == 1 );
    REQUIRE( profile.RecentSongs.size() == 2 );
    CHECK( profile.RecentSongs[0] == "Band - Song B" );

    // It writes version 2 (the current one), and that reads back the same without migrating again.
    const json written = profile.ToJson();
    CHECK( PlayerProfile::kVersion >= 2 );
    CHECK( written["Version"] == PlayerProfile::kVersion );
    CHECK( written["Story"]["set-part"]["Beaten"] == json::parse( "[ true, false, true, true, false ]" ) );
    CHECK( written["Story"]["set-part"]["Banked"].size() == 5 );
    CHECK( written["Songs"]["Band - Song A"]["LastPlayed"] == 0 );
    PlayerProfile again( "" );
    again.FromJson( written );
    CHECK( again.LoadedVersion() == PlayerProfile::kVersion );
    CHECK( again.ToJson() == written );
}


TEST_CASE( "Profile: a version 1 file is version 2 once saved, and loads the same again" )
{
    const TempProfile temp( "drumsmith_profile_v1_test.json" );
    temp.Write( kVersion1Profile );
    json saved;
    {
        PlayerProfile profile( temp.File );
        CHECK( profile.LoadedVersion() == 1 );
        // Loading alone leaves the file as it was.
        CHECK( temp.Text() == kVersion1Profile );
        CHECK( Flags( profile, "set-part" ) == std::vector<bool>{ true, false, true, true, false } );
        profile.Save();
        saved = profile.ToJson();
    }
    const json onDisk = json::parse( temp.Text(), nullptr, false );
    REQUIRE( onDisk.is_object() );
    CHECK( onDisk["Version"] == PlayerProfile::kVersion );
    CHECK( onDisk == saved );
    {
        PlayerProfile profile( temp.File );
        CHECK( profile.LoadedVersion() == PlayerProfile::kVersion );
        CHECK( profile.ToJson() == saved );
        CHECK( Flags( profile, "set-part" ) == std::vector<bool>{ true, false, true, true, false } );
    }
    CHECK_FALSE( std::filesystem::exists( temp.File + ".bad" ) );
}


TEST_CASE( "Profile: a profile with no Version is version 1, and an odd Version is read as best it can be" )
{
    json root = json::parse( kVersion1Profile );
    root.erase( "Version" );
    PlayerProfile profile( "" );
    profile.FromJson( root );
    CHECK( profile.LoadedVersion() == 1 );
    CHECK( Flags( profile, "set-part" ) == std::vector<bool>{ true, false, true, true, false } );
    CHECK( profile.ToJson()["Version"] == PlayerProfile::kVersion );

    // Not a number, or below 1: version 1. A whole number written as a float is that number.
    for( const char* version : { R"("2")", "null", "0", "-4", "0.5", "[ 2 ]" } )
    {
        CAPTURE( version );
        root["Version"] = json::parse( version );
        profile.FromJson( root );
        CHECK( profile.LoadedVersion() == 1 );
        CHECK( Flags( profile, "set-part" ) == std::vector<bool>{ true, false, true, true, false } );
    }
    root["Version"] = 2.0;
    profile.FromJson( root );
    CHECK( profile.LoadedVersion() == 2 );
    root["Version"] = 1e300;
    profile.FromJson( root );
    CHECK( profile.LoadedVersion() > PlayerProfile::kVersion );

    // Nothing to migrate is fine too.
    profile.FromJson( json::object() );
    CHECK( profile.LoadedVersion() == 1 );
    CHECK( profile.Story.empty() );
    profile.FromJson( json::parse( R"({ "Story": [ 1, 2 ] })" ) );
    CHECK( profile.Story.empty() );
    profile.FromJson( json::parse( R"({ "Story": { "set-a": 5, "set-b": { "Banked": "all" }, "set-c": { "Banked": [ "x", 70.0 ] } } })" ) );
    CHECK( profile.FindStory( "set-a" ) == nullptr );
    CHECK( Flags( profile, "set-b" ).empty() );
    CHECK( Flags( profile, "set-c" ) == std::vector<bool>{ false, true } );
    profile.FromJson( json::parse( "[]" ) );
    CHECK( profile.Story.empty() );
}


TEST_CASE( "Profile: a version 2 profile is read as it is, banked or not" )
{
    // Version 2 means what it says: a banked song that isn't beaten stays unbeaten.
    PlayerProfile profile( "" );
    profile.FromJson( json::parse( R"({
        "Version": 2,
        "Story": { "set-a": { "Banked": [ 95.0, 40.0, -1.0 ], "Beaten": [ true, false, false ], "Passed": false } }
    })" ) );
    CHECK( profile.LoadedVersion() == 2 );
    CHECK( Flags( profile, "set-a" ) == std::vector<bool>{ true, false, false } );

    // A version 1 file that somehow has Beaten keeps what is beaten and adds what is banked.
    profile.FromJson( json::parse( R"({
        "Story": { "set-a": { "Banked": [ -1.0, 40.0, -1.0 ], "Beaten": [ true, false, false, true ] } }
    })" ) );
    CHECK( Flags( profile, "set-a" ) == std::vector<bool>{ true, true, false, true } );
}


TEST_CASE( "Profile: Beaten and LastPlayed round-trip" )
{
    const TempProfile temp( "drumsmith_profile_beaten_test.json" );
    {
        PlayerProfile profile( temp.File );
        profile.RecordSong( "Song A", Result( 1000, 80.0, 50, 3, 100 ), 1700000000 );
        profile.RecordSong( "Song B", Result( 500, 70.0, 20, 9, 100 ), 1700000500 );
        PlayerProfile::StoryRecord& record = profile.Story["set-a"];
        record.Banked = { 91.0, 55.0, -1.0, -1.0, -1.0 };
        record.SetBeaten( 0 );
        record.SetBeaten( 3 );
        record.Passed = false;
        profile.Story["set-b"].SetBeaten( 1 );
        profile.Save();
    }
    {
        PlayerProfile profile( temp.File );
        CHECK( profile.LoadedVersion() == PlayerProfile::kVersion );
        REQUIRE( profile.FindSong( "Song A" ) );
        CHECK( profile.FindSong( "Song A" )->LastPlayed == 1700000000 );
        CHECK( profile.FindSong( "Song B" )->LastPlayed == 1700000500 );
        const PlayerProfile::StoryRecord* record = profile.FindStory( "set-a" );
        REQUIRE( record );
        CHECK( record->Banked == std::vector<double>{ 91.0, 55.0, -1.0, -1.0, -1.0 } );
        CHECK( record->Beaten == std::vector<bool>{ true, false, false, true, false } );
        CHECK_FALSE( record->Passed );
        // A record with nothing banked is written at Beaten's length.
        const PlayerProfile::StoryRecord* other = profile.FindStory( "set-b" );
        REQUIRE( other );
        CHECK( other->Beaten == std::vector<bool>{ false, true } );
        CHECK( other->Banked == std::vector<double>{ -1.0, -1.0 } );

        PlayerProfile copy( "" );
        copy.FromJson( profile.ToJson() );
        CHECK( copy.ToJson() == profile.ToJson() );
    }
}


TEST_CASE( "Profile: a play is stamped with the time it ended" )
{
    PlayerProfile profile( "" );
    // The time given, when one is given.
    profile.RecordSong( "Song A", Result( 10, 50.0, 1, 1, 2 ), 1000 );
    CHECK( profile.FindSong( "Song A" )->LastPlayed == 1000 );
    profile.RecordSong( "Song A", Result( 10, 50.0, 1, 1, 2 ), 2000 );
    CHECK( profile.FindSong( "Song A" )->LastPlayed == 2000 );
    // The latest play recorded, even when the clock has gone back.
    profile.RecordSong( "Song A", Result( 10, 50.0, 1, 1, 2 ), 1500 );
    CHECK( profile.FindSong( "Song A" )->LastPlayed == 1500 );
    // No time: the play counts, the stamp stays.
    profile.RecordSong( "Song A", Result( 10, 50.0, 1, 1, 2 ), 0 );
    profile.RecordSong( "Song A", Result( 10, 50.0, 1, 1, 2 ), -5 );
    CHECK( profile.FindSong( "Song A" )->LastPlayed == 1500 );
    CHECK( profile.FindSong( "Song A" )->Plays == 5 );
    profile.RecordSong( "Song B", Result( 10, 50.0, 1, 1, 2 ), 0 );
    CHECK( profile.FindSong( "Song B" )->LastPlayed == 0 );
    CHECK( profile.RecordSong( "", Result( 1, 1.0, 1, 0, 1 ), 3000 ).NewBestScore == false );
    CHECK( profile.FindSong( "" ) == nullptr );

    // No time asked for: now, in seconds since 1970 (after 2020, and not milliseconds).
    const std::int64_t before = PlayerProfile::NowUtc();
    profile.RecordSong( "Song C", Result( 10, 50.0, 1, 1, 2 ) );
    const std::int64_t after = PlayerProfile::NowUtc();
    CHECK( before > 1577836800 );
    CHECK( before < 100000000000LL );
    CHECK( profile.FindSong( "Song C" )->LastPlayed >= before );
    CHECK( profile.FindSong( "Song C" )->LastPlayed <= after );

    // A stamp that isn't a whole number of seconds since the epoch is not known, never now.
    PlayerProfile odd( "" );
    odd.FromJson( json::parse( R"({ "Version": 2, "Songs": {
        "None": { "Plays": 1 },
        "Text": { "Plays": 1, "LastPlayed": "yesterday" },
        "Negative": { "Plays": 1, "LastPlayed": -20 },
        "Float": { "Plays": 1, "LastPlayed": 1700000000.5 },
        "Null": { "Plays": 1, "LastPlayed": null },
        "Good": { "Plays": 1, "LastPlayed": 4102444800 }
    } })" ) );
    for( const char* key : { "None", "Text", "Negative", "Float", "Null" } )
    {
        CAPTURE( key );
        REQUIRE( odd.FindSong( key ) );
        CHECK( odd.FindSong( key )->LastPlayed == 0 );
    }
    // Past 2038: the stamp is 64 bits.
    CHECK( odd.FindSong( "Good" )->LastPlayed == 4102444800LL );
}


TEST_CASE( "Profile: Banked and Beaten of different lengths load at the longer one" )
{
    PlayerProfile profile( "" );
    profile.FromJson( json::parse( R"({
        "Version": 2,
        "Story": {
            "short-beaten": { "Banked": [ 80.0, 70.0, -1.0, 60.0, -1.0 ], "Beaten": [ true ], "Passed": false },
            "long-beaten": { "Banked": [ 80.0, -1.0 ], "Beaten": [ true, false, true, true, false ], "Passed": true },
            "no-beaten": { "Banked": [ 80.0, 70.0 ] },
            "no-banked": { "Beaten": [ false, true ] },
            "odd-beaten": { "Banked": [ 80.0, 70.0, 60.0, 50.0 ], "Beaten": [ 1, "true", null, true ] },
            "not-arrays": { "Banked": 5, "Beaten": true, "Passed": true }
        }
    })" ) );
    // Past the end of Beaten: not beaten, even when banked (this is version 2, not a migration).
    const PlayerProfile::StoryRecord* record = profile.FindStory( "short-beaten" );
    REQUIRE( record );
    CHECK( record->Banked == std::vector<double>{ 80.0, 70.0, -1.0, 60.0, -1.0 } );
    CHECK( record->Beaten == std::vector<bool>{ true, false, false, false, false } );
    // Past the end of Banked: not banked, and still beaten.
    record = profile.FindStory( "long-beaten" );
    REQUIRE( record );
    CHECK( record->Banked == std::vector<double>{ 80.0, -1.0, -1.0, -1.0, -1.0 } );
    CHECK( record->Beaten == std::vector<bool>{ true, false, true, true, false } );
    CHECK( record->Passed );
    CHECK( Flags( profile, "no-beaten" ) == std::vector<bool>{ false, false } );
    CHECK( profile.FindStory( "no-banked" )->Banked == std::vector<double>{ -1.0, -1.0 } );
    CHECK( Flags( profile, "no-banked" ) == std::vector<bool>{ false, true } );
    // Only a JSON true is beaten.
    CHECK( Flags( profile, "odd-beaten" ) == std::vector<bool>{ false, false, false, true } );
    record = profile.FindStory( "not-arrays" );
    REQUIRE( record );
    CHECK( record->Banked.empty() );
    CHECK( record->Beaten.empty() );
    CHECK( record->Passed );

    // Saved, the two are the same length.
    const json written = profile.ToJson();
    for( auto it = written["Story"].begin(); it != written["Story"].end(); ++it )
    {
        const std::string set = it.key();
        CAPTURE( set );
        CHECK( it.value()["Banked"].size() == it.value()["Beaten"].size() );
    }

    // In memory either can run short (GigSession::Bank grows Banked alone); it is written padded.
    PlayerProfile live( "" );
    live.Story["set-a"].Banked = { 50.0, 60.0, 70.0 };
    live.Story["set-a"].SetBeaten( 1 );
    CHECK( live.Story["set-a"].Beaten.size() == 2 );
    CHECK( live.ToJson()["Story"]["set-a"]["Beaten"] == json::parse( "[ false, true, false ]" ) );
    CHECK( live.Story["set-a"].Beaten.size() == 2 );
}


TEST_CASE( "Profile: keys it doesn't know are ignored" )
{
    PlayerProfile profile( "" );
    profile.FromJson( json::parse( R"({
        "Version": 2,
        "Mystery": { "Deep": [ 1, 2, 3 ] },
        "Songs": { "Song A": { "Plays": 2, "BestScore": 300, "LastPlayed": 1700000000, "Stars": 5, "Grade": "A" } },
        "Lessons": { "flam": { "Passed": true, "Medal": "gold" } },
        "Story": { "set-a": { "Banked": [ 70.0 ], "Beaten": [ true ], "Passed": false, "Crowd": [ 0.4 ], "Notes": "hand-edited" } },
        "HideoutTier": 2
    })" ) );
    const PlayerProfile::SongRecord* song = profile.FindSong( "Song A" );
    REQUIRE( song );
    CHECK( song->Plays == 2 );
    CHECK( song->BestScore == 300 );
    CHECK( song->LastPlayed == 1700000000 );
    CHECK( profile.LessonPassed( "flam" ) );
    CHECK( Flags( profile, "set-a" ) == std::vector<bool>{ true } );
    CHECK( profile.HideoutTier == 2 );
    // They aren't written back.
    const json written = profile.ToJson();
    CHECK_FALSE( written.contains( "Mystery" ) );
    CHECK_FALSE( written["Songs"]["Song A"].contains( "Stars" ) );
    CHECK_FALSE( written["Story"]["set-a"].contains( "Crowd" ) );

    // The same in a version 1 file, through the migration.
    profile.FromJson( json::parse( R"({
        "Version": 1,
        "Mystery": 4,
        "Story": { "set-a": { "Banked": [ 70.0, -1.0 ], "Crowd": [ 0.4 ] } }
    })" ) );
    CHECK( Flags( profile, "set-a" ) == std::vector<bool>{ true, false } );
}


TEST_CASE( "Profile: a newer build's file is copied aside before it is saved over, and no copy is written over" )
{
    const TempProfile temp( "drumsmith_profile_newer_test.json" );
    // Whatever the next version turns out to be: this build doesn't know it.
    const int version = PlayerProfile::kVersion + 1;
    const std::string copy = ".v" + std::to_string( version );
    const auto newerFile = [version]( int inPlays ) {
        return R"({
 "Version": )" + std::to_string( version ) + R"(,
 "Encore": { "Unlocked": true },
 "Songs": { "Song A": { "Plays": )" + std::to_string( inPlays ) + R"(, "BestScore": 800, "BestAccuracy": 77.0, "LastPlayed": 1700000000, "Stars": 5 } },
 "Story": { "set-a": { "Banked": [ 90.0, 30.0, -1.0 ], "Beaten": [ true, false, false ], "Passed": false, "Crowd": [ 0.9, 0.2, 0.0 ] } },
 "HideoutTier": 3
})";
    };
    const std::string newer = newerFile( 4 );
    temp.Write( newer );
    {
        PlayerProfile profile( temp.File );
        // What this build knows is read, with no migration: banked and not beaten stays so.
        CHECK( profile.LoadedVersion() == version );
        REQUIRE( profile.FindSong( "Song A" ) );
        CHECK( profile.FindSong( "Song A" )->Plays == 4 );
        CHECK( profile.FindSong( "Song A" )->LastPlayed == 1700000000 );
        CHECK( Flags( profile, "set-a" ) == std::vector<bool>{ true, false, false } );
        CHECK( profile.HideoutTier == 3 );
        // The newer file is beside it, byte for byte, and loading alone changed nothing.
        CHECK( temp.Text( copy.c_str() ) == newer );
        CHECK( temp.Text() == newer );
    }
    {
        // Loaded again unsaved: the same file isn't copied twice.
        PlayerProfile profile( temp.File );
        CHECK_FALSE( std::filesystem::exists( temp.File + copy + ".1" ) );
        profile.RecordSong( "Song B", Result( 10, 50.0, 1, 1, 2 ), 1700000100 );
    }
    // Saved in this build's format; the copy still has what that dropped.
    const json onDisk = json::parse( temp.Text(), nullptr, false );
    REQUIRE( onDisk.is_object() );
    CHECK( onDisk["Version"] == PlayerProfile::kVersion );
    CHECK_FALSE( onDisk.contains( "Encore" ) );
    CHECK( onDisk["Songs"].contains( "Song B" ) );
    CHECK( onDisk["Songs"]["Song A"]["Plays"] == 4 );
    CHECK( temp.Text( copy.c_str() ) == newer );
    {
        PlayerProfile profile( temp.File );
        CHECK( profile.LoadedVersion() == PlayerProfile::kVersion );
    }

    // The newer build comes back and goes again: its second file gets a copy of its own, and
    // the first copy is still the first file.
    const std::string later = newerFile( 9 );
    temp.Write( later );
    {
        PlayerProfile profile( temp.File );
        CHECK( profile.FindSong( "Song A" )->Plays == 9 );
        profile.Save();
    }
    CHECK( temp.Text( copy.c_str() ) == newer );
    CHECK( temp.Text( ( copy + ".1" ).c_str() ) == later );
    CHECK_FALSE( std::filesystem::exists( temp.File + copy + ".2" ) );
    CHECK( json::parse( temp.Text(), nullptr, false )["Version"] == PlayerProfile::kVersion );
}


TEST_CASE( "Profile: a newer build's file that can't be copied aside is never written" )
{
    const TempProfile temp( "drumsmith_profile_blocked_test.json" );
    const int version = PlayerProfile::kVersion + 5;
    const std::string newer = R"({ "Version": )" + std::to_string( version ) + R"(, "Encore": true, "Songs": { "Song A": { "Plays": 4 } } })";
    temp.Write( newer );
    // Something in the way of the copy that isn't a file: a folder of that name.
    std::filesystem::create_directory( temp.File + ".v" + std::to_string( version ) );
    {
        PlayerProfile profile( temp.File );
        CHECK( profile.LoadedVersion() == version );
        REQUIRE( profile.FindSong( "Song A" ) );
        CHECK( profile.FindSong( "Song A" )->Plays == 4 );
        // The run still works in memory.
        profile.RecordSong( "Song A", Result( 10, 50.0, 1, 1, 2 ), 1700000100 );
        CHECK( profile.FindSong( "Song A" )->Plays == 5 );
        profile.Save();
    }
    CHECK( temp.Text() == newer );
    CHECK_FALSE( std::filesystem::exists( temp.File + ".tmp" ) );
}


TEST_CASE( "Profile: a story record's beaten songs" )
{
    PlayerProfile::StoryRecord record;
    CHECK_FALSE( record.IsBeaten( 0 ) );
    CHECK_FALSE( record.IsBeaten( -1 ) );
    CHECK_FALSE( record.IsBeaten( 99 ) );
    CHECK( record.BeatenCount() == 0 );
    CHECK_FALSE( record.AllBeaten( 5 ) );
    CHECK_FALSE( record.AllBeaten( 0 ) );

    // Marking a song grows the flags to it and leaves Banked alone.
    record.SetBeaten( 2 );
    CHECK( record.Beaten == std::vector<bool>{ false, false, true } );
    CHECK( record.Banked.empty() );
    CHECK( record.IsBeaten( 2 ) );
    CHECK_FALSE( record.IsBeaten( 1 ) );
    CHECK_FALSE( record.IsBeaten( 3 ) );
    // A song that was never there needs no flag to be unbeaten.
    record.SetBeaten( 7, false );
    record.SetBeaten( -1 );
    record.SetBeaten( -3, false );
    CHECK( record.Beaten.size() == 3 );

    for( int song : { 0, 1, 3, 4 } )
    {
        CHECK_FALSE( record.AllBeaten( 5 ) );
        record.SetBeaten( song );
    }
    CHECK( record.BeatenCount() == 5 );
    CHECK( record.AllBeaten( 5 ) );
    CHECK( record.AllBeaten( 3 ) );
    CHECK_FALSE( record.AllBeaten( 6 ) );
    CHECK_FALSE( record.AllBeaten( 0 ) );
    CHECK_FALSE( record.Passed );

    record.SetBeaten( 4, false );
    CHECK_FALSE( record.IsBeaten( 4 ) );
    CHECK( record.BeatenCount() == 4 );
    CHECK_FALSE( record.AllBeaten( 5 ) );
    CHECK( record.AllBeaten( 4 ) );

    PlayerProfile profile( "" );
    CHECK( profile.FindStory( "set-a" ) == nullptr );
    profile.Story["set-a"] = record;
    REQUIRE( profile.FindStory( "set-a" ) );
    CHECK( profile.FindStory( "set-a" )->BeatenCount() == 4 );
    CHECK( profile.FindStory( "" ) == nullptr );
}
