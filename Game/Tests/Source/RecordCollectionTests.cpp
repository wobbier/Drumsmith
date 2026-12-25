#include <doctest/doctest.h>
#include "CoreGame/RecordCollection.h"
#include "Config/PlayerProfile.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    using Songs = std::map<std::string, PlayerProfile::SongRecord>;

    PlayerProfile::SongRecord Record( int inPlays, double inAccuracy, bool inFullCombo = false, std::int64_t inLastPlayed = 0 )
    {
        PlayerProfile::SongRecord record;
        record.Plays = inPlays;
        record.BestAccuracy = inAccuracy;
        record.FullCombo = inFullCombo;
        record.LastPlayed = inLastPlayed;
        return record;
    }


    // A library song played once with that best accuracy.
    RecordFormat LibraryFormat( double inAccuracy, bool inFullCombo = false )
    {
        return RecordCollection::FormatOf( RecordRules(), Record( 1, inAccuracy, inFullCombo ), false, false );
    }


    RecordFormat CampaignFormat( double inAccuracy, bool inFullCombo, bool inBeaten )
    {
        return RecordCollection::FormatOf( RecordRules(), Record( 1, inAccuracy, inFullCombo ), true, inBeaten );
    }


    RecordSongInfo Song( const std::string& inTitle, const std::string& inArtist = "", const std::string& inArt = "" )
    {
        RecordSongInfo song;
        song.Title = inTitle;
        song.Artist = inArtist;
        song.ArtPath = inArt;
        return song;
    }


    std::vector<std::string> Keys( const std::vector<RecordEntry>& inEntries )
    {
        std::vector<std::string> keys;
        for( const RecordEntry& entry : inEntries )
        {
            keys.push_back( entry.Key );
        }
        return keys;
    }


    RecordEntry Entry( const std::string& inKey, RecordFormat inFormat, const std::string& inTitle = "" )
    {
        RecordEntry entry;
        entry.Key = inKey;
        entry.Format = inFormat;
        entry.Title = inTitle.empty() ? inKey : inTitle;
        return entry;
    }


    RecordStorageUnit Unit( const std::string& inId, RecordFormat inStores, int inCapacity, int inAppears, int inTier )
    {
        RecordStorageUnit unit;
        unit.Id = inId;
        unit.Name = inId;
        unit.Stores = inStores;
        unit.Capacity = inCapacity;
        unit.Appears = inAppears;
        unit.Tier = inTier;
        return unit;
    }


    // Two tape units and two vinyl units, the second of each in the second room.
    RecordRules SmallRoom()
    {
        RecordRules rules;
        rules.Units.push_back( Unit( "stack", RecordFormat::Tape, 3, 1, 0 ) );
        rules.Units.push_back( Unit( "box", RecordFormat::Tape, 5, 4, 0 ) );
        rules.Units.push_back( Unit( "lean", RecordFormat::Vinyl, 2, 1, 0 ) );
        rules.Units.push_back( Unit( "crate", RecordFormat::Vinyl, 4, 3, 1 ) );
        return rules;
    }


    RecordCounts Counts( int inTapes, int inVinyls, int inGolds )
    {
        RecordCounts counts;
        counts.Tapes = inTapes;
        counts.Vinyls = inVinyls;
        counts.Golds = inGolds;
        return counts;
    }


    // The game's Progression.json, found from the build's folder or the project's; false when it
    // can't be reached.
    bool ShippedRoot( json& outRoot )
    {
        std::filesystem::path root = std::filesystem::current_path();
        for( int up = 0; up < 8 && !std::filesystem::exists( root / "Assets/Progression/Progression.json" ) && root.has_parent_path() && root != root.parent_path(); ++up )
        {
            root = root.parent_path();
        }
        std::ifstream file( root / "Assets/Progression/Progression.json" );
        if( !file )
        {
            return false;
        }
        std::stringstream text;
        text << file.rdbuf();
        outRoot = json::parse( text.str(), nullptr, false );
        return !outRoot.is_discarded();
    }
}


TEST_CASE( "RecordCollection: a library song is a tape from 60%" )
{
    CHECK( LibraryFormat( 0.0 ) == RecordFormat::None );
    CHECK( LibraryFormat( 59.9 ) == RecordFormat::None );
    CHECK( LibraryFormat( 60.0 ) == RecordFormat::Tape );
    CHECK( LibraryFormat( 75.0 ) == RecordFormat::Tape );
    CHECK( LibraryFormat( 89.9 ) == RecordFormat::Tape );
}


TEST_CASE( "RecordCollection: 90% presses a song to vinyl" )
{
    CHECK( LibraryFormat( 89.9 ) == RecordFormat::Tape );
    CHECK( LibraryFormat( 90.0 ) == RecordFormat::Vinyl );
    CHECK( LibraryFormat( 100.0 ) == RecordFormat::Vinyl );
}


TEST_CASE( "RecordCollection: an accuracy counts as the results screen shows it" )
{
    // The screen prints one decimal: a run shown as 90.0% is a vinyl, one shown as 89.9% isn't.
    CHECK( LibraryFormat( 89.94 ) == RecordFormat::Tape );
    CHECK( LibraryFormat( 89.96 ) == RecordFormat::Vinyl );
    CHECK( LibraryFormat( 59.94 ) == RecordFormat::None );
    CHECK( LibraryFormat( 59.96 ) == RecordFormat::Tape );
}


TEST_CASE( "RecordCollection: a full combo is a gold pressing at any accuracy" )
{
    CHECK( LibraryFormat( 100.0, true ) == RecordFormat::Gold );
    CHECK( LibraryFormat( 90.0, true ) == RecordFormat::Gold );
    // Every note hit, most of them "Great" or "Good": under the vinyl mark, and even under the
    // tape's, it is gold all the same.
    CHECK( LibraryFormat( 80.0, true ) == RecordFormat::Gold );
    CHECK( LibraryFormat( 50.0, true ) == RecordFormat::Gold );
    CHECK( LibraryFormat( 100.0, false ) == RecordFormat::Vinyl );
}


TEST_CASE( "RecordCollection: a library song never finished is not owned" )
{
    // A record with bests and no plays (a file changed by hand).
    CHECK( RecordCollection::FormatOf( RecordRules(), Record( 0, 95.0, true ), false, false ) == RecordFormat::None );
    // A tape rule that asks for nothing takes any finished song, and still not an unplayed one.
    RecordRules anything;
    anything.Tape.Accuracy = 0.0;
    CHECK( RecordCollection::FormatOf( anything, Record( 1, 3.0 ), false, false ) == RecordFormat::Tape );
    CHECK( RecordCollection::FormatOf( anything, Record( 0, 0.0 ), false, false ) == RecordFormat::None );
}


TEST_CASE( "RecordCollection: a rule with no accuracy to reach doesn't look at the record's" )
{
    // A full combo whose accuracy is nonsense (a profile changed by hand) is gold all the same.
    CHECK( RecordCollection::FormatOf( RecordRules(), Record( 1, -5.0, true ), false, false ) == RecordFormat::Gold );
    CHECK( RecordCollection::FormatOf( RecordRules(), Record( 1, -5.0, false ), false, false ) == RecordFormat::None );
    RecordRules anything;
    anything.Tape.Accuracy = 0.0;
    CHECK( RecordCollection::FormatOf( anything, Record( 1, -5.0 ), false, false ) == RecordFormat::Tape );
    // An accuracy that rounds to 0.0 asks for none.
    RecordFormatRule rule;
    CHECK_FALSE( rule.Asks() );
    rule.Accuracy = 0.04;
    CHECK_FALSE( rule.AsksAccuracy() );
    CHECK_FALSE( rule.Asks() );
    CHECK( rule.Holds( Record( 1, -5.0 ) ) );
    rule.Accuracy = 0.05;
    CHECK( rule.AsksAccuracy() );
    CHECK_FALSE( rule.Holds( Record( 1, 0.0 ) ) );
    CHECK( rule.Holds( Record( 1, 0.06 ) ) );
    rule = RecordFormatRule{ 0.0, true };
    CHECK( rule.Asks() );
    CHECK_FALSE( rule.AsksAccuracy() );
}


