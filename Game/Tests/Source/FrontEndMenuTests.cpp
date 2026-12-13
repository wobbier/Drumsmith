#include <doctest/doctest.h>
#include "UI/FrontEndMenu.h"
#include "Components/Hideout/HideoutMarkers.h"
#include "Reflection/Reflection.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    // The tests run from the build's folder or the project's; look up from there for the game's Assets.
    std::filesystem::path ProjectRoot()
    {
        std::filesystem::path root = std::filesystem::current_path();
        for( int up = 0; up < 8 && !std::filesystem::exists( root / FrontEndMenu::kFile ) && root.has_parent_path() && root != root.parent_path(); ++up )
        {
            root = root.parent_path();
        }
        return root;
    }


    bool ReadJson( const std::filesystem::path& inPath, json& outJson )
    {
        std::ifstream file( inPath );
        if( !file )
        {
            return false;
        }
        std::stringstream text;
        text << file.rdbuf();
        outJson = json::parse( text.str(), nullptr, false );
        return !outJson.is_discarded();
    }


    // Every station kind a room's level file has (HideoutStation components, at any depth).
    void StationsIn( const json& inEntity, std::set<std::string>& outKinds )
    {
        if( inEntity.is_object() && inEntity.contains( "Components" ) && inEntity["Components"].is_array() )
        {
            for( const json& component : inEntity["Components"] )
            {
                if( component.value( "Type", std::string() ) == "HideoutStation" )
                {
                    outKinds.insert( component.value( "Station", std::string() ) );
                }
            }
        }
        for( const char* key : { "Children", "Entities" } )
        {
            if( inEntity.is_object() && inEntity.contains( key ) && inEntity[key].is_array() )
            {
                for( const json& child : inEntity[key] )
                {
                    StationsIn( child, outKinds );
                }
            }
        }
    }


    // A small list: room-only entries, entries with a fallback, one that names its prop, and one
    // that works anywhere.
    json SmallList()
    {
        return json::parse( R"({ "Entries": [
            { "Id": "gigs", "Label": "GIGS", "Hint": "Gig board", "Station": "GigBoard" },
            { "Id": "quickplay", "Label": "QUICKPLAY", "Station": "Kit", "Fallback": { "Action": "library" } },
            { "Id": "practice", "Label": "PRACTICE", "Hint": "Lessons", "Station": "PracticePad", "Fallback": { "Scene": "Assets/Practice.lvl" } },
            { "Id": "the_band", "Label": "THE BAND", "Action": "roster", "Prop": "Band" },
            { "Id": "wishlist", "Label": "WISHLIST", "Station": "Wishlist" },
            { "Id": "settings", "Label": "SETTINGS", "Hint": "Options", "Station": "Mixer", "Fallback": { "Action": "settings" } },
            { "Id": "exit", "Label": "EXIT", "Action": "quit" }
        ] })" );
    }


    // A room with every station, or none (fallbacks only; the band's pages need the room too).
    bool InRoom( const FrontEndMenu::Target& )
    {
        return true;
    }


    bool NoRoom( const FrontEndMenu::Target& inTarget )
    {
        return inTarget.Kind != FrontEndMenu::TargetKind::Station
            && !( inTarget.Kind == FrontEndMenu::TargetKind::Action && ( inTarget.Value == "roster" || inTarget.Value == "band_name" ) );
    }


    // The labels of the rows shown, in order.
    std::vector<std::string> Labels( const FrontEndMenu& inMenu )
    {
        std::vector<std::string> labels;
        for( int row : inMenu.Rows() )
        {
            labels.push_back( inMenu.Entries()[row].Label );
        }
        return labels;
    }
}


