#include <doctest/doctest.h>
#include "UI/PracticeCardNav.h"

TEST_CASE( "PracticeCardNav: BARS cycles 8, 16, 32 and wraps" )
{
    CHECK( PracticeCardNav::NextBars( 8 ) == 16 );
    CHECK( PracticeCardNav::NextBars( 16 ) == 32 );
    CHECK( PracticeCardNav::NextBars( 32 ) == 8 );
    CHECK( PracticeCardNav::NextBars( 12 ) == 8 );
}


TEST_CASE( "PracticeCardNav: TEMPO steps by 5 and stays in range" )
{
    CHECK( PracticeCardNav::SteppedTempo( 80, 1, 40, 220 ) == 85 );
    CHECK( PracticeCardNav::SteppedTempo( 80, -1, 40, 220 ) == 75 );
    CHECK( PracticeCardNav::SteppedTempo( 42, -1, 40, 220 ) == 40 );
    CHECK( PracticeCardNav::SteppedTempo( 218, 1, 40, 220 ) == 220 );
}