TEST_CASE( "RecordCollection: nothing orders the marks: a song is on the best format it meets" )
{
    RecordRules rules;
    rules.Tape.Accuracy = 95.0;
    rules.Vinyl.Accuracy = 50.0;
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 40.0 ), false, false ) == RecordFormat::None );
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 55.0 ), false, false ) == RecordFormat::Vinyl );
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 96.0 ), false, false ) == RecordFormat::Vinyl );
}


TEST_CASE( "RecordCollection: a campaign song is owned once beaten, whatever its accuracy" )
{
    // Not beaten: nothing, however well it was played.
    CHECK( CampaignFormat( 75.0, false, false ) == RecordFormat::None );
    CHECK( CampaignFormat( 99.0, false, false ) == RecordFormat::None );
    CHECK( CampaignFormat( 100.0, true, false ) == RecordFormat::None );
    // Beaten: a tape under the library's mark too, and better as its record says.
    CHECK( CampaignFormat( 20.0, false, true ) == RecordFormat::Tape );
    CHECK( CampaignFormat( 59.9, false, true ) == RecordFormat::Tape );
    CHECK( CampaignFormat( 89.9, false, true ) == RecordFormat::Tape );
    CHECK( CampaignFormat( 90.0, false, true ) == RecordFormat::Vinyl );
    CHECK( CampaignFormat( 70.0, true, true ) == RecordFormat::Gold );
    // Beaten with no record at all.
    CHECK( RecordCollection::FormatOf( RecordRules(), PlayerProfile::SongRecord(), true, true ) == RecordFormat::Tape );
}


TEST_CASE( "RecordCollection: the thresholds come from the rules" )
{
    RecordRules rules;
    rules.Tape.Accuracy = 40.0;
    rules.Vinyl.Accuracy = 80.0;
    rules.Gold = RecordFormatRule{ 95.0, false };
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 39.0 ), false, false ) == RecordFormat::None );
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 40.0 ), false, false ) == RecordFormat::Tape );
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 80.0 ), false, false ) == RecordFormat::Vinyl );
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 94.0, true ), false, false ) == RecordFormat::Vinyl );
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 95.0 ), false, false ) == RecordFormat::Gold );
    // Both conditions set: both must hold.
    rules.Gold = RecordFormatRule{ 95.0, true };
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 96.0 ), false, false ) == RecordFormat::Vinyl );
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 94.0, true ), false, false ) == RecordFormat::Vinyl );
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 96.0, true ), false, false ) == RecordFormat::Gold );
    CHECK( &rules.Rule( RecordFormat::Tape ) == &rules.Tape );
    CHECK( &rules.Rule( RecordFormat::Vinyl ) == &rules.Vinyl );
    CHECK( &rules.Rule( RecordFormat::Gold ) == &rules.Gold );
    CHECK_FALSE( rules.Rule( RecordFormat::None ).Asks() );
}


TEST_CASE( "RecordCollection: the collection holds what is owned, with the library's title, artist and art" )
{
    Songs songs;
    songs["Band - Owned"] = Record( 4, 72.5, false, 1000 );
    songs["Band - Pressed"] = Record( 2, 93.0, false, 2000 );
    songs["Band - Gold"] = Record( 9, 97.0, true, 3000 );
    songs["Band - Rough"] = Record( 6, 41.0, false, 4000 );
    songs["Band - Deleted"] = Record( 30, 99.0, true, 5000 );
    songs["NoTitle"] = Record( 1, 60.0 );
    RecordLibrary library;
    library["Band - Owned"] = Song( "Owned", "Band", "/songs/Band - Owned/album.png" );
    library["Band - Pressed"] = Song( "Pressed", "Band", "/songs/Band - Pressed/album.jpg" );
    library["Band - Gold"] = Song( "Gold", "Band" );
    library["Band - Rough"] = Song( "Rough", "Band" );
    library["Band - Unplayed"] = Song( "Unplayed", "Band" );
    library["NoTitle"] = Song( "" );

    const std::vector<RecordEntry> collection = RecordCollection::Collect( RecordRules(), songs, library, RecordCampaign() );
    // Shelf order: no artist first, then Band's by title. The song under 60%, the one never
    // played and the one whose folder is gone are not in it.
    REQUIRE( Keys( collection ) == std::vector<std::string>{ "NoTitle", "Band - Gold", "Band - Owned", "Band - Pressed" } );
    CHECK( collection[0].Title == "NoTitle" );     // no title in the library: its key
    CHECK( collection[0].Format == RecordFormat::Tape );
    CHECK( collection[1].Format == RecordFormat::Gold );
    CHECK( collection[1].Plays == 9 );
    CHECK( collection[1].FullCombo );
    CHECK( collection[1].ArtPath.empty() );
    CHECK( collection[2].Format == RecordFormat::Tape );
    CHECK( collection[2].Title == "Owned" );
    CHECK( collection[2].Artist == "Band" );
    CHECK( collection[2].ArtPath == "/songs/Band - Owned/album.png" );
    CHECK( collection[2].Plays == 4 );
    CHECK( collection[2].BestAccuracy == doctest::Approx( 72.5 ) );
    CHECK( collection[2].LastPlayed == 1000 );
    CHECK_FALSE( collection[2].Campaign );
    CHECK( collection[3].Format == RecordFormat::Vinyl );

    const RecordCounts counts = RecordCollection::Count( collection );
    CHECK( counts.Tapes == 2 );
    CHECK( counts.Vinyls == 1 );
    CHECK( counts.Golds == 1 );
    CHECK( counts.Owned() == 4 );

    // Songs lists the unowned one too, by key.
    const std::vector<RecordEntry> all = RecordCollection::Songs( RecordRules(), songs, library, RecordCampaign() );
    REQUIRE( Keys( all ) == std::vector<std::string>{ "Band - Gold", "Band - Owned", "Band - Pressed", "Band - Rough", "NoTitle" } );
    CHECK( all[3].Format == RecordFormat::None );
}


TEST_CASE( "RecordCollection: campaign songs in the collection" )
{
    Songs songs;
    songs["Story - Beaten"] = Record( 1, 48.0 );
    songs["Story - Not Yet"] = Record( 3, 96.0, true );
    songs["Story - Beaten Well"] = Record( 2, 91.0 );
    songs["Story - Gone"] = Record( 2, 91.0 );
    RecordLibrary library;
    library["Story - Beaten"] = Song( "Beaten", "Story" );
    library["Story - Not Yet"] = Song( "Not Yet", "Story" );
    library["Story - Beaten Well"] = Song( "Beaten Well", "Story" );
    library["Story - Beaten (stand-in)"] = Song( "Beaten", "Story" );
    library["Story - Beaten (second chart)"] = Song( "Beaten", "Story" );
    library["Story - Untouched"] = Song( "Untouched", "Story" );
    RecordCampaign campaign;
    campaign["Story - Beaten"] = true;
    campaign["Story - Not Yet"] = false;
    campaign["Story - Beaten Well"] = true;
    // The same recording's other charts answer as beaten too. Never played, they are not three
    // tapes of one song.
    campaign["Story - Beaten (stand-in)"] = true;
    campaign["Story - Beaten (second chart)"] = true;
    campaign["Story - Untouched"] = false;
    campaign["Story - Gone"] = true;         // beaten, its folder gone
    campaign["Story - Never Charted"] = true;

    std::vector<RecordEntry> collection = RecordCollection::Collect( RecordRules(), songs, library, campaign );
    REQUIRE( Keys( collection ) == std::vector<std::string>{ "Story - Beaten", "Story - Beaten Well" } );
    CHECK( collection[0].Format == RecordFormat::Tape );
    CHECK( collection[0].Campaign );
    CHECK( collection[1].Format == RecordFormat::Vinyl );

    const std::vector<RecordEntry> all = RecordCollection::Songs( RecordRules(), songs, library, campaign );
    REQUIRE( Keys( all ) == std::vector<std::string>{ "Story - Beaten", "Story - Beaten Well", "Story - Not Yet" } );
    CHECK( all[2].Format == RecordFormat::None );
    CHECK( all[2].Campaign );

    // The second chart played too is its own tape, and a record with no plays (changed by hand)
    // of a beaten song is one as well.
    songs["Story - Beaten (second chart)"] = Record( 1, 30.0 );
    songs["Story - Beaten (stand-in)"] = Record( 0, 0.0 );
    collection = RecordCollection::Collect( RecordRules(), songs, library, campaign );
    CHECK( Keys( collection ) == std::vector<std::string>{ "Story - Beaten", "Story - Beaten (second chart)", "Story - Beaten (stand-in)", "Story - Beaten Well" } );
}


