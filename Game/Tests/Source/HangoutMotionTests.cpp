#include <doctest/doctest.h>
#undef INFO // CLog defines INFO through the hideout components.
#include "Hideout/HangoutMotion.h"
#include "Animation/IKSolver.h"
#include "JSON.h"
#include <filesystem>
#include <fstream>
#include <algorithm>

namespace
{
    using Rest = HideoutMember::Rest;
    const glm::vec3 kDrummer( 3.f, 1.15f, 3.f );
    constexpr float kStep = 1.f / 60.f;
}


TEST_CASE( "Hideout: a live kit strike draws attention with the radio off, then settles" )
{
    HangoutMotion::State live, quiet;
    HangoutMotion::Frame hit, idle;
    float turn = 0.f, tap = 0.f;
    for( int i = 0; i < 300; ++i )
    {
        HangoutMotion::Music music;
        if( i == 1 ) music.Strike = 1.f;
        const float time = 6.f + i * kStep;
        hit = HangoutMotion::Animate( live, music, time, kStep, "bass", Rest::Lounge, 0.505f, false, kDrummer, false );
        idle = HangoutMotion::Animate( quiet, {}, time, kStep, "bass", Rest::Lounge, 0.505f, false, kDrummer, false );
        turn = std::max( turn, hit.Pose.HeadTurn - idle.Pose.HeadTurn );
        tap = std::max( tap, hit.Pose.Legs[1].Toe );
    }
    CHECK( turn > 15.f );
    CHECK( tap > 5.f );
    CHECK( live.Energy < 0.02f );
    CHECK( std::abs( hit.Pose.HeadTurn - idle.Pose.HeadTurn ) < 1.f );
}


TEST_CASE( "Hideout: the floor guitarist nods and taps a heel with both hands planted" )
{
    HangoutMotion::State guitar;
    const auto idle = HangoutMotion::Animate( guitar, {}, 0.f, kStep, "guitar", Rest::Floor, 0.1f, false, kDrummer, false ).Pose;
    for( const auto& hand : idle.Arms )
    {
        CHECK( hand.Target.z < 0.f );
        CHECK( hand.Target.y < 0.05f );
        CHECK( hand.Palm.y < -0.9f );
    }
    float low = 90.f, high = -90.f;
    for( int i = 1; i <= 240; ++i )
    {
        HangoutMotion::Music music;
        music.Drums = i <= 120 ? 1.f : 0.f;
        music.Beat = i / 30.f;
        const auto pose = HangoutMotion::Animate( guitar, music, i * kStep, kStep, "guitar", Rest::Floor, 0.1f, false, kDrummer, false ).Pose;
        for( int side = 0; side < 2; ++side )
        {
            const auto& hand = pose.Arms[side];
            REQUIRE( hand.Reach );
            REQUIRE( hand.Target == idle.Arms[side].Target );
            REQUIRE( hand.Grip < 0.1f );
        }
        if( i < 60 || i > 120 ) continue;
        const float pitch = pose.Bow + pose.Lean + pose.Nod;
        low = std::min( low, pitch );
        high = std::max( high, pitch );
        if( i % 30 == 0 ) CHECK( pose.Legs[0].Toe > 12.f );
        if( i % 30 == 15 ) CHECK( pose.Legs[0].Toe < 4.f );
    }
    CHECK( high - low > 15.f );
}


TEST_CASE( "Hideout: the bassist taps in half time without sliding" )
{
    HangoutMotion::State bass;
    for( int i = 0; i <= 120; ++i )
    {
        HangoutMotion::Music music;
        music.Drums = 1.f;
        music.Beat = i / 30.f;
        const auto beat = HangoutMotion::Animate( bass, music, i * kStep, kStep, "bass", Rest::Lounge, 0.505f, false, kDrummer, false ).Pose;
        if( i < 60 ) continue;
        CHECK( beat.Seated );
        CHECK( beat.SeatHeight == 0.505f );
        CHECK( beat.Offset == glm::vec3( 0.f ) );
        if( i == 60 || i == 120 ) CHECK( beat.Legs[1].Toe > 12.f );
        if( i == 90 ) CHECK( beat.Legs[1].Toe < 4.f );
    }
}


TEST_CASE( "Hideout: the bassist gets up for a busy run and settles back on the same seat" )
{
    for( auto how : { Rest::Lounge, Rest::Perch } )
    {
        const float height = how == Rest::Perch ? 0.64f : 0.505f;
        HangoutMotion::State motion;
        auto step = [&]( int i, bool playing, bool preview ) {
            HangoutMotion::Music music;
            music.Strike = playing && i % 10 == 0 ? 1.f : 0.f;
            return HangoutMotion::Animate( motion, music, i * kStep, kStep, "bass", how, height, false, kDrummer, preview ).Pose;
        };
        const auto start = step( 0, false, false );
        auto pose = start;
        bool stood = false;
        for( int i = 1; i <= 600; ++i )
        {
            const auto previous = pose;
            pose = step( i, i <= 330, how == Rest::Perch && i > 330 );
            REQUIRE( glm::distance( pose.Offset, previous.Offset ) < 0.035f );
            REQUIRE( std::abs( pose.SeatHeight - previous.SeatHeight ) < 0.035f );
            for( int side = 0; side < 2; ++side )
                REQUIRE( pose.Legs[side].Target == start.Legs[side].Target );
            if( pose.SeatHeight > 0.73f && pose.Offset.z > 0.32f ) stood = true;
        }
        CHECK( stood );
        CHECK( pose.Offset == start.Offset );
        CHECK( pose.SeatHeight == height );
    }
}


