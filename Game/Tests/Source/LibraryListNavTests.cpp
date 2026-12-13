#include <doctest/doctest.h>
#include "UI/LibraryListNav.h"
#include <string>
#include <vector>

using namespace LibraryListNav;

TEST_CASE( "LibraryListNav: headings come from the rows that start them" )
{
    // A, A, B, D, D, D (sorted by title: the first row under each letter carries it).
    const std::vector<std::string> rows = { "A", "", "B", "D", "", "" };
    const std::vector<Heading> headings = Headings( rows );
    REQUIRE( headings.size() == 3 );
    CHECK( headings[0].Name == "A" );
    CHECK( headings[0].FirstRow == 0 );
    CHECK( headings[0].Rows == 2 );
    CHECK( headings[1].Name == "B" );
    CHECK( headings[1].FirstRow == 2 );
    CHECK( headings[1].Rows == 1 );
    CHECK( headings[2].Name == "D" );
    CHECK( headings[2].FirstRow == 3 );
    CHECK( headings[2].Rows == 3 );
    CHECK( HeadingOf( headings, 0 ) == 0 );
    CHECK( HeadingOf( headings, 1 ) == 0 );
    CHECK( HeadingOf( headings, 2 ) == 1 );
    CHECK( HeadingOf( headings, 5 ) == 2 );
    CHECK( HeadingOf( headings, 6 ) == -1 );
}


TEST_CASE( "LibraryListNav: an unsorted list has no headings, and Left/Right stay put" )
{
    const std::vector<Heading> headings = Headings( { "", "", "" } );
    CHECK( headings.empty() );
    CHECK( HeadingOf( headings, 1 ) == -1 );
    CHECK( StepHeading( headings, 1, 1 ) == 1 );
    CHECK( StepHeading( headings, 1, -1 ) == 1 );
    CHECK( Headings( {} ).empty() );
}


TEST_CASE( "LibraryListNav: Left/Right go to the previous/next heading's first row and stop at the ends" )
{
    const std::vector<Heading> headings = Headings( { "1990", "", "1994", "", "", "2001" } );
    REQUIRE( headings.size() == 3 );
    CHECK( StepHeading( headings, 0, 1 ) == 2 );
    CHECK( StepHeading( headings, 1, 1 ) == 2 );
    CHECK( StepHeading( headings, 3, 1 ) == 5 );
    CHECK( StepHeading( headings, 5, 1 ) == 5 );     // the last heading: nowhere further
    CHECK( StepHeading( headings, 4, -1 ) == 0 );    // from inside 1994 back to 1990's first row
    CHECK( StepHeading( headings, 2, -1 ) == 0 );
    CHECK( StepHeading( headings, 1, -1 ) == 1 );    // the first heading: stays
    CHECK( StepHeading( headings, 5, -1 ) == 2 );
}


TEST_CASE( "LibraryListNav: rows above the first heading" )
{
    const std::vector<Heading> headings = Headings( { "", "", "C", "" } );
    REQUIRE( headings.size() == 1 );
    CHECK( headings[0].FirstRow == 2 );
    CHECK( headings[0].Rows == 2 );
    CHECK( HeadingOf( headings, 0 ) == -1 );
    CHECK( StepHeading( headings, 0, 1 ) == 2 );
    CHECK( StepHeading( headings, 0, -1 ) == 0 );
}


TEST_CASE( "LibraryListNav: Back closes the innermost thing first" )
{
    BackState state;
    CHECK( Back( state ) == BackStep::Close );
    state.HasSearch = true;
    CHECK( Back( state ) == BackStep::Search );
    state.CardOpen = true;
    CHECK( Back( state ) == BackStep::Card );
    state.ConfirmRemove = true;
    CHECK( Back( state ) == BackStep::ConfirmRemove );
    state.OptionsOpen = true;
    CHECK( Back( state ) == BackStep::Options );
    state.OptionsPage = 3;
    CHECK( Back( state ) == BackStep::OptionsPage );

    // The options opened from the list (the mouse's footer button, or an empty list) go back to it.
    BackState fromList;
    fromList.OptionsOpen = true;
    CHECK( Back( fromList ) == BackStep::Options );
}