TEST_CASE( "RecordCollection: shelf order is by artist, then title, then key, in any case" )
{
    Songs songs;
    RecordLibrary library;
    const auto add = [&]( const std::string& inKey, const std::string& inTitle, const std::string& inArtist ) {
        songs[inKey] = Record( 1, 70.0 );
        library[inKey] = Song( inTitle, inArtist );
    };
    add( "k1", "Zebra", "abba" );
    add( "k2", "apple", "ABBA" );
    add( "k3", "Middle", "Abba" );
    add( "k4", "First", "blink-182" );
    add( "k5", "Aardvark", "Zed" );
    add( "k7", "Same", "Twins" );
    add( "k6", "Same", "Twins" );
    add( "k8", "same", "twins" );
    const std::vector<RecordEntry> collection = RecordCollection::Collect( RecordRules(), songs, library, RecordCampaign() );
    CHECK( Keys( collection ) == std::vector<std::string>{ "k2", "k3", "k1", "k4", "k6", "k7", "k8", "k5" } );
}


TEST_CASE( "RecordCollection: most played is by plays, then the latest played, then title" )
{
    Songs songs;
    songs["a"] = Record( 5, 70.0, false, 100 );
    songs["b"] = Record( 9, 30.0, false, 50 );      // not owned: still what the player plays
    songs["c"] = Record( 5, 70.0, false, 300 );
    songs["d"] = Record( 5, 70.0, false, 0 );       // time not known: after those that are
    songs["e"] = Record( 5, 70.0, false, 0 );
    songs["f"] = Record( 5, 70.0, false, 0 );
    songs["g"] = Record( 5, 70.0, false, 0 );
    songs["h"] = Record( 5, 70.0, false, 100 );     // as "a": the title decides
    songs["gone"] = Record( 99, 100.0, true, 900 );
    songs["zero"] = Record( 0, 80.0 );
    songs["campaign"] = Record( 7, 88.0, false, 10 );   // played, not beaten: on the list all the same
    RecordLibrary library;
    library["a"] = Song( "Alpha" );
    library["b"] = Song( "Bravo" );
    library["c"] = Song( "Charlie" );
    library["d"] = Song( "zulu" );
    library["e"] = Song( "Echo" );
    library["f"] = Song( "Tango" );
    library["g"] = Song( "TANGO" );
    library["h"] = Song( "able" );
    library["zero"] = Song( "Zero" );
    library["campaign"] = Song( "Campaign" );
    library["by-hand"] = Song( "By Hand" );
    RecordCampaign campaign;
    campaign["campaign"] = false;
    campaign["by-hand"] = true;     // beaten with no record: never played

    const std::vector<RecordEntry> played = RecordCollection::MostPlayed( RecordRules(), songs, library, campaign, 50 );
    // b (9), campaign (7), then the fives: c (300), then at 100 "able" before "Alpha", then no
    // time: Echo, Tango (f before g by key, their titles the same but for case), zulu.
    REQUIRE( Keys( played ) == std::vector<std::string>{ "b", "campaign", "c", "h", "a", "e", "f", "g", "d" } );
    CHECK( played[0].Format == RecordFormat::None );
    CHECK( played[0].Plays == 9 );
    CHECK( played[1].Format == RecordFormat::None );
    CHECK( played[2].Format == RecordFormat::Tape );

    CHECK( Keys( RecordCollection::MostPlayed( RecordRules(), songs, library, campaign, 3 ) ) == std::vector<std::string>{ "b", "campaign", "c" } );
    CHECK( RecordCollection::MostPlayed( RecordRules(), songs, library, campaign, 0 ).empty() );
    CHECK( RecordCollection::MostPlayed( RecordRules(), songs, library, campaign, -2 ).empty() );
    CHECK( RecordCollection::MostPlayed( RecordRules(), Songs(), library, campaign, 5 ).empty() );
}


TEST_CASE( "RecordCollection: counts by format" )
{
    const RecordCounts counts = Counts( 7, 3, 2 );
    CHECK( counts.Owned() == 12 );
    // Reached never falls as a tape is pressed: every record was a tape once.
    CHECK( counts.Reached( RecordFormat::Tape ) == 12 );
    CHECK( counts.Reached( RecordFormat::Vinyl ) == 5 );
    CHECK( counts.Reached( RecordFormat::Gold ) == 2 );
    CHECK( counts.Reached( RecordFormat::None ) == 0 );
    // Stored: the tapes still on tape; a gold pressing stays with the vinyl.
    CHECK( counts.Stored( RecordFormat::Tape ) == 7 );
    CHECK( counts.Stored( RecordFormat::Vinyl ) == 5 );
    CHECK( counts.Stored( RecordFormat::Gold ) == 2 );
    CHECK( counts.Stored( RecordFormat::None ) == 0 );
}


TEST_CASE( "RecordCollection: storage is empty for a new player" )
{
    const RecordRules rules = SmallRoom();
    const RecordStorage storage = RecordCollection::Store( rules, RecordCounts(), 0 );
    REQUIRE( storage.Units.size() == 4 );
    for( size_t i = 0; i < storage.Units.size(); ++i )
    {
        CHECK( storage.Units[i].Unit == static_cast<int>( i ) );
        CHECK_FALSE( storage.Units[i].Unlocked );
        CHECK( storage.Units[i].Held == 0 );
        CHECK_FALSE( storage.Units[i].Full() );
        CHECK( storage.Units[i].Capacity == rules.Units[i].Capacity );
    }
    CHECK( storage.LooseOf( RecordFormat::Tape ) == 0 );
    CHECK( storage.LooseOf( RecordFormat::Vinyl ) == 0 );
    CHECK( storage.LooseOf( RecordFormat::Gold ) == 0 );
}


TEST_CASE( "RecordCollection: storage fills in order: one short, exactly full, overflowing" )
{
    const RecordRules rules = SmallRoom();
    // One tape: the stack appears with it; the box waits for the fourth.
    RecordStorage storage = RecordCollection::Store( rules, Counts( 1, 0, 0 ), 0 );
    CHECK( storage.Units[0].Unlocked );
    CHECK( storage.Units[0].Held == 1 );
    CHECK( storage.Units[0].First == 0 );
    CHECK_FALSE( storage.Units[1].Unlocked );

    // One short of filling the stack.
    storage = RecordCollection::Store( rules, Counts( 2, 0, 0 ), 0 );
    CHECK( storage.Units[0].Held == 2 );
    CHECK_FALSE( storage.Units[0].Full() );
    CHECK_FALSE( storage.Units[1].Unlocked );

    // Exactly full: the box still isn't there, and nothing is loose.
    storage = RecordCollection::Store( rules, Counts( 3, 0, 0 ), 0 );
    CHECK( storage.Units[0].Held == 3 );
    CHECK( storage.Units[0].Full() );
    CHECK_FALSE( storage.Units[1].Unlocked );
    CHECK( storage.LooseOf( RecordFormat::Tape ) == 0 );

    // The fourth brings the box and goes in it.
    storage = RecordCollection::Store( rules, Counts( 4, 0, 0 ), 0 );
    CHECK( storage.Units[0].Full() );
    CHECK( storage.Units[1].Unlocked );
    CHECK( storage.Units[1].Held == 1 );
    CHECK( storage.Units[1].First == 3 );
    CHECK_FALSE( storage.Units[1].Full() );

    // Both exactly full.
    storage = RecordCollection::Store( rules, Counts( 8, 0, 0 ), 0 );
    CHECK( storage.Units[0].Full() );
    CHECK( storage.Units[1].Held == 5 );
    CHECK( storage.Units[1].Full() );
    CHECK( storage.LooseOf( RecordFormat::Tape ) == 0 );

    // More than the room holds: the rest is loose.
    storage = RecordCollection::Store( rules, Counts( 30, 0, 0 ), 0 );
    CHECK( storage.Units[0].Held == 3 );
    CHECK( storage.Units[1].Held == 5 );
    CHECK( storage.LooseOf( RecordFormat::Tape ) == 22 );
    CHECK( storage.LooseOf( RecordFormat::Vinyl ) == 0 );

    REQUIRE( storage.Find( rules, "box" ) != nullptr );
    CHECK( storage.Find( rules, "box" )->Held == 5 );
    CHECK( storage.Find( rules, "shelf" ) == nullptr );
}