TEST_CASE( "FrontEndMenu: the shipped list is the label map, in order, every entry with its target" )
{
    json root;
    if( !ReadJson( ProjectRoot() / FrontEndMenu::kFile, root ) )
    {
        MESSAGE( "Assets/UI/FrontEnd.json not reachable from the test's working folder; skipped" );
        return;
    }
    FrontEndMenu menu;
    std::vector<std::string> problems;
    REQUIRE( menu.Parse( root, &problems ) );
    for( const std::string& problem : problems )
    {
        FAIL_CHECK( problem );
    }
    // Nothing was dropped: as many entries as the file has.
    REQUIRE( root["Entries"].is_array() );
    CHECK( menu.Entries().size() == root["Entries"].size() );

    using Kind = FrontEndMenu::TargetKind;
    using Station = HideoutStation::Kind;
    struct Expected
    {
        const char* Id;
        const char* Label;
        Kind Primary;
        const char* PrimaryValue;
        Kind Fallback;
        const char* FallbackValue;
        // The station whose spot carries the label; -1 a corner label.
        int Prop;
    };
    const std::vector<Expected> kMap = {
        { "gigs", "GIGS", Kind::Station, "GigBoard", Kind::None, "", static_cast<int>( Station::GigBoard ) },
        { "quickplay", "QUICKPLAY", Kind::Station, "Kit", Kind::Action, "library", static_cast<int>( Station::Kit ) },
        { "practice", "PRACTICE", Kind::Station, "PracticePad", Kind::Scene, "Assets/Practice.lvl", static_cast<int>( Station::PracticePad ) },
        { "get_songs", "GET SONGS", Kind::Station, "Laptop", Kind::Scene, "Assets/DLC.lvl", static_cast<int>( Station::Laptop ) },
        { "records", "RECORDS", Kind::Station, "Records", Kind::None, "", static_cast<int>( Station::Records ) },
        { "stats", "STATS", Kind::Station, "TrophyWall", Kind::None, "", static_cast<int>( Station::TrophyWall ) },
        { "radio", "RADIO", Kind::Station, "Radio", Kind::Action, "radio", static_cast<int>( Station::Radio ) },
        { "drum_roll", "DRUM ROLL", Kind::Station, "Slots", Kind::None, "", static_cast<int>( Station::Slots ) },
        { "vocal_test", "VOCAL TEST", Kind::Scene, "Assets/Vocals.lvl", Kind::None, "", static_cast<int>( Station::VocalTest ) },
        { "the_band", "THE BAND", Kind::Action, "roster", Kind::None, "", static_cast<int>( Station::Band ) },
        { "band_name", "BAND NAME", Kind::Action, "band_name", Kind::None, "", static_cast<int>( Station::BandName ) },
        { "wishlist", "WISHLIST", Kind::Station, "Wishlist", Kind::None, "", static_cast<int>( Station::Wishlist ) },
        { "settings", "SETTINGS", Kind::Station, "Mixer", Kind::Action, "settings", static_cast<int>( Station::Mixer ) },
        { "exit", "EXIT", Kind::Action, "quit", Kind::None, "", -1 },
    };
    REQUIRE( menu.Entries().size() == kMap.size() );
    std::set<std::string> ids;
    for( size_t e = 0; e < kMap.size(); ++e )
    {
        const FrontEndMenu::Entry& entry = menu.Entries()[e];
        const Expected& expected = kMap[e];
        CAPTURE( expected.Id );
        CHECK( entry.Id == expected.Id );
        CHECK( entry.Label == expected.Label );
        CHECK( ids.insert( entry.Id ).second );
        // Every entry says what it is for.
        CHECK( !entry.Hint.empty() );
        CHECK( entry.Primary.Kind == expected.Primary );
        CHECK( entry.Primary.Value == expected.PrimaryValue );
        CHECK( entry.Fallback.Kind == expected.Fallback );
        CHECK( entry.Fallback.Value == expected.FallbackValue );
        CHECK( entry.Prop == expected.Prop );
        if( entry.Primary.Kind == Kind::Station )
        {
            // A station target is its own prop.
            CHECK( FrontEndMenu::StationKind( entry.Primary.Value ) == entry.Primary.Number );
            CHECK( entry.Prop == entry.Primary.Number );
        }
    }
    // EXIT is the last row, away from the rest, so one stray hit can't quit.
    CHECK( menu.Entries().back().Primary.Value == "quit" );
    // SETTINGS is an entry like any other: the mixer in a room, the settings page without one.
    CHECK( std::find( std::begin( FrontEndMenu::kActions ), std::end( FrontEndMenu::kActions ), std::string( "settings" ) ) != std::end( FrontEndMenu::kActions ) );

    // In a room with every station all fourteen are listed in the file's order, on their own targets.
    menu.Refresh( InRoom, false );
    REQUIRE( menu.Rows().size() == kMap.size() );
    for( size_t row = 0; row < kMap.size(); ++row )
    {
        CHECK( menu.Rows()[row] == static_cast<int>( row ) );
        CHECK( menu.RowTarget( static_cast<int>( row ) ) == &menu.Entries()[row].Primary );
    }
    // With no room: the entries with a fallback, and the ones that never needed the room.
    menu.Refresh( NoRoom, true );
    CHECK( Labels( menu ) == std::vector<std::string>{ "QUICKPLAY", "PRACTICE", "GET SONGS", "RADIO", "VOCAL TEST", "SETTINGS", "EXIT" } );
}


