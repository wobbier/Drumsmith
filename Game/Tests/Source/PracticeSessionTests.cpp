#include <doctest/doctest.h>
#include "CoreGame/PracticeSession.h"
#include "Cores/NoteHighwayCore.h"

#include <cmath>

namespace
{
    // The highway's hit windows, either side of the note, in the player's ms.
    constexpr double kPerfectMs = NoteHighwayCore::kPerfectWindowMs;
    constexpr double kGreatMs = NoteHighwayCore::kGreatWindowMs;
    constexpr double kGoodMs = NoteHighwayCore::kGoodWindowMs;
    // (The cases below are written for these.)
    static_assert( NoteHighwayCore::kPerfectWindowMs == 30.f && NoteHighwayCore::kGreatWindowMs == 60.f && NoteHighwayCore::kGoodWindowMs == 90.f, "the hit windows changed: revisit the practice timing cases" );


    // A beat grid in 4/4: inBars bars at inBpm from 0, with one more bar line to close the last.
    std::vector<PracticeBeat> Grid( int inBars, double inBpm, bool inBarLines = true )
    {
        std::vector<PracticeBeat> beats;
        for( int i = 0; i <= inBars * 4; ++i )
        {
            beats.push_back( { 60000.0 / inBpm * static_cast<double>( i ), inBarLines && i % 4 == 0 } );
        }
        return beats;
    }


    // A note every inStepMs from inFromMs up to (not including) inToMs.
    std::vector<double> Notes( double inFromMs, double inToMs, double inStepMs )
    {
        std::vector<double> notes;
        for( double t = inFromMs; t < inToMs; t += inStepMs )
        {
            notes.push_back( t );
        }
        return notes;
    }


    // Four sections of 10 s from 10 s, a note every 500 ms from 10 s to 50 s, 120 bpm.
    PracticeSession Session( int inSpeed, int inFirst, int inLast, int inPasses = 0 )
    {
        const std::vector<std::pair<double, std::string>> marks = { { 10000.0, "intro" }, { 20000.0, "verse_1" }, { 30000.0, "chorus_1" }, { 40000.0, "outro" } };
        const std::vector<double> notes = Notes( 10000.0, 50000.0, 500.0 );
        const std::vector<PracticeBeat> beats = Grid( 30, 120.0 );
        PracticeRequest request;
        request.TrackIndex = 3;
        request.SpeedPercent = inSpeed;
        request.FirstSection = inFirst;
        request.LastSection = inLast;
        request.Passes = inPasses;
        PracticeSession session;
        session.Begin( PracticeSession::BuildSections( marks, beats, notes, 50500.0 ), beats, notes, request );
        return session;
    }


    // The grade a hit gets from its offset in the player's ms, as NoteHighwayCore::JudgeHit grades it.
    const char* GradeOf( double inRealOffsetMs )
    {
        const double magnitude = std::fabs( inRealOffsetMs );
        return magnitude <= kPerfectMs ? "perfect" : magnitude <= kGreatMs ? "great" : magnitude <= kGoodMs ? "good" : "none";
    }
}


TEST_CASE( "Song practice: speed is 50 to 100 percent in steps of 5" )
{
    CHECK( PracticeSession::SnapSpeed( 70 ) == 70 );
    CHECK( PracticeSession::SnapSpeed( 72 ) == 70 );
    CHECK( PracticeSession::SnapSpeed( 73 ) == 75 );
    CHECK( PracticeSession::SnapSpeed( 10 ) == 50 );
    CHECK( PracticeSession::SnapSpeed( -5 ) == 50 );
    CHECK( PracticeSession::SnapSpeed( 140 ) == 100 );
    CHECK( PracticeSession::SnapSpeed( 98 ) == 100 );
    for( int percent = 0; percent <= 200; ++percent )
    {
        const int snapped = PracticeSession::SnapSpeed( percent );
        CHECK( snapped >= PracticeSession::kMinSpeedPercent );
        CHECK( snapped <= PracticeSession::kMaxSpeedPercent );
        CHECK( snapped % PracticeSession::kSpeedStepPercent == 0 );
    }

    CHECK( PracticeSession::StepSpeed( 70, 1 ) == 75 );
    CHECK( PracticeSession::StepSpeed( 70, -2 ) == 60 );
    CHECK( PracticeSession::StepSpeed( 100, 1 ) == 100 );
    CHECK( PracticeSession::StepSpeed( 50, -1 ) == 50 );
    CHECK( PracticeSession::StepSpeed( 72, -1 ) == 65 );
    CHECK( PracticeSession::StepSpeed( 55, 40 ) == 100 );
}