TEST_CASE( "RecordCollection: a storage unit waits for its room" )
{
    const RecordRules rules = SmallRoom();
    // Five vinyl in the first room: two lean on the wall, the crate is a room away, three are loose.
    RecordStorage storage = RecordCollection::Store( rules, Counts( 0, 5, 0 ), 0 );
    CHECK( storage.Units[2].Unlocked );
    CHECK( storage.Units[2].Held == 2 );
    CHECK_FALSE( storage.Units[3].Unlocked );
    CHECK( storage.Units[3].Held == 0 );
    CHECK( storage.LooseOf( RecordFormat::Vinyl ) == 3 );

    // The second room has the crate, and every room after it.
    for( const int tier : { 1, 2, 7 } )
    {
        storage = RecordCollection::Store( rules, Counts( 0, 5, 0 ), tier );
        CHECK( storage.Units[3].Unlocked );
        CHECK( storage.Units[3].Held == 3 );
        CHECK( storage.Units[3].First == 2 );
        CHECK( storage.LooseOf( RecordFormat::Vinyl ) == 0 );
    }

    // In the second room with too few to bring it out.
    storage = RecordCollection::Store( rules, Counts( 0, 2, 0 ), 1 );
    CHECK_FALSE( storage.Units[3].Unlocked );

    // A tier under the first room has nothing; every record is loose.
    storage = RecordCollection::Store( rules, Counts( 6, 5, 0 ), -1 );
    for( const RecordUnitState& state : storage.Units )
    {
        CHECK_FALSE( state.Unlocked );
        CHECK( state.Held == 0 );
    }
    CHECK( storage.LooseOf( RecordFormat::Tape ) == 6 );
    CHECK( storage.LooseOf( RecordFormat::Vinyl ) == 5 );
}


TEST_CASE( "RecordCollection: pressing a tape to vinyl moves it, and no storage goes away" )
{
    const RecordRules rules = SmallRoom();
    // Four tapes: the box is out, holding one.
    RecordStorage storage = RecordCollection::Store( rules, Counts( 4, 0, 0 ), 0 );
    CHECK( storage.Units[1].Unlocked );
    CHECK( storage.Units[1].Held == 1 );
    CHECK_FALSE( storage.Units[2].Unlocked );

    // Two pressed: the box stays (four were owned), now empty; the two lean on the wall.
    storage = RecordCollection::Store( rules, Counts( 2, 2, 0 ), 0 );
    CHECK( storage.Units[0].Held == 2 );
    CHECK( storage.Units[1].Unlocked );
    CHECK( storage.Units[1].Held == 0 );
    CHECK( storage.Units[2].Unlocked );
    CHECK( storage.Units[2].Held == 2 );

    // Gold pressings sit with the vinyl; with no unit storing Gold none is loose.
    storage = RecordCollection::Store( rules, Counts( 0, 1, 3 ), 0 );
    CHECK( storage.Units[2].Held == 2 );
    CHECK( storage.LooseOf( RecordFormat::Vinyl ) == 2 );
    CHECK( storage.LooseOf( RecordFormat::Gold ) == 0 );
}


TEST_CASE( "RecordCollection: a unit storing Gold shows the gold pressings a second time" )
{
    RecordRules rules = SmallRoom();
    rules.Units.push_back( Unit( "frames", RecordFormat::Gold, 2, 1, 0 ) );
    RecordStorage storage = RecordCollection::Store( rules, Counts( 1, 1, 0 ), 0 );
    CHECK_FALSE( storage.Units[4].Unlocked );

    storage = RecordCollection::Store( rules, Counts( 1, 1, 3 ), 1 );
    CHECK( storage.Units[2].Held == 2 );    // on the vinyl shelf with the rest
    CHECK( storage.Units[3].Held == 2 );
    CHECK( storage.Units[4].Unlocked );
    CHECK( storage.Units[4].Held == 2 );
    CHECK( storage.Units[4].Full() );
    CHECK( storage.LooseOf( RecordFormat::Gold ) == 1 );
    CHECK( storage.LooseOf( RecordFormat::Vinyl ) == 0 );
}


TEST_CASE( "RecordCollection: a locked unit is passed over, and a unit can be there from the start" )
{
    RecordRules rules;
    rules.Units.push_back( Unit( "later", RecordFormat::Tape, 10, 1, 2 ) );
    rules.Units.push_back( Unit( "now", RecordFormat::Tape, 4, 0, 0 ) );
    RecordStorage storage = RecordCollection::Store( rules, RecordCounts(), 0 );
    CHECK_FALSE( storage.Units[0].Unlocked );
    CHECK( storage.Units[1].Unlocked );     // Appears 0: an empty shelf from the first visit
    CHECK( storage.Units[1].Held == 0 );

    storage = RecordCollection::Store( rules, Counts( 6, 0, 0 ), 0 );
    CHECK( storage.Units[0].Held == 0 );
    CHECK( storage.Units[1].Held == 4 );
    CHECK( storage.Units[1].First == 0 );
    CHECK( storage.LooseOf( RecordFormat::Tape ) == 2 );

    storage = RecordCollection::Store( rules, Counts( 6, 0, 0 ), 2 );
    CHECK( storage.Units[0].Held == 6 );
    CHECK( storage.Units[1].Held == 0 );
    CHECK( storage.Units[1].First == 6 );
}


TEST_CASE( "RecordCollection: which record sits in which unit" )
{
    const RecordRules rules = SmallRoom();
    const std::vector<RecordEntry> collection = {
        Entry( "a", RecordFormat::Tape ), Entry( "b", RecordFormat::Vinyl ), Entry( "c", RecordFormat::Tape ), Entry( "d", RecordFormat::Gold ),
        Entry( "e", RecordFormat::Tape ), Entry( "f", RecordFormat::Tape ), Entry( "g", RecordFormat::Vinyl ), Entry( "h", RecordFormat::None ),
    };
    const std::vector<int> tapes = RecordCollection::Stored( collection, RecordFormat::Tape );
    const std::vector<int> vinyls = RecordCollection::Stored( collection, RecordFormat::Vinyl );
    CHECK( tapes == std::vector<int>{ 0, 2, 4, 5 } );
    CHECK( vinyls == std::vector<int>{ 1, 3, 6 } );    // the gold pressing among them
    CHECK( RecordCollection::Stored( collection, RecordFormat::Gold ) == std::vector<int>{ 3 } );
    CHECK( RecordCollection::Stored( collection, RecordFormat::None ).empty() );

    const RecordCounts counts = RecordCollection::Count( collection );
    CHECK( static_cast<int>( tapes.size() ) == counts.Stored( RecordFormat::Tape ) );
    CHECK( static_cast<int>( vinyls.size() ) == counts.Stored( RecordFormat::Vinyl ) );
    const RecordStorage storage = RecordCollection::Store( rules, counts, 1 );
    // The box holds the fourth tape, "f"; the crate the third vinyl, "g".
    const RecordUnitState* box = storage.Find( rules, "box" );
    const RecordUnitState* crate = storage.Find( rules, "crate" );
    REQUIRE( box != nullptr );
    REQUIRE( crate != nullptr );
    REQUIRE( box->Held == 1 );
    CHECK( collection[static_cast<size_t>( tapes[static_cast<size_t>( box->First )] )].Key == "f" );
    REQUIRE( crate->Held == 1 );
    CHECK( collection[static_cast<size_t>( vinyls[static_cast<size_t>( crate->First )] )].Key == "g" );
}


