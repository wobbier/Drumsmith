#include <doctest/doctest.h>
#include "CoreGame/GuitarChart.h"
#include "CoreGame/GuitarJudge.h"
#include <vector>

namespace
{
    using Event = GuitarJudge::Event;
    using State = GuitarJudge::NoteState;

    // An Expert key held for inTicks from inTick, at 480 ticks and 500 ms a beat.
    GuitarCharts::RawNote Raw( int inTick, int inKey, int inTicks = 60 )
    {
        GuitarCharts::RawNote raw;
        raw.Tick = inTick;
        raw.EndTick = inTick + inTicks;
        raw.Ms = inTick * 500.0 / 480.0;
        raw.EndMs = raw.EndTick * 500.0 / 480.0;
        raw.Key = inKey;
        return raw;
    }

    GuitarNote Note( double inTimeMs, uint8_t inFrets, bool inHopo = false, double inSustainMs = 0.0 )
    {
        GuitarNote note;
        note.TimeMs = inTimeMs;
        note.Frets = inFrets;
        note.Hopo = inHopo;
        note.SustainMs = inSustainMs;
        return note;
    }

    // One frame of the judge; returns what it reported.
    std::vector<Event> Frame( GuitarJudge& ioJudge, double inTimeMs, uint8_t inHeld, bool inStrum )
    {
        std::vector<Event> events;
        ioJudge.Update( inTimeMs, GuitarJudge::kWindowMs, inHeld, inStrum, events );
        return events;
    }
}


TEST_CASE( "Guitar chart: frets, chords, sustains and the other difficulties' notes left out" )
{
    const int expert = GuitarCharts::BaseKey( GuitarDifficulty::Expert );
    CHECK( expert == 96 );
    CHECK( GuitarCharts::BaseKey( GuitarDifficulty::Easy ) == 60 );
    const GuitarChart chart = GuitarCharts::Build( {
        Raw( 960, expert + 1 ), Raw( 960, expert + 3 ),         // a red + blue chord
        Raw( 0, expert ),                                       // green, given out of order
        Raw( 0, GuitarCharts::BaseKey( GuitarDifficulty::Hard ) + 2 ),   // Hard's: not ours
        Raw( 1920, expert + 4, 960 ),                           // orange held for two beats
        Raw( 0, 116, 1000 ),                                    // star power
    }, 480, GuitarDifficulty::Expert );
    REQUIRE( chart.Notes.size() == 3 );
    CHECK( chart.Notes[0].Frets == GuitarFret::Green );
    CHECK( chart.Notes[0].SustainMs == 0.0 );
    CHECK( chart.Notes[1].Frets == ( GuitarFret::Red | GuitarFret::Blue ) );
    CHECK( chart.Notes[1].TimeMs == doctest::Approx( 1000.0 ) );
    CHECK( chart.Notes[2].Frets == GuitarFret::Orange );
    CHECK( chart.Notes[2].SustainMs == doctest::Approx( 1000.0 ) );
    CHECK( chart.EndMs() == doctest::Approx( 3000.0 ) );
    CHECK( chart.StarPower.size() == 1 );
}


TEST_CASE( "Guitar chart: hammer-ons by spacing, and the force markers" )
{
    const int expert = GuitarCharts::BaseKey( GuitarDifficulty::Expert );
    const GuitarChart chart = GuitarCharts::Build( {
        Raw( 0, expert ),                               // 0 the first note: strummed
        Raw( 120, expert + 1 ),                         // 1 a sixteenth later, another fret: hammer-on
        Raw( 240, expert + 1 ),                         // 2 the same fret again: strummed
        Raw( 360, expert + 2 ), Raw( 360, expert + 3 ), // 3 a chord: strummed
        Raw( 480, expert + 2 ),                         // 4 a fret the chord before held: strummed
        Raw( 1440, expert ),                            // 5 two beats on: too far
        Raw( 1560, expert + 1 ), Raw( 1560, expert + 6 ),   // 6 close, but forced to a strum
        Raw( 2880, expert + 4 ), Raw( 2880, expert + 5 ),   // 7 far, but forced to a hammer-on
    }, 480, GuitarDifficulty::Expert );
    REQUIRE( chart.Notes.size() == 8 );
    const bool expected[8] = { false, true, false, false, false, false, false, true };
    for( size_t i = 0; i < 8; ++i )
    {
        CAPTURE( i );
        CHECK( chart.Notes[i].Hopo == expected[i] );
    }
}