TEST_CASE( "Song practice: song time and the player's time at a speed" )
{
    // At 70% a second of the player's time covers 700 ms of song.
    CHECK( PracticeSession::RealToSongMs( 1000.0, 70 ) == doctest::Approx( 700.0 ) );
    CHECK( PracticeSession::SongToRealMs( 700.0, 70 ) == doctest::Approx( 1000.0 ) );
    CHECK( PracticeSession::SongToRealMs( 1000.0, 50 ) == doctest::Approx( 2000.0 ) );
    for( int percent = 50; percent <= 100; percent += 5 )
    {
        CHECK( PracticeSession::SongToRealMs( PracticeSession::RealToSongMs( 1234.5, percent ), percent ) == doctest::Approx( 1234.5 ) );
    }
    // Full speed leaves a time exactly as it is: the highway outside practice is untouched.
    for( double ms : { 0.1, 33.333333333333336, 123456.789, -2000.0 } )
    {
        CHECK( PracticeSession::RealToSongMs( ms, 100 ) == ms );
        CHECK( PracticeSession::SongToRealMs( ms, 100 ) == ms );
        CHECK( PracticeSession::RealOffsetMs( ms + 17.0, ms, 100 ) == ( ms + 17.0 ) - ms );
    }
}


TEST_CASE( "Song practice: hit windows stay the same width in the player's time" )
{
    const double note = 61234.0;
    // 28 ms of song late at 70% is 40 ms late for the player: a Great, though 28 would pass for a Perfect.
    CHECK( PracticeSession::RealOffsetMs( note + 28.0, note, 70 ) == doctest::Approx( 40.0 ) );
    CHECK( std::string( GradeOf( PracticeSession::RealOffsetMs( note + 28.0, note, 70 ) ) ) == "great" );
    CHECK( std::string( GradeOf( PracticeSession::RealOffsetMs( note + 28.0, note, 100 ) ) ) == "perfect" );
    // Early, at half speed: 14 ms of song is 28 ms, a Perfect; 40 ms of song is 80 ms, only a Good.
    CHECK( PracticeSession::RealOffsetMs( note - 14.0, note, 50 ) == doctest::Approx( -28.0 ) );
    CHECK( std::string( GradeOf( PracticeSession::RealOffsetMs( note - 14.0, note, 50 ) ) ) == "perfect" );
    CHECK( std::string( GradeOf( PracticeSession::RealOffsetMs( note + 40.0, note, 50 ) ) ) == "good" );
    CHECK( std::string( GradeOf( PracticeSession::RealOffsetMs( note + 46.0, note, 50 ) ) ) == "none" );

    // The same player, as late in their own time, gets the same grade at every speed.
    for( double lateMs : { 0.0, 12.0, 29.0, 31.0, 59.0, 61.0, 89.0, 91.0, -29.0, -45.0, -95.0 } )
    {
        const std::string atFull = GradeOf( lateMs );
        for( int percent = 50; percent <= 100; percent += 5 )
        {
            const double hit = note + PracticeSession::RealToSongMs( lateMs, percent );
            CHECK( std::string( GradeOf( PracticeSession::RealOffsetMs( hit, note, percent ) ) ) == atFull );
        }
    }
    // A window's reach in song time shrinks with the speed (when a note counts as missed).
    CHECK( PracticeSession::RealToSongMs( kGoodMs, 70 ) == doctest::Approx( 63.0 ) );
    CHECK( PracticeSession::RealToSongMs( kPerfectMs, 50 ) == doctest::Approx( 15.0 ) );
}


TEST_CASE( "Song practice: accuracy weighs perfect 1, great 3/4, good 1/2, miss 0" )
{
    CHECK( PracticeSession::Accuracy( 4, 0, 0, 0 ) == doctest::Approx( 100.0 ) );
    CHECK( PracticeSession::Accuracy( 1, 1, 1, 1 ) == doctest::Approx( 56.25 ) );
    CHECK( PracticeSession::Accuracy( 0, 0, 0, 5 ) == doctest::Approx( 0.0 ) );
    CHECK( PracticeSession::Accuracy( 0, 0, 0, 0 ) == doctest::Approx( 100.0 ) );
    CHECK( PracticeSession::Accuracy( 0, 0, 0, 0, 0.0 ) == doctest::Approx( 0.0 ) );
    PracticePass pass;
    CHECK( pass.Judged() == 0 );
    CHECK( pass.Accuracy() == doctest::Approx( 0.0 ) );
    pass.Perfect = 3;
    pass.Missed = 1;
    CHECK( pass.Judged() == 4 );
    CHECK( pass.Accuracy() == doctest::Approx( 75.0 ) );
}


