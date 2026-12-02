#include <doctest/doctest.h>
#include "CoreGame/CrowdMeter.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <vector>

namespace
{
    using Judgement = CrowdMeter::Judgement;

    // One chart note and how the player did on it.
    struct Stroke
    {
        double TimeMs = 0.0;
        Judgement Kind = Judgement::Miss;
    };

    // What the meter showed while a song was fed to it.
    struct Trace
    {
        int DangerSteps = 0;            // judgements after which it was in danger
        double FirstDangerMs = -1.0;    // the chart time of the first of them
        double Highest = 0.0;           // the highest value seen after a judgement
    };

    // A small seeded generator, so a "random" player is the same on every machine.
    struct Lcg
    {
        uint32_t State = 1;

        uint32_t Below( uint32_t inBelow )
        {
            State = State * 1664525u + 1013904223u;
            return ( State >> 8 ) % inBelow;
        }
    };


    const double kNotANumber = std::numeric_limits<double>::quiet_NaN();
    const double kInfinity = std::numeric_limits<double>::infinity();


    CrowdMeterTuning Tuning( double inStart, double inDanger, double inPerfect, double inGreat, double inGood, double inMiss, double inGraceSeconds )
    {
        CrowdMeterTuning tuning;
        tuning.Start = inStart;
        tuning.Danger = inDanger;
        tuning.Perfect = inPerfect;
        tuning.Great = inGreat;
        tuning.Good = inGood;
        tuning.Miss = inMiss;
        tuning.GraceSeconds = inGraceSeconds;
        return tuning;
    }


    // Story set 1 as shipped: the most forgiving.
    CrowdMeterTuning FirstSet()
    {
        return Tuning( 0.5, 0.25, 0.100, 0.080, 0.060, 0.050, 15.0 );
    }


    // Story set 13 as shipped: the strictest.
    CrowdMeterTuning LastSet()
    {
        return Tuning( 0.5, 0.25, 0.065, 0.052, 0.039, 0.111, 5.0 );
    }


    CrowdMeterTuning Clamped( CrowdMeterTuning inTuning )
    {
        inTuning.Clamp();
        return inTuning;
    }


    bool Equal( const CrowdMeterTuning& inA, const CrowdMeterTuning& inB )
    {
        return inA.Start == inB.Start && inA.Danger == inB.Danger && inA.Perfect == inB.Perfect && inA.Great == inB.Great
            && inA.Good == inB.Good && inA.Miss == inB.Miss && inA.GraceSeconds == inB.GraceSeconds;
    }


    // Set 1 with misses costing from the first note, for the small charts that pin one rule.
    CrowdMeterTuning FirstSetNoGrace()
    {
        CrowdMeterTuning tuning = FirstSet();
        tuning.GraceSeconds = 0.0;
        return tuning;
    }


    // inCount single notes, inStepMs apart, from 0.
    std::vector<double> Steady( double inStepMs, int inCount )
    {
        std::vector<double> times;
        for( int i = 0; i < inCount; ++i )
        {
            times.push_back( inStepMs * i );
        }
        return times;
    }


    // A rock beat at 120 bpm: hats on the eighths (250 ms), and a kick or snare with the hat on
    // every beat, so every other moment is a two-note chord.
    std::vector<double> Rock( double inSeconds )
    {
        std::vector<double> times;
        for( int eighth = 0; eighth * 250.0 < inSeconds * 1000.0; ++eighth )
        {
            times.push_back( eighth * 250.0 );
            if( eighth % 2 == 0 )
            {
                times.push_back( eighth * 250.0 );
            }
        }
        return times;
    }


    // True for inHits of every inOf indices, spread as evenly as they go.
    bool Spread( size_t inIndex, size_t inHits, size_t inOf )
    {
        return ( inIndex * inHits ) % inOf < inHits;
    }


    // Perfect, Great, Good in turn.
    Judgement MixedHit( size_t inIndex )
    {
        const Judgement kinds[3] = { Judgement::Perfect, Judgement::Great, Judgement::Good };
        return kinds[inIndex % 3];
    }


    // A chart played: note inIndex (in the order given) gets inKind( inIndex ).
    std::vector<Stroke> Played( const std::vector<double>& inTimes, const std::function<Judgement( size_t )>& inKind )
    {
        std::vector<Stroke> strokes;
        for( size_t i = 0; i < inTimes.size(); ++i )
        {
            strokes.push_back( { inTimes[i], inKind( i ) } );
        }
        return strokes;
    }


    std::vector<double> Times( const std::vector<Stroke>& inStrokes )
    {
        std::vector<double> times;
        for( const Stroke& stroke : inStrokes )
        {
            times.push_back( stroke.TimeMs );
        }
        return times;
    }


    // Judges the strokes in the order given.
    Trace Feed( CrowdMeter& inMeter, const std::vector<Stroke>& inStrokes )
    {
        Trace trace;
        for( const Stroke& stroke : inStrokes )
        {
            inMeter.Judge( stroke.TimeMs, stroke.Kind );
            trace.Highest = std::max( trace.Highest, inMeter.Value() );
            if( inMeter.InDanger() )
            {
                if( trace.DangerSteps == 0 )
                {
                    trace.FirstDangerMs = stroke.TimeMs;
                }
                ++trace.DangerSteps;
            }
        }
        return trace;
    }


    // A whole song: the chart is the strokes' notes, judged in the order given.
    CrowdMeter Play( const CrowdMeterTuning& inTuning, const std::vector<Stroke>& inStrokes, bool inRelaxed = false )
    {
        CrowdMeter meter;
        meter.Begin( inTuning, Times( inStrokes ), inRelaxed );
        Feed( meter, inStrokes );
        return meter;
    }


    // The strokes with each run of inWindow shuffled among themselves: how hits and late misses
    // interleave on the highway, and then some.
    std::vector<Stroke> Shuffled( std::vector<Stroke> inStrokes, size_t inWindow, uint32_t inSeed )
    {
        Lcg lcg{ inSeed };
        for( size_t first = 0; first < inStrokes.size(); first += inWindow )
        {
            const size_t count = std::min( inWindow, inStrokes.size() - first );
            for( size_t i = count - 1; i > 0; --i )
            {
                std::swap( inStrokes[first + i], inStrokes[first + lcg.Below( static_cast<uint32_t>( i + 1 ) )] );
            }
        }
        return inStrokes;
    }


    // Bit for bit the same end of song.
    bool Same( const CrowdMeter& inA, const CrowdMeter& inB )
    {
        return inA.Value() == inB.Value() && inA.Lowest() == inB.Lowest()
            && inA.Failed() == inB.Failed() && inA.FailedAtMs() == inB.FailedAtMs();
    }


    // How far the notes at inTimes move the meter, judged inKinds in turn, on set 1 without grace.
    // A note at 0 hit first gives them music to stand for (and keeps the value clear of 0 and 1).
    double Move( const std::vector<double>& inTimes, const std::vector<Judgement>& inKinds )
    {
        std::vector<double> chart = inTimes;
        chart.push_back( 0.0 );
        CrowdMeter meter;
        meter.Begin( FirstSetNoGrace(), chart );
        meter.Judge( 0.0, Judgement::Great );
        const double before = meter.Value();
        for( size_t i = 0; i < inTimes.size(); ++i )
        {
            meter.Judge( inTimes[i], inKinds[i] );
        }
        return meter.Value() - before;
    }