TEST_CASE( "Guitar judge: which frets play a note" )
{
    CHECK( GuitarJudge::Plays( GuitarFret::Red, GuitarFret::Red ) );
    // A finger left down below the note is fine; one above, or the wrong one, is not.
    CHECK( GuitarJudge::Plays( GuitarFret::Green | GuitarFret::Red, GuitarFret::Red ) );
    CHECK_FALSE( GuitarJudge::Plays( GuitarFret::Red | GuitarFret::Yellow, GuitarFret::Red ) );
    CHECK_FALSE( GuitarJudge::Plays( GuitarFret::Green, GuitarFret::Red ) );
    CHECK_FALSE( GuitarJudge::Plays( 0, GuitarFret::Red ) );
    // A chord needs all of its frets and nothing between or above them.
    const uint8_t chord = GuitarFret::Red | GuitarFret::Blue;
    CHECK( GuitarJudge::Plays( chord, chord ) );
    CHECK( GuitarJudge::Plays( chord | GuitarFret::Green, chord ) );
    CHECK_FALSE( GuitarJudge::Plays( chord | GuitarFret::Yellow, chord ) );
    CHECK_FALSE( GuitarJudge::Plays( GuitarFret::Red, chord ) );
}


TEST_CASE( "Guitar judge: strums hit, miss and overstrum" )
{
    GuitarChart chart;
    chart.Notes = { Note( 1000.0, GuitarFret::Green ), Note( 2000.0, GuitarFret::Red ), Note( 3000.0, GuitarFret::Red | GuitarFret::Blue ) };
    GuitarJudge judge;
    judge.Begin( &chart );

    // A strum long before anything: nothing to play, and the streak (none yet) is broken.
    std::vector<Event> events = Frame( judge, 500.0, GuitarFret::Green, true );
    REQUIRE( events.size() == 1 );
    CHECK( events[0].What == Event::Kind::Overstrum );

    // In the window, right fret: a hit, 30 ms late.
    events = Frame( judge, 1030.0, GuitarFret::Green, true );
    REQUIRE( events.size() == 1 );
    CHECK( events[0].What == Event::Kind::Hit );
    CHECK( events[0].OffsetMs == doctest::Approx( 30.0 ) );
    CHECK( judge.Streak() == 1 );
    CHECK( judge.Score() == GuitarJudge::kNotePoints );

    // The wrong fret in the next note's window: a stray strum, and then the note goes by.
    events = Frame( judge, 2000.0, GuitarFret::Yellow, true );
    CHECK( events[0].What == Event::Kind::Overstrum );
    CHECK( judge.Streak() == 0 );
    events = Frame( judge, 2200.0, 0, false );
    REQUIRE( events.size() == 1 );
    CHECK( events[0].What == Event::Kind::Miss );
    CHECK( events[0].Note == 1 );
    CHECK( judge.StateOf( 1 ) == State::Missed );

    // The chord scores per fret.
    events = Frame( judge, 2990.0, GuitarFret::Red | GuitarFret::Blue, true );
    CHECK( events[0].What == Event::Kind::Hit );
    CHECK( judge.Score() == GuitarJudge::kNotePoints * 3 );
    CHECK( judge.Hits() == 2 );
    CHECK( judge.Misses() == 1 );
    CHECK( judge.Accuracy() == doctest::Approx( 200.0 / 3.0 ) );
}


TEST_CASE( "Guitar judge: a strum plays the note its frets match, missing the ones before it" )
{
    GuitarChart chart;
    chart.Notes = { Note( 1000.0, GuitarFret::Green ), Note( 1060.0, GuitarFret::Yellow ) };
    GuitarJudge judge;
    judge.Begin( &chart );
    const std::vector<Event> events = Frame( judge, 1050.0, GuitarFret::Yellow, true );
    REQUIRE( events.size() == 2 );
    CHECK( events[0].What == Event::Kind::Miss );
    CHECK( events[0].Note == 0 );
    CHECK( events[1].What == Event::Kind::Hit );
    CHECK( events[1].Note == 1 );
}