TEST_CASE( "Song practice: section names are made readable" )
{
    CHECK( PracticeSession::SectionTitle( "chorus_1", 0 ) == "Chorus 1" );
    CHECK( PracticeSession::SectionTitle( "gtr_solo_2a", 0 ) == "Gtr Solo 2a" );
    CHECK( PracticeSession::SectionTitle( "Verse 1", 4 ) == "Verse 1" );
    CHECK( PracticeSession::SectionTitle( "Enter Barker", 4 ) == "Enter Barker" );
    CHECK( PracticeSession::SectionTitle( "", 2 ) == "Section 3" );
    CHECK( PracticeSession::SectionTitle( "  ", 0 ) == "Section 1" );
    CHECK( PracticeSession::SectionTitle( " bridge ", 0 ) == "Bridge" );
}


TEST_CASE( "Song practice: the chart's sections become back-to-back loop spans" )
{
    // Out of order, as a chart may list them; one mark is past the end.
    const std::vector<std::pair<double, std::string>> marks = { { 30000.0, "chorus_1" }, { 10000.0, "intro" }, { 20000.0, "verse_1" }, { 90000.0, "after the end" } };
    const std::vector<double> notes = Notes( 12000.0, 40000.0, 250.0 );
    const std::vector<PracticeSection> sections = PracticeSession::BuildSections( marks, Grid( 30, 120.0 ), notes, 41000.0 );
    REQUIRE( sections.size() == 3 );
    CHECK( sections[0].Name == "Intro" );
    CHECK( sections[0].StartMs == doctest::Approx( 10000.0 ) );
    CHECK( sections[0].EndMs == doctest::Approx( 20000.0 ) );
    CHECK( sections[0].Notes == 32 );    // 12 s to 20 s, four a second
    CHECK( sections[1].Name == "Verse 1" );
    CHECK( sections[1].StartMs == doctest::Approx( 20000.0 ) );
    CHECK( sections[1].EndMs == doctest::Approx( 30000.0 ) );
    CHECK( sections[1].Notes == 40 );
    CHECK( sections[2].Name == "Chorus 1" );
    CHECK( sections[2].EndMs == doctest::Approx( 41000.0 ) );
    CHECK( sections[2].Notes == 40 );
    int total = 0;
    for( size_t i = 0; i < sections.size(); ++i )
    {
        total += sections[i].Notes;
        if( i > 0 )
        {
            CHECK( sections[i].StartMs == sections[i - 1].EndMs );
        }
    }
    CHECK( total == static_cast<int>( notes.size() ) );
}


TEST_CASE( "Song practice: notes before the first section get a section of their own, and marks on one tick make one" )
{
    const std::vector<std::pair<double, std::string>> marks = { { 8000.0, "verse" }, { 8000.0, "verse_1" }, { 16000.0, "" } };
    const std::vector<double> notes = Notes( 2000.0, 24000.0, 500.0 );
    const std::vector<PracticeSection> sections = PracticeSession::BuildSections( marks, {}, notes, 24500.0 );
    REQUIRE( sections.size() == 3 );
    CHECK( sections[0].Name == "Start" );
    CHECK( sections[0].StartMs == doctest::Approx( 0.0 ) );
    CHECK( sections[0].EndMs == doctest::Approx( 8000.0 ) );
    CHECK( sections[0].Notes == 12 );
    CHECK( sections[1].Name == "Verse 1" );
    CHECK( sections[2].Name == "Section 3" );
    CHECK( sections[2].EndMs == doctest::Approx( 24500.0 ) );

    // No notes before the first mark: no extra section.
    const std::vector<PracticeSection> plain = PracticeSession::BuildSections( marks, {}, Notes( 9000.0, 24000.0, 500.0 ), 24500.0 );
    REQUIRE( plain.size() == 2 );
    CHECK( plain[0].Name == "Verse 1" );
}


TEST_CASE( "Song practice: a chart with no sections is cut into even chunks of bars" )
{
    // 40 bars at 120 bpm (2 s a bar); the drums come in during the third bar and stop in bar 38.
    const std::vector<double> notes = Notes( 5000.0, 75000.0, 500.0 );
    const std::vector<PracticeSection> sections = PracticeSession::BuildSections( {}, Grid( 40, 120.0 ), notes, 76000.0 );
    REQUIRE( sections.size() == 5 );
    CHECK( sections[0].Name == "Bars 3-10" );
    CHECK( sections[0].StartMs == doctest::Approx( 4000.0 ) );
    CHECK( sections[1].Name == "Bars 11-18" );
    CHECK( sections[2].Name == "Bars 19-26" );
    CHECK( sections[3].Name == "Bars 27-34" );
    CHECK( sections[4].Name == "Bars 35-38" );
    CHECK( sections[4].EndMs == doctest::Approx( 76000.0 ) );
    int total = 0;
    for( size_t i = 0; i < sections.size(); ++i )
    {
        total += sections[i].Notes;
        if( i + 1 < sections.size() )
        {
            // Even: eight bars each, back to back.
            CHECK( sections[i].EndMs - sections[i].StartMs == doctest::Approx( 16000.0 ) );
            CHECK( sections[i].EndMs == sections[i + 1].StartMs );
        }
    }
    CHECK( total == static_cast<int>( notes.size() ) );

    // One section mark names nothing to choose between: chunks again.
    const std::vector<PracticeSection> oneMark = PracticeSession::BuildSections( { { 0.0, "song" } }, Grid( 40, 120.0 ), notes, 76000.0 );
    REQUIRE( oneMark.size() == 5 );
    CHECK( oneMark[0].Name == "Bars 3-10" );

    // A last chunk of a bar or two joins the one before it.
    const std::vector<PracticeSection> tail = PracticeSession::BuildSections( {}, Grid( 40, 120.0 ), Notes( 0.0, 35000.0, 500.0 ), 35500.0 );
    REQUIRE( tail.size() == 2 );
    CHECK( tail[0].Name == "Bars 1-8" );
    CHECK( tail[1].Name == "Bars 9-18" );
    CHECK( tail[1].EndMs == doctest::Approx( 35500.0 ) );

    // A grid without bar lines counts four beats to the bar.
    const std::vector<PracticeSection> noBars = PracticeSession::BuildSections( {}, Grid( 40, 120.0, false ), notes, 76000.0 );
    REQUIRE( noBars.size() == 5 );
    CHECK( noBars[0].Name == "Bars 3-10" );
    CHECK( noBars[1].StartMs == doctest::Approx( 20000.0 ) );
}


