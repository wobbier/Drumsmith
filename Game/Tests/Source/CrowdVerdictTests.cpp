#include <doctest/doctest.h>
#include "CoreGame/CrowdMeter.h"
#include "CoreGame/GigSession.h"
#include "CoreGame/Progression.h"
#include "Config/PlayerProfile.h"
#include <vector>

// The decisions NoteHighwayCore makes about a campaign song without the engine in them (DRU-98):
// where the crowd meter runs, the HUD's danger state, the results' verdict, what a run cut short
// reports, and what a failed run leaves in a gig session.

namespace
{
    // A story set by hand: inSongs songs, a pass mark of 60.
    ProgressionStorySet MakeSet( int inSongs, bool inOneSitting = false, bool inContinuous = false )
    {
        ProgressionStorySet set;
        set.Id = "verdict-set";
        set.Name = "Verdict Set";
        set.PassAccuracy = 60.0;
        set.OneSitting = inOneSitting;
        set.Continuous = inContinuous;
        set.Songs.resize( static_cast<size_t>( inSongs ) );
        return set;
    }


    // A recorded story song in a plain run.
    CrowdMeterRun StoryRun()
    {
        CrowdMeterRun run;
        run.StorySong = true;
        return run;
    }


    // A note every 250 ms for inSeconds, from 1 s.
    std::vector<double> Quarters( double inSeconds )
    {
        std::vector<double> chart;
        for( double time = 1000.0; time < 1000.0 + inSeconds * 1000.0; time += 250.0 )
        {
            chart.push_back( time );
        }
        return chart;
    }
}


TEST_CASE( "CrowdVerdict: the meter runs for a recorded story song and for nothing else" )
{
    CHECK( CrowdMeter::RunsIn( StoryRun() ) );

    // Free play, a side gig and a library song have no story set behind them.
    CHECK_FALSE( CrowdMeter::RunsIn( CrowdMeterRun() ) );

    CrowdMeterRun run = StoryRun();
    run.NoStakes = true;    // song practice
    CHECK_FALSE( CrowdMeter::RunsIn( run ) );

    run = StoryRun();
    run.Lesson = true;
    CHECK_FALSE( CrowdMeter::RunsIn( run ) );

    run = StoryRun();
    run.Calibration = true;
    CHECK_FALSE( CrowdMeter::RunsIn( run ) );

    run = StoryRun();
    run.NoFail = true;
    CHECK_FALSE( CrowdMeter::RunsIn( run ) );

    run = StoryRun();
    run.SkippedAhead = true;
    CHECK_FALSE( CrowdMeter::RunsIn( run ) );

    // (Autoplay is not asked about: its runs are recorded, so it is a run like any other.)
    run = StoryRun();
    run.StorySong = false;
    CHECK_FALSE( CrowdMeter::RunsIn( run ) );
}


TEST_CASE( "CrowdVerdict: the HUD's danger state holds until the meter is clear of the mark" )
{
    // No grace, so misses drain from the first note; a second of music per note. (Sixteenths and
    // thirty-seconds of the meter, so the sums are exact.)
    CrowdMeterTuning tuning;
    tuning.Start = 0.5;
    tuning.Danger = 0.25;
    tuning.Miss = 0.0625;
    tuning.Perfect = 0.03125;
    tuning.GraceSeconds = 0.0;
    std::vector<double> chart;
    for( int note = 0; note < 60; ++note )
    {
        chart.push_back( 1000.0 * ( note + 1 ) );
    }
    CrowdMeter meter;
    meter.Begin( tuning, chart );
    bool shown = false;
    CHECK_FALSE( ( shown = meter.ShowsDanger( shown ) ) );

    // Four misses: 0.25, the mark itself. Danger is at or under it.
    size_t next = 0;
    for( int miss = 0; miss < 3; ++miss )
    {
        REQUIRE( meter.Judge( chart[next++], CrowdMeter::Judgement::Miss ) );
        CHECK_FALSE( ( shown = meter.ShowsDanger( shown ) ) );
    }
    REQUIRE( meter.Judge( chart[next++], CrowdMeter::Judgement::Miss ) );
    CHECK( meter.Value() == doctest::Approx( 0.25 ) );
    CHECK( ( shown = meter.ShowsDanger( shown ) ) );

    // A hit lifts it over the mark (0.28): the bare comparison lets go, the HUD doesn't, being
    // inside the release band (0.25 + 0.06).
    REQUIRE( meter.Judge( chart[next++], CrowdMeter::Judgement::Perfect ) );
    CHECK( meter.Value() == doctest::Approx( 0.28125 ) );
    CHECK_FALSE( meter.InDanger() );
    CHECK( ( shown = meter.ShowsDanger( shown ) ) );
    // A HUD that wasn't showing danger wouldn't start at that value.
    CHECK_FALSE( meter.ShowsDanger( false ) );
    // Another (0.31): clear of it.
    REQUIRE( meter.Judge( chart[next++], CrowdMeter::Judgement::Perfect ) );
    CHECK( meter.Value() == doctest::Approx( 0.3125 ) );
    CHECK_FALSE( ( shown = meter.ShowsDanger( shown ) ) );
    // Back to the mark: on again at once.
    REQUIRE( meter.Judge( chart[next++], CrowdMeter::Judgement::Miss ) );
    CHECK( ( shown = meter.ShowsDanger( shown ) ) );

    // Emptied: failed is its own state, not danger.
    while( !meter.Failed() && next < chart.size() )
    {
        meter.Judge( chart[next++], CrowdMeter::Judgement::Miss );
    }
    REQUIRE( meter.Failed() );
    CHECK_FALSE( meter.ShowsDanger( true ) );
}