TEST_CASE( "FrontEndMenu: station names are HideoutStation::Kind's, as the level files write them" )
{
    for( int kind = 0; kind <= static_cast<int>( HideoutStation::Kind::VocalTest ); ++kind )
    {
        const std::string name = FrontEndMenu::StationName( kind );
        CHECK_MESSAGE( !name.empty(), kind );
        CHECK( FrontEndMenu::StationKind( name ) == kind );
    }
    CHECK( FrontEndMenu::StationKind( "Nope" ) == -1 );
    // The reflected enum (ME_REFLECT_ENUM in HideoutMarkers.cpp), when this binary registered it.
    if( const Reflection::EnumInfo* info = Reflection::GetEnumInfo<HideoutStation::Kind>() )
    {
        for( const auto& [name, value] : info->Values )
        {
            CHECK_MESSAGE( FrontEndMenu::StationKind( name ) == static_cast<int>( value ), name );
        }
    }
}


TEST_CASE( "FrontEndMenu: every station the list names is in every room" )
{
    const std::filesystem::path root = ProjectRoot();
    json list;
    if( !ReadJson( root / FrontEndMenu::kFile, list ) )
    {
        MESSAGE( "Assets/UI/FrontEnd.json not reachable; skipped" );
        return;
    }
    FrontEndMenu menu;
    REQUIRE( menu.Parse( list ) );
    for( const char* room : { "Assets/Hideout/Basement.lvl", "Assets/Hideout/Garage.lvl", "Assets/Hideout/Rehearsal.lvl", "Assets/Hideout/Studio.lvl" } )
    {
        json level;
        REQUIRE_MESSAGE( ReadJson( root / room, level ), room );
        std::set<std::string> kinds;
        StationsIn( level, kinds );
        for( const FrontEndMenu::Entry& entry : menu.Entries() )
        {
            // The station it opens, and the one whose spot carries its label and light.
            if( entry.Primary.Kind == FrontEndMenu::TargetKind::Station )
            {
                CHECK_MESSAGE( kinds.count( entry.Primary.Value ) == 1, room << ": " << entry.Id << " opens " << entry.Primary.Value );
            }
            if( entry.Prop >= 0 )
            {
                const std::string prop = FrontEndMenu::StationName( entry.Prop );
                CHECK_MESSAGE( kinds.count( prop ) == 1, room << ": " << entry.Id << " sits on " << prop );
            }
        }
    }
}


TEST_CASE( "FrontEndMenu: broken entries are left out and said" )
{
    const json list = json::parse( R"({ "Entries": [
        { "Label": "NO TARGET" },
        { "Label": "BAD STATION", "Station": "Fridge" },
        { "Label": "TWO TARGETS", "Scene": "a.lvl", "Action": "quit" },
        { "Label": "BAD ACTION", "Action": "dance" },
        { "Label": "OLD SECTION", "Settings": 0 },
        { "Hint": "no label", "Action": "quit" },
        7,
        { "Label": "GOOD", "Action": "quit", "Fallback": { "Station": "Fridge" } },
        { "Label": "Good again", "Id": "good", "Action": "library" },
        { "Label": "BAD PROP", "Id": "prop", "Action": "quit", "Prop": "Fridge" }
    ] })" );
    FrontEndMenu menu;
    std::vector<std::string> problems;
    REQUIRE( menu.Parse( list, &problems ) );
    REQUIRE( menu.Entries().size() == 2 );
    // With no Id an entry is called by its label, in lower case.
    CHECK( menu.Entries()[0].Id == "good" );
    // An id used twice: the first is kept, as it was.
    CHECK( menu.Entries()[0].Label == "GOOD" );
    CHECK( menu.Entries()[0].Primary.Value == "quit" );
    // The broken fallback is dropped, the entry kept.
    CHECK( menu.Entries()[0].Fallback.Kind == FrontEndMenu::TargetKind::None );
    // A prop that isn't a station kind is dropped, the entry kept.
    CHECK( menu.Entries()[1].Id == "prop" );
    CHECK( menu.Entries()[1].Prop == -1 );
    // One each: no target, bad station, two targets, bad action, the old settings section (no
    // target now), no label, the broken fallback, the second "good", the bad prop. The stray 7
    // is passed over.
    CHECK( problems.size() == 9 );

    // No list, an empty one, or the old tree of categories: nothing to show.
    problems.clear();
    CHECK_FALSE( menu.Parse( json::parse( R"({ "Nope": [] })" ), &problems ) );
    CHECK( problems.size() == 1 );
    CHECK( menu.Entries().empty() );
    CHECK_FALSE( menu.Parse( json::parse( R"({ "Entries": [] })" ) ) );
    CHECK_FALSE( menu.Parse( json::parse( R"({ "Categories": [ { "Label": "PLAY", "Entries": [ { "Label": "QUIT", "Action": "quit" } ] } ] })" ) ) );
}