TEST_CASE( "Song practice: with no beat grid either, the chunks are of clock time" )
{
    const std::vector<double> notes = Notes( 25000.0, 95000.0, 1000.0 );
    const std::vector<PracticeSection> sections = PracticeSession::BuildSections( {}, {}, notes, 96000.0 );
    REQUIRE( sections.size() == 4 );
    CHECK( sections[0].Name == "0:20 - 0:40" );
    CHECK( sections[0].StartMs == doctest::Approx( 20000.0 ) );
    CHECK( sections[0].Notes == 15 );
    CHECK( sections[1].Name == "0:40 - 1:00" );
    CHECK( sections[3].Name == "1:20 - 1:36" );
    CHECK( sections[3].EndMs == doctest::Approx( 96000.0 ) );

    // A chart with no notes still gives one stretch.
    const std::vector<PracticeSection> empty = PracticeSession::BuildSections( {}, {}, {}, 5000.0 );
    REQUIRE( empty.size() == 1 );
    CHECK( empty[0].Notes == 0 );
}


TEST_CASE( "Song practice: the count-in is a bar or some beats of about three of the player's seconds" )
{
    const std::vector<PracticeBeat> grid = Grid( 30, 120.0 );    // a beat every 500 ms, a bar every 2 s
    // Full speed: the bar line 2 s back is too short a run-up, the one 4 s back is in reach.
    CHECK( PracticeSession::CountInMs( 20000.0, grid, 100 ) == doctest::Approx( 4000.0 ) );
    // At 70% one bar is 2.86 s for the player; at 50%, 4 s.
    CHECK( PracticeSession::CountInMs( 20000.0, grid, 70 ) == doctest::Approx( 2000.0 ) );
    CHECK( PracticeSession::CountInMs( 20000.0, grid, 50 ) == doctest::Approx( 2000.0 ) );
    // No bar line in reach: the nearest beat that gives at least 2.25 s.
    CHECK( PracticeSession::CountInMs( 20000.0, Grid( 30, 120.0, false ), 100 ) == doctest::Approx( 2500.0 ) );
    // No grid: three seconds of the player's time.
    CHECK( PracticeSession::CountInMs( 20000.0, {}, 100 ) == doctest::Approx( 3000.0 ) );
    CHECK( PracticeSession::CountInMs( 20000.0, {}, 70 ) == doctest::Approx( 2100.0 ) );
    // A loop too near the top of the song for the grid: the plain length, which starts before 0.
    CHECK( PracticeSession::CountInMs( 1000.0, grid, 100 ) == doctest::Approx( 3000.0 ) );
    // Always within the limits, in the player's time, whatever the tempo and speed.
    for( double bpm : { 60.0, 93.0, 120.0, 174.0, 240.0 } )
    {
        for( int percent = 50; percent <= 100; percent += 5 )
        {
            const double real = PracticeSession::SongToRealMs( PracticeSession::CountInMs( 60000.0, Grid( 200, bpm ), percent ), percent );
            CHECK( real >= PracticeSession::kCountInMinRealMs - 0.001 );
            CHECK( real <= PracticeSession::kCountInMaxRealMs + 0.001 );
        }
    }
}


