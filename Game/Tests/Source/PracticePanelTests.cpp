#include <doctest/doctest.h>
#include "CoreGame/PracticeSession.h"

#include <utility>
#include <vector>

// The practice UI's pure pieces (DRU-100): the section preselected after a campaign run that wasn't
// beaten (PracticeSession::FocusSection), the panel's section picks (PickSection), and the pending
// request the panel edits (CurrentRequest, AmendRequest).

namespace
{
    using Grade = PracticeSession::Grade;
    using Judged = std::vector<std::pair<double, Grade>>;


    // Four back-to-back sections of 10 s each.
    std::vector<PracticeSection> FourSections()
    {
        return { { "Intro", 0.0, 10000.0, 0 }, { "Verse 1", 10000.0, 20000.0, 0 }, { "Chorus 1", 20000.0, 30000.0, 0 }, { "Outro", 30000.0, 40000.0, 0 } };
    }


    // inCount notes evenly over [inFromMs, inFromMs + 10 s), the first inMisses of them missed and
    // the rest Perfect.
    void AddNotes( Judged& ioJudged, double inFromMs, int inCount, int inMisses )
    {
        for( int i = 0; i < inCount; ++i )
        {
            ioJudged.emplace_back( inFromMs + 10000.0 * i / inCount, i < inMisses ? Grade::Miss : Grade::Perfect );
        }
    }
}


TEST_CASE( "PracticeFocus: the section where the crowd meter emptied comes first" )
{
    Judged judged;
    AddNotes( judged, 0.0, 20, 0 );
    AddNotes( judged, 10000.0, 20, 15 );     // the worst
    AddNotes( judged, 20000.0, 20, 5 );
    // It emptied early in the chorus, after the verse went badly: the chorus is still the pick.
    const PracticeFocus focus = PracticeSession::FocusSection( FourSections(), judged, 21500.0 );
    CHECK( focus.Section == 2 );
    CHECK( focus.WhereFailed );
    CHECK( focus.Accuracy == doctest::Approx( 75.0 ) );
}


TEST_CASE( "PracticeFocus: a fail time on a section's start, or past the end, belongs to a section" )
{
    Judged judged;
    AddNotes( judged, 0.0, 10, 0 );
    CHECK( PracticeSession::FocusSection( FourSections(), judged, 10000.0 ).Section == 1 );
    CHECK( PracticeSession::FocusSection( FourSections(), judged, 0.0 ).Section == 0 );
    CHECK( PracticeSession::FocusSection( FourSections(), judged, 99999.0 ).Section == 3 );
    // A section the run never reached has no accuracy.
    CHECK( PracticeSession::FocusSection( FourSections(), judged, 35000.0 ).Accuracy < 0.0 );
}


TEST_CASE( "PracticeFocus: with no fail, the worst accuracy; ties go to the earlier section" )
{
    Judged judged;
    AddNotes( judged, 0.0, 20, 2 );
    AddNotes( judged, 10000.0, 20, 10 );
    AddNotes( judged, 20000.0, 20, 10 );
    AddNotes( judged, 30000.0, 20, 4 );
    const PracticeFocus focus = PracticeSession::FocusSection( FourSections(), judged, -1.0 );
    CHECK( focus.Section == 1 );
    CHECK_FALSE( focus.WhereFailed );
    CHECK( focus.Accuracy == doctest::Approx( 50.0 ) );
}


TEST_CASE( "PracticeFocus: a section with too few notes can't be the worst unless nothing has enough" )
{
    Judged judged;
    AddNotes( judged, 0.0, 20, 6 );       // 70%
    AddNotes( judged, 10000.0, 3, 3 );    // 0%, but three notes
    AddNotes( judged, 20000.0, 20, 2 );
    CHECK( PracticeSession::FocusSection( FourSections(), judged, -1.0 ).Section == 0 );

    Judged sparse;
    AddNotes( sparse, 0.0, 2, 0 );
    AddNotes( sparse, 20000.0, 3, 2 );
    CHECK( PracticeSession::kFocusMinNotes > 3 );
    CHECK( PracticeSession::FocusSection( FourSections(), sparse, -1.0 ).Section == 2 );
}


TEST_CASE( "PracticeFocus: nothing to point at" )
{
    CHECK( PracticeSession::FocusSection( {}, Judged{ { 100.0, Grade::Miss } }, 100.0 ).Section == -1 );
    CHECK( PracticeSession::FocusSection( FourSections(), {}, -1.0 ).Section == -1 );
}