TEST_CASE( "FrontEndMenu: only entries with a way to work are listed, and fallbacks are for no room" )
{
    FrontEndMenu::Forget();
    FrontEndMenu menu;
    REQUIRE( menu.Parse( SmallList() ) );
    // Nothing is shown before the first Refresh.
    CHECK( menu.Rows().empty() );
    CHECK( menu.RowEntry( 0 ) == nullptr );
    CHECK( menu.RowTarget( 0 ) == nullptr );

    // No room: GIGS and WISHLIST have only their stations, THE BAND needs the room: gone.
    menu.Refresh( NoRoom, true );
    CHECK( Labels( menu ) == std::vector<std::string>{ "QUICKPLAY", "PRACTICE", "SETTINGS", "EXIT" } );
    CHECK( menu.Rows() == std::vector<int>{ 1, 2, 5, 6 } );
    REQUIRE( menu.RowTarget( 0 ) );
    CHECK( menu.RowTarget( 0 )->Kind == FrontEndMenu::TargetKind::Action );
    CHECK( menu.RowTarget( 0 )->Value == "library" );
    CHECK( menu.RowTarget( 1 )->Kind == FrontEndMenu::TargetKind::Scene );
    CHECK( menu.RowTarget( 1 )->Value == "Assets/Practice.lvl" );
    CHECK( menu.RowTarget( 2 )->Kind == FrontEndMenu::TargetKind::Action );
    CHECK( menu.RowTarget( 2 )->Value == "settings" );
    CHECK( menu.RowTarget( 3 )->Value == "quit" );
    REQUIRE( menu.RowEntry( 2 ) );
    CHECK( menu.RowEntry( 2 )->Id == "settings" );
    CHECK( menu.RowOf( "settings" ) == 2 );
    CHECK( menu.RowOf( "gigs" ) == -1 );
    CHECK( menu.RowOf( "nowhere" ) == -1 );
    CHECK( menu.RowEntry( -1 ) == nullptr );
    CHECK( menu.RowEntry( 4 ) == nullptr );
    CHECK( menu.RowTarget( -1 ) == nullptr );
    CHECK( menu.RowTarget( 4 ) == nullptr );

    // In a room the stations are used, and a missing one isn't swapped for its fallback.
    menu.Refresh( []( const FrontEndMenu::Target& inTarget ) { return inTarget.Value != "PracticePad"; }, false );
    CHECK( Labels( menu ) == std::vector<std::string>{ "GIGS", "QUICKPLAY", "THE BAND", "WISHLIST", "SETTINGS", "EXIT" } );
    CHECK( menu.RowTarget( 1 )->Kind == FrontEndMenu::TargetKind::Station );
    CHECK( menu.RowTarget( 1 )->Number == static_cast<int>( HideoutStation::Kind::Kit ) );
    CHECK( menu.RowTarget( 4 )->Kind == FrontEndMenu::TargetKind::Station );
    CHECK( menu.RowTarget( 4 )->Number == static_cast<int>( HideoutStation::Kind::Mixer ) );

    // A room with everything: the whole list, in the file's order.
    menu.Refresh( InRoom, false );
    CHECK( Labels( menu ) == std::vector<std::string>{ "GIGS", "QUICKPLAY", "PRACTICE", "THE BAND", "WISHLIST", "SETTINGS", "EXIT" } );
    // Nothing works: nothing listed.
    menu.Refresh( []( const FrontEndMenu::Target& ) { return false; }, true );
    CHECK( menu.Rows().empty() );
    CHECK( menu.Row() == 0 );
    CHECK( menu.Hint().empty() );
    FrontEndMenu::Forget();
}