TEST_CASE( "Song practice: a loop over consecutive sections" )
{
    PracticeSession session = Session( 70, 1, 2 );
    REQUIRE( session.IsActive() );
    REQUIRE( session.Sections().size() == 4 );
    CHECK( session.IsLooping() );
    CHECK( session.SpeedPercent() == 70 );
    CHECK( session.Speed() == doctest::Approx( 0.7 ) );
    CHECK( session.FirstSection() == 1 );
    CHECK( session.LastSection() == 2 );
    CHECK( session.SpanTitle() == "Verse 1 to Chorus 1" );
    CHECK( session.SpanStartMs() == doctest::Approx( 20000.0 ) );
    CHECK( session.SpanEndMs() == doctest::Approx( 40000.0 ) );

    // Which notes are in the pass: from the loop's start up to, not including, its end.
    CHECK_FALSE( session.InSpan( 19999.9 ) );
    CHECK( session.InSpan( 20000.0 ) );
    CHECK( session.InSpan( 39999.9 ) );
    CHECK_FALSE( session.InSpan( 40000.0 ) );
    const std::pair<size_t, size_t> notes = session.SpanNotes();
    CHECK( notes.first == 20 );          // the notes start at 10 s, two a second
    CHECK( notes.second == 60 );
    CHECK( session.FirstSpanNoteMs() == doctest::Approx( 20000.0 ) );

    // The pass starts a bar before the loop (2 s of song, 2.86 s for the player at 70%).
    CHECK( session.CountInMs() == doctest::Approx( 2000.0 ) );
    CHECK( session.RestartMs() == doctest::Approx( 18000.0 ) );

    // One section; the wrong way round; out of range.
    CHECK( session.SetLoop( 2, 2 ) );
    CHECK( session.SpanTitle() == "Chorus 1" );
    CHECK_FALSE( session.SetLoop( 2, 2 ) );
    CHECK( session.SetLoop( 3, 1 ) );
    CHECK( session.FirstSection() == 1 );
    CHECK( session.LastSection() == 3 );
    CHECK( session.SetLoop( 2, 99 ) );
    CHECK( session.LastSection() == 3 );
    CHECK( session.SetLoop( 0, -1 ) );
    CHECK( session.FirstSection() == 0 );
    CHECK( session.LastSection() == 0 );

    // The loop off: the whole song is the pass.
    CHECK( session.SetLoop( -1, -1 ) );
    CHECK_FALSE( session.IsLooping() );
    CHECK( session.SpanTitle().empty() );
    CHECK( session.InSpan( 5.0 ) );
    CHECK( session.InSpan( 49999.0 ) );
    CHECK( session.SpanNotes().first == 0 );
    CHECK( session.SpanNotes().second == 80 );
    CHECK( session.CountInMs() == doctest::Approx( 0.0 ) );
    CHECK_FALSE( session.ShouldWrap( 1e9, kGoodMs ) );

    session.End();
    CHECK_FALSE( session.IsActive() );
    CHECK_FALSE( session.IsLooping() );
}


TEST_CASE( "Song practice: a loop at the top of the song starts its run-up before 0" )
{
    const std::vector<double> notes = Notes( 500.0, 30000.0, 500.0 );
    PracticeRequest request;
    request.SpeedPercent = 100;
    request.FirstSection = 0;
    request.LastSection = 0;
    PracticeSession session;
    session.Begin( PracticeSession::BuildSections( { { 0.0, "intro" }, { 10000.0, "verse" } }, {}, notes, 30500.0 ), {}, notes, request );
    CHECK( session.SpanStartMs() == doctest::Approx( 0.0 ) );
    CHECK( session.RestartMs() == doctest::Approx( -3000.0 ) );
    CHECK( session.FirstSpanNoteMs() == doctest::Approx( 500.0 ) );
}


TEST_CASE( "Song practice: the pass wraps at the loop's end, once its last note is out of reach" )
{
    // Sections 1 and 2: 20 s to 40 s; the loop's last note is at 39.5 s.
    PracticeSession session = Session( 100, 1, 2 );
    CHECK_FALSE( session.ShouldWrap( 30000.0, kGoodMs ) );
    CHECK_FALSE( session.ShouldWrap( 39999.0, kGoodMs ) );
    CHECK( session.ShouldWrap( 40000.0, kGoodMs ) );

    // A note right at the end of the loop keeps the pass open until its window has closed: 90 ms
    // of the player's time, which is 90 ms of song at full speed and 45 ms at half.
    const std::vector<double> notes = { 20000.0, 39990.0, 40000.0 };
    const std::vector<PracticeSection> sections = PracticeSession::BuildSections( { { 20000.0, "a" }, { 40000.0, "b" } }, {}, notes, 41000.0 );
    PracticeRequest request;
    request.FirstSection = 0;
    request.LastSection = 0;
    PracticeSession full;
    full.Begin( sections, {}, notes, request );
    CHECK( full.SpanNotes().second - full.SpanNotes().first == 2 );    // the note on the boundary is the next section's
    CHECK_FALSE( full.ShouldWrap( 40000.0, kGoodMs ) );
    CHECK_FALSE( full.ShouldWrap( 40080.0, kGoodMs ) );
    CHECK( full.ShouldWrap( 40080.5, kGoodMs ) );
    request.SpeedPercent = 50;
    PracticeSession half;
    half.Begin( sections, {}, notes, request );
    CHECK_FALSE( half.ShouldWrap( 40035.0, kGoodMs ) );
    CHECK( half.ShouldWrap( 40035.5, kGoodMs ) );

    // A loop with no notes in it wraps at its end.
    PracticeSession bare;
    request.SpeedPercent = 100;
    request.FirstSection = 0;
    bare.Begin( { { "a", 20000.0, 40000.0, 0 }, { "b", 40000.0, 46000.0, 1 } }, {}, { 45000.0 }, request );
    CHECK( bare.SpanNotes().first == bare.SpanNotes().second );
    CHECK( bare.FirstSpanNoteMs() == doctest::Approx( 20000.0 ) );
    CHECK_FALSE( bare.ShouldWrap( 39999.0, kGoodMs ) );
    CHECK( bare.ShouldWrap( 40000.0, kGoodMs ) );
}