    // The same, every note judged alike.
    double Move( const std::vector<double>& inTimes, Judgement inKind )
    {
        return Move( inTimes, std::vector<Judgement>( inTimes.size(), inKind ) );
    }
}


TEST_CASE( "CrowdMeter: a steady 70% run on the first set's tuning never fails" )
{
    // Three minutes of the rock beat, 7 notes of every 10 hit, the hits a mix of all three.
    const std::vector<Stroke> strokes = Played( Rock( 180.0 ), []( size_t inIndex )
    {
        return Spread( inIndex, 7, 10 ) ? MixedHit( inIndex ) : Judgement::Miss;
    } );
    CrowdMeter meter;
    meter.Begin( FirstSet(), Times( strokes ) );
    const Trace trace = Feed( meter, strokes );

    CHECK_FALSE( meter.Failed() );
    CHECK( meter.FailedAtMs() == -1.0 );
    CHECK( trace.DangerSteps == 0 );
    // A second of it gains at least 0.7 x Good - 0.3 x Miss = +0.027, so it only climbs: the
    // starting half is the lowest it ever is, and it ends near full.
    CHECK( meter.Lowest() == doctest::Approx( 0.5 ) );
    CHECK( meter.Value() > 0.9 );
}


TEST_CASE( "CrowdMeter: a 70% run with its misses in random clumps stays out of danger, even with no grace" )
{
    Lcg lcg{ 2026 };
    const std::vector<Stroke> strokes = Played( Rock( 180.0 ), [&lcg]( size_t )
    {
        return lcg.Below( 10 ) < 7 ? MixedHit( lcg.Below( 3 ) ) : Judgement::Miss;
    } );
    CrowdMeter meter;
    meter.Begin( FirstSetNoGrace(), Times( strokes ) );
    const Trace trace = Feed( meter, strokes );

    CHECK_FALSE( meter.Failed() );
    CHECK( trace.DangerSteps == 0 );
    CHECK( meter.Lowest() > 0.4 );
    CHECK( meter.Value() > 0.8 );
}


TEST_CASE( "CrowdMeter: a sustained 20% run on the first set's tuning fails within the first minute" )
{
    // One note in five hit, as Greats. The 15 s of grace bank 15 x 0.2 x 0.08 = 0.24 on top of
    // the starting half; after it a second loses 0.8 x 0.05 - 0.2 x 0.08 = 0.024, so the 0.74 is
    // gone about 31 s later: around 46 s into the song.
    const std::vector<Stroke> strokes = Played( Rock( 120.0 ), []( size_t inIndex )
    {
        return Spread( inIndex, 1, 5 ) ? Judgement::Great : Judgement::Miss;
    } );
    CrowdMeter meter;
    meter.Begin( FirstSet(), Times( strokes ) );
    const Trace trace = Feed( meter, strokes );

    CHECK( meter.Failed() );
    CHECK( meter.Value() == 0.0 );
    CHECK( meter.FailedAtMs() > 40000.0 );
    CHECK( meter.FailedAtMs() < 52000.0 );
    // The crowd turned before it left: 0.25 at 0.024 a second is some ten seconds of warning.
    CHECK( trace.DangerSteps > 0 );
    CHECK( trace.FirstDangerMs < meter.FailedAtMs() - 5000.0 );
}


TEST_CASE( "CrowdMeter: a bar missed in the middle of clean playing dips the meter and it comes back" )
{
    // A minute of eighths at 120 bpm, all Great but the 2 s bar from 30 s (notes 120 to 127).
    const std::vector<double> chart = Steady( 250.0, 240 );
    CrowdMeter meter;
    meter.Begin( FirstSet(), chart );

    double before = 0.0;
    double afterBar = 0.0;
    double backAtMs = -1.0;
    bool danger = false;
    for( size_t i = 0; i < chart.size(); ++i )
    {
        const bool inBar = i >= 120 && i < 128;
        if( i == 120 )
        {
            before = meter.Value();
        }
        meter.Judge( chart[i], inBar ? Judgement::Miss : Judgement::Great );
        danger = danger || meter.InDanger();
        if( i == 127 )
        {
            afterBar = meter.Value();
        }
        if( i > 127 && backAtMs < 0.0 && meter.Value() >= before - 1e-9 )
        {
            backAtMs = chart[i];
        }
    }

    // Clean playing has long since filled it.
    CHECK( before == doctest::Approx( 1.0 ) );
    // 2 s of misses at 0.05 a second.
    CHECK( before - afterBar == doctest::Approx( 0.10 ) );
    // Still well over where the song started, which stays the lowest it has been.
    CHECK( meter.Lowest() == doctest::Approx( 0.5 ) );
    CHECK_FALSE( meter.Failed() );
    CHECK_FALSE( danger );
    // 0.10 comes back in 1.25 s of Greats at 0.08 a second; allow 2 s from the bar's end at 32 s.
    CHECK( backAtMs >= 32000.0 );
    CHECK( backAtMs <= 34000.0 );
    CHECK( meter.Value() == doctest::Approx( before ) );
}


TEST_CASE( "CrowdMeter: relaxed outlasts standard on the same misses" )
{
    const CrowdMeterTuning tuning = FirstSet();
    CHECK( tuning.DrainSeconds( true ) == doctest::Approx( 2.0 * tuning.DrainSeconds( false ) ) );

    // Every note missed: the starting half lasts half the drain time past the 15 s of grace,
    // 10 s standard and 20 s relaxed, give or take the eighth note it lands on.
    const std::vector<Stroke> silence = Played( Steady( 250.0, 240 ), []( size_t ) { return Judgement::Miss; } );
    const CrowdMeter standard = Play( tuning, silence, false );
    const CrowdMeter relaxed = Play( tuning, silence, true );
    CHECK_FALSE( standard.Relaxed() );
    CHECK( relaxed.Relaxed() );
    CHECK( standard.Failed() );
    CHECK( relaxed.Failed() );
    CHECK( standard.FailedAtMs() == doctest::Approx( 25000.0 ).epsilon( 0.02 ) );
    CHECK( relaxed.FailedAtMs() == doctest::Approx( 35000.0 ).epsilon( 0.02 ) );
    CHECK( relaxed.FailedAtMs() > standard.FailedAtMs() );

    // 30% hit is under standard's break-even (0.385) and over relaxed's (0.025 / 0.105 = 0.238):
    // the same stream fails one and not the other.
    const std::vector<Stroke> struggling = Played( Rock( 180.0 ), []( size_t inIndex )
    {
        return Spread( inIndex, 3, 10 ) ? Judgement::Great : Judgement::Miss;
    } );
    CHECK( Play( tuning, struggling, false ).Failed() );
    CHECK_FALSE( Play( tuning, struggling, true ).Failed() );
}


TEST_CASE( "CrowdMeter: a full meter on the first set's tuning empties after 20 s of music all missed" )
{
    CrowdMeterTuning tuning = FirstSet();
    CHECK( tuning.DrainSeconds() == doctest::Approx( 20.0 ) );

    tuning.Start = 1.0;
    const std::vector<Stroke> silence = Played( Steady( 250.0, 240 ), []( size_t ) { return Judgement::Miss; } );
    const CrowdMeter meter = Play( tuning, silence );
    // 15 s of grace, then the 20 s.
    CHECK( meter.Failed() );
    CHECK( meter.FailedAtMs() == doctest::Approx( 35000.0 ).epsilon( 0.02 ) );
}