TEST_CASE( "FrontEndMenu: the entry last on is kept across menus, and a row that comes and goes doesn't shift it" )
{
    FrontEndMenu::Forget();
    {
        FrontEndMenu menu;
        REQUIRE( menu.Parse( SmallList() ) );
        menu.Refresh( InRoom, false );
        // Nothing remembered: the first row.
        CHECK( menu.Row() == 0 );
        CHECK( menu.Hint() == "Gig board" );
        CHECK( menu.Focus( "practice" ) );
        CHECK( menu.Row() == 2 );
        CHECK( menu.Hint() == "Lessons" );
        CHECK( FrontEndMenu::Remembered().Entry == "practice" );
        // A Refresh keeps it.
        menu.Refresh( InRoom, false );
        CHECK( menu.Row() == 2 );
    }
    {
        // Back from the practice page: a new menu lands on PRACTICE.
        FrontEndMenu menu;
        REQUIRE( menu.Parse( SmallList() ) );
        menu.Refresh( InRoom, false );
        CHECK( menu.Row() == 2 );
        // The same entry is found by id when a row before it comes and goes (GIGS not in this room).
        menu.Refresh( []( const FrontEndMenu::Target& inTarget ) { return inTarget.Value != "GigBoard"; }, false );
        CHECK( menu.Row() == 1 );
        REQUIRE( menu.RowEntry( menu.Row() ) );
        CHECK( menu.RowEntry( menu.Row() )->Id == "practice" );
        // Its own row gone: the first row for now, and still the one to come back to.
        menu.Refresh( []( const FrontEndMenu::Target& inTarget ) { return inTarget.Value != "PracticePad"; }, false );
        CHECK( menu.Row() == 0 );
        CHECK( menu.Hint() == "Gig board" );
        CHECK( FrontEndMenu::Remembered().Entry == "practice" );
        menu.Refresh( InRoom, false );
        CHECK( menu.Row() == 2 );
        CHECK( menu.Hint() == "Lessons" );
    }
    FrontEndMenu::Forget();
    {
        // Forgotten: the top again.
        FrontEndMenu menu;
        REQUIRE( menu.Parse( SmallList() ) );
        menu.Refresh( InRoom, false );
        CHECK( menu.Row() == 0 );
    }
    FrontEndMenu::Forget();
}


TEST_CASE( "FrontEndMenu: a label focused or picked is found by its id, and one not listed changes nothing" )
{
    FrontEndMenu::Forget();
    FrontEndMenu menu;
    REQUIRE( menu.Parse( SmallList() ) );
    menu.Refresh( InRoom, false );
    const FrontEndMenu::Target* target = menu.Pick( "practice" );
    REQUIRE( target );
    CHECK( target->Kind == FrontEndMenu::TargetKind::Station );
    CHECK( target->Number == static_cast<int>( HideoutStation::Kind::PracticePad ) );
    CHECK( target == menu.RowTarget( 2 ) );
    // Picked: the one to come back to.
    CHECK( FrontEndMenu::Remembered().Entry == "practice" );
    CHECK( menu.Row() == 2 );

    // No entry is called that: nothing, and the menu as it was.
    CHECK_FALSE( menu.Focus( "nowhere" ) );
    CHECK( menu.Pick( "nowhere" ) == nullptr );
    CHECK_FALSE( menu.Focus( "" ) );
    // Ids, not labels.
    CHECK_FALSE( menu.Focus( "PRACTICE" ) );
    CHECK( menu.Pick( "THE BAND" ) == nullptr );
    CHECK( FrontEndMenu::Remembered().Entry == "practice" );

    // Not listed here (no room: GIGS has no fallback): nothing, and the menu as it was.
    menu.Refresh( NoRoom, true );
    CHECK_FALSE( menu.Focus( "gigs" ) );
    CHECK( menu.Pick( "gigs" ) == nullptr );
    CHECK( menu.Pick( "the_band" ) == nullptr );
    CHECK( FrontEndMenu::Remembered().Entry == "practice" );
    CHECK( menu.Row() == 1 );
    // With no room a pick runs the fallback.
    target = menu.Pick( "quickplay" );
    REQUIRE( target );
    CHECK( target->Kind == FrontEndMenu::TargetKind::Action );
    CHECK( target->Value == "library" );
    CHECK( FrontEndMenu::Remembered().Entry == "quickplay" );
    CHECK( menu.Row() == 0 );
    target = menu.Pick( "settings" );
    REQUIRE( target );
    CHECK( target->Value == "settings" );
    CHECK( menu.Focus( "exit" ) );
    CHECK( menu.Row() == 3 );
    FrontEndMenu::Forget();
}


