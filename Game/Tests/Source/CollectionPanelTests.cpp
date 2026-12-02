#include <doctest/doctest.h>
#include "Hideout/CollectionPanel.h"
#include "CoreGame/RecordCollection.h"
#include <string>
#include <vector>

namespace
{
    RecordStorageUnit PanelUnit( const std::string& inId, const std::string& inName, RecordFormat inStores, int inCapacity, int inAppears, int inTier )
    {
        RecordStorageUnit unit;
        unit.Id = inId;
        unit.Name = inName;
        unit.Stores = inStores;
        unit.Capacity = inCapacity;
        unit.Appears = inAppears;
        unit.Tier = inTier;
        return unit;
    }


    // The shipped storage's shape: two tape and two vinyl units in the first room, one of each in the next.
    RecordRules PanelRules()
    {
        RecordRules rules;
        rules.Units = { PanelUnit( "tape-stack", "Loose tapes", RecordFormat::Tape, 3, 1, 0 ), PanelUnit( "tape-shoebox", "Shoebox of tapes", RecordFormat::Tape, 17, 4, 0 ),
            PanelUnit( "tape-crate", "Milk crate of tapes", RecordFormat::Tape, 20, 21, 1 ), PanelUnit( "vinyl-lean", "Records against the wall", RecordFormat::Vinyl, 5, 1, 0 ),
            PanelUnit( "vinyl-crate", "Record crate", RecordFormat::Vinyl, 15, 6, 0 ), PanelUnit( "vinyl-cabinet", "Record cabinet", RecordFormat::Vinyl, 20, 21, 1 ) };
        return rules;
    }


    const std::vector<std::string> kRooms = { "the Basement", "the Garage" };


    RecordCounts Counts( int inTapes, int inVinyls, int inGolds )
    {
        RecordCounts counts;
        counts.Tapes = inTapes;
        counts.Vinyls = inVinyls;
        counts.Golds = inGolds;
        return counts;
    }


    std::string NextLineFor( const RecordRules& inRules, const RecordCounts& inCounts, RecordFormat inStores, int inTier )
    {
        const RecordStorage storage = RecordCollection::Store( inRules, inCounts, inTier );
        return CollectionPanel::NextLine( inRules, CollectionPanel::Next( inRules, inCounts, storage, inStores, inTier ), inStores, kRooms );
    }


    RecordEntry Entry( const std::string& inKey, RecordFormat inFormat, double inBest, int inPlays = 1 )
    {
        RecordEntry entry;
        entry.Key = inKey;
        entry.Title = inKey;
        entry.Format = inFormat;
        entry.BestAccuracy = inBest;
        entry.Plays = inPlays;
        return entry;
    }
}


TEST_CASE( "CollectionPanel: percentages drop a .0 and round to one decimal" )
{
    CHECK( CollectionPanel::Percent( 84.0 ) == "84%" );
    CHECK( CollectionPanel::Percent( 84.5 ) == "84.5%" );
    CHECK( CollectionPanel::Percent( 89.96 ) == "90%" );
    CHECK( CollectionPanel::Percent( 72.04 ) == "72%" );
    CHECK( CollectionPanel::Percent( 0.0 ) == "0%" );
    CHECK( CollectionPanel::Percent( 100.0 ) == "100%" );
}


TEST_CASE( "CollectionPanel: the counts line names each format the player has" )
{
    const RecordRules rules = PanelRules();
    CHECK( CollectionPanel::CountsLine( rules, Counts( 12, 3, 1 ) ) == "16 records: 12 tapes, 3 vinyl, 1 gold" );
    CHECK( CollectionPanel::CountsLine( rules, Counts( 1, 0, 0 ) ) == "1 record: 1 tape" );
    CHECK( CollectionPanel::CountsLine( rules, Counts( 0, 2, 0 ) ) == "2 records: 2 vinyl" );
    CHECK( CollectionPanel::CountsLine( rules, Counts( 2, 0, 3 ) ) == "5 records: 2 tapes, 3 gold" );
    // Nothing yet: how to get the first, from the tape mark.
    CHECK( CollectionPanel::CountsLine( rules, Counts( 0, 0, 0 ) ) == "No records yet. Finish a song at 60% or better, or beat a campaign song, for your first tape." );
}