TEST_CASE( "Guitar judge: hammer-ons need no strum while the streak holds" )
{
    GuitarChart chart;
    chart.Notes = { Note( 1000.0, GuitarFret::Green ), Note( 1200.0, GuitarFret::Red, true ), Note( 1400.0, GuitarFret::Yellow, true ), Note( 3000.0, GuitarFret::Green ), Note( 3200.0, GuitarFret::Red, true ) };
    GuitarJudge judge;
    judge.Begin( &chart );
    Frame( judge, 1000.0, GuitarFret::Green, true );
    // Fretting red in its window plays it.
    std::vector<Event> events = Frame( judge, 1190.0, GuitarFret::Green | GuitarFret::Red, false );
    REQUIRE( events.size() == 1 );
    CHECK( events[0].What == Event::Kind::Hit );
    CHECK( events[0].Note == 1 );
    // Strumming it anyway straight after is let go, once.
    events = Frame( judge, 1230.0, GuitarFret::Green | GuitarFret::Red, true );
    CHECK( events.empty() );
    CHECK( judge.Streak() == 2 );
    // Yellow goes by unplayed.
    events = Frame( judge, 1600.0, GuitarFret::Green, false );
    REQUIRE( events.size() == 1 );
    CHECK( events[0].What == Event::Kind::Miss );
    // The streak is gone: after a strummed green, red is a hammer-on again...
    Frame( judge, 3000.0, GuitarFret::Green, true );
    events = Frame( judge, 3200.0, GuitarFret::Red, false );
    REQUIRE( events.size() == 1 );
    CHECK( events[0].What == Event::Kind::Hit );

    // ...but not when the note before it was missed: it has to be strummed.
    judge.Begin( &chart );
    Frame( judge, 3200.0, GuitarFret::Red, false );
    CHECK( judge.StateOf( 4 ) == State::Pending );
    events = Frame( judge, 3210.0, GuitarFret::Red, true );
    CHECK( events.back().What == Event::Kind::Hit );

    // Fretting it long before its window opens doesn't play it when the window comes.
    judge.Begin( &chart );
    Frame( judge, 1000.0, GuitarFret::Green, true );
    Frame( judge, 1020.0, GuitarFret::Green | GuitarFret::Red, false );
    events = Frame( judge, 1200.0, GuitarFret::Green | GuitarFret::Red, false );
    CHECK( events.empty() );
}


TEST_CASE( "Guitar judge: sustains score while held, and letting go only ends them" )
{
    GuitarChart chart;
    chart.Notes = { Note( 1000.0, GuitarFret::Blue, false, 1000.0 ), Note( 3000.0, GuitarFret::Blue, false, 1000.0 ) };
    GuitarJudge judge;
    judge.Begin( &chart );
    Frame( judge, 1000.0, GuitarFret::Blue, true );
    CHECK( judge.Sustaining() == 0 );
    std::vector<Event> events = Frame( judge, 1500.0, GuitarFret::Blue, false );
    CHECK( events.empty() );
    // Half a second held at the base multiplier.
    CHECK( judge.Score() == GuitarJudge::kNotePoints + static_cast<int>( GuitarJudge::kSustainPointsPerSecond * 0.5 ) );
    events = Frame( judge, 2100.0, GuitarFret::Blue, false );
    REQUIRE( events.size() == 1 );
    CHECK( events[0].What == Event::Kind::SustainEnded );
    CHECK_FALSE( events[0].Dropped );
    CHECK( judge.Sustaining() == -1 );
    const int afterFirst = judge.Score();
    CHECK( afterFirst == GuitarJudge::kNotePoints + static_cast<int>( GuitarJudge::kSustainPointsPerSecond ) );

    // Let go early: it ends, nothing is lost and the streak stands.
    // (Held up to the last frame the frets were seen down.)
    Frame( judge, 3000.0, GuitarFret::Blue, true );
    Frame( judge, 3300.0, GuitarFret::Blue, false );
    events = Frame( judge, 3316.0, 0, false );
    REQUIRE( events.size() == 1 );
    CHECK( events[0].What == Event::Kind::SustainEnded );
    CHECK( events[0].Dropped );
    CHECK( judge.Streak() == 2 );
    Frame( judge, 3600.0, GuitarFret::Blue, false );
    CHECK( judge.Score() == afterFirst + GuitarJudge::kNotePoints + static_cast<int>( GuitarJudge::kSustainPointsPerSecond * 0.3 ) );
}


TEST_CASE( "Guitar judge: autoplay hits everything, and a moved clock re-arms" )
{
    GuitarChart chart;
    for( int i = 0; i < 40; ++i )
    {
        chart.Notes.push_back( Note( 1000.0 + i * 250.0, static_cast<uint8_t>( 1 << ( i % 5 ) ), i % 3 == 1, i % 8 == 0 ? 200.0 : 0.0 ) );
    }
    GuitarJudge judge;
    judge.Begin( &chart );
    for( double time = 0.0; time < 12000.0; time += 16.0 )
    {
        uint8_t held = 0;
        bool strum = false;
        judge.Autoplay( time, held, strum );
        Frame( judge, time, held, strum );
    }
    CHECK( judge.Hits() == 40 );
    CHECK( judge.Misses() == 0 );
    CHECK( judge.BestStreak() == 40 );
    CHECK( GuitarJudge::Multiplier( judge.Streak() ) == 4 );

    // Back to the middle: what is behind is skipped without counting, the rest is to play again.
    judge.Rearm( 6000.0, GuitarJudge::kWindowMs );
    CHECK( judge.StateOf( 0 ) == State::Skipped );
    CHECK( judge.StateOf( 39 ) == State::Pending );
    judge.ResetScore();
    const std::vector<Event> events = Frame( judge, 20000.0, 0, false );
    CHECK( judge.Hits() == 0 );
    CHECK( judge.Misses() == static_cast<int>( events.size() ) );
    CHECK( judge.Misses() == 20 );
}