TEST_CASE( "RecordCollection: what a run changed" )
{
    const std::vector<RecordEntry> before = { Entry( "a", RecordFormat::Tape, "Alpha" ), Entry( "b", RecordFormat::Tape, "Bravo" ), Entry( "c", RecordFormat::Vinyl, "Charlie" ),
        Entry( "x", RecordFormat::Gold, "X-Ray" ) };

    SUBCASE( "nothing changed" )
    {
        const std::vector<RecordChange> changes = RecordCollection::Changes( RecordCollection::Formats( before ), before );
        CHECK( changes.empty() );
        CHECK( RecordCollection::NoticeLines( changes ).empty() );
    }
    SUBCASE( "a new tape" )
    {
        std::vector<RecordEntry> after = before;
        after.push_back( Entry( "d", RecordFormat::Tape, "Delta" ) );
        const std::vector<RecordChange> changes = RecordCollection::Changes( RecordCollection::Formats( before ), after );
        REQUIRE( changes.size() == 1 );
        CHECK( changes[0].Key == "d" );
        CHECK( changes[0].Title == "Delta" );
        CHECK( changes[0].From == RecordFormat::None );
        CHECK( changes[0].To == RecordFormat::Tape );
        CHECK( changes[0].Text == "New tape: Delta" );
        CHECK( RecordCollection::NoticeLines( changes ) == std::vector<std::string>{ "New tape: Delta" } );
    }
    SUBCASE( "pressed to vinyl" )
    {
        std::vector<RecordEntry> after = before;
        after[1].Format = RecordFormat::Vinyl;
        const std::vector<RecordChange> changes = RecordCollection::Changes( RecordCollection::Formats( before ), after );
        REQUIRE( changes.size() == 1 );
        CHECK( changes[0].From == RecordFormat::Tape );
        CHECK( changes[0].To == RecordFormat::Vinyl );
        CHECK( changes[0].Text == "Bravo pressed to vinyl" );
    }
    SUBCASE( "a gold pressing, from vinyl and from tape" )
    {
        std::vector<RecordEntry> after = before;
        after[0].Format = RecordFormat::Gold;
        after[2].Format = RecordFormat::Gold;
        const std::vector<RecordChange> changes = RecordCollection::Changes( RecordCollection::Formats( before ), after );
        REQUIRE( changes.size() == 2 );
        CHECK( changes[0].From == RecordFormat::Tape );
        CHECK( changes[0].Text == "Gold pressing: Alpha" );
        CHECK( changes[1].From == RecordFormat::Vinyl );
        CHECK( changes[1].Text == "Gold pressing: Charlie" );
    }
    SUBCASE( "from nothing straight to gold: one line" )
    {
        std::vector<RecordEntry> after = before;
        after.push_back( Entry( "e", RecordFormat::Gold, "Echo" ) );
        after.push_back( Entry( "f", RecordFormat::Vinyl, "Foxtrot" ) );
        const std::vector<RecordChange> changes = RecordCollection::Changes( RecordCollection::Formats( before ), after );
        REQUIRE( changes.size() == 2 );
        CHECK( changes[0].From == RecordFormat::None );
        CHECK( changes[0].To == RecordFormat::Gold );
        CHECK( changes[0].Text == "Gold pressing: Echo" );
        CHECK( changes[1].Text == "Foxtrot pressed to vinyl" );
    }
    SUBCASE( "a record gone or worse than it was is no news" )
    {
        std::vector<RecordEntry> after = { Entry( "a", RecordFormat::Tape, "Alpha" ), Entry( "c", RecordFormat::Tape, "Charlie" ), Entry( "x", RecordFormat::None, "X-Ray" ) };
        CHECK( RecordCollection::Changes( RecordCollection::Formats( before ), after ).empty() );
    }
    SUBCASE( "an unowned song after is no news" )
    {
        std::vector<RecordEntry> after = before;
        after.push_back( Entry( "n", RecordFormat::None, "Nope" ) );
        CHECK( RecordCollection::Changes( RecordCollection::Formats( before ), after ).empty() );
    }
}


TEST_CASE( "RecordCollection: many changes at once are told in one line" )
{
    std::vector<RecordEntry> after;
    for( int i = 0; i < 5; ++i )
    {
        after.push_back( Entry( "tape" + std::to_string( i ), RecordFormat::Tape ) );
    }
    after.push_back( Entry( "vinyl", RecordFormat::Vinyl ) );
    std::vector<RecordChange> changes = RecordCollection::Changes( {}, after );
    REQUIRE( changes.size() == 6 );
    // Up to the limit each has its own line.
    CHECK( RecordCollection::NoticeLines( changes ).size() == 6 );
    CHECK( RecordCollection::NoticeLines( changes, 5 ) == std::vector<std::string>{ "The collection grew: 5 new tapes, 1 pressed to vinyl" } );

    after.push_back( Entry( "gold", RecordFormat::Gold ) );
    changes = RecordCollection::Changes( {}, after );
    CHECK( RecordCollection::NoticeLines( changes ) == std::vector<std::string>{ "The collection grew: 5 new tapes, 1 pressed to vinyl, 1 gold pressing" } );

    after.push_back( Entry( "gold2", RecordFormat::Gold ) );
    after.erase( after.begin(), after.begin() + 4 );
    changes = RecordCollection::Changes( {}, after );
    CHECK( RecordCollection::NoticeLines( changes, 1 ) == std::vector<std::string>{ "The collection grew: 1 new tape, 1 pressed to vinyl, 2 gold pressings" } );
    // Only gold: no leading comma, and a limit under nothing is nothing.
    changes = RecordCollection::Changes( {}, { Entry( "g1", RecordFormat::Gold ), Entry( "g2", RecordFormat::Gold ) } );
    CHECK( RecordCollection::NoticeLines( changes, -3 ) == std::vector<std::string>{ "The collection grew: 2 gold pressings" } );
}


TEST_CASE( "RecordCollection: what was announced is read back from the profile's unlocks" )
{
    CHECK( std::string( RecordCollection::Kind( RecordFormat::Tape ) ) == "tape" );
    CHECK( std::string( RecordCollection::Kind( RecordFormat::Vinyl ) ) == "vinyl" );
    CHECK( std::string( RecordCollection::Kind( RecordFormat::Gold ) ) == "gold" );
    CHECK( std::string( RecordCollection::Kind( RecordFormat::None ) ).empty() );

    const std::set<std::string> unlocks = {
        "item:radio", "tier:garage", "milestone:first-song", "story:s01-basement",
        "tape:Band - Song", "vinyl:Band - Song",
        "gold:Straight To Gold",
        "tape:Ratio 3:1 (Live)",
        "tape:", "vinyl", "Tape:Wrong Case", "tapes:Not A Kind",
    };
    const std::map<std::string, RecordFormat> announced = RecordCollection::Announced( unlocks );
    REQUIRE( announced.size() == 3 );
    CHECK( announced.at( "Band - Song" ) == RecordFormat::Vinyl );
    CHECK( announced.at( "Straight To Gold" ) == RecordFormat::Gold );
    CHECK( announced.at( "Ratio 3:1 (Live)" ) == RecordFormat::Tape );

    // A change kept as "<kind>:<key>" is not a change the next time.
    std::set<std::string> kept = unlocks;
    const std::vector<RecordEntry> collection = { Entry( "Band - Song", RecordFormat::Gold ), Entry( "New One", RecordFormat::Tape ), Entry( "Straight To Gold", RecordFormat::Gold ) };
    const std::vector<RecordChange> changes = RecordCollection::Changes( RecordCollection::Announced( kept ), collection );
    REQUIRE( changes.size() == 2 );
    CHECK( changes[0].Text == "Gold pressing: Band - Song" );
    CHECK( changes[1].Text == "New tape: New One" );
    for( const RecordChange& change : changes )
    {
        kept.insert( std::string( RecordCollection::Kind( change.To ) ) + ":" + change.Key );
    }
    CHECK( RecordCollection::Changes( RecordCollection::Announced( kept ), collection ).empty() );
}