TEST_CASE( "PracticeFocus: grades weigh as the highway's accuracy" )
{
    Judged judged = { { 1000.0, Grade::Perfect }, { 2000.0, Grade::Great }, { 3000.0, Grade::Good }, { 4000.0, Grade::Miss } };
    for( int i = 0; i < 4; ++i )
    {
        judged.emplace_back( 5000.0 + i, Grade::Perfect );
    }
    // 5 + 0.75 + 0.5 + 0 over 8.
    CHECK( PracticeSession::FocusSection( FourSections(), judged, -1.0 ).Accuracy == doctest::Approx( 6.25 * 100.0 / 8.0 ) );
}


TEST_CASE( "PickSection: building a loop from the list" )
{
    using Loop = std::pair<int, int>;
    // Nothing looped: the section alone.
    CHECK( PracticeSession::PickSection( -1, -1, 2 ) == Loop( 2, 2 ) );
    // Outside the loop: it stretches to it, either way.
    CHECK( PracticeSession::PickSection( 2, 2, 4 ) == Loop( 2, 4 ) );
    CHECK( PracticeSession::PickSection( 2, 4, 0 ) == Loop( 0, 4 ) );
    // An end of the loop: given up.
    CHECK( PracticeSession::PickSection( 2, 4, 2 ) == Loop( 3, 4 ) );
    CHECK( PracticeSession::PickSection( 2, 4, 4 ) == Loop( 2, 3 ) );
    // The only one: no loop.
    CHECK( PracticeSession::PickSection( 3, 3, 3 ) == Loop( -1, -1 ) );
    // Inside: a new loop of that one.
    CHECK( PracticeSession::PickSection( 1, 5, 3 ) == Loop( 3, 3 ) );
    // Nothing picked: unchanged. An open end is the first section; a reversed loop is put right.
    CHECK( PracticeSession::PickSection( 1, 5, -1 ) == Loop( 1, 5 ) );
    CHECK( PracticeSession::PickSection( 2, -1, 4 ) == Loop( 2, 4 ) );
    CHECK( PracticeSession::PickSection( 5, 1, 0 ) == Loop( 0, 5 ) );
}


TEST_CASE( "Practice request: the panel's fields, read and amended without losing the track" )
{
    PracticeSession::ClearRequest();
    CHECK( PracticeSession::CurrentRequest() == nullptr );
    PracticeRequest request;
    request.TrackIndex = 7;
    request.Setup = true;
    request.ReturnToHideout = true;
    request.FirstSection = request.LastSection = 2;
    request.Reason = "Chorus 1 is where the crowd walked out.";
    PracticeSession::Request( request );
    REQUIRE( PracticeSession::CurrentRequest() != nullptr );
    CHECK( PracticeSession::CurrentRequest()->Setup );
    CHECK( PracticeSession::CurrentRequest()->ReturnToHideout );
    CHECK( PracticeSession::CurrentRequest()->Reason == request.Reason );
    // Taken for its track, then amended (the panel's START clears Setup): still tied to it.
    REQUIRE( PracticeSession::RequestFor( 7, "DLC/Song A" ) != nullptr );
    PracticeRequest started = *PracticeSession::CurrentRequest();
    started.Setup = false;
    started.SpeedPercent = 73;
    CHECK( PracticeSession::AmendRequest( started ) );
    const PracticeRequest* again = PracticeSession::RequestFor( 7, "DLC/Song A" );
    REQUIRE( again != nullptr );
    CHECK_FALSE( again->Setup );
    CHECK( again->SpeedPercent == 75 );
    CHECK( again->ReturnToHideout );
    // Still tied: another song at that index drops it.
    CHECK( PracticeSession::RequestFor( 7, "DLC/Song B" ) == nullptr );
    CHECK_FALSE( PracticeSession::HasRequest() );
    // Nothing to amend, or another track's: refused.
    CHECK_FALSE( PracticeSession::AmendRequest( started ) );
    PracticeSession::Request( request );
    started.TrackIndex = 8;
    CHECK_FALSE( PracticeSession::AmendRequest( started ) );
    CHECK( PracticeSession::CurrentRequest()->TrackIndex == 7 );
    PracticeSession::ClearRequest();
}
