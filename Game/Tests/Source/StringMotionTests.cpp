#include <doctest/doctest.h>
#undef INFO // CLog defines INFO when TrackList is included.
#include "Venue/Band.h"
#include "Venue/StringMotion.h"
#include "Venue/VenueKit.h"
#include "Venue/VenuePlan.h"
#include "Venue/VenueTiming.h"
#include <cmath>

namespace
{
    struct Part
    {
        std::vector<TimedCueData> States{ { 0.f, "intense" } };
        std::vector<float> Drums;
        std::vector<float> Strums;
        std::vector<BeatData> Beats;
        std::vector<VenueData::SpanData> Singing;
        float Bpm = 120.f;
        bool Bass = false;
        bool Generated = false;

        StringMotion::Cue At( float t, float crowd = 0.6f ) const
        {
            double beat;
            int bar;
            VenueTiming::BeatAt( Beats, Bpm, t, beat, bar );
            return StringMotion::Sample( { States, Drums, Strums, Beats, Singing, Bpm, 60.f, Bass, Generated }, t, beat, crowd );
        }
    };

    Performer::Pose PoseAt( const StringMotion::Cue& cue )
    {
        Performer::Pose pose;
        StringMotion::Perform( pose, cue );
        return pose;
    }
}


TEST_CASE( "Strings: drum-only charts follow local drum density through rests" )
{
    Part part;
    part.States = { { 0.f, "play" } };
    part.Generated = true;
    for( int i = 0; i < 100; ++i )
    {
        part.Drums.push_back( 6.f + 0.1f * i );
        part.Strums.push_back( 0.25f * i );
    }
    const float rest = part.At( 3.f, 1.2f ).Power;
    const float build = part.At( 6.f ).Power;
    const float riff = part.At( 9.f, 0.f ).Power;
    CHECK( rest < 0.3f );
    CHECK( rest < build );
    CHECK( build < riff );
    CHECK( riff > 0.85f );
    CHECK( part.At( 20.f ).Power < 0.2f );
    part.Strums.clear();
    CHECK( part.At( 9.f, 0.f ).Power == doctest::Approx( riff ) );
}


TEST_CASE( "Strings: charted attacks and intensity respect quiet cues, including idle_intense" )
{
    Part part;
    part.States = { { 0.f, "idle_intense" }, { 4.f, "mellow" }, { 8.f, "play" }, { 12.f, "intense" } };
    for( int i = 0; i < 100; ++i ) part.Strums.push_back( 0.125f * i );
    CHECK( part.At( 2.06f ).Idle );
    CHECK( part.At( 2.06f ).Attack == 0.f );
    CHECK( part.At( 5.f, 1.2f ).Power < 0.35f );
    CHECK( part.At( 10.f ).Power > 0.8f );
    CHECK( part.At( 10.06f ).Attack > 0.9f );
    CHECK( part.At( 15.f ).Power < 0.35f );
    CHECK( part.At( 25.f ).Stride == 0.f );
    part.Strums.push_back( 15.f );
    part.Strums.push_back( 15.125f );
    CHECK( part.At( 15.f ).Power > 0.8f );
    CHECK( std::abs( part.At( 7.999f ).Power - part.At( 8.001f ).Power ) < 0.01f );
}


TEST_CASE( "Strings: solo markers preserve rests, the following state and explicit solo direction" )
{
    Part part;
    part.States = { { 0.f, "play" }, { 5.f, "intense" }, { 10.f, "idle" }, { 12.f, "mellow" } };
    const std::vector<VenueData::SpanData> markers{ { 2.f, 8.f }, { 9.f, 13.f } };
    StringMotion::PrepareStates( part.States, &markers );
    CHECK( part.At( 5.f ).Walk == 1.f );
    CHECK( part.At( 8.5f ).Solo == 0.f );
    CHECK( part.At( 8.5f ).Power > 0.8f );
    CHECK( part.At( 9.5f ).Solo == 1.f );
    CHECK( part.At( 9.5f ).Walk == 0.f );
    CHECK( part.At( 11.f ).Idle );
    CHECK( part.At( 14.f ).Power < 0.35f );
    const std::vector<VenueData::SpanData> extra{ { 14.f, 21.f } };
    StringMotion::PrepareStates( part.States, &extra );
    CHECK( part.At( 16.f ).Solo == 0.f );
}