TEST_CASE( "RecordCollection: a run that crosses 90% reads as pressed to vinyl" )
{
    // The whole path on a real profile, kept in memory: record, collect, compare.
    PlayerProfile profile( "" );
    RecordLibrary library;
    library["Band - Song"] = Song( "Song", "Band", "/songs/Band - Song/album.png" );
    library["Story - Opener"] = Song( "Opener", "Story" );
    RecordCampaign campaign;
    campaign["Story - Opener"] = false;
    const RecordRules rules;
    const auto collect = [&]() { return RecordCollection::Collect( rules, profile.Songs(), library, campaign ); };
    const auto play = [&]( const std::string& inKey, double inAccuracy, int inMissed ) {
        const std::map<std::string, RecordFormat> before = RecordCollection::Formats( collect() );
        PlayerProfile::SongResult result;
        result.Accuracy = inAccuracy;
        result.TotalNotes = 200;
        result.Missed = inMissed;
        result.MaxCombo = inMissed == 0 ? 200 : 80;
        profile.RecordSong( inKey, result, 1000 );
        return RecordCollection::NoticeLines( RecordCollection::Changes( before, collect() ) );
    };

    CHECK( play( "Band - Song", 52.0, 60 ).empty() );
    CHECK( play( "Band - Song", 71.0, 30 ) == std::vector<std::string>{ "New tape: Song" } );
    CHECK( play( "Band - Song", 84.0, 12 ).empty() );
    CHECK( play( "Band - Song", 91.5, 4 ) == std::vector<std::string>{ "Song pressed to vinyl" } );
    CHECK( play( "Band - Song", 70.0, 20 ).empty() );      // a worse run takes nothing away
    CHECK( play( "Band - Song", 97.0, 0 ) == std::vector<std::string>{ "Gold pressing: Song" } );
    CHECK( play( "Band - Song", 99.0, 0 ).empty() );

    // The campaign's opener: played well, nothing until it is beaten.
    CHECK( play( "Story - Opener", 93.0, 5 ).empty() );
    const std::map<std::string, RecordFormat> before = RecordCollection::Formats( collect() );
    campaign["Story - Opener"] = true;
    CHECK( RecordCollection::NoticeLines( RecordCollection::Changes( before, collect() ) ) == std::vector<std::string>{ "Opener pressed to vinyl" } );

    const std::vector<RecordEntry> played = RecordCollection::MostPlayed( rules, profile.Songs(), library, campaign, 5 );
    REQUIRE( played.size() == 2 );
    CHECK( played[0].Key == "Band - Song" );
    CHECK( played[0].Plays == 7 );
    CHECK( played[0].ArtPath == "/songs/Band - Song/album.png" );
}


TEST_CASE( "RecordCollection: format names" )
{
    RecordFormat format = RecordFormat::None;
    CHECK( RecordCollection::FormatFromName( "Tape", format ) );
    CHECK( format == RecordFormat::Tape );
    CHECK( RecordCollection::FormatFromName( "vinyl", format ) );
    CHECK( format == RecordFormat::Vinyl );
    CHECK( RecordCollection::FormatFromName( "GOLD", format ) );
    CHECK( format == RecordFormat::Gold );
    CHECK( RecordCollection::FormatFromName( "None", format ) );
    CHECK( format == RecordFormat::None );
    format = RecordFormat::Gold;
    CHECK_FALSE( RecordCollection::FormatFromName( "Cassette", format ) );
    CHECK_FALSE( RecordCollection::FormatFromName( "", format ) );
    CHECK( format == RecordFormat::Gold );     // left alone
    for( const RecordFormat each : { RecordFormat::None, RecordFormat::Tape, RecordFormat::Vinyl, RecordFormat::Gold } )
    {
        RecordFormat back = RecordFormat::None;
        CHECK( RecordCollection::FormatFromName( RecordCollection::FormatName( each ), back ) );
        CHECK( back == each );
    }
}


TEST_CASE( "RecordCollection: rules with no data are the defaults" )
{
    const auto isDefault = []( const RecordRules& inRules ) {
        return inRules.Tape.Accuracy == 60.0 && !inRules.Tape.FullCombo && inRules.Vinyl.Accuracy == 90.0 && !inRules.Vinyl.FullCombo
            && inRules.Gold.Accuracy == 0.0 && inRules.Gold.FullCombo && inRules.Units.empty();
    };
    CHECK( isDefault( RecordRules() ) );
    CHECK( isDefault( RecordCollection::LoadRules( json() ) ) );
    CHECK( isDefault( RecordCollection::LoadRules( json::object() ) ) );
    CHECK( isDefault( RecordCollection::LoadRules( json::array( { 1, 2 } ) ) ) );
    CHECK( isDefault( RecordCollection::LoadRules( json::parse( R"({ "Tiers": [] })" ) ) ) );
    CHECK( isDefault( RecordCollection::LoadRules( json::parse( R"({ "Collection": 7 })" ) ) ) );
    CHECK( isDefault( RecordCollection::LoadRules( json::parse( R"({ "Collection": { "Formats": [ 1 ], "Storage": { "Id": "x" } } })" ) ) ) );
}


TEST_CASE( "RecordCollection: rules from data" )
{
    const RecordRules rules = RecordCollection::LoadRules( json::parse( R"({
        "Collection": {
            "Formats": {
                "Tape": { "Accuracy": 50 },
                "Vinyl": { "Accuracy": 85.5 },
                "Gold": { "Accuracy": 98, "FullCombo": false }
            },
            "Storage": [
                { "Id": "box", "Name": "A box", "Stores": "Tape", "Capacity": 12, "Appears": 3, "Tier": 0 },
                { "Id": "shelf", "Stores": "vinyl", "Capacity": 30, "Appears": 0, "Tier": 2 },
                { "Id": "frames", "Stores": "Gold" }
            ]
        }
    })" ) );
    // A format is named in any case, in "Formats" as in "Stores".
    const RecordRules lower = RecordCollection::LoadRules( json::parse( R"({ "Collection": { "Formats": {
        "tape": { "Accuracy": 10 }, "VINYL": { "Accuracy": 70 }, "gold": { "Accuracy": 99, "FullCombo": false } } } })" ) );
    CHECK( lower.Tape.Accuracy == doctest::Approx( 10.0 ) );
    CHECK( lower.Vinyl.Accuracy == doctest::Approx( 70.0 ) );
    CHECK( lower.Gold.Accuracy == doctest::Approx( 99.0 ) );
    CHECK_FALSE( lower.Gold.FullCombo );
    CHECK( rules.Tape.Accuracy == doctest::Approx( 50.0 ) );
    CHECK( rules.Vinyl.Accuracy == doctest::Approx( 85.5 ) );
    CHECK( rules.Gold.Accuracy == doctest::Approx( 98.0 ) );
    CHECK_FALSE( rules.Gold.FullCombo );
    REQUIRE( rules.Units.size() == 3 );
    CHECK( rules.Units[0].Id == "box" );
    CHECK( rules.Units[0].Name == "A box" );
    CHECK( rules.Units[0].Stores == RecordFormat::Tape );
    CHECK( rules.Units[0].Capacity == 12 );
    CHECK( rules.Units[0].Appears == 3 );
    CHECK( rules.Units[0].Tier == 0 );
    CHECK( rules.Units[1].Name == "shelf" );    // no name: its id
    CHECK( rules.Units[1].Stores == RecordFormat::Vinyl );
    CHECK( rules.Units[1].Appears == 0 );
    CHECK( rules.Units[1].Tier == 2 );
    CHECK( rules.Units[2].Stores == RecordFormat::Gold );
    CHECK( rules.Units[2].Capacity == 1 );
    CHECK( rules.Units[2].Appears == 1 );
    CHECK( rules.Units[2].Tier == 0 );
    REQUIRE( rules.FindUnit( "shelf" ) != nullptr );
    CHECK( rules.FindUnit( "shelf" )->Capacity == 30 );
    CHECK( rules.FindUnit( "nope" ) == nullptr );
}