TEST_CASE( "CollectionPanel: the next storage unit and how far it is" )
{
    const RecordRules rules = PanelRules();
    SUBCASE( "nothing owned: the first unit, one record away" )
    {
        CHECK( NextLineFor( rules, Counts( 0, 0, 0 ), RecordFormat::Tape, 0 ) == "Next for your tapes: Loose tapes, 1 more record to go." );
        CHECK( NextLineFor( rules, Counts( 0, 0, 0 ), RecordFormat::Vinyl, 0 ) == "Next for your vinyl: Records against the wall, 1 more on vinyl to go." );
    }
    SUBCASE( "a pressed record still counts toward the tape units" )
    {
        // 2 tapes and a vinyl: 3 owned, the shoebox at 4.
        CHECK( NextLineFor( rules, Counts( 2, 1, 0 ), RecordFormat::Tape, 0 ) == "Next for your tapes: Shoebox of tapes, 1 more record to go." );
        // Gold pressings are vinyl too: the crate at 6.
        CHECK( NextLineFor( rules, Counts( 0, 2, 2 ), RecordFormat::Vinyl, 0 ) == "Next for your vinyl: Record crate, 2 more on vinyl to go." );
    }
    SUBCASE( "the next unit is a later room's" )
    {
        // 15 owned in the basement: the garage's crate appears at 21.
        CHECK( NextLineFor( rules, Counts( 15, 0, 0 ), RecordFormat::Tape, 0 ) == "Next for your tapes: Milk crate of tapes, in the Garage (6 more records to go)." );
        // Enough records for it, and more than the basement holds (3 + 17 = 20).
        CHECK( NextLineFor( rules, Counts( 25, 0, 0 ), RecordFormat::Tape, 0 ) == "Next for your tapes: Milk crate of tapes, in the Garage (you have enough). 5 tapes have nowhere to go yet." );
    }
    SUBCASE( "a room with no name in the list" )
    {
        const RecordStorage storage = RecordCollection::Store( rules, Counts( 15, 0, 0 ), 0 );
        const CollectionPanel::NextUnit next = CollectionPanel::Next( rules, Counts( 15, 0, 0 ), storage, RecordFormat::Tape, 0 );
        CHECK( next.Unit == 2 );
        CHECK( next.ToGo == 6 );
        CHECK( next.LaterRoom );
        CHECK( CollectionPanel::NextLine( rules, next, RecordFormat::Tape, {} ) == "Next for your tapes: Milk crate of tapes, in a later room (6 more records to go)." );
    }
    SUBCASE( "every unit in" )
    {
        CHECK( NextLineFor( rules, Counts( 30, 0, 0 ), RecordFormat::Tape, 1 ) == "Every tape unit is in the room." );
        CHECK( NextLineFor( rules, Counts( 41, 0, 0 ), RecordFormat::Tape, 1 ) == "Every tape unit is in the room. 1 tape has nowhere to go." );
        CHECK( NextLineFor( rules, Counts( 0, 45, 0 ), RecordFormat::Vinyl, 1 ) == "Every vinyl unit is in the room. 5 vinyl have nowhere to go." );
    }
    SUBCASE( "no unit stores the format: no line" )
    {
        CHECK( NextLineFor( rules, Counts( 1, 1, 1 ), RecordFormat::Gold, 1 ).empty() );
        CHECK( NextLineFor( RecordRules(), Counts( 1, 1, 1 ), RecordFormat::Tape, 0 ).empty() );
    }
}


TEST_CASE( "CollectionPanel: what it takes to press a record" )
{
    RecordRules rules = PanelRules();
    CHECK( CollectionPanel::UpgradeLine( rules, Entry( "a", RecordFormat::Tape, 84.0 ) ) == "90% to press this to vinyl; your best is 84%." );
    CHECK( CollectionPanel::UpgradeLine( rules, Entry( "a", RecordFormat::Tape, 72.36 ) ) == "90% to press this to vinyl; your best is 72.4%." );
    CHECK( CollectionPanel::UpgradeLine( rules, Entry( "a", RecordFormat::Vinyl, 93.0 ) ) == "A full combo makes this a gold pressing." );
    CHECK( CollectionPanel::UpgradeLine( rules, Entry( "a", RecordFormat::Gold, 99.0 ) ).empty() );
    CHECK( CollectionPanel::UpgradeLine( rules, Entry( "a", RecordFormat::None, 50.0 ) ).empty() );
    // The marks come from the rules.
    rules.Vinyl = { 85.5, false };
    CHECK( CollectionPanel::UpgradeLine( rules, Entry( "a", RecordFormat::Tape, 80.0 ) ) == "85.5% to press this to vinyl; your best is 80%." );
    rules.Vinyl = { 90.0, true };
    CHECK( CollectionPanel::UpgradeLine( rules, Entry( "a", RecordFormat::Tape, 91.0 ) ) == "90% and a full combo to press this to vinyl; your best is 91%." );
    rules.Vinyl = { 0.0, true };
    CHECK( CollectionPanel::UpgradeLine( rules, Entry( "a", RecordFormat::Tape, 91.0 ) ) == "A full combo presses this to vinyl." );
    rules.Gold = { 95.0, true };
    CHECK( CollectionPanel::UpgradeLine( rules, Entry( "a", RecordFormat::Vinyl, 92.0 ) ) == "A full combo at 95% makes this a gold pressing; your best is 92%." );
}


TEST_CASE( "CollectionPanel: the most-played strip shows owned records only" )
{
    const std::vector<RecordEntry> collection = { Entry( "a", RecordFormat::Tape, 70.0 ), Entry( "b", RecordFormat::Vinyl, 95.0 ), Entry( "c", RecordFormat::Gold, 99.0 ),
        Entry( "d", RecordFormat::Tape, 61.0 ) };
    // Most played first; "locked" is an unbeaten campaign song (Format None) and "gone" isn't in the collection.
    const std::vector<RecordEntry> mostPlayed = { Entry( "c", RecordFormat::Gold, 99.0, 30 ), Entry( "locked", RecordFormat::None, 80.0, 20 ), Entry( "a", RecordFormat::Tape, 70.0, 10 ),
        Entry( "gone", RecordFormat::Tape, 70.0, 8 ), Entry( "d", RecordFormat::Tape, 61.0, 5 ), Entry( "b", RecordFormat::Vinyl, 95.0, 2 ) };
    CHECK( CollectionPanel::Strip( collection, mostPlayed ) == std::vector<int>{ 2, 0, 3, 1 } );
    CHECK( CollectionPanel::Strip( collection, mostPlayed, 2 ) == std::vector<int>{ 2, 0 } );
    CHECK( CollectionPanel::Strip( {}, mostPlayed ).empty() );
}


TEST_CASE( "CollectionPanel: format marks" )
{
    CHECK( std::string( CollectionPanel::Mark( RecordFormat::Tape ) ) == "TAPE" );
    CHECK( std::string( CollectionPanel::Mark( RecordFormat::Gold ) ) == "GOLD" );
    CHECK( std::string( CollectionPanel::Mark( RecordFormat::None ) ).empty() );
    CHECK( std::string( CollectionPanel::MarkClass( RecordFormat::Vinyl ) ) == "vinyl" );
}