TEST_CASE( "CrowdVerdict: the grace covers the opening and ends with it" )
{
    CrowdMeterTuning tuning;
    tuning.GraceSeconds = 9.0;
    CrowdMeter meter;
    // An empty chart has no grace to show.
    meter.Begin( tuning, {} );
    CHECK_FALSE( meter.InGrace( 0.0 ) );

    meter.Begin( tuning, Quarters( 60.0 ) );
    CHECK( meter.GraceEndMs() == doctest::Approx( 10000.0 ) );
    // Before the first note (the lead-in, the count-in) the meter can't drain either.
    CHECK( meter.InGrace( -2000.0 ) );
    CHECK( meter.InGrace( 1000.0 ) );
    CHECK( meter.InGrace( 9999.0 ) );
    CHECK_FALSE( meter.InGrace( 10000.0 ) );
    CHECK_FALSE( meter.InGrace( 30000.0 ) );

    // No grace in the tuning: none shown.
    tuning.GraceSeconds = 0.0;
    meter.Begin( tuning, Quarters( 60.0 ) );
    CHECK_FALSE( meter.InGrace( 1000.0 ) );
    CHECK( meter.InGrace( 999.0 ) );
}


TEST_CASE( "CrowdVerdict: BEATEN, NOT ENOUGH and FAILED follow the one rule for beating a song" )
{
    const ProgressionStorySet set = MakeSet( 3 );
    GigSongRun run;

    run.Accuracy = 60.0;
    CHECK( GigSession::Verdict( run, set ) == GigVerdict::Beaten );
    run.Accuracy = 100.0;
    CHECK( GigSession::Verdict( run, set ) == GigVerdict::Beaten );
    run.Accuracy = 59.9;
    CHECK( GigSession::Verdict( run, set ) == GigVerdict::NotEnough );
    run.Accuracy = 0.0;
    CHECK( GigSession::Verdict( run, set ) == GigVerdict::NotEnough );

    // The meter emptying is a fail whatever the accuracy says.
    run.MeterFailed = true;
    run.Accuracy = 100.0;
    CHECK( GigSession::Verdict( run, set ) == GigVerdict::Failed );
    run.Accuracy = 10.0;
    CHECK( GigSession::Verdict( run, set ) == GigVerdict::Failed );

    // Beaten is the verdict exactly when SongBeaten says so.
    for( double accuracy : { 0.0, 30.0, 59.99, 60.0, 60.01, 85.0, 100.0 } )
    {
        for( bool failed : { false, true } )
        {
            CAPTURE( accuracy );
            CAPTURE( failed );
            const GigSongRun each{ accuracy, failed };
            CHECK( ( GigSession::Verdict( each, set ) == GigVerdict::Beaten ) == GigSession::SongBeaten( each, set ) );
        }
    }
}