TEST_CASE( "CrowdMeter: at the break-even share the meter holds level, under it it sinks, over it it climbs" )
{
    const CrowdMeterTuning tuning = FirstSetNoGrace();
    // Set 1's break-even is Miss / ( Great + Miss ) = 0.05 / 0.13: 5 notes in 13.
    CHECK( tuning.BreakEven() == doctest::Approx( 5.0 / 13.0 ) );

    const std::vector<double> chart = Steady( 250.0, 720 );     // three minutes of eighths
    const auto share = [&chart]( size_t inHits )
    {
        return Played( chart, [inHits]( size_t inIndex )
        {
            return Spread( inIndex, inHits, 13 ) ? Judgement::Great : Judgement::Miss;
        } );
    };

    // 5 in 13: every 13 notes gain 5 x 0.08 and lose 8 x 0.05 of the same music. Level, give
    // or take the swing inside one cycle and what the song's first note is worth.
    CrowdMeter level;
    level.Begin( tuning, chart );
    const Trace trace = Feed( level, share( 5 ) );
    CHECK_FALSE( level.Failed() );
    CHECK( level.Lowest() > 0.5 - 0.12 );
    CHECK( trace.Highest < 0.5 + 0.12 );

    // 3 in 13 loses ( 10 x 0.05 - 3 x 0.08 ) / 13 = 0.02 a second: the half is gone in about
    // 25 s, and a few more for what the first note earned.
    const CrowdMeter under = Play( tuning, share( 3 ) );
    CHECK( under.Failed() );
    CHECK( under.FailedAtMs() > 20000.0 );
    CHECK( under.FailedAtMs() < 32000.0 );

    const CrowdMeter over = Play( tuning, share( 7 ) );
    CHECK_FALSE( over.Failed() );
    CHECK( over.Value() > 0.9 );
}


TEST_CASE( "CrowdMeter: a fast fill and a slow groove drain alike for the same share of notes missed" )
{
    // 16ths at 180 bpm and quarters at 90 bpm: eight notes of the fill to one of the groove.
    // Both are played Great up to 16 s (the meter is full by then, and grace is over), then go
    // wrong for the 8 s to 24 s: notes 193 to 288 of the fill, 25 to 36 of the groove.
    const std::vector<double> fill = Steady( 60000.0 / 180.0 / 4.0, 289 );
    const std::vector<double> groove = Steady( 60000.0 / 90.0, 37 );

    // From note inFirstWrong on, every note is missed; or all but each fourth, which is a Great.
    const auto played = []( const std::vector<double>& inChart, size_t inFirstWrong, bool inHitEveryFourth )
    {
        return Play( FirstSet(), Played( inChart, [=]( size_t inIndex )
        {
            const bool wrong = inIndex >= inFirstWrong && !( inHitEveryFourth && ( inIndex - inFirstWrong ) % 4 == 3 );
            return wrong ? Judgement::Miss : Judgement::Great;
        } ) );
    };

    // Every note missed: 8 s at 0.05 a second off a full meter, for 96 notes and for 12.
    CHECK( played( fill, 193, false ).Value() == doctest::Approx( 0.60 ) );
    CHECK( played( groove, 25, false ).Value() == doctest::Approx( 0.60 ) );
    // Three of every four missed: 6 s missed and 2 s Great, 1 - 6 x 0.05 + 2 x 0.08.
    CHECK( played( fill, 193, true ).Value() == doctest::Approx( 0.86 ) );
    CHECK( played( groove, 25, true ).Value() == doctest::Approx( 0.86 ) );
}


TEST_CASE( "CrowdMeter: a chord is one moment, and its notes share it" )
{
    // A note alone half a second after the last: 0.5 s x 0.05.
    CHECK( Move( { 500.0 }, Judgement::Miss ) == doctest::Approx( -0.025 ) );
    // Three notes on that tick, all missed, cost the same and not three times it.
    CHECK( Move( { 500.0, 500.0, 500.0 }, Judgement::Miss ) == doctest::Approx( -0.025 ) );
    // So does a flam: two notes 15 ms apart, within kChordMs.
    CHECK( Move( { 500.0, 515.0 }, Judgement::Miss ) == doctest::Approx( -0.025 ) );

    // One of two hit: halfway between both hit and both missed.
    const double bothHit = Move( { 500.0, 500.0 }, Judgement::Great );
    const double bothMissed = Move( { 500.0, 500.0 }, Judgement::Miss );
    CHECK( bothHit == doctest::Approx( 0.5 * 0.08 ) );
    CHECK( Move( { 500.0, 500.0 }, { Judgement::Great, Judgement::Miss } ) == doctest::Approx( ( bothHit + bothMissed ) / 2.0 ) );
    CHECK( Move( { 500.0, 500.0 }, { Judgement::Miss, Judgement::Great } ) == doctest::Approx( 0.0075 ) );

    // Past kChordMs the second note is a moment of its own, and stands for the 30 ms since.
    CHECK( Move( { 500.0, 530.0 }, Judgement::Miss ) == doctest::Approx( -0.53 * 0.05 ) );
}


TEST_CASE( "CrowdMeter: a missed double-kick run costs the time it lasted, not a miss per note" )
{
    // 1.6 s of kicks after the last note, as 32 notes 50 ms apart and as 16 notes 100 ms apart.
    std::vector<double> fast;
    std::vector<double> slow;
    for( int i = 1; i <= 32; ++i )
    {
        fast.push_back( 50.0 * i );
    }
    for( int i = 1; i <= 16; ++i )
    {
        slow.push_back( 100.0 * i );
    }
    CHECK( Move( fast, Judgement::Miss ) == doctest::Approx( -1.6 * 0.05 ) );
    CHECK( Move( slow, Judgement::Miss ) == doctest::Approx( -1.6 * 0.05 ) );
    // And a run all hit earns its 1.6 s once.
    CHECK( Move( fast, Judgement::Perfect ) == doctest::Approx( 1.6 * 0.10 ) );
}


TEST_CASE( "CrowdMeter: a rest costs nothing, and the note after it stands for one second at most" )
{
    const double second = CrowdMeter::kMaxSpanMs / 1000.0;
    // A note one second after the last, three seconds after and twenty seconds after: missed,
    // each costs one second of misses.
    CHECK( Move( { 1000.0 }, Judgement::Miss ) == doctest::Approx( -second * 0.05 ) );
    CHECK( Move( { 3000.0 }, Judgement::Miss ) == doctest::Approx( -second * 0.05 ) );
    CHECK( Move( { 20000.0 }, Judgement::Miss ) == doctest::Approx( -second * 0.05 ) );
    // Hit, each earns one second: a rest can't be cashed in either.
    CHECK( Move( { 20000.0 }, Judgement::Perfect ) == doctest::Approx( second * 0.10 ) );
    // The rest between two phrases: only the notes count.
    CHECK( Move( { 500.0, 1000.0, 31000.0, 31500.0 }, Judgement::Miss ) == doctest::Approx( -( 0.5 + 0.5 + second + 0.5 ) * 0.05 ) );

    // The song's first note has no moment before it; it stands for no more than a rest would.
    CrowdMeter meter;
    meter.Begin( FirstSetNoGrace(), { 60000.0, 60500.0 } );
    CHECK( meter.Judge( 60000.0, Judgement::Great ) );
    CHECK( meter.Value() > 0.5 );
    CHECK( meter.Value() <= 0.5 + second * 0.08 + 1e-12 );
}