TEST_CASE( "FrontEndMenu: --hideout-menu lands on an entry by id or label, in any case" )
{
    FrontEndMenu::Forget();
    FrontEndMenu menu;
    REQUIRE( menu.Parse( SmallList() ) );
    CHECK_FALSE( menu.OpenPath( "nowhere" ) );
    CHECK_FALSE( menu.OpenPath( "" ) );
    CHECK( FrontEndMenu::Remembered().Entry.empty() );
    // By id, before the rows are worked out.
    CHECK( menu.OpenPath( "practice" ) );
    menu.Refresh( InRoom, false );
    CHECK( menu.Row() == 2 );
    // By label, and in any case.
    CHECK( menu.OpenPath( "THE BAND" ) );
    CHECK( FrontEndMenu::Remembered().Entry == "the_band" );
    CHECK( menu.Row() == 3 );
    CHECK( menu.OpenPath( "the band" ) );
    CHECK( FrontEndMenu::Remembered().Entry == "the_band" );
    CHECK( menu.OpenPath( "Settings" ) );
    CHECK( menu.Row() == 5 );
    CHECK( menu.OpenPath( "THE_BAND" ) );
    CHECK( menu.Row() == 3 );
    // The old category paths still land on their entry: what is before the last '/' is ignored.
    CHECK( menu.OpenPath( "play/gigs" ) );
    CHECK( FrontEndMenu::Remembered().Entry == "gigs" );
    CHECK( menu.Row() == 0 );
    CHECK( menu.OpenPath( "a/b/Wishlist" ) );
    CHECK( FrontEndMenu::Remembered().Entry == "wishlist" );
    // Nothing after the slash, or no such entry: false, and the entry last on kept.
    CHECK_FALSE( menu.OpenPath( "play/" ) );
    CHECK_FALSE( menu.OpenPath( "gigs/nowhere" ) );
    CHECK( FrontEndMenu::Remembered().Entry == "wishlist" );
    // An entry the room doesn't list is still remembered; the menu shows the first row until it is.
    menu.Refresh( NoRoom, true );
    CHECK( menu.OpenPath( "gigs" ) );
    CHECK( menu.Row() == 0 );
    menu.Refresh( InRoom, false );
    CHECK( menu.OpenPath( "wishlist" ) );
    CHECK( menu.Row() == 4 );
    FrontEndMenu::Forget();
}


TEST_CASE( "FrontEndMenu: an entry's prop is its station, or the one it names" )
{
    FrontEndMenu menu;
    std::vector<std::string> problems;
    REQUIRE( menu.Parse( json::parse( R"({ "Entries": [
        { "Label": "OWN", "Station": "Kit" },
        { "Label": "NAMED", "Action": "roster", "Prop": "Band" },
        { "Label": "MOVED", "Station": "Laptop", "Prop": "Radio" },
        { "Label": "SCENE", "Scene": "a.lvl" },
        { "Label": "CORNER", "Action": "quit" },
        { "Label": "BAD", "Station": "Mixer", "Prop": "Fridge" },
        { "Label": "NOT A NAME", "Action": "quit", "Prop": 3 }
    ] })" ), &problems ) );
    REQUIRE( menu.Entries().size() == 7 );
    // A station target is its own prop.
    CHECK( menu.Entries()[0].Prop == static_cast<int>( HideoutStation::Kind::Kit ) );
    // A scene or an action sits where it says.
    CHECK( menu.Entries()[1].Prop == static_cast<int>( HideoutStation::Kind::Band ) );
    // A station may sit on another's spot; its target is still its own.
    CHECK( menu.Entries()[2].Prop == static_cast<int>( HideoutStation::Kind::Radio ) );
    CHECK( menu.Entries()[2].Primary.Number == static_cast<int>( HideoutStation::Kind::Laptop ) );
    // No station and no prop: a corner label.
    CHECK( menu.Entries()[3].Prop == -1 );
    CHECK( menu.Entries()[4].Prop == -1 );
    // A prop that isn't a station kind is dropped, the entry kept on what it had.
    CHECK( menu.Entries()[5].Prop == static_cast<int>( HideoutStation::Kind::Mixer ) );
    CHECK( menu.Entries()[6].Prop == -1 );
    CHECK( problems.size() == 2 );
}