TEST_CASE( "CrowdVerdict: a run cut short reports its accuracy over the whole chart" )
{
    // A full run: the same number Accuracy gives (perfect whole, great 3/4, good half).
    CHECK( GigSession::ChartAccuracy( 100, 0, 0, 100 ) == doctest::Approx( 100.0 ) );
    CHECK( GigSession::ChartAccuracy( 40, 40, 20, 100 ) == doctest::Approx( 80.0 ) );
    CHECK( GigSession::ChartAccuracy( 0, 0, 0, 100 ) == doctest::Approx( 0.0 ) );

    // Died 30 notes into 100, all of them Perfect: 30%, not 100%.
    CHECK( GigSession::ChartAccuracy( 30, 0, 0, 100 ) == doctest::Approx( 30.0 ) );
    // 20 hit of the 30 reached (10 perfect, 6 great, 4 good), 70 never reached.
    CHECK( GigSession::ChartAccuracy( 10, 6, 4, 100 ) == doctest::Approx( 16.5 ) );

    // Never over 100, never a division by nothing, never negative.
    CHECK( GigSession::ChartAccuracy( 50, 0, 0, 10 ) == doctest::Approx( 100.0 ) );
    CHECK( GigSession::ChartAccuracy( 0, 0, 0, 0 ) == doctest::Approx( 0.0 ) );
    CHECK( GigSession::ChartAccuracy( 5, 0, 0, 0 ) == doctest::Approx( 100.0 ) );
    CHECK( GigSession::ChartAccuracy( -3, -1, -1, 10 ) == doctest::Approx( 0.0 ) );
}


TEST_CASE( "CrowdVerdict: a song the meter failed is played, may raise the best, and is never beaten" )
{
    const ProgressionStorySet set = MakeSet( 3 );
    PlayerProfile profile( "" );
    GigSession session;
    REQUIRE( session.BeginStory( set, { 4, 5, 6 }, profile ) );
    REQUIRE( session.CurrentTrack() == 4 );
    CHECK_FALSE( session.CanGoOn() );

    // An all-miss run on the set's meter: it empties.
    CrowdMeter meter;
    const std::vector<double> chart = Quarters( 120.0 );
    meter.Begin( set.Meter, chart );
    int reached = 0;
    for( double time : chart )
    {
        if( !meter.Judge( time, CrowdMeter::Judgement::Miss ) )
        {
            break;
        }
        ++reached;
    }
    REQUIRE( meter.Failed() );
    CHECK( reached < static_cast<int>( chart.size() ) );

    // What the highway records for it: the whole chart's accuracy, and that the meter failed.
    GigSongRun failed;
    failed.Accuracy = GigSession::ChartAccuracy( 0, 0, 0, static_cast<int>( chart.size() ) );
    failed.MeterFailed = meter.Failed();
    CHECK( GigSession::Verdict( failed, set ) == GigVerdict::Failed );
    CHECK_FALSE( session.RecordSong( 4, failed ) );
    session.Bank( profile );
    CHECK_FALSE( session.RunBeaten() );
    CHECK_FALSE( session.CurrentBeaten() );
    CHECK_FALSE( session.CanGoOn() );
    CHECK( session.NextTrack() == -1 );
    CHECK_FALSE( session.SittingOver() );   // not a one-sitting set: only this run is lost
    CHECK( profile.Story["verdict-set"].Banked[0] == doctest::Approx( 0.0 ) );
    CHECK_FALSE( profile.Story["verdict-set"].IsBeaten( 0 ) );

    // A failed run that had played well so far still isn't a beat, even over the pass mark:
    // the best accuracy goes up, the song stays unbeaten and the next stays shut.
    GigSongRun strong;
    strong.Accuracy = 72.0;
    strong.MeterFailed = true;
    CHECK_FALSE( session.RecordSong( 4, strong ) );
    session.Bank( profile );
    CHECK( profile.Story["verdict-set"].Banked[0] == doctest::Approx( 72.0 ) );
    CHECK_FALSE( profile.Story["verdict-set"].IsBeaten( 0 ) );
    CHECK_FALSE( session.CanGoOn() );
    CHECK_FALSE( session.SongOpen( 1 ) );

    // The next launch of the set is the same song.
    session.End();
    REQUIRE( session.BeginStory( set, { 4, 5, 6 }, profile ) );
    CHECK( session.SongIndex() == 0 );

    // Surviving under the mark: NOT ENOUGH, and still shut.
    GigSongRun low;
    low.Accuracy = 50.0;
    CHECK( GigSession::Verdict( low, set ) == GigVerdict::NotEnough );
    CHECK_FALSE( session.RecordSong( 4, low ) );
    CHECK_FALSE( session.CanGoOn() );

    // Surviving at the mark beats it and opens the next.
    GigSongRun good;
    good.Accuracy = 60.0;
    CHECK( GigSession::Verdict( good, set ) == GigVerdict::Beaten );
    CHECK_FALSE( session.RecordSong( 4, good ) );
    session.Bank( profile );
    CHECK( session.RunBeaten() );
    CHECK( session.CanGoOn() );
    CHECK( session.NextTrack() == 5 );
    CHECK( profile.Story["verdict-set"].IsBeaten( 0 ) );
    // A later failed run of a beaten song takes nothing back.
    CHECK_FALSE( session.RecordSong( 4, failed ) );
    session.Bank( profile );
    CHECK( profile.Story["verdict-set"].IsBeaten( 0 ) );
    CHECK( session.CanGoOn() );
}