TEST_CASE( "CrowdMeter: misses in the grace after the first note cost nothing, hits there still count" )
{
    // Notes every half second from 2 s; set 1's 15 s of grace run from that first note.
    std::vector<double> chart;
    for( int i = 0; i < 60; ++i )
    {
        chart.push_back( 2000.0 + 500.0 * i );
    }
    CrowdMeter meter;
    meter.Begin( FirstSet(), chart );
    CHECK( meter.GraceEndMs() == doctest::Approx( 17000.0 ) );

    SUBCASE( "misses" )
    {
        // Notes 0 to 29 are before 17 s.
        for( size_t i = 0; i < 30; ++i )
        {
            CHECK( meter.Judge( chart[i], Judgement::Miss ) );
        }
        CHECK( meter.Value() == 0.5 );
        CHECK( meter.Lowest() == 0.5 );
        // The note at 17 s is the first that isn't before the end of grace: half a second of misses.
        CHECK( meter.Judge( chart[30], Judgement::Miss ) );
        CHECK( meter.Value() == doctest::Approx( 0.5 - 0.5 * 0.05 ) );
        CHECK( meter.Judge( chart[31], Judgement::Miss ) );
        CHECK( meter.Value() == doctest::Approx( 0.5 - 1.0 * 0.05 ) );
    }

    SUBCASE( "hits" )
    {
        meter.Judge( chart[0], Judgement::Miss );
        const double before = meter.Value();
        // Three notes, half a second each.
        meter.Judge( chart[1], Judgement::Perfect );
        meter.Judge( chart[2], Judgement::Great );
        meter.Judge( chart[3], Judgement::Good );
        CHECK( meter.Value() - before == doctest::Approx( 0.5 * ( 0.10 + 0.08 + 0.06 ) ) );
    }
}


TEST_CASE( "CrowdMeter: the order judgements arrive in changes nothing" )
{
    Lcg lcg{ 97 };
    const std::vector<Stroke> coinFlips = Played( Rock( 90.0 ), [&lcg]( size_t )
    {
        return lcg.Below( 2 ) == 0 ? MixedHit( lcg.Below( 3 ) ) : Judgement::Miss;
    } );
    const std::vector<Stroke> struggling = Played( Rock( 150.0 ), []( size_t inIndex )
    {
        return Spread( inIndex, 3, 10 ) ? MixedHit( inIndex ) : Judgement::Miss;
    } );
    const std::vector<Stroke> steady = Played( Rock( 90.0 ), []( size_t inIndex )
    {
        return Spread( inIndex, 7, 10 ) ? MixedHit( inIndex ) : Judgement::Miss;
    } );

    struct Song
    {
        const char* Name;
        CrowdMeterTuning Tuning;
        const std::vector<Stroke>* Strokes;
        bool Fails;
    };
    // One that fails early, one that fails late, two that survive.
    const Song songs[] = {
        { "coin flips on the last set", LastSet(), &coinFlips, true },
        { "30% on the first set", FirstSet(), &struggling, true },
        { "70% on the first set", FirstSet(), &steady, false },
        { "coin flips on the first set", FirstSetNoGrace(), &coinFlips, false },
    };
    for( const Song& song : songs )
    {
        CAPTURE( song.Name );
        const CrowdMeter inOrder = Play( song.Tuning, *song.Strokes );
        CHECK( inOrder.Failed() == song.Fails );

        std::vector<Stroke> reversed = *song.Strokes;
        std::reverse( reversed.begin(), reversed.end() );
        CHECK( Same( inOrder, Play( song.Tuning, reversed ) ) );
        // A few notes out of order, as the highway does it, and then far out of order.
        CHECK( Same( inOrder, Play( song.Tuning, Shuffled( *song.Strokes, 6, 11 ) ) ) );
        CHECK( Same( inOrder, Play( song.Tuning, Shuffled( *song.Strokes, 6, 12 ) ) ) );
        CHECK( Same( inOrder, Play( song.Tuning, Shuffled( *song.Strokes, 64, 13 ) ) ) );
    }
}


TEST_CASE( "CrowdMeter: a hit and a miss in one chord come to the same thing either way round, even on the edge of empty" )
{
    // The strictest amounts, a crowd all but gone (0.05), and half a second of grace so the
    // opening miss is free. The chord at 1 s stands for a second: its miss alone would be
    // 0.111 / 2 = 0.0555, more than is left, and with the hit the chord nets
    // ( 0.052 - 0.111 ) / 2 = -0.0295, which leaves 0.0205.
    CrowdMeterTuning tuning = LastSet();
    tuning.Start = 0.05;
    tuning.GraceSeconds = 0.5;

    SUBCASE( "a chord that leaves a little" )
    {
        const std::vector<double> chart = { 0.0, 1000.0, 1000.0 };
        CrowdMeter missFirst;
        missFirst.Begin( tuning, chart );
        missFirst.Judge( 0.0, Judgement::Miss );
        CHECK( missFirst.Judge( 1000.0, Judgement::Miss ) );
        // Half a chord settles nothing.
        CHECK( missFirst.Value() == 0.05 );
        CHECK_FALSE( missFirst.Failed() );
        CHECK( missFirst.Judge( 1000.0, Judgement::Great ) );

        CrowdMeter hitFirst;
        hitFirst.Begin( tuning, chart );
        hitFirst.Judge( 0.0, Judgement::Miss );
        hitFirst.Judge( 1000.0, Judgement::Great );
        CHECK( hitFirst.Value() == 0.05 );
        hitFirst.Judge( 1000.0, Judgement::Miss );

        CHECK_FALSE( missFirst.Failed() );
        CHECK( missFirst.Value() == doctest::Approx( 0.0205 ) );
        CHECK( Same( missFirst, hitFirst ) );
    }

    SUBCASE( "a sliver left is not empty" )
    {
        // A second of misses at 0.045 leaves 0.005 of the 0.05: the song goes on, and a hit
        // lifts it again.
        tuning.Miss = 0.045;
        CrowdMeter meter;
        meter.Begin( tuning, { 0.0, 1000.0, 2000.0 } );
        meter.Judge( 0.0, Judgement::Miss );
        meter.Judge( 1000.0, Judgement::Miss );
        CHECK_FALSE( meter.Failed() );
        CHECK( meter.InDanger() );
        CHECK( meter.Value() == doctest::Approx( 0.005 ) );
        CHECK( meter.FailedAtMs() == -1.0 );
        CHECK( meter.Judge( 2000.0, Judgement::Great ) );
        CHECK( meter.Value() == doctest::Approx( 0.005 + 0.052 ) );
    }

    SUBCASE( "a chord that empties it" )
    {
        // Two missed and one hit of three: ( 0.052 - 2 x 0.111 ) / 3 = -0.0567.
        const std::vector<double> chart = { 0.0, 1000.0, 1000.0, 1000.0 };
        const Judgement orders[3][3] = {
            { Judgement::Great, Judgement::Miss, Judgement::Miss },
            { Judgement::Miss, Judgement::Great, Judgement::Miss },
            { Judgement::Miss, Judgement::Miss, Judgement::Great },
        };
        for( const auto& order : orders )
        {
            CrowdMeter meter;
            meter.Begin( tuning, chart );
            meter.Judge( 0.0, Judgement::Miss );
            meter.Judge( 1000.0, order[0] );
            meter.Judge( 1000.0, order[1] );
            CHECK_FALSE( meter.Failed() );
            meter.Judge( 1000.0, order[2] );
            CHECK( meter.Failed() );
            CHECK( meter.Value() == 0.0 );
            CHECK( meter.FailedAtMs() == 1000.0 );
        }
    }
}