TEST_CASE( "Hideout: both grips follow the phone from reading to filming and back" )
{
    for( bool paws : { false, true } )
    {
        HangoutMotion::State motion;
        const glm::vec3 shoulders( 0.02f, 1.06f, 0.05f );
        bool raised = false;
        for( int i = 0; i < 720; ++i )
        {
            HangoutMotion::Music music;
            music.Beat = i / 15.f;
            music.Drums = 1.f;
            const bool preview = i >= 660;
            auto frame = HangoutMotion::Animate( motion, music, i / 30.f, 1.f / 30.f, "keys", Rest::Lounge, 0.505f, true, kDrummer, preview );
            HangoutMotion::HoldPhone( frame, shoulders, paws );
            const auto& phone = frame.Device;
            const glm::quat local = glm::conjugate( phone.Rotation );
            for( int side = 0; side < 2; ++side )
            {
                const float s = side == 0 ? -1.f : 1.f;
                const auto& arm = frame.Pose.Arms[side];
                const glm::vec3 grip = local * ( arm.Target - phone.Centre );
                REQUIRE( arm.Reach );
                REQUIRE( s * grip.x >= 0.5f * HangoutMotion::kPhoneWidth - 0.001f );
                REQUIRE( s * grip.x < 0.1f );
                REQUIRE( std::abs( grip.z ) < 0.001f );
                REQUIRE( std::abs( grip.y ) < 0.5f * HangoutMotion::kPhoneHeight );
                REQUIRE( s * ( local * arm.Palm ).x < 0.f );
                REQUIRE( ( local * arm.Fingers ).z > 0.f );
            }
            const glm::vec3 camera = phone.Rotation * glm::vec3( 0.f, 0.f, 1.f );
            if( i == 0 ) CHECK( camera.y < -0.4f );
            if( motion.Film > 0.98f )
            {
                CHECK( phone.Centre.y > shoulders.y + 0.15f );
                CHECK( glm::dot( camera, glm::normalize( kDrummer - phone.Centre ) ) > 0.98f );
                raised = true;
            }
        }
        CHECK( raised );
        CHECK( motion.Film < 0.01f );
    }
}


TEST_CASE( "Hideout: seated hips, knees and heels clear the shipped sofas" )
{
    auto root = std::filesystem::current_path();
    while( !std::filesystem::exists( root / "Assets/Hideout" ) && root != root.parent_path() ) root = root.parent_path();
    if( !std::filesystem::exists( root / "Assets/Hideout" ) )
    {
        MESSAGE( "Hideout scenes not installed in this test workspace" );
        return;
    }
    for( const char* room : { "Basement", "Garage", "Rehearsal", "Studio" } )
    {
        CAPTURE( room );
        std::ifstream source( root / "Assets/Hideout" / ( std::string( room ) + ".lvl" ) );
        REQUIRE( source );
        const json scene = json::parse( source );
        const auto& entities = scene.at( "Entities" );
        const auto sofa = std::find_if( entities.begin(), entities.end(), []( const json& e ) { return e.at( "Name" ) == "Couch"; } );
        REQUIRE( sofa != entities.end() );
        const auto& couch = sofa->at( "Components" )[0];
        // Sofa.obj, facing -X. Top of the cushions, front piping, inside of the arms.
        const float top = 0.60f * couch["Scale"][1].get<float>();
        const float front = 0.446f * couch["Scale"][2].get<float>();
        const float end = 0.84f * couch["Scale"][0].get<float>();
        int seated = 0;
        for( const auto& entity : entities )
        {
            const auto& parts = entity.at( "Components" );
            for( const auto& marker : parts )
            {
                if( marker["Type"] != "HideoutMember" ) continue;
                const auto& position = parts[0]["Position"];
                const float across = position[2].get<float>() - couch["Position"][2].get<float>();
                const float forward = couch["Position"][0].get<float>() - position[0].get<float>();
                if( std::abs( forward ) > front || std::abs( across ) > end ) continue;
                ++seated;
                const std::string seat = marker.at( "Seat" );
                CAPTURE( seat );
                const float height = marker["SeatHeight"].get<float>();
                CHECK( height - top == doctest::Approx( 0.11f ).epsilon( 0.2f ) );
                CHECK( std::abs( across ) + 0.21f < end );
                const Rest how = marker["How"] == "Perch" ? Rest::Perch : Rest::Lounge;
                HangoutMotion::State state;
                const auto pose = HangoutMotion::Animate( state, {}, 0.f, kStep, seat, how, height, marker["Phone"].get<bool>(), kDrummer, false ).Pose;
                for( int i = 0; i < 2; ++i )
                {
                    const auto& leg = pose.Legs[i];
                    REQUIRE( leg.Reach );
                    // The shared Town skeleton in performer space at rest.
                    const float sign = i == 0 ? -1.f : 1.f;
                    const glm::vec3 hip( sign * 0.099f, height, -0.0205f );
                    const glm::vec3 thigh( sign * 0.0126f, -0.3992f, 0.f );
                    const glm::vec3 shin( sign * 0.0028f, -0.3767f, -0.0164f );
                    const auto chain = IK::SolveTwoBone( hip, hip + thigh, hip + thigh + shin,
                        leg.Target + glm::vec3( 0.f, 0.0557f, 0.f ), hip + leg.Pole, true );
                    CHECK( chain.Reached );
                    const glm::vec3 knee = hip + chain.RootDelta.InternalQuat * thigh;
                    CHECK( forward + knee.z > front + 0.075f );
                    CHECK( forward + leg.Target.z > front + 0.07f );
                }
            }
        }
        CHECK( seated >= 2 );
    }
}