TEST_CASE( "CrowdVerdict: a fail ends a one-sitting run, and Restart starts the run again" )
{
    const ProgressionStorySet set = MakeSet( 3, true );
    PlayerProfile profile( "" );
    GigSession session;
    // Outside a story set there is nothing to start over.
    CHECK_FALSE( session.RetryStartsOver() );
    CHECK_FALSE( session.StartOver( profile ) );

    REQUIRE( session.BeginStory( set, { 4, 5, 6 }, profile ) );
    CHECK( session.RetryStartsOver() );
    // The first song beaten, on to the second.
    CHECK_FALSE( session.RecordSong( 4, GigSongRun{ 90.0, false } ) );
    REQUIRE( session.CanGoOn() );
    CHECK_FALSE( session.SittingOver() );

    // The meter fails a song: the sitting is over, whatever was beaten before it and however
    // well the run was going.
    CHECK_FALSE( session.RecordSong( 4, GigSongRun{ 95.0, true } ) );
    CHECK( session.SittingOver() );
    CHECK_FALSE( session.CanGoOn() );
    CHECK_FALSE( session.Passed() );
    CHECK( session.NextTrack() == -1 );
    // Nothing of a one-sitting run is kept until it passes.
    session.Bank( profile );
    CHECK( profile.FindStory( "verdict-set" ) == nullptr );

    // Start the run again: the first song, nothing counted, the sitting alive.
    REQUIRE( session.StartOver( profile ) );
    CHECK( session.IsStory() );
    CHECK( session.IsOneSitting() );
    CHECK( session.SongIndex() == 0 );
    CHECK( session.CurrentTrack() == 4 );
    CHECK_FALSE( session.SittingOver() );
    CHECK_FALSE( session.CurrentBeaten() );
    CHECK_FALSE( session.RunBeaten() );
    CHECK( session.StorySet() != nullptr );
    CHECK( session.StorySet()->Id == "verdict-set" );
    CHECK( session.RetryStartsOver() );

    // A debug session (the locks off) keeps the plain retry of one song, through a start over too.
    REQUIRE( session.JumpTo( 2, true ) );
    CHECK_FALSE( session.RetryStartsOver() );
    REQUIRE( session.StartOver( profile ) );
    CHECK_FALSE( session.RetryStartsOver() );
    CHECK( session.SongOpen( 2 ) );
    session.End();

    // An ordinary set retries its song: nothing starts over.
    const ProgressionStorySet plain = MakeSet( 3 );
    REQUIRE( session.BeginStory( plain, { 4, 5, 6 }, profile ) );
    CHECK_FALSE( session.RetryStartsOver() );
    // Starting it over all the same goes back to the profile's next song.
    CHECK_FALSE( session.RecordSong( 4, GigSongRun{ 80.0, false } ) );
    session.Bank( profile );
    REQUIRE( session.StartOver( profile ) );
    CHECK( session.SongIndex() == 1 );
    CHECK( session.CurrentTrack() == 5 );
    session.End();
}


TEST_CASE( "CrowdVerdict: a continuous show stops at a song the meter failed" )
{
    const ProgressionStorySet set = MakeSet( 3, false, true );
    PlayerProfile profile( "" );
    GigSession session;
    REQUIRE( session.BeginStory( set, { 4, 5, 6 }, profile ) );
    // Before any run is recorded the show can hand off (an unrecorded run changes nothing).
    CHECK( session.NextTrack() == 5 );
    CHECK_FALSE( session.RecordSong( 4, GigSongRun{ 88.0, true } ) );
    CHECK( session.NextTrack() == -1 );
    CHECK( session.Advance() == -1 );
    CHECK( session.SongIndex() == 0 );
    // Beaten on the next go: the show goes on.
    CHECK_FALSE( session.RecordSong( 4, GigSongRun{ 88.0, false } ) );
    CHECK( session.NextTrack() == 5 );
    CHECK( session.Advance() == 5 );
    CHECK( session.SongIndex() == 1 );
    session.End();
}