TEST_CASE( "CrowdMeter: the value waits for the earliest note not yet judged, then catches up" )
{
    CrowdMeter meter;
    meter.Begin( FirstSetNoGrace(), { 0.0, 1000.0, 2000.0, 3000.0 } );
    meter.Judge( 0.0, Judgement::Miss );
    const double before = meter.Value();

    // The hits at 2 s and 3 s are in before the miss at 1 s is known.
    CHECK( meter.Judge( 2000.0, Judgement::Great ) );
    CHECK( meter.Judge( 3000.0, Judgement::Perfect ) );
    CHECK( meter.Value() == before );

    // A second each: -0.05, +0.08, +0.10.
    CHECK( meter.Judge( 1000.0, Judgement::Miss ) );
    CHECK( meter.Value() - before == doctest::Approx( 0.13 ) );
    // The dip on the way was real, though nobody saw it: the lowest is the same as it would
    // be had the miss come in first.
    CHECK( meter.Lowest() == doctest::Approx( before - 0.05 ) );
}


TEST_CASE( "CrowdMeter: empty is failed for good, until the next song begins" )
{
    const std::vector<double> chart = Steady( 250.0, 240 );
    CrowdMeter meter;
    meter.Begin( FirstSet(), chart );
    CHECK( meter.Value() == 0.5 );
    CHECK( meter.Lowest() == 0.5 );
    CHECK_FALSE( meter.Failed() );
    CHECK( meter.FailedAtMs() == -1.0 );

    // Every note missed: the half is gone 10 s after the 15 s of grace.
    size_t failedOn = chart.size();
    for( size_t i = 0; i < chart.size() && !meter.Failed(); ++i )
    {
        CHECK( meter.FailedAtMs() == -1.0 );
        CHECK( meter.Judge( chart[i], Judgement::Miss ) );
        failedOn = i;
    }
    REQUIRE( meter.Failed() );
    CHECK( meter.Value() == 0.0 );
    CHECK( meter.Lowest() == 0.0 );
    CHECK_FALSE( meter.InDanger() );
    // The chart time of the note that emptied it.
    CHECK( meter.FailedAtMs() == chart[failedOn] );
    CHECK( meter.FailedAtMs() == doctest::Approx( 25000.0 ).epsilon( 0.02 ) );

    // No way back: the best playing changes nothing now.
    for( size_t i = failedOn + 1; i < chart.size(); ++i )
    {
        CHECK_FALSE( meter.Judge( chart[i], Judgement::Perfect ) );
    }
    meter.SkipTo( 1e9 );
    CHECK( meter.Failed() );
    CHECK( meter.Value() == 0.0 );
    CHECK( meter.FailedAtMs() == chart[failedOn] );

    // The next song starts clean, on its own tuning, and its notes can be judged again.
    meter.Begin( LastSet(), chart, true );
    CHECK( meter.Value() == 0.5 );
    CHECK( meter.Lowest() == 0.5 );
    CHECK_FALSE( meter.Failed() );
    CHECK( meter.FailedAtMs() == -1.0 );
    CHECK( meter.Relaxed() );
    CHECK( meter.Tuning().Miss == 0.111 );
    CHECK( meter.GraceEndMs() == doctest::Approx( 5000.0 ) );
    CHECK( meter.Judge( chart[0], Judgement::Great ) );
    CHECK( meter.Value() > 0.5 );
}


TEST_CASE( "CrowdMeter: the value never goes above 1, and nothing is banked past it" )
{
    const std::vector<double> chart = Steady( 250.0, 260 );
    CrowdMeter meter;
    meter.Begin( FirstSet(), chart );
    // A minute of Perfects is worth 6.0 on paper.
    const std::vector<Stroke> clean = Played( Steady( 250.0, 240 ), []( size_t ) { return Judgement::Perfect; } );
    const Trace trace = Feed( meter, clean );
    CHECK( trace.Highest == 1.0 );
    CHECK( meter.Value() == 1.0 );

    // The next 2 s missed come straight off the top.
    for( size_t i = 240; i < 248; ++i )
    {
        meter.Judge( chart[i], Judgement::Miss );
    }
    CHECK( meter.Value() == doctest::Approx( 0.90 ) );
}


TEST_CASE( "CrowdMeter: danger is at or under the tuning's mark, and over once the song is failed" )
{
    // Every note missed on set 1: the half reaches 0.25 after 5 s of misses past the grace
    // (20 s in), and 0 after 10 s.
    const std::vector<double> chart = Steady( 250.0, 240 );
    CrowdMeter meter;
    meter.Begin( FirstSet(), chart );
    CHECK_FALSE( meter.InDanger() );

    int disagreements = 0;
    double firstDangerMs = -1.0;
    double lowestSeen = meter.Value();
    for( double time : chart )
    {
        meter.Judge( time, Judgement::Miss );
        lowestSeen = std::min( lowestSeen, meter.Value() );
        const bool expected = !meter.Failed() && meter.Value() <= 0.25;
        disagreements += meter.InDanger() != expected ? 1 : 0;
        disagreements += meter.Lowest() != lowestSeen ? 1 : 0;
        if( meter.InDanger() && firstDangerMs < 0.0 )
        {
            firstDangerMs = time;
        }
    }
    CHECK( disagreements == 0 );
    CHECK( firstDangerMs == doctest::Approx( 20000.0 ).epsilon( 0.02 ) );
    CHECK( meter.Failed() );
    CHECK_FALSE( meter.InDanger() );

    // "At" counts: a song that starts on the mark starts in danger.
    CrowdMeterTuning onTheMark = FirstSet();
    onTheMark.Start = 0.25;
    meter.Begin( onTheMark, chart );
    CHECK( meter.InDanger() );
    onTheMark.Start = 0.26;
    meter.Begin( onTheMark, chart );
    CHECK_FALSE( meter.InDanger() );
}


TEST_CASE( "CrowdMeter: the lowest value stays where the worst moment left it" )
{
    // Greats to 20 s, the 12 s to 32 s missed (0.60 off a full meter), Greats to the end.
    const std::vector<Stroke> strokes = Played( Steady( 250.0, 240 ), []( size_t inIndex )
    {
        return inIndex > 80 && inIndex <= 128 ? Judgement::Miss : Judgement::Great;
    } );
    CrowdMeter meter;
    meter.Begin( FirstSet(), Times( strokes ) );
    CHECK( meter.Lowest() == 0.5 );
    const Trace trace = Feed( meter, strokes );
    CHECK_FALSE( meter.Failed() );
    CHECK( trace.DangerSteps == 0 );
    CHECK( meter.Value() == doctest::Approx( 1.0 ) );
    CHECK( meter.Lowest() == doctest::Approx( 0.40 ) );
}


