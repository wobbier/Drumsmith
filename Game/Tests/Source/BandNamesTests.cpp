#include <doctest/doctest.h>
#include "Hideout/BandNames.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace
{
    // The tests run from the build's folder or the project's: look up for the game's Assets.
    json ReadShipped()
    {
        std::filesystem::path root = std::filesystem::current_path();
        for( int up = 0; up < 8 && !std::filesystem::exists( root / BandNames::kFile ) && root.has_parent_path() && root != root.parent_path(); ++up )
        {
            root = root.parent_path();
        }
        std::ifstream file( root / BandNames::kFile );
        std::stringstream text;
        text << file.rdbuf();
        return json::parse( text.str(), nullptr, false );
    }
}


TEST_CASE( "BandNames: the list is read clean" )
{
    const json root = json::parse( R"({ "BandNames": [ " The Rimshots ", "", 7, "the rimshots", "A name far too long for any bedsheet at all", "Ghost Notes" ] })" );
    const std::vector<std::string> names = BandNames::Parse( root );
    REQUIRE( names.size() == 3 );
    CHECK( names[0] == "The Rimshots" );
    CHECK( names[1].size() <= BandNames::kMaxLetters );
    CHECK( names[2] == "Ghost Notes" );
    CHECK( BandNames::Parse( json::parse( "{}" ) ).empty() );
    CHECK( BandNames::Parse( json::parse( R"({ "BandNames": "one" })" ) ).empty() );
}


TEST_CASE( "BandNames: ROLL A NAME steps through them and wraps; the debug chip ends on none" )
{
    const std::vector<std::string> names = { "A", "B", "C" };
    CHECK( BandNames::Next( names, "" ) == "A" );
    CHECK( BandNames::Next( names, "My own name" ) == "A" );
    CHECK( BandNames::Next( names, "a" ) == "B" );
    CHECK( BandNames::Next( names, " B " ) == "C" );
    CHECK( BandNames::Next( names, "C" ) == "A" );
    CHECK( BandNames::Next( names, "C", true ) == "" );
    CHECK( BandNames::Next( {}, "A" ) == "" );
}


TEST_CASE( "BandNames: the shipped list" )
{
    const json root = ReadShipped();
    REQUIRE( root.is_object() );
    const std::vector<std::string> names = BandNames::Parse( root );
    // Nothing in the file is dropped: every entry is a usable, distinct name that fits.
    CHECK( names.size() == root["BandNames"].size() );
    CHECK( names.size() >= 40 );
    std::set<std::string> seen;
    for( const std::string& name : names )
    {
        CHECK( name.size() <= BandNames::kMaxLetters );
        std::string key = name;
        std::transform( key.begin(), key.end(), key.begin(), []( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
        CHECK( seen.insert( key ).second );
    }
}
