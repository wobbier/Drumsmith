#include <doctest/doctest.h>
#include "Hideout/RecordDisplayPlan.h"
#include "CoreGame/RecordCollection.h"
#include "JSON.h"
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

namespace
{
    RecordStorageUnit Unit( const std::string& inId, RecordFormat inStores, int inCapacity, int inAppears, int inTier = 0 )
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


    // Two tape units and a vinyl unit, all in the first room.
    RecordRules Rules()
    {
        RecordRules rules;
        rules.Units = { Unit( "tape-stack", RecordFormat::Tape, 3, 1 ), Unit( "tape-box", RecordFormat::Tape, 5, 4 ), Unit( "vinyl-crate", RecordFormat::Vinyl, 4, 2 ),
            Unit( "vinyl-later", RecordFormat::Vinyl, 10, 1, 2 ) };
        return rules;
    }


    RecordEntry Entry( const std::string& inKey, RecordFormat inFormat, int inPlays = 1 )
    {
        RecordEntry entry;
        entry.Key = inKey;
        entry.Title = inKey;
        entry.Format = inFormat;
        entry.Plays = inPlays;
        return entry;
    }


    // inTapes tapes, then inVinyls vinyls, then inGolds gold pressings, keyed in shelf order
    // ("t00", "v00", "g00" sort as the collection would have them only by luck; the plan keeps
    // whatever order it is given).
    std::vector<RecordEntry> Collection( int inTapes, int inVinyls, int inGolds )
    {
        std::vector<RecordEntry> entries;
        const auto add = [&entries]( const char* inPrefix, int inCount, RecordFormat inFormat ) {
            for( int i = 0; i < inCount; ++i )
            {
                entries.push_back( Entry( inPrefix + std::to_string( 10 + i ), inFormat ) );
            }
        };
        add( "t", inTapes, RecordFormat::Tape );
        add( "v", inVinyls, RecordFormat::Vinyl );
        add( "g", inGolds, RecordFormat::Gold );
        return entries;
    }


    RecordDisplaySpec Run( const std::string& inUnit, int inCapacity = 0 )
    {
        RecordDisplaySpec spec;
        spec.Unit = inUnit;
        spec.Capacity = inCapacity;
        return spec;
    }


    RecordDisplaySpec Wall( int inCapacity, int inRank = 0, bool inGoldFirst = false )
    {
        RecordDisplaySpec spec;
        spec.Shows = RecordDisplaySpec::Kind::Wall;
        spec.Capacity = inCapacity;
        spec.Rank = inRank;
        spec.GoldFirst = inGoldFirst;
        return spec;
    }


    std::vector<std::string> Keys( const RecordDisplayPlan& inPlan )
    {
        std::vector<std::string> keys;
        for( const RecordEntry& entry : inPlan.Records )
        {
            keys.push_back( entry.Key );
        }
        return keys;
    }


    std::vector<RecordDisplayPlan> PlanFor( const std::vector<RecordEntry>& inCollection, const std::vector<RecordDisplaySpec>& inSpecs, int inTier = 0,
        const std::vector<RecordEntry>& inMostPlayed = {} )
    {
        const RecordRules rules = Rules();
        const RecordStorage storage = RecordCollection::Store( rules, RecordCollection::Count( inCollection ), inTier );
        return RecordDisplayPlanner::Plan( rules, inCollection, storage, inMostPlayed, inSpecs );
    }
}


TEST_CASE( "RecordDisplayPlan: a unit's records are dealt to its runs in order, each up to its capacity" )
{
    // 7 tapes: the stack holds 3, the box the other 4.
    const std::vector<RecordEntry> collection = Collection( 7, 0, 0 );
    const auto plans = PlanFor( collection, { Run( "tape-box", 2 ), Run( "tape-stack" ), Run( "tape-box", 3 ) } );
    REQUIRE( plans.size() == 3 );
    CHECK( Keys( plans[0] ) == std::vector<std::string>{ "t13", "t14" } );
    CHECK( Keys( plans[1] ) == std::vector<std::string>{ "t10", "t11", "t12" } );
    CHECK( Keys( plans[2] ) == std::vector<std::string>{ "t15", "t16" } );
    for( const RecordDisplayPlan& plan : plans )
    {
        CHECK( plan.Shown );
        CHECK_FALSE( plan.UnknownUnit );
    }
}