TEST_CASE( "Song practice: each pass keeps its own tally, and the history shows the improvement" )
{
    PracticeSession session = Session( 70, 1, 2, 3 );
    CHECK( session.PassNumber() == 1 );
    CHECK( session.History().empty() );
    CHECK( session.BestAccuracy() < 0.0 );
    CHECK( session.LastAccuracy() < 0.0 );
    CHECK( session.LastChange() == doctest::Approx( 0.0 ) );
    CHECK_FALSE( session.Done() );

    // Pass 1: half the notes missed.
    for( int i = 0; i < 20; ++i )
    {
        session.Count( PracticeSession::Grade::Perfect );
        session.Count( PracticeSession::Grade::Miss );
    }
    CHECK( session.CurrentPass().Perfect == 20 );
    CHECK( session.CurrentPass().Missed == 20 );
    const PracticePass first = session.EndPass();
    CHECK( first.Number == 1 );
    CHECK( first.SpeedPercent == 70 );
    CHECK( first.FirstSection == 1 );
    CHECK( first.LastSection == 2 );
    CHECK( first.Judged() == 40 );
    CHECK( first.Accuracy() == doctest::Approx( 50.0 ) );
    CHECK( session.PassNumber() == 2 );
    // The next pass starts from nothing.
    CHECK( session.CurrentPass().Judged() == 0 );
    CHECK( session.CurrentPass().Number == 2 );
    CHECK( session.LastAccuracy() == doctest::Approx( 50.0 ) );
    CHECK( session.LastChange() == doctest::Approx( 0.0 ) );

    // A pass in hand is dropped by starting again (a speed or loop change): it isn't history.
    session.Count( PracticeSession::Grade::Miss );
    session.BeginPass();
    CHECK( session.CurrentPass().Judged() == 0 );
    CHECK( session.History().size() == 1 );

    // Pass 2: better. Each grade lands in its own count.
    for( int i = 0; i < 10; ++i )
    {
        session.Count( PracticeSession::Grade::Perfect );
        session.Count( PracticeSession::Grade::Great );
        session.Count( PracticeSession::Grade::Good );
        session.Count( PracticeSession::Grade::Perfect );
    }
    const PracticePass second = session.EndPass();
    CHECK( second.Number == 2 );
    CHECK( second.Perfect == 20 );
    CHECK( second.Great == 10 );
    CHECK( second.Good == 10 );
    CHECK( second.Missed == 0 );
    CHECK( second.Accuracy() == doctest::Approx( 81.25 ) );
    CHECK( session.LastChange() == doctest::Approx( 31.25 ) );
    CHECK( session.BestAccuracy() == doctest::Approx( 81.25 ) );
    CHECK_FALSE( session.Done() );

    // Pass 3, slower and worse: the best stands, the change is negative, and the three asked for are done.
    CHECK( session.SetSpeed( 62 ) );
    CHECK( session.SpeedPercent() == 60 );
    CHECK_FALSE( session.SetSpeed( 60 ) );
    for( int i = 0; i < 40; ++i )
    {
        session.Count( i % 4 == 0 ? PracticeSession::Grade::Miss : PracticeSession::Grade::Perfect );
    }
    const PracticePass third = session.EndPass();
    CHECK( third.SpeedPercent == 60 );
    CHECK( third.Accuracy() == doctest::Approx( 75.0 ) );
    CHECK( session.BestAccuracy() == doctest::Approx( 81.25 ) );
    CHECK( session.LastAccuracy() == doctest::Approx( 75.0 ) );
    CHECK( session.LastChange() == doctest::Approx( -6.25 ) );
    REQUIRE( session.History().size() == 3 );
    CHECK( session.History()[0].Accuracy() == doctest::Approx( 50.0 ) );
    CHECK( session.Done() );

    // The best pass is known with its speed.
    REQUIRE( session.BestPass() != nullptr );
    CHECK( session.BestPass()->Number == 2 );
    CHECK( session.BestPass()->SpeedPercent == 70 );

    // A pass that judged nothing (a loop with no notes) doesn't count as a best or a last.
    session.EndPass();
    CHECK( session.History().size() == 4 );
    CHECK( session.LastAccuracy() == doctest::Approx( 75.0 ) );
    CHECK( session.LastChange() == doctest::Approx( -6.25 ) );
    CHECK( session.BestPass()->Number == 2 );

    // It is still a pass played: it counts toward the passes asked for.
    PracticeSession empty = Session( 100, 0, 0, 2 );
    CHECK( empty.BestPass() == nullptr );
    empty.EndPass();
    CHECK_FALSE( empty.Done() );
    empty.EndPass();
    CHECK( empty.Done() );
    CHECK( empty.BestPass() == nullptr );
    CHECK( empty.BestAccuracy() < 0.0 );

    // With no pass count asked for, the loop is never done.
    PracticeSession endless = Session( 70, 1, 2 );
    endless.EndPass();
    endless.EndPass();
    CHECK_FALSE( endless.Done() );
}