TEST_CASE( "CrowdMeter: a judgement that matches no note, or a note already judged, is refused" )
{
    CrowdMeter meter;
    meter.Begin( FirstSetNoGrace(), { 0.0, 500.0, 1000.0, 1000.0, 1500.0, 2000.0 } );

    // Between notes, before the first, after the last.
    CHECK_FALSE( meter.Judge( 250.0, Judgement::Great ) );
    CHECK_FALSE( meter.Judge( -500.0, Judgement::Great ) );
    CHECK_FALSE( meter.Judge( 60000.0, Judgement::Miss ) );
    // Not a time at all, not a judgement at all.
    CHECK_FALSE( meter.Judge( kNotANumber, Judgement::Miss ) );
    CHECK_FALSE( meter.Judge( kInfinity, Judgement::Miss ) );
    CHECK_FALSE( meter.Judge( -kInfinity, Judgement::Miss ) );
    CHECK_FALSE( meter.Judge( 0.0, static_cast<Judgement>( 9 ) ) );
    CHECK_FALSE( meter.Judge( 0.0, static_cast<Judgement>( -1 ) ) );
    CHECK( meter.Value() == 0.5 );

    // A note is judged once.
    CHECK( meter.Judge( 0.0, Judgement::Great ) );
    const double afterFirst = meter.Value();
    CHECK_FALSE( meter.Judge( 0.0, Judgement::Miss ) );
    CHECK( meter.Value() == afterFirst );

    // Within kMatchMs of its note is close enough; ten times that is not.
    CHECK( meter.Judge( 500.0 + CrowdMeter::kMatchMs / 2.0, Judgement::Miss ) );
    CHECK( meter.Value() == doctest::Approx( afterFirst - 0.5 * 0.05 ) );
    CHECK_FALSE( meter.Judge( 1500.0 + CrowdMeter::kMatchMs * 10.0, Judgement::Miss ) );

    // A chord of two takes two judgements and no third.
    CHECK( meter.Judge( 1000.0, Judgement::Great ) );
    CHECK( meter.Judge( 1000.0, Judgement::Great ) );
    const double afterChord = meter.Value();
    CHECK_FALSE( meter.Judge( 1000.0, Judgement::Miss ) );
    CHECK( meter.Value() == afterChord );

    // None of that got in the way of the rest of the song.
    CHECK( meter.Judge( 1500.0, Judgement::Great ) );
    CHECK( meter.Value() == doctest::Approx( afterChord + 0.5 * 0.08 ) );

    // Judged twice while an earlier note is still open: the second is refused then too, and
    // the note counts once when its turn comes.
    meter.Begin( FirstSetNoGrace(), { 0.0, 500.0, 1000.0 } );
    CHECK( meter.Judge( 1000.0, Judgement::Great ) );
    CHECK_FALSE( meter.Judge( 1000.0, Judgement::Great ) );
    CHECK_FALSE( meter.Judge( 1000.0, Judgement::Miss ) );
    meter.Judge( 0.0, Judgement::Great );
    const double opened = meter.Value();
    CHECK( meter.Judge( 500.0, Judgement::Great ) );
    CHECK( meter.Value() == doctest::Approx( opened + 0.5 * 0.08 + 0.5 * 0.08 ) );
}


TEST_CASE( "CrowdMeter: an empty chart, or one with times that aren't numbers, is harmless" )
{
    CrowdMeter meter;

    // Never begun: nothing to judge.
    CHECK_FALSE( meter.Judge( 0.0, Judgement::Miss ) );
    meter.SkipTo( 1000.0 );
    CHECK_FALSE( meter.Failed() );

    meter.Begin( FirstSet(), {} );
    CHECK( meter.Value() == 0.5 );
    CHECK_FALSE( meter.Judge( 0.0, Judgement::Miss ) );
    CHECK_FALSE( meter.Judge( 1000.0, Judgement::Perfect ) );
    meter.SkipTo( 60000.0 );
    CHECK( meter.Value() == 0.5 );
    CHECK_FALSE( meter.Failed() );
    CHECK_FALSE( meter.InDanger() );

    // The times that aren't numbers are dropped; the notes around them play as if alone.
    meter.Begin( FirstSetNoGrace(), { kNotANumber, 1000.0, kInfinity, 1500.0, -kInfinity, kNotANumber } );
    CHECK( meter.GraceEndMs() == 1000.0 );
    CHECK( meter.Judge( 1000.0, Judgement::Great ) );
    const double before = meter.Value();
    CHECK( meter.Judge( 1500.0, Judgement::Miss ) );
    CHECK( meter.Value() == doctest::Approx( before - 0.5 * 0.05 ) );
    CHECK_FALSE( meter.Judge( kNotANumber, Judgement::Miss ) );
    meter.SkipTo( kNotANumber );
    CHECK( std::isfinite( meter.Value() ) );

    // Only times that aren't numbers: an empty chart.
    meter.Begin( FirstSet(), { kNotANumber, kInfinity } );
    CHECK_FALSE( meter.Judge( 0.0, Judgement::Miss ) );
    CHECK( meter.Value() == 0.5 );
}


TEST_CASE( "CrowdMeter: the chart's notes can be given in any order" )
{
    const std::vector<Stroke> strokes = Played( Rock( 60.0 ), []( size_t inIndex )
    {
        return Spread( inIndex, 2, 5 ) ? MixedHit( inIndex ) : Judgement::Miss;
    } );
    std::vector<double> backwards = Times( strokes );
    std::reverse( backwards.begin(), backwards.end() );

    CrowdMeter sorted;
    sorted.Begin( FirstSet(), Times( strokes ) );
    Feed( sorted, strokes );
    CrowdMeter unsorted;
    unsorted.Begin( FirstSet(), backwards );
    Feed( unsorted, strokes );
    CHECK( unsorted.GraceEndMs() == sorted.GraceEndMs() );
    CHECK( Same( sorted, unsorted ) );
}


TEST_CASE( "CrowdMeter: tuning out of range is clamped, and a field that isn't a number gets its default" )
{
    CHECK( Equal( Clamped( Tuning( 7.0, 2.0, 3.0, 1.5, 40.0, 12.0, 5000.0 ) ), Tuning( 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 600.0 ) ) );
    // A song can't start empty (it would have failed before its first note): Start has a floor.
    CHECK( Equal( Clamped( Tuning( -1.0, -0.5, -0.1, -0.1, -0.1, -0.3, -8.0 ) ), Tuning( 0.05, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 ) ) );
    CHECK( Clamped( Tuning( 0.0, 0.25, 0.1, 0.08, 0.06, 0.05, 15.0 ) ).Start == 0.05 );

    const double bad = kNotANumber;
    CHECK( Equal( Clamped( Tuning( bad, bad, bad, bad, bad, bad, bad ) ), CrowdMeterTuning() ) );
    // One bad field doesn't touch its neighbours.
    CHECK( Equal( Clamped( Tuning( 0.5, 0.25, 0.100, bad, 0.060, 9.0, 15.0 ) ), Tuning( 0.5, 0.25, 0.100, CrowdMeterTuning().Great, 0.060, 1.0, 15.0 ) ) );

    // The shipped sets are in range: clamping leaves them as written.
    CHECK( Equal( Clamped( FirstSet() ), FirstSet() ) );
    CHECK( Equal( Clamped( LastSet() ), LastSet() ) );
}