TEST_CASE( "Strings: the band uses section fallbacks and puts marked solos on the right player" )
{
    // An empty kit skips the renderer. Build still prepares the band's timelines.
    Band band;
    VenueKit kit;
    VenueData venue;
    venue.m_guitarStrums = { 0.f, 35.f };
    venue.m_bassStrums = { 2.f, 32.f };
    venue.m_sections = { { 0.f, "Intro" }, { 5.f, "Chorus" }, { 10.f, "Gtr Solo A" },
        { 14.f, "Gtr Solo B" }, { 18.f, "Bass Solo" }, { 24.f, "Drum Solo" }, { 30.f, "Outro" } };
    band.Build( kit, nullptr, VenuePlan(), venue, {}, {}, 120.f );
    CHECK( band.StateOf( VenueData::Guitar, 1. ) == "mellow" );
    CHECK( band.StateOf( VenueData::Bass, 6. ) == "intense" );
    CHECK( band.StateOf( VenueData::Guitar, 14. ) == "play_solo" );
    CHECK( band.StateOf( VenueData::Bass, 19. ) == "play_solo" );
    CHECK( band.StateOf( VenueData::Guitar, 19. ) == "play" );
    CHECK( band.StateOf( VenueData::Guitar, 25. ) == "play" );
    venue.m_guitarSolos = { { 11.f, 15.f }, { 31.f, 34.f } };
    band.Build( kit, nullptr, VenuePlan(), venue, {}, {}, 120.f );
    CHECK( band.StateOf( VenueData::Guitar, 10.5 ) == "play" );
    CHECK( band.StateOf( VenueData::Guitar, 12. ) == "play_solo" );
    CHECK( band.StateOf( VenueData::Guitar, 16. ) == "play" );
    CHECK( band.StateOf( VenueData::Guitar, 33. ) == "play_solo" );
    CHECK( band.StateOf( VenueData::Guitar, 37. ) == "idle" );
}


TEST_CASE( "Strings: a backing line without a mic leaves the roof and cab players moving" )
{
    // The first chorus has nearly eight beats of backing vocals, with
    // neither a stand on the roof nor one beside the passenger seat.
    Band band;
    VenueKit kit;
    VenuePlan plan;
    plan.Members[VenueData::Guitar].PowerStance = true;
    plan.Members[VenueData::Guitar].Gear = false;
    plan.Members[VenueData::Bass].SeatHeight = 0.56f;
    VenueData venue;
    for( int member : { VenueData::Guitar, VenueData::Bass } )
        venue.m_singalong.push_back( { 68.243f, 70.754f, member } );
    band.Build( kit, nullptr, plan, venue, {}, {}, 179.f );
    for( int member : { VenueData::Guitar, VenueData::Bass } )
    {
        StringMotion::Cue cue;
        cue.Power = 1.f;
        cue.Bass = member == VenueData::Bass;
        cue.PowerStance = plan.Members[member].PowerStance;
        cue.Planted = true;
        cue.AtMic = band.AtSingalong( member, 69. );
        CHECK( cue.AtMic == 0.f );
        Performer::Pose down, up;
        down.Seated = up.Seated = cue.Bass;
        cue.Beat = 2.18;
        StringMotion::Perform( down, cue );
        cue.Beat += 0.5;
        StringMotion::Perform( up, cue );
        CHECK( down.Nod - up.Nod > 20.f );
        CHECK( glm::length( up.Offset ) == 0.f );
        CHECK( glm::length( down.Offset ) == 0.f );
    }
}


TEST_CASE( "Strings: guitar rejoins the band when a solo releases on the coda" )
{
    Band band;
    VenueKit kit;
    VenueData venue;
    auto& guitar = venue.m_bandStates[VenueData::Guitar];
    guitar = { { 208.73f, "play_solo" }, { 279.69f, "mellow" } };
    venue.m_guitarSolos = { { 208.89f, 262.44f } };
    venue.m_songEvents = { { 262.44f, "coda" }, { 284.94f, "music_end" } };
    band.Build( kit, nullptr, VenuePlan(), venue, {}, {}, 179.f );
    CHECK( band.StateOf( VenueData::Guitar, 262.43 ) == "play_solo" );
    CHECK( band.StateOf( VenueData::Guitar, 262.45 ) == "intense" );
    CHECK( band.StateOf( VenueData::Guitar, 280. ) == "mellow" );
    guitar.insert( guitar.begin() + 1, { 262.44f, "idle" } );
    band.Build( kit, nullptr, VenuePlan(), venue, {}, {}, 179.f );
    CHECK( band.StateOf( VenueData::Guitar, 262.45 ) == "idle" );
}