TEST_CASE( "Song practice: pitch keeping is part of the session" )
{
    PracticeSession session = Session( 80, 0, 0 );
    CHECK( session.KeepPitch() );
    CHECK( session.SetKeepPitch( false ) );
    CHECK_FALSE( session.KeepPitch() );
    CHECK_FALSE( session.SetKeepPitch( false ) );
}


TEST_CASE( "Song practice: the request waits for its track and no other" )
{
    PracticeSession::ClearRequest();
    CHECK_FALSE( PracticeSession::HasRequest() );
    CHECK( PracticeSession::RequestFor( 3, "DLC/Song A/song.ogg" ) == nullptr );

    PracticeRequest request;
    request.TrackIndex = 3;
    request.SpeedPercent = 72;
    request.FirstSection = 1;
    request.LastSection = 2;
    PracticeSession::Request( request );
    CHECK( PracticeSession::HasRequest() );
    CHECK( PracticeSession::RequestFor( 4, "DLC/Song B/song.ogg" ) == nullptr );
    CHECK( PracticeSession::RequestFor( -1, "" ) == nullptr );
    const PracticeRequest* pending = PracticeSession::RequestFor( 3, "DLC/Song A/song.ogg" );
    REQUIRE( pending != nullptr );
    CHECK( pending->SpeedPercent == 70 );
    CHECK( pending->FirstSection == 1 );
    CHECK( pending->LastSection == 2 );
    CHECK( pending->KeepPitch );
    // It stays for a retry of the same track.
    CHECK( PracticeSession::RequestFor( 3, "DLC/Song A/song.ogg" ) != nullptr );
    CHECK( PracticeSession::HasRequest() );

    // The library reloaded and index 3 is another song now: the request is dropped, not handed over.
    CHECK( PracticeSession::RequestFor( 3, "DLC/Song B/song.ogg" ) == nullptr );
    CHECK_FALSE( PracticeSession::HasRequest() );
    CHECK( PracticeSession::RequestFor( 3, "DLC/Song A/song.ogg" ) == nullptr );

    // A new request is tied to whichever track takes it first.
    PracticeSession::Request( request );
    CHECK( PracticeSession::RequestFor( 3, "DLC/Song B/song.ogg" ) != nullptr );
    PracticeSession::Request( request );
    CHECK( PracticeSession::RequestFor( 3, "DLC/Song A/song.ogg" ) != nullptr );

    // A request for a track with no library index (a lesson, the calibration) matches nothing.
    request.TrackIndex = -1;
    PracticeSession::Request( request );
    CHECK( PracticeSession::RequestFor( -1, "" ) == nullptr );

    PracticeSession::ClearRequest();
    CHECK_FALSE( PracticeSession::HasRequest() );
    CHECK( PracticeSession::RequestFor( 3, "DLC/Song A/song.ogg" ) == nullptr );
}