TEST_CASE( "RecordDisplayPlan: a unit that isn't in the room is not shown and takes nothing" )
{
    // 3 tapes: the box appears at 4 owned. 1 vinyl: the crate appears at 2.
    const auto plans = PlanFor( Collection( 2, 1, 0 ), { Run( "tape-box" ), Run( "vinyl-crate" ), Run( "tape-stack" ), Run( "vinyl-later" ) } );
    CHECK_FALSE( plans[0].Shown );
    CHECK( plans[0].Records.empty() );
    CHECK_FALSE( plans[1].Shown );
    CHECK( plans[2].Shown );
    CHECK( Keys( plans[2] ) == std::vector<std::string>{ "t10", "t11" } );
    // A unit of a later room isn't in this one.
    CHECK_FALSE( plans[3].Shown );
    // In that room it holds the vinyl.
    const auto later = PlanFor( Collection( 2, 1, 0 ), { Run( "vinyl-later" ) }, 2 );
    CHECK( later[0].Shown );
    CHECK( Keys( later[0] ) == std::vector<std::string>{ "v10" } );
}


TEST_CASE( "RecordDisplayPlan: gold pressings stay with the vinyl, and a full unit leaves the rest loose" )
{
    // 3 vinyl and 3 gold: the crate holds 4, the later room's unit isn't here, so 2 are loose.
    const auto plans = PlanFor( Collection( 0, 3, 3 ), { Run( "vinyl-crate" ), Run( "vinyl-crate" ) } );
    CHECK( Keys( plans[0] ) == std::vector<std::string>{ "v10", "v11", "v12", "g10" } );
    CHECK( plans[1].Shown );
    CHECK( plans[1].Records.empty() );
}


TEST_CASE( "RecordDisplayPlan: a run naming no unit there is stays, empty" )
{
    const auto plans = PlanFor( Collection( 3, 0, 0 ), { Run( "tape-shoebx" ) } );
    CHECK( plans[0].Shown );
    CHECK( plans[0].UnknownUnit );
    CHECK( plans[0].Records.empty() );
}


TEST_CASE( "RecordDisplayPlan: a run with no unit shows the collection from its Rank" )
{
    RecordDisplaySpec spec = Run( "", 3 );
    spec.Rank = 2;
    const auto plans = PlanFor( Collection( 4, 2, 0 ), { spec, Run( "" ) } );
    CHECK( Keys( plans[0] ) == std::vector<std::string>{ "t12", "t13", "v10" } );
    CHECK( plans[1].Records.size() == 6 );
    // A Rank past the end shows nothing.
    spec.Rank = 50;
    CHECK( PlanFor( Collection( 4, 2, 0 ), { spec } )[0].Records.empty() );
}


TEST_CASE( "RecordDisplayPlan: a wall shows the most played that are owned, from its Rank" )
{
    const std::vector<RecordEntry> mostPlayed = { Entry( "a", RecordFormat::Tape, 9 ), Entry( "b", RecordFormat::None, 8 ), Entry( "c", RecordFormat::Gold, 7 ),
        Entry( "d", RecordFormat::Vinyl, 6 ), Entry( "e", RecordFormat::Gold, 5 ), Entry( "f", RecordFormat::Tape, 4 ) };
    const std::vector<RecordEntry> collection = Collection( 1, 0, 0 );
    const auto plans = PlanFor( collection, { Wall( 3 ), Wall( 3, 3 ), Wall( 2, 0, true ), Wall( 0, 1 ), Wall( 4, 9 ) }, 0, mostPlayed );
    CHECK( Keys( plans[0] ) == std::vector<std::string>{ "a", "c", "d" } );
    CHECK( Keys( plans[1] ) == std::vector<std::string>{ "e", "f" } );
    CHECK( Keys( plans[2] ) == std::vector<std::string>{ "c", "e" } );
    CHECK( Keys( plans[3] ) == std::vector<std::string>{ "c", "d", "e", "f" } );
    CHECK( plans[4].Records.empty() );
    CHECK( RecordDisplayPlanner::HasWall( { Run( "" ), Wall( 1 ) } ) );
    CHECK_FALSE( RecordDisplayPlanner::HasWall( { Run( "" ) } ) );
}