TEST_CASE( "CrowdMeter: a song begins on the tuning clamped, whatever it was handed" )
{
    const std::vector<double> chart = Steady( 250.0, 240 );
    CrowdMeterTuning wild = FirstSet();
    wild.Start = 7.0;
    wild.Miss = kNotANumber;
    wild.GraceSeconds = -3.0;

    CrowdMeter meter;
    meter.Begin( wild, chart );
    CHECK( meter.Value() == 1.0 );
    CHECK( meter.Tuning().Start == 1.0 );
    CHECK( meter.Tuning().Miss == CrowdMeterTuning().Miss );
    CHECK( meter.Tuning().GraceSeconds == 0.0 );
    CHECK( meter.GraceEndMs() == 0.0 );
    // And plays on it: every note missed, the full meter lasts the default Miss's drain time.
    for( double time : chart )
    {
        meter.Judge( time, Judgement::Miss );
    }
    CHECK( meter.Failed() );
    CHECK( meter.FailedAtMs() == doctest::Approx( 1000.0 * CrowdMeterTuning().DrainSeconds() ).epsilon( 0.1 ) );

    // A start under the floor is lifted to it, not begun failed.
    wild.Start = -3.0;
    meter.Begin( wild, chart );
    CHECK( meter.Value() == 0.05 );
    CHECK_FALSE( meter.Failed() );
}


TEST_CASE( "CrowdMeter: a tuning with no drain never empties" )
{
    CrowdMeterTuning tuning = FirstSetNoGrace();
    tuning.Miss = 0.0;
    CHECK( tuning.DrainSeconds() > 1e9 );
    CHECK_FALSE( std::isnan( tuning.BreakEven() ) );
    tuning.Great = 0.0;
    CHECK_FALSE( std::isnan( tuning.BreakEven() ) );

    const CrowdMeter meter = Play( tuning, Played( Steady( 250.0, 240 ), []( size_t ) { return Judgement::Miss; } ) );
    CHECK_FALSE( meter.Failed() );
    CHECK( meter.Value() == 0.5 );
}


TEST_CASE( "CrowdMeter: notes skipped past count for nothing, the ones judged before the skip still do" )
{
    // A note every half second for 40 s on set 1; Greats to 19.5 s fill the meter.
    const std::vector<double> chart = Steady( 500.0, 80 );
    CrowdMeter meter;
    meter.Begin( FirstSet(), chart );
    for( size_t i = 0; i < 40; ++i )
    {
        meter.Judge( chart[i], Judgement::Great );
    }
    REQUIRE( meter.Value() == doctest::Approx( 1.0 ) );

    // One miss at 25 s, with 20 s to 24.5 s still open before it: it waits.
    CHECK( meter.Judge( 25000.0, Judgement::Miss ) );
    CHECK( meter.Value() == doctest::Approx( 1.0 ) );

    // The seek to 30 s: the nineteen notes never judged cost nothing, the miss its half second.
    meter.SkipTo( 30000.0 );
    CHECK_FALSE( meter.Failed() );
    CHECK( meter.Value() == doctest::Approx( 1.0 - 0.5 * 0.05 ) );

    // What was skipped is gone, judged or not.
    CHECK_FALSE( meter.Judge( 22000.0, Judgement::Miss ) );
    CHECK_FALSE( meter.Judge( 25000.0, Judgement::Miss ) );
    CHECK( meter.Value() == doctest::Approx( 0.975 ) );

    // The note at 30 s itself was not skipped, and the song goes on from it.
    CHECK( meter.Judge( 30000.0, Judgement::Miss ) );
    CHECK( meter.Value() == doctest::Approx( 0.950 ) );
    CHECK( meter.Judge( 30500.0, Judgement::Great ) );
    CHECK( meter.Value() == doctest::Approx( 0.990 ) );

    // Skipping back, or to where the song already is, does nothing.
    meter.SkipTo( 10000.0 );
    meter.SkipTo( 31000.0 );
    CHECK( meter.Value() == doctest::Approx( 0.990 ) );
    CHECK( meter.Judge( 31000.0, Judgement::Miss ) );

    // Skipping the rest of the song leaves the value be.
    const double value = meter.Value();
    meter.SkipTo( 1e9 );
    CHECK( meter.Value() == value );
    CHECK_FALSE( meter.Judge( 39500.0, Judgement::Miss ) );
    CHECK_FALSE( meter.Failed() );
}


TEST_CASE( "CrowdMeter: a whole song skipped without a judgement can't fail it" )
{
    const std::vector<double> chart = Rock( 120.0 );
    CrowdMeter meter;
    meter.Begin( LastSet(), chart );
    for( double time = 0.0; time <= 121000.0; time += 16.0 )
    {
        meter.SkipTo( time );
    }
    CHECK( meter.Value() == 0.5 );
    CHECK( meter.Lowest() == 0.5 );
    CHECK_FALSE( meter.Failed() );
}


TEST_CASE( "CrowdMeter: the strictest set fails a run the first set forgives" )
{
    const CrowdMeterTuning first = FirstSet();
    const CrowdMeterTuning last = LastSet();

    // The design numbers: set 1 holds level at 38% hit and drains in 20 s, set 13 wants 68% and
    // drains in 9 s. Relaxed asks less of the player in both.
    CHECK( first.BreakEven() == doctest::Approx( 0.385 ).epsilon( 0.01 ) );
    CHECK( first.DrainSeconds() == doctest::Approx( 20.0 ) );
    CHECK( last.BreakEven() == doctest::Approx( 0.68 ).epsilon( 0.01 ) );
    CHECK( last.DrainSeconds() == doctest::Approx( 9.0 ).epsilon( 0.01 ) );
    CHECK( first.BreakEven( true ) < first.BreakEven() );
    CHECK( last.BreakEven( true ) < last.BreakEven() );
    CHECK( last.DrainSeconds( true ) == doctest::Approx( 2.0 * last.DrainSeconds() ) );

    // 11 notes of every 20 hit, as Greats: over set 1's break-even, under set 13's.
    const std::vector<Stroke> strokes = Played( Rock( 120.0 ), []( size_t inIndex )
    {
        return Spread( inIndex, 11, 20 ) ? Judgement::Great : Judgement::Miss;
    } );

    CrowdMeter forgiving;
    forgiving.Begin( first, Times( strokes ) );
    const Trace trace = Feed( forgiving, strokes );
    CHECK_FALSE( forgiving.Failed() );
    CHECK( trace.DangerSteps == 0 );
    CHECK( forgiving.Value() > 0.9 );

    // On set 13 the 5 s of grace bank 5 x 0.55 x 0.052 = 0.143; then a second loses
    // 0.45 x 0.111 - 0.55 x 0.052 = 0.0214, and the 0.643 is gone about 30 s later.
    const CrowdMeter strict = Play( last, strokes );
    CHECK( strict.Failed() );
    CHECK( strict.FailedAtMs() > 28000.0 );
    CHECK( strict.FailedAtMs() < 42000.0 );
}