TEST_CASE( "Song practice: chart sections count only when two of them have notes" )
{
    const std::vector<PracticeBeat> grid = Grid( 40, 120.0 );
    const std::vector<double> notes = Notes( 5000.0, 75000.0, 500.0 );
    // One mark mid-song: "Start" and one section is nothing to choose between. Bars instead.
    const std::vector<PracticeSection> oneMark = PracticeSession::BuildSections( { { 30000.0, "verse" } }, grid, notes, 76000.0 );
    REQUIRE( oneMark.size() == 5 );
    CHECK( oneMark[0].Name == "Bars 3-10" );
    // A mark after the last note: the same.
    const std::vector<PracticeSection> lateMark = PracticeSession::BuildSections( { { 75500.0, "end" } }, grid, notes, 76000.0 );
    REQUIRE( lateMark.size() == 5 );
    CHECK( lateMark[0].Name == "Bars 3-10" );
    // Marks around a single stretch of drums: the same.
    const std::vector<PracticeSection> oneBusy = PracticeSession::BuildSections( { { 0.0, "intro" }, { 4000.0, "song" }, { 75800.0, "outro" } }, grid, notes, 76000.0 );
    REQUIRE( oneBusy.size() == 5 );
    CHECK( oneBusy[0].Name == "Bars 3-10" );
    // Two sections with notes are enough, whatever is empty around them.
    const std::vector<PracticeSection> two = PracticeSession::BuildSections( { { 0.0, "intro" }, { 4000.0, "verse" }, { 40000.0, "chorus" }, { 75800.0, "outro" } }, grid, notes, 76000.0 );
    REQUIRE( two.size() == 4 );
    CHECK( two[0].Notes == 0 );
    CHECK( two[1].Name == "Verse" );
    CHECK( two[1].Notes == 70 );
    CHECK( two[2].Notes == 70 );
    CHECK( two[3].Notes == 0 );
    // A mark before 0 starts at 0.
    const std::vector<PracticeSection> early = PracticeSession::BuildSections( { { -500.0, "verse" }, { 40000.0, "chorus" } }, grid, notes, 76000.0 );
    REQUIRE( early.size() == 2 );
    CHECK( early[0].StartMs == doctest::Approx( 0.0 ) );
    CHECK( early[0].Notes + early[1].Notes == static_cast<int>( notes.size() ) );
}


TEST_CASE( "Song practice: bar chunks from a grid that doesn't fit the notes" )
{
    const std::vector<double> notes = Notes( 5000.0, 75000.0, 500.0 );
    // The grid stops at 20 s: it carries on at its last bar's length, so the chunks stay even.
    const std::vector<PracticeSection> shortGrid = PracticeSession::BuildSections( {}, Grid( 10, 120.0 ), notes, 76000.0 );
    REQUIRE( shortGrid.size() == 5 );
    CHECK( shortGrid[0].Name == "Bars 3-10" );
    CHECK( shortGrid[1].EndMs - shortGrid[1].StartMs == doctest::Approx( 16000.0 ) );
    CHECK( shortGrid[4].Name == "Bars 35-38" );
    CHECK( shortGrid[4].EndMs == doctest::Approx( 76000.0 ) );

    // The grid starts after the first notes: the first chunk reaches back to take them.
    std::vector<PracticeBeat> late;
    for( const PracticeBeat& beat : Grid( 30, 120.0 ) )
    {
        late.push_back( { beat.TimeMs + 10000.0, beat.Measure } );
    }
    const std::vector<PracticeSection> lateGrid = PracticeSession::BuildSections( {}, late, notes, 76000.0 );
    REQUIRE( lateGrid.size() >= 2 );
    CHECK( lateGrid[0].StartMs == doctest::Approx( 5000.0 ) );
    CHECK( lateGrid[0].Name == "Bars 1-8" );
    int total = 0;
    for( size_t i = 0; i < lateGrid.size(); ++i )
    {
        total += lateGrid[i].Notes;
        if( i > 0 )
        {
            CHECK( lateGrid[i].StartMs == lateGrid[i - 1].EndMs );
        }
    }
    CHECK( total == static_cast<int>( notes.size() ) );

    // A grid and no notes: chunks of the stretch asked for, none with notes.
    const std::vector<PracticeSection> noNotes = PracticeSession::BuildSections( {}, Grid( 40, 120.0 ), {}, 40000.0 );
    REQUIRE( noNotes.size() == 3 );
    CHECK( noNotes[0].Name == "Bars 1-8" );
    CHECK( noNotes[0].Notes == 0 );
    CHECK( noNotes[2].EndMs == doctest::Approx( 40000.0 ) );
}


TEST_CASE( "Song practice: a session with nothing to loop" )
{
    PracticeRequest request;
    request.SpeedPercent = 70;
    request.FirstSection = 0;
    request.LastSection = 3;
    PracticeSession session;
    session.Begin( {}, {}, {}, request );
    CHECK( session.IsActive() );
    CHECK_FALSE( session.IsLooping() );
    CHECK_FALSE( session.SetLoop( 2, 5 ) );
    CHECK( session.FirstSection() == -1 );
    CHECK( session.SpanStartMs() == doctest::Approx( 0.0 ) );
    CHECK( session.SpanEndMs() == doctest::Approx( 0.0 ) );
    CHECK( session.RestartMs() == doctest::Approx( 0.0 ) );
    CHECK( session.InSpan( 123.0 ) );
    CHECK_FALSE( session.ShouldWrap( 1e9, kGoodMs ) );
    CHECK( session.SpanNotes().first == session.SpanNotes().second );
}