TEST_CASE( "Strings: the walk around the mic alternates planted boots and retraces its steps" )
{
    Part part;
    part.States = { { 0.f, "play_solo" }, { 6.f, "play_solo" }, { 12.f, "play" } };
    StringMotion::PrepareStates( part.States, nullptr );
    CHECK( part.At( 6.f ).Walk == 1.f );
    for( int i = 0; i <= 40; ++i )
    {
        const float t = 1.45f * i / 40.f;
        const auto out = PoseAt( part.At( t ) );
        const auto back = PoseAt( part.At( 12.f - t ) );
        CAPTURE( t );
        CHECK( std::min( out.Legs[0].Target.y, out.Legs[1].Target.y ) == doctest::Approx( 0.f ) );
        for( int side : { 0, 1 } )
            CHECK( glm::distance( out.Legs[side].Target, back.Legs[side].Target ) < 0.001f );
    }
    CHECK( PoseAt( part.At( 1.45f ) ).Offset.z > 1.f );
    CHECK( glm::length( PoseAt( part.At( 12.f ) ).Offset ) == 0.f );
}


TEST_CASE( "Strings: shared accents have distinct silhouettes and stay grounded between steps" )
{
    Part part;
    for( int i = 0; i < 200; ++i ) part.Strums.push_back( i * 0.125f );
    Performer::Pose guitar, bass;
    const float high = StringMotion::Perform( guitar, part.At( 17.f ) );
    part.Bass = true;
    const float low = StringMotion::Perform( bass, part.At( 17.f ) );
    CHECK( high - low > 20.f );
    CHECK( bass.Lean - guitar.Lean > 20.f );
    CHECK( bass.Crouch > guitar.Crouch );
    const auto held = PoseAt( part.At( 18.15f ) );
    CHECK( glm::distance( held.Legs[1].Target, bass.Legs[1].Target ) < 0.001f );
    CHECK( std::abs( held.Thrown.x - bass.Thrown.x ) > 0.04f );
    const auto fold = PoseAt( part.At( 21.f ) );
    const auto release = PoseAt( part.At( 22.25f ) );
    CHECK( fold.Bow - release.Bow > 31.f );
}


TEST_CASE( "Strings: jump timing survives tempo changes, with a windup, split kick and landing" )
{
    Part part;
    for( int i = 0; i < 40; ++i ) part.Beats.push_back( { i < 18 ? i * 0.5f : 9.f + ( i - 18 ) * 0.32f, i % 4 == 0 } );
    for( int i = 0; i < 100; ++i ) part.Strums.push_back( i * 0.125f );
    const auto leap = PoseAt( part.At( 9.23f ) );
    CHECK( leap.Offset.y == doctest::Approx( 4.905f * 0.23f * 0.23f ) );
    CHECK( leap.Legs[0].Target.y > 0.55f );
    CHECK( leap.Legs[1].Target.y > 0.45f );
    CHECK( leap.Legs[1].Target.x - leap.Legs[0].Target.x > 1.f );
    CHECK( PoseAt( part.At( 8.86f ) ).Crouch > 0.2f );
    CHECK( PoseAt( part.At( 9.6f ) ).Crouch > 0.2f );
    CHECK( PoseAt( part.At( 9.6f ) ).Offset.y == 0.f );
    part.Singing.push_back( { 9.6f, 11.f, VenueData::Guitar } );
    CHECK( PoseAt( part.At( 9.23f ) ).Offset.y == 0.f );
}


TEST_CASE( "Strings: seated, fixed and power stance players stay put, backing lines face the mic" )
{
    StringMotion::Cue cue;
    cue.Power = cue.Stride = cue.Solo = cue.Walk = 1.f;
    cue.Gesture = StringMotion::Move::Split;
    cue.Phase = 3.5f;
    cue.JumpTime = 0.23f;
    for( int mode = 0; mode < 3; ++mode )
    {
        Performer::Pose pose;
        pose.Seated = mode == 0;
        cue.Planted = mode == 1;
        cue.PowerStance = mode == 2;
        StringMotion::Perform( pose, cue );
        CHECK( glm::length( pose.Offset ) == 0.f );
        CHECK_FALSE( pose.Legs[0].Reach );
        if( cue.PowerStance ) CHECK( pose.Legs[0].Spread >= 30.f );
    }
    cue.PowerStance = false;
    cue.AtMic = 1.f;
    cue.Gesture = StringMotion::Move::Whip;
    cue.Solo = cue.Walk = cue.Stride = 0.f;
    cue.Beat = 2.18;
    const auto mic = PoseAt( cue );
    cue.Beat += 0.5;
    const auto offbeat = PoseAt( cue );
    CHECK( mic.Turn == 0.f );
    CHECK( mic.Bow == 0.f );
    CHECK( mic.HeadTurn == 0.f );
    CHECK( mic.Nod - offbeat.Nod == doctest::Approx( 8.f ) );
    CHECK( 0.f < mic.Crouch - offbeat.Crouch );
    CHECK( mic.Crouch - offbeat.Crouch <= 0.012f );
    CHECK( mic.Thrown.z > 0.1f );
}
