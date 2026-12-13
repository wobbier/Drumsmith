#include <doctest/doctest.h>
#include "Hideout/GigBoardNav.h"
#include <vector>

using Row = GigBoardNav::Row;
using Kind = GigBoardNav::RowKind;

TEST_CASE( "GigBoardNav: the board lands on what's next" )
{
    CHECK( GigBoardNav::NextUp( {} ) == -1 );

    // An audition always comes first, wherever it is.
    std::vector<Row> rows = { { Kind::StorySet, true, true, true }, { Kind::StorySet, true, false, true }, { Kind::Audition }, { Kind::SideGig, true, false, true } };
    CHECK( GigBoardNav::NextUp( rows ) == 2 );

    // Then the first booked set not passed that the library can play.
    rows = { { Kind::StorySet, true, true, true }, { Kind::StorySet, true, false, false }, { Kind::StorySet, true, false, true }, { Kind::SideGig, true, false, true } };
    CHECK( GigBoardNav::NextUp( rows ) == 2 );

    // A booked set missing a chart is next when nothing booked is complete.
    rows = { { Kind::StorySet, true, true, true }, { Kind::StorySet, true, false, false }, { Kind::StorySet, false, false, true }, { Kind::SideGig, true, true, true } };
    CHECK( GigBoardNav::NextUp( rows ) == 1 );

    // Every set passed: the first open side gig not played.
    rows = { { Kind::StorySet, true, true, true }, { Kind::SideGig, true, true, true }, { Kind::SideGig, false, false, true }, { Kind::SideGig, true, false, true } };
    CHECK( GigBoardNav::NextUp( rows ) == 3 );

    // Nothing left to do: the top.
    rows = { { Kind::StorySet, true, true, true }, { Kind::SideGig, true, true, true } };
    CHECK( GigBoardNav::NextUp( rows ) == 0 );
}


TEST_CASE( "GigBoardNav: Accept on a song plays it, offers the choice, or does nothing" )
{
    CHECK( GigBoardNav::OnSong( true, false ) == GigBoardNav::SongAction::Play );
    CHECK( GigBoardNav::OnSong( true, true ) == GigBoardNav::SongAction::Choose );
    // A song that can only be practised still asks: a stray snare doesn't start practice.
    CHECK( GigBoardNav::OnSong( false, true ) == GigBoardNav::SongAction::Choose );
    CHECK( GigBoardNav::OnSong( false, false ) == GigBoardNav::SongAction::None );
}


TEST_CASE( "GigBoardNav: Back goes up one level and lands on the row that was left" )
{
    GigBoardNav nav;
    nav.Reset( 3 );
    CHECK( nav.Level() == 0 );
    CHECK( nav.RowAt() == 3 );

    // Open set 5 on its next song (2), choose song 4, then back out step by step.
    nav.OpenSetAt( 5, 2 );
    CHECK( nav.Level() == 1 );
    CHECK( nav.OpenSet() == 5 );
    CHECK( nav.SongAt() == 2 );
    nav.ChooseSong( 4 );
    CHECK( nav.Level() == 2 );
    CHECK( nav.OpenSong() == 4 );

    CHECK( nav.Back() );
    CHECK( nav.Level() == 1 );
    CHECK( nav.SongAt() == 4 );
    CHECK( nav.Back() );
    CHECK( nav.Level() == 0 );
    CHECK( nav.RowAt() == 5 );
    // At the board's rows Back is the panel's.
    CHECK_FALSE( nav.Back() );
    CHECK( nav.RowAt() == 5 );
}


TEST_CASE( "GigBoardNav: the mouse can open another set, or close the open one" )
{
    GigBoardNav nav;
    nav.Reset( 0 );
    nav.OpenSetAt( 1, 0 );
    nav.ChooseSong( 2 );
    // Another set's heading: that set opens, the choice goes.
    nav.OpenSetAt( 4, 1 );
    CHECK( nav.Level() == 1 );
    CHECK( nav.OpenSet() == 4 );
    CHECK( nav.SongAt() == 1 );
    // Its own heading again: it closes, the focus back on it.
    nav.OpenSetAt( 4, 1 );
    CHECK( nav.Level() == 0 );
    CHECK( nav.RowAt() == 4 );
    // A choice needs an open set; a reset forgets everything.
    nav.ChooseSong( 2 );
    CHECK( nav.Level() == 0 );
    nav.OpenSetAt( 2, -1 );
    CHECK( nav.SongAt() == 0 );
    nav.Reset( -1 );
    CHECK( nav.Level() == 0 );
    CHECK( nav.RowAt() == 0 );
}