TEST_CASE( "CrowdMeter: notes a millisecond apart on either side of a moment's edge each find their own" )
{
    // 19.5 ms closes the first moment and 20.4 ms opens the next: each is within kMatchMs of the
    // other. All Great, the spans are 1 s (two notes), 0.0204 s, 0.4796 s and 0.5 s: two seconds.
    const std::vector<double> chart = { 0.0, 19.5, 20.4, 500.0, 1000.0 };
    for( bool reversed : { false, true } )
    {
        CAPTURE( reversed );
        std::vector<double> order = chart;
        if( reversed )
        {
            std::reverse( order.begin(), order.end() );
        }
        CrowdMeter meter;
        meter.Begin( FirstSetNoGrace(), chart );
        for( double time : order )
        {
            CHECK( meter.Judge( time, Judgement::Great ) );
        }
        CHECK( meter.WaitingAtMs() == -1.0 );
        CHECK( meter.Value() == doctest::Approx( 0.5 + 2.0 * 0.080 ) );
    }

    // One of each: the miss is the lone note at 20.4, whichever arrives first.
    for( bool missFirst : { false, true } )
    {
        CAPTURE( missFirst );
        CrowdMeter meter;
        meter.Begin( FirstSetNoGrace(), { 0.0, 19.5, 20.4 } );
        CHECK( meter.Judge( 0.0, Judgement::Great ) );
        CHECK( meter.Judge( missFirst ? 20.4 : 19.5, missFirst ? Judgement::Miss : Judgement::Great ) );
        CHECK( meter.Judge( missFirst ? 19.5 : 20.4, missFirst ? Judgement::Great : Judgement::Miss ) );
        CHECK( meter.Value() == doctest::Approx( 0.5 + 0.080 - 0.0204 * 0.050 ) );
    }
}


TEST_CASE( "CrowdMeter: a seek that lands inside a flam leaves its later note live" )
{
    // A flam at 1000 / 1015, then a note every 250 ms. The seek drops what is before 1010.
    std::vector<double> chart = { 1000.0, 1015.0 };
    for( int i = 1; i <= 120; ++i )
    {
        chart.push_back( 1015.0 + 250.0 * i );
    }
    for( bool lateNoteFirst : { false, true } )
    {
        CAPTURE( lateNoteFirst );
        CrowdMeter meter;
        meter.Begin( FirstSetNoGrace(), chart );
        if( lateNoteFirst )
        {
            CHECK( meter.Judge( 1015.0, Judgement::Miss ) );
            meter.SkipTo( 1010.0 );
        }
        else
        {
            meter.SkipTo( 1010.0 );
            CHECK( meter.WaitingAtMs() == 1000.0 );
            CHECK( meter.Judge( 1015.0, Judgement::Miss ) );
        }
        // The flam is settled on its judged half: half of its second, missed.
        CHECK( meter.Value() == doctest::Approx( 0.5 - 0.5 * 0.050 ) );
        CHECK( meter.WaitingAtMs() == 1265.0 );
        CHECK_FALSE( meter.Judge( 1000.0, Judgement::Great ) );
        // And the song goes on to empty the meter: nothing is left waiting on the skipped note.
        for( size_t i = 2; i < chart.size(); ++i )
        {
            meter.Judge( chart[i], Judgement::Miss );
        }
        CHECK( meter.Failed() );
    }
}


TEST_CASE( "CrowdMeter: it says which note it is waiting on" )
{
    CrowdMeter meter;
    CHECK( meter.WaitingAtMs() == -1.0 );
    meter.Begin( FirstSetNoGrace(), Steady( 250.0, 8 ) );
    CHECK( meter.WaitingAtMs() == 0.0 );
    // Later notes judged first: still waiting on the first.
    CHECK( meter.Judge( 250.0, Judgement::Great ) );
    CHECK( meter.Judge( 500.0, Judgement::Great ) );
    CHECK( meter.WaitingAtMs() == 0.0 );
    CHECK( meter.Judge( 0.0, Judgement::Great ) );
    CHECK( meter.WaitingAtMs() == 750.0 );
    // A note nobody judges holds it there, until a skip passes it.
    CHECK( meter.Judge( 1000.0, Judgement::Great ) );
    CHECK( meter.WaitingAtMs() == 750.0 );
    meter.SkipTo( 760.0 );
    CHECK( meter.WaitingAtMs() == 1250.0 );
    for( double time : { 1250.0, 1500.0, 1750.0 } )
    {
        CHECK( meter.Judge( time, Judgement::Great ) );
    }
    CHECK( meter.WaitingAtMs() == -1.0 );

    // Nothing is waited on once the song has failed.
    meter.Begin( Tuning( 0.05, 0.25, 0.1, 0.08, 0.06, 0.5, 0.0 ), Steady( 250.0, 8 ) );
    CHECK( meter.Judge( 0.0, Judgement::Miss ) );
    REQUIRE( meter.Failed() );
    CHECK( meter.WaitingAtMs() == -1.0 );
}


TEST_CASE( "CrowdMeter: a skip must trail the judge time by the miss window, or the misses are thrown away" )
{
    // Every note missed, each miss known 90 ms after its note, as the highway finds them; frames
    // of 16 ms. Skipping to the song time each frame drops every note before its miss arrives.
    const std::vector<double> chart = Steady( 250.0, 240 );
    const double window = 90.0;
    for( bool trailing : { false, true } )
    {
        CAPTURE( trailing );
        CrowdMeter meter;
        meter.Begin( FirstSetNoGrace(), chart );
        size_t next = 0;
        int refused = 0;
        for( double now = 0.0; now < 61000.0; now += 16.0 )
        {
            while( next < chart.size() && chart[next] + window < now )
            {
                refused += meter.Judge( chart[next], Judgement::Miss ) || meter.Failed() ? 0 : 1;
                ++next;
            }
            meter.SkipTo( trailing ? now - window - 1.0 : now );
        }
        if( trailing )
        {
            CHECK( refused == 0 );
            CHECK( meter.Failed() );
            // Half a meter at 0.05 a second: the first note stands for a second, each of the
            // next 36 for a quarter, ten seconds of music in all.
            CHECK( meter.FailedAtMs() == doctest::Approx( 9000.0 ) );
        }
        else
        {
            CHECK( refused == static_cast<int>( chart.size() ) );
            CHECK_FALSE( meter.Failed() );
            CHECK( meter.Value() == 0.5 );
        }
    }
}


TEST_CASE( "CrowdMeter: Empty fails the song on the spot, once, and needs a chart" )
{
    CrowdMeter meter;
    CHECK_FALSE( meter.Empty( 1000.0 ) );
    meter.Begin( FirstSet(), Steady( 250.0, 40 ) );
    CHECK( meter.Judge( 0.0, Judgement::Perfect ) );
    CHECK_FALSE( meter.Empty( kNotANumber ) );
    CHECK_FALSE( meter.Failed() );
    CHECK( meter.Empty( 1234.0 ) );
    CHECK( meter.Failed() );
    CHECK( meter.Value() == 0.0 );
    CHECK( meter.Lowest() == 0.0 );
    CHECK( meter.FailedAtMs() == 1234.0 );
    CHECK( meter.WaitingAtMs() == -1.0 );
    CHECK_FALSE( meter.InDanger() );
    // Failed already: nothing changes, and nothing more is judged.
    CHECK_FALSE( meter.Empty( 5000.0 ) );
    CHECK( meter.FailedAtMs() == 1234.0 );
    CHECK_FALSE( meter.Judge( 250.0, Judgement::Perfect ) );
    // A new song starts afresh.
    meter.Begin( FirstSet(), Steady( 250.0, 40 ) );
    CHECK_FALSE( meter.Failed() );
    CHECK( meter.Value() == 0.5 );
}