TEST_CASE( "RecordCollection: bad values in the data keep their defaults or are brought into range" )
{
    const RecordRules rules = RecordCollection::LoadRules( json::parse( R"({
        "Collection": {
            "Formats": {
                "Tape": { "Accuracy": -20, "FullCombo": "yes" },
                "Vinyl": { "Accuracy": 250 },
                "Gold": { "Accuracy": "high", "FullCombo": 1 },
                "Platinum": { "Accuracy": 99 }
            },
            "Storage": [
                { "Id": "ok", "Stores": "Tape", "Capacity": 0, "Appears": -5, "Tier": -1 },
                { "Id": "huge", "Stores": "Vinyl", "Capacity": 1e12, "Appears": 1e12, "Tier": 900 },
                { "Id": "words", "Stores": "Tape", "Capacity": "lots", "Appears": null, "Tier": [ 1 ] },
                { "Id": "half", "Stores": "Tape", "Capacity": 7.9, "Appears": 2.5, "Tier": 1.2 },
                { "Id": "ok", "Stores": "Vinyl", "Capacity": 9 },
                { "Id": "", "Stores": "Tape" },
                { "Stores": "Tape" },
                { "Id": 12, "Stores": "Tape" },
                { "Id": "no-format" },
                { "Id": "none", "Stores": "None" },
                { "Id": "cd", "Stores": "CD" },
                { "Id": "number", "Stores": 2 },
                "tape-box",
                null
            ]
        }
    })" ) );
    CHECK( rules.Tape.Accuracy == doctest::Approx( 0.0 ) );
    CHECK_FALSE( rules.Tape.FullCombo );
    CHECK( rules.Vinyl.Accuracy == doctest::Approx( 100.0 ) );
    CHECK( rules.Gold.Accuracy == doctest::Approx( 0.0 ) );
    CHECK( rules.Gold.FullCombo );
    REQUIRE( rules.Units.size() == 4 );
    CHECK( rules.Units[0].Id == "ok" );
    CHECK( rules.Units[0].Stores == RecordFormat::Tape );   // the first of an id is kept
    CHECK( rules.Units[0].Capacity == 1 );
    CHECK( rules.Units[0].Appears == 0 );
    CHECK( rules.Units[0].Tier == 0 );
    CHECK( rules.Units[1].Id == "huge" );
    CHECK( rules.Units[1].Capacity == 100000 );
    CHECK( rules.Units[1].Appears == 1000000 );
    CHECK( rules.Units[1].Tier == 64 );
    CHECK( rules.Units[2].Id == "words" );
    CHECK( rules.Units[2].Capacity == 1 );
    CHECK( rules.Units[2].Appears == 1 );
    CHECK( rules.Units[2].Tier == 0 );
    CHECK( rules.Units[3].Id == "half" );
    CHECK( rules.Units[3].Capacity == 7 );
    CHECK( rules.Units[3].Appears == 2 );
    CHECK( rules.Units[3].Tier == 1 );
}


TEST_CASE( "RecordCollection: a better format that asks for nothing goes back to its default" )
{
    // Every tape would be gold, or every tape a vinyl.
    RecordRules rules = RecordCollection::LoadRules( json::parse( R"({ "Collection": { "Formats": {
        "Tape": { "Accuracy": 0 }, "Vinyl": { "Accuracy": 0 }, "Gold": { "FullCombo": false } } } })" ) );
    CHECK( rules.Tape.Accuracy == doctest::Approx( 0.0 ) );     // a tape may ask for nothing
    CHECK( rules.Vinyl.Accuracy == doctest::Approx( 90.0 ) );
    CHECK( rules.Gold.FullCombo );
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 10.0 ), false, false ) == RecordFormat::Tape );

    // An accuracy that rounds to nothing asks for nothing: a 10% play would be a vinyl.
    rules = RecordCollection::LoadRules( json::parse( R"({ "Collection": { "Formats": { "Vinyl": { "Accuracy": 0.04 } } } })" ) );
    CHECK( rules.Vinyl.Accuracy == doctest::Approx( 90.0 ) );
    CHECK( RecordCollection::FormatOf( rules, Record( 1, 70.0 ), false, false ) == RecordFormat::Tape );

    // A rule that asks for one thing is kept as written.
    rules = RecordCollection::LoadRules( json::parse( R"({ "Collection": { "Formats": {
        "Vinyl": { "Accuracy": 0, "FullCombo": true }, "Gold": { "Accuracy": 99, "FullCombo": false } } } })" ) );
    CHECK( rules.Vinyl.Accuracy == doctest::Approx( 0.0 ) );
    CHECK( rules.Vinyl.FullCombo );
    CHECK( rules.Gold.Accuracy == doctest::Approx( 99.0 ) );
    CHECK_FALSE( rules.Gold.FullCombo );
}


