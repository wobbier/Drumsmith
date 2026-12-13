#include <doctest/doctest.h>
#include "Midi/KitBindGate.h"

TEST_CASE( "KitBindGate: an armed bind takes a hit after the arming stroke, and times out" )
{
    KitBindGate gate;
    CHECK_FALSE( gate.Armed() );
    CHECK_FALSE( gate.Accepts( 1.0 ) );
    CHECK_FALSE( gate.TimedOut( 100.0 ) );
    CHECK( gate.SecondsLeft( 1.0 ) == 0 );

    gate.Arm( 10.0 );
    CHECK( gate.Armed() );
    // The snare that pressed Accept, still ringing: not the answer.
    CHECK_FALSE( gate.Accepts( 10.0 ) );
    CHECK_FALSE( gate.Accepts( 10.0 + KitBindGate::kSettle * 0.5 ) );
    CHECK( gate.Accepts( 10.0 + KitBindGate::kSettle ) );
    CHECK( gate.Accepts( 14.9 ) );
    CHECK( gate.SecondsLeft( 10.0 ) == 5 );
    CHECK( gate.SecondsLeft( 10.5 ) == 5 );
    CHECK( gate.SecondsLeft( 11.0 ) == 4 );
    CHECK( gate.SecondsLeft( 14.99 ) == 1 );
    CHECK_FALSE( gate.TimedOut( 14.99 ) );
    CHECK( gate.TimedOut( 10.0 + KitBindGate::kTimeout ) );
    CHECK( gate.SecondsLeft( 16.0 ) == 0 );

    gate.Disarm();
    CHECK_FALSE( gate.Armed() );
    CHECK_FALSE( gate.Accepts( 12.0 ) );
    CHECK_FALSE( gate.TimedOut( 20.0 ) );

    // Arming again starts the wait over.
    gate.Arm( 30.0 );
    CHECK_FALSE( gate.TimedOut( 34.0 ) );
    CHECK( gate.TimedOut( 35.0 ) );
}