TEST_CASE( "RecordDisplayPlan: a wall or turntable naming a unit waits for it; a turntable holds no records" )
{
    RecordDisplaySpec table;
    table.Shows = RecordDisplaySpec::Kind::Turntable;
    RecordDisplaySpec lockedTable = table;
    lockedTable.Unit = "vinyl-crate";
    RecordDisplaySpec wall = Wall( 3 );
    wall.Unit = "vinyl-crate";
    const auto plans = PlanFor( Collection( 2, 0, 0 ), { table, lockedTable, wall }, 0, { Entry( "a", RecordFormat::Tape, 2 ) } );
    CHECK( plans[0].Shown );
    CHECK( plans[0].Records.empty() );
    CHECK_FALSE( plans[1].Shown );
    CHECK_FALSE( plans[2].Shown );
}


TEST_CASE( "RecordDisplayPlan: no display builds more than kMaxRecords" )
{
    RecordRules rules;
    rules.Units = { Unit( "big", RecordFormat::Tape, 1000, 1 ) };
    const std::vector<RecordEntry> collection = Collection( 400, 0, 0 );
    const RecordStorage storage = RecordCollection::Store( rules, RecordCollection::Count( collection ), 0 );
    const auto plans = RecordDisplayPlanner::Plan( rules, collection, storage, collection, { Run( "big" ), Run( "big" ), Run( "", 0 ), Wall( 0 ) } );
    CHECK( plans[0].Records.size() == static_cast<size_t>( RecordDisplayPlanner::kMaxRecords ) );
    CHECK( plans[1].Records.size() == 400u - static_cast<size_t>( RecordDisplayPlanner::kMaxRecords ) );
    CHECK( plans[2].Records.size() == static_cast<size_t>( RecordDisplayPlanner::kMaxRecords ) );
    CHECK( plans[3].Records.size() == static_cast<size_t>( RecordDisplayPlanner::kMaxRecords ) );
}


TEST_CASE( "RecordDisplayPlan: the records test room has a run for every storage unit, and a wall and a turntable" )
{
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / "Assets/Progression/Progression.json" ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream roomFile( root / "Assets/Hideout/RecordsTest.lvl" );
    std::ifstream rulesFile( root / "Assets/Progression/Progression.json" );
    if( !rulesFile )
    {
        MESSAGE( "Progression.json is not reachable from the test's working folder; skipped" );
        return;
    }
    // The project is there, so the room must be too (Tools/Hideout/make_records_test.py writes it).
    REQUIRE_MESSAGE( roomFile, "Assets/Hideout/RecordsTest.lvl is missing" );
    const RecordRules rules = RecordCollection::LoadRules( json::parse( rulesFile ) );
    const json room = json::parse( roomFile );
    std::set<std::string> units;
    std::set<std::string> modes;
    for( const json& entity : room["Entities"] )
    {
        for( const json& component : entity.value( "Components", json::array() ) )
        {
            if( component.value( "Type", "" ) != "HideoutRecords" )
            {
                continue;
            }
            CHECK_FALSE( component.value( "Library", true ) );
            modes.insert( component.value( "Mode", "" ) );
            const std::string unit = component.value( "Unit", "" );
            if( !unit.empty() )
            {
                CHECK_MESSAGE( rules.FindUnit( unit ) != nullptr, unit );
                units.insert( unit );
            }
        }
    }
    REQUIRE_FALSE( rules.Units.empty() );
    for( const RecordStorageUnit& unit : rules.Units )
    {
        CHECK_MESSAGE( units.count( unit.Id ) == 1, unit.Id );
    }
    CHECK( modes.count( "Wall" ) == 1 );
    CHECK( modes.count( "Turntable" ) == 1 );
}