TEST_CASE( "RecordCollection: the shipped rules" )
{
    json root;
    if( !ShippedRoot( root ) )
    {
        MESSAGE( "Progression.json not reachable from the test's working folder; skipped" );
        return;
    }
    REQUIRE( root.contains( "Collection" ) );
    const RecordRules rules = RecordCollection::LoadRules( root );
    // A tape at 60%, a vinyl at 90%, gold for a full combo.
    CHECK( rules.Tape.Accuracy == doctest::Approx( 60.0 ) );
    CHECK_FALSE( rules.Tape.FullCombo );
    CHECK( rules.Vinyl.Accuracy == doctest::Approx( 90.0 ) );
    CHECK_FALSE( rules.Vinyl.FullCombo );
    CHECK( rules.Gold.FullCombo );
    CHECK_FALSE( rules.Gold.AsksAccuracy() );

    // Nothing was left out or brought into range as it loaded: the file says what the game does.
    const json& written = root["Collection"]["Storage"];
    REQUIRE( written.is_array() );
    REQUIRE( rules.Units.size() == written.size() );
    const size_t tiers = root.contains( "Tiers" ) ? root["Tiers"].size() : 0;
    REQUIRE( tiers > 0 );
    std::set<std::string> items;
    for( const json& item : root["Items"] )
    {
        items.insert( item.value( "Id", std::string() ) );
    }
    bool hasTape = false;
    bool hasVinyl = false;
    for( size_t i = 0; i < rules.Units.size(); ++i )
    {
        const RecordStorageUnit& unit = rules.Units[i];
        CAPTURE( unit.Id );
        CHECK( unit.Id == written[i].value( "Id", std::string() ) );
        CHECK( items.count( unit.Id ) == 0 );       // not also a hideout item
        CHECK_FALSE( unit.Name.empty() );
        CHECK( static_cast<double>( unit.Capacity ) == written[i].value( "Capacity", -1.0 ) );
        CHECK( static_cast<double>( unit.Appears ) == written[i].value( "Appears", -1.0 ) );
        CHECK( static_cast<double>( unit.Tier ) == written[i].value( "Tier", -1.0 ) );
        CHECK( unit.Tier < static_cast<int>( tiers ) );
        CHECK( unit.Appears >= 1 );     // a new player's room has no storage in it
        hasTape = hasTape || unit.Stores == RecordFormat::Tape;
        hasVinyl = hasVinyl || unit.Stores == RecordFormat::Vinyl;
        // Among the units storing the same thing: a later one is in the same room or a later
        // one, appears no sooner, and appears no later than the record that overflows the ones
        // before it, so no record is loose while a unit is still to come in that room.
        int capacityBefore = 0;
        for( size_t j = 0; j < i; ++j )
        {
            const RecordStorageUnit& earlier = rules.Units[j];
            if( earlier.Stores != unit.Stores )
            {
                continue;
            }
            CHECK( earlier.Tier <= unit.Tier );
            CHECK( earlier.Appears <= unit.Appears );
            capacityBefore += earlier.Capacity;
        }
        CHECK( unit.Appears <= capacityBefore + 1 );
    }
    CHECK( hasTape );
    CHECK( hasVinyl );

    // A new player's room has no storage; the first tape and the first vinyl each bring some.
    for( int tier = 0; tier < static_cast<int>( tiers ); ++tier )
    {
        for( const RecordUnitState& state : RecordCollection::Store( rules, RecordCounts(), tier ).Units )
        {
            CHECK_FALSE( state.Unlocked );
        }
    }
    RecordStorage storage = RecordCollection::Store( rules, Counts( 1, 0, 0 ), 0 );
    int unlocked = 0;
    for( const RecordUnitState& state : storage.Units )
    {
        unlocked += state.Unlocked ? 1 : 0;
    }
    CHECK( unlocked == 1 );
    CHECK( storage.LooseOf( RecordFormat::Tape ) == 0 );
    storage = RecordCollection::Store( rules, Counts( 0, 1, 0 ), 0 );
    CHECK( storage.LooseOf( RecordFormat::Vinyl ) == 0 );

    // What each room holds (Docs/Hideout-and-Progression.md → The record collection has these
    // numbers: change both together).
    REQUIRE( tiers == 4 );
    const int holds[4] = { 20, 40, 80, 160 };
    // The Dive Bar, Radio Station and Gardens move the band. Highway adds four
    // records before the Gardens. The Stadium reprises Free Bird (74 slots, 73 records).
    const int ownedByMove[4] = { 20, 35, 64, 73 };
    for( int tier = 0; tier < 4; ++tier )
    {
        CAPTURE( tier );
        CHECK( 100000 - RecordCollection::Store( rules, Counts( 100000, 0, 0 ), tier ).LooseOf( RecordFormat::Tape ) == holds[tier] );
        CHECK( 100000 - RecordCollection::Store( rules, Counts( 0, 100000, 0 ), tier ).LooseOf( RecordFormat::Vinyl ) == holds[tier] );
        // A campaign player's records are all on show, whether every one is still a tape, every
        // one was pressed to vinyl, or half and half.
        const int owned = ownedByMove[tier];
        CHECK( RecordCollection::Store( rules, Counts( owned, 0, 0 ), tier ).LooseOf( RecordFormat::Tape ) == 0 );
        CHECK( RecordCollection::Store( rules, Counts( 0, owned, 0 ), tier ).LooseOf( RecordFormat::Vinyl ) == 0 );
        const RecordStorage mixed = RecordCollection::Store( rules, Counts( owned / 2, owned - owned / 2 - 1, 1 ), tier );
        CHECK( mixed.LooseOf( RecordFormat::Tape ) == 0 );
        CHECK( mixed.LooseOf( RecordFormat::Vinyl ) == 0 );
        // The first song beaten in a room (the sixth, in the first) brings out everything that
        // room has for tapes, and pressed to vinyl everything it has for vinyl: the campaign
        // alone reaches every unit.
        const int arriving = tier == 0 ? 6 : ownedByMove[tier - 1] + 1;
        for( const RecordFormat format : { RecordFormat::Tape, RecordFormat::Vinyl } )
        {
            const RecordCounts counts = format == RecordFormat::Tape ? Counts( arriving, 0, 0 ) : Counts( 0, arriving, 0 );
            const RecordStorage storage = RecordCollection::Store( rules, counts, tier );
            for( const RecordUnitState& state : storage.Units )
            {
                const RecordStorageUnit& unit = rules.Units[static_cast<size_t>( state.Unit )];
                if( unit.Stores == format )
                {
                    CAPTURE( unit.Id );
                    CHECK( state.Unlocked == ( unit.Tier <= tier ) );
                }
            }
        }
    }
}


TEST_CASE( "RecordCollection: the radio plays nothing of its own with nothing on show and no favourites" )
{
    const RecordRules rules = SmallRoom();
    const std::vector<RecordEntry> none;
    CHECK( RecordCollection::RadioKeys( rules, none, RecordCollection::Store( rules, RecordCounts(), 0 ), {} ).empty() );
    // Favourites are on it with nothing owned.
    const std::vector<std::string> keys = RecordCollection::RadioKeys( rules, none, RecordCollection::Store( rules, RecordCounts(), 0 ), { "b", "a" } );
    CHECK( keys == std::vector<std::string>{ "a", "b" } );
}


TEST_CASE( "RecordCollection: the radio plays what the room shows, then the favourites" )
{
    const RecordRules rules = SmallRoom();
    // Two tapes and one vinyl: all on show in the first room.
    const std::vector<RecordEntry> collection = { Entry( "t1", RecordFormat::Tape ), Entry( "v1", RecordFormat::Vinyl ), Entry( "t2", RecordFormat::Tape ) };
    const RecordStorage storage = RecordCollection::Store( rules, RecordCollection::Count( collection ), 0 );
    // Units in order: the tape stack (t1, t2), then the vinyl lean (v1); a favourite on show isn't twice.
    const std::vector<std::string> keys = RecordCollection::RadioKeys( rules, collection, storage, { "v1", "unowned" } );
    CHECK( keys == std::vector<std::string>{ "t1", "t2", "v1", "unowned" } );
    // The same inputs give the same list.
    CHECK( RecordCollection::RadioKeys( rules, collection, storage, { "v1", "unowned" } ) == keys );
}


TEST_CASE( "RecordCollection: a loose record is off the radio unless it is a favourite" )
{
    const RecordRules rules = SmallRoom();
    // Three vinyl in the first room: the lean holds two, the crate is the second room's.
    const std::vector<RecordEntry> collection = { Entry( "v1", RecordFormat::Vinyl ), Entry( "v2", RecordFormat::Vinyl ), Entry( "v3", RecordFormat::Vinyl ) };
    RecordStorage storage = RecordCollection::Store( rules, RecordCollection::Count( collection ), 0 );
    REQUIRE( storage.LooseOf( RecordFormat::Vinyl ) == 1 );
    CHECK( RecordCollection::RadioKeys( rules, collection, storage, {} ) == std::vector<std::string>{ "v1", "v2" } );
    CHECK( RecordCollection::RadioKeys( rules, collection, storage, { "v3" } ) == std::vector<std::string>{ "v1", "v2", "v3" } );

    // Better storage: the second room's crate puts the third on the radio.
    storage = RecordCollection::Store( rules, RecordCollection::Count( collection ), 1 );
    CHECK( RecordCollection::RadioKeys( rules, collection, storage, {} ) == std::vector<std::string>{ "v1", "v2", "v3" } );
}


TEST_CASE( "RecordCollection: a gold pressing is on the radio once, though two units show it" )
{
    RecordRules rules = SmallRoom();
    rules.Units.push_back( Unit( "frames", RecordFormat::Gold, 3, 1, 0 ) );
    const std::vector<RecordEntry> collection = { Entry( "g1", RecordFormat::Gold ), Entry( "v1", RecordFormat::Vinyl ) };
    const RecordStorage storage = RecordCollection::Store( rules, RecordCollection::Count( collection ), 0 );
    CHECK( RecordCollection::RadioKeys( rules, collection, storage, { "g1" } ) == std::vector<std::string>{ "g1", "v1" } );
}
