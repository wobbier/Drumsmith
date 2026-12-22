#include <doctest/doctest.h>
#include "Venue/VocalMotion.h"
#include "Venue/ArmReach.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
    float LowestTripodFoot( const VocalMotion::Stand& stand )
    {
        // The ends of the three feet in the runtime MicStand model.
        const glm::vec3 feet[] = { { -0.221f, 0.f, 0.1275f }, { 0.221f, 0.f, 0.1275f }, { 0.f, 0.f, -0.255f } };
        float lowest = stand.Base.y;
        for( const glm::vec3& foot : feet )
            lowest = std::min( lowest, ( stand.Base + stand.Turn * foot ).y );
        return lowest;
    }

    void CheckStandGrips( const Performer::Pose& pose, const VocalMotion::Stand& stand )
    {
        for( const auto& arm : pose.Arms )
        {
            REQUIRE( arm.Reach );
            const glm::vec3 grip = glm::conjugate( stand.Turn ) * ( arm.Target - stand.Base );
            CHECK( std::hypot( grip.x, grip.z ) < 0.01f );
            CHECK( grip.y > 0.18f );
            CHECK( grip.y < 1.47f );
        }
    }
}


TEST_CASE( "Singer: the collarbone lifts overhead and rolls forward into a reach" )
{
    for( float side : { -1.f, 1.f } )
    {
        // Socket relative to the collarbone on the Town rig.
        const glm::vec3 socket( side * 0.117f, -0.002f, -0.062f );
        const auto up = ArmReach::Collar( side, { side * 0.13f, 0.59f, 0.18f } ) * socket;
        const auto forward = ArmReach::Collar( side, { 0.f, -0.05f, 0.55f } ) * socket;
        CHECK( up.y > socket.y + 0.05f );
        CHECK( forward.z > socket.z + 0.04f );
        CHECK( glm::length( up ) == doctest::Approx( glm::length( socket ) ) );
    }

    VocalMotion::Cue cue;
    cue.Voiced = 1.f;
    cue.Beat = 9.;
    Performer::Pose pose;
    VocalMotion::Perform( pose, cue );
    CHECK( pose.Arms[0].Target.y > 1.8f );
    CHECK( pose.Arms[0].FollowReach );
    CHECK_FALSE( Performer::Arm().FollowReach );
}


TEST_CASE( "Singer: swinging a wrist past the elbow pole keeps the bend continuous" )
{
    for( float side : { -1.f, 1.f } )
    {
        const glm::vec3 pole( side * 0.72f, -1.f, -0.15f );
        glm::vec3 previous( 0.f );
        for( int i = -40; i <= 40; ++i )
        {
            const glm::vec3 reach = pole + glm::vec3( 0.f, 0.f, i * 0.025f );
            const auto bend = glm::normalize( ArmReach::Bend( side, reach, pole ) );
            CHECK( std::abs( glm::dot( reach, bend ) ) < 0.001f );
            if( i > -40 ) CHECK( glm::dot( previous, bend ) > 0.99f );
            previous = bend;
        }
    }
}


TEST_CASE( "Singer: the clap closes into a charted hit, then opens again clear of the stand" )
{
    using VocalMotion::ClapContact;
    const float between = ClapContact( 0.5f, 0.5f );
    CHECK( ClapContact( 0.45f, 0.05f ) > between );
    CHECK( ClapContact( 0.5f, 0.f ) == doctest::Approx( 1.f ) );
    CHECK( ClapContact( 0.f, 0.5f ) == doctest::Approx( 1.f ) );
    CHECK( ClapContact( 0.05f, 0.45f ) > between );
    CHECK( ClapContact( 0.12f, 0.38f ) < 1.f );

    VocalMotion::Cue cue;
    cue.Percussion = true;
    cue.Clap = 1.f;
    cue.Contact = 1.f;
    Performer::Pose hit;
    const VocalMotion::Stand stand = VocalMotion::Perform( hit, cue );
    const auto& left = hit.Arms[0];
    const auto& right = hit.Arms[1];
    REQUIRE( left.Reach );
    REQUIRE( right.Reach );
    CHECK( glm::distance( left.Target, right.Target ) < 0.04f );
    CHECK( glm::dot( left.Palm, right.Palm ) < -0.8f );
    CHECK( std::hypot( left.Target.x - stand.Base.x, left.Target.z - stand.Base.z ) > 0.07f );

    cue.Contact = between;
    Performer::Pose open;
    VocalMotion::Perform( open, cue );
    CHECK( glm::distance( open.Arms[0].Target, open.Arms[1].Target ) > 0.2f );
}


TEST_CASE( "Singer: both sung lines and rests vary the pose and rock the stand on its tripod" )
{
    for( float voiced : { 0.f, 1.f } )
    {
        CAPTURE( voiced );
        VocalMotion::Cue cue;
        cue.Voiced = voiced;
        cue.CanLift = voiced > 0.f;
        bool tilted = false;
        std::vector<glm::vec3> gestures;
        for( int beat = 0; beat < 64; ++beat )
        {
            CAPTURE( beat );
            cue.Beat = beat;
            Performer::Pose pose;
            const VocalMotion::Stand stand = VocalMotion::Perform( pose, cue );
            const glm::vec3 hand = pose.Arms[0].Target;
            if( std::none_of( gestures.begin(), gestures.end(), [&]( const glm::vec3& previous ) { return glm::distance( hand, previous ) < 0.12f; } ) )
                gestures.push_back( hand );

            const float lowest = LowestTripodFoot( stand );
            CHECK( lowest >= -0.002f );
            // The last two sung accents may lift the whole tripod.
            if( voiced > 0.f && beat >= 47 && beat < 63 ) continue;
            CHECK( lowest < 0.002f );
            const glm::vec3 up( 0.f, 1.f, 0.f );
            if( glm::distance( stand.Turn * up, up ) < 0.01f ) continue;
            CHECK( glm::length( stand.Turn ) == doctest::Approx( 1.f ) );
            REQUIRE( pose.Arms[1].Reach );
            const glm::vec3 grip = glm::conjugate( stand.Turn ) * ( pose.Arms[1].Target - stand.Base );
            CHECK( std::hypot( grip.x, grip.z ) < 0.005f );
            CHECK( grip.y > 0.8f );
            CHECK( grip.y < 1.47f );

            if( tilted ) continue;
            tilted = true;

            // Seek away and back to the same gesture. Percussion and scenes
            // without a stand must leave its transform at rest.
            auto percussion = cue;
            percussion.Percussion = true;
            auto noStand = cue;
            noStand.HasStand = false;
            for( const auto& other : { percussion, noStand } )
            {
                Performer::Pose fresh;
                const auto parked = VocalMotion::Perform( fresh, other );
                CHECK( parked.Turn == VocalMotion::Stand().Turn );
                CHECK( parked.Base == VocalMotion::Stand().Base );
            }
            Performer::Pose replay;
            const VocalMotion::Stand again = VocalMotion::Perform( replay, cue );
            CHECK( again.Turn == stand.Turn );
            CHECK( again.Base == stand.Base );
            CHECK( replay.Arms[1].Target == pose.Arms[1].Target );
        }
        CHECK( tilted );
        CHECK( gestures.size() >= 3 );
    }
}


TEST_CASE( "Singer: lunge over the front knee and tip the stand forward from the back foot" )
{
    VocalMotion::Cue cue;
    cue.Voiced = 1.f;
    cue.CanLift = true;
    glm::vec3 planted( 0.f );
    glm::vec3 pivot( 0.221f, 0.f, 0.1275f );
    for( int frame = 0; frame <= 64; ++frame )
    {
        cue.Beat = 47. + frame / 8.;
        CAPTURE( cue.Beat );
        Performer::Pose pose;
        const auto stand = VocalMotion::Perform( pose, cue );
        CHECK( LowestTripodFoot( stand ) >= -0.002f );
        CHECK( std::abs( pose.Side ) < 3.f );
        if( frame < 24 || frame > 40 ) continue;

        CHECK( pose.Bow + pose.Lean > 40.f );
        CHECK( std::abs( pose.Bow + pose.Lean + pose.Nod ) < 15.f );
        const auto& back = pose.Legs[0];
        const auto& front = pose.Legs[1];
        const float hips = pose.Offset.z + pose.Thrown.z;
        CHECK( front.Target.z - back.Target.z >= 0.75f );
        CHECK( hips > 0.5f * ( front.Target.z + back.Target.z ) );
        CHECK( pose.Crouch > 0.1f );
        CHECK( front.Pole.z > 0.f );
        for( const auto& leg : pose.Legs )
        {
            CHECK( leg.Reach );
            CHECK( std::abs( leg.Target.y ) < 0.002f );
        }
        CHECK( std::abs( stand.Base.z - back.Target.z ) < 0.35f );
        // Either audience-side foot can take the weight, but the same one
        // must stay planted through the sustained note.
        if( frame == 24 && ( stand.Turn * glm::vec3( 1.f, 0.f, 0.f ) ).y > 0.f ) pivot.x = -pivot.x;
        const auto foot = stand.Base + stand.Turn * pivot;
        if( frame == 24 ) planted = foot;
        CHECK( std::abs( foot.y ) < 0.002f );
        CHECK( glm::distance( foot, planted ) < 0.002f );
        const glm::vec3 shaft = stand.Turn * glm::vec3( 0.f, 1.f, 0.f );
        CHECK( shaft.z > 0.5f );
        CHECK( std::abs( shaft.x ) < 0.25f );
        REQUIRE( pose.Arms[0].Reach );
        REQUIRE( pose.Arms[1].Reach );
        const auto local = glm::conjugate( stand.Turn );
        const auto grip = local * ( pose.Arms[0].Target - stand.Base );
        CHECK( std::hypot( grip.x, grip.z ) < 0.01f );
        CHECK( grip.y < 1.15f );
        const auto mic = local * ( pose.Arms[1].Target - stand.Base );
        CHECK( glm::distance( mic, glm::vec3( 0.f, 1.5f, -0.058f ) ) < 0.01f );
    }
}


TEST_CASE( "Singer: carry the stand out and back and set it down on the mark" )
{
    VocalMotion::Cue cue;
    cue.Voiced = 1.f;
    cue.CanLift = true;
    float previous = 0.f, furthest = 0.f, standTravel = 0.f;
    struct Strides
    {
        bool LeftAhead = false, RightAhead = false;
        bool Lifted[2]{};
        bool TurnedFoot = false;
    };
    Strides out, back;
    for( int frame = 0; frame <= 64; ++frame )
    {
        cue.Beat = 55. + frame / 8.;
        CAPTURE( cue.Beat );
        Performer::Pose pose;
        const auto stand = VocalMotion::Perform( pose, cue );
        const float clearance = LowestTripodFoot( stand );
        CHECK( clearance >= -0.002f );
        const float distance = std::hypot( pose.Offset.x, pose.Offset.z );
        furthest = std::max( furthest, distance );
        // Follow the shaft between the hands. Tilting the post sweeps its base
        // in the opposite direction to the singer on the first trip.
        const auto shaft = stand.Base + stand.Turn * glm::vec3( 0.f, 1.12f, 0.f );
        standTravel = std::max( standTravel, std::hypot( shaft.x, shaft.z - VocalMotion::kStandZ ) );
        if( distance > 0.05f ) CheckStandGrips( pose, stand );
        const bool outward = frame < 32;
        const float direction = outward ? 1.f : -1.f;
        auto& strides = outward ? out : back;
        if( frame == 16 || frame == 48 ) CHECK( direction * pose.Heading > 50.f );
        // The feet take turns leading along the route.
        const float step = pose.Legs[1].Target.x - pose.Legs[0].Target.x;
        if( direction * pose.Heading > 45.f && direction * ( distance - previous ) > 0.001f )
        {
            if( step > 0.05f ) strides.RightAhead = true;
            if( step < -0.05f ) strides.LeftAhead = true;
        }
        for( int i = 0; i < 2; ++i )
        {
            const auto& leg = pose.Legs[i];
            CHECK( leg.Target.y >= -0.002f );
            if( clearance <= 0.01f || !leg.Reach ) continue;
            if( leg.Target.y > 0.01f ) strides.Lifted[i] = true;
            if( leg.Target.y < 0.002f && direction * leg.Yaw > 35.f ) strides.TurnedFoot = true;
        }
        previous = distance;
        if( frame == 64 )
        {
            CHECK( distance < 0.002f );
            CHECK( glm::distance( stand.Base, VocalMotion::Stand().Base ) < 0.002f );
            CHECK( stand.Turn == VocalMotion::Stand().Turn );
            CHECK( std::abs( pose.Heading ) < 0.1f );
            for( const auto& leg : pose.Legs )
            {
                CHECK( std::abs( leg.Target.y ) < 0.002f );
                CHECK( std::abs( leg.Yaw ) < 0.1f );
            }
        }
    }
    CHECK( furthest >= 0.85f );
    CHECK( standTravel >= 0.65f );
    for( const auto& strides : { out, back } )
    {
        CHECK( strides.LeftAhead );
        CHECK( strides.RightAhead );
        CHECK( strides.Lifted[0] );
        CHECK( strides.Lifted[1] );
        CHECK( strides.TurnedFoot );
    }
}


TEST_CASE( "Singer: stand lifts stay clear of other cues and alternate sides" )
{
    VocalMotion::Cue cue;
    cue.Voiced = 1.f;
    for( double beat : { 50.5, 59. } )
    {
        cue.Beat = beat;
        for( int mode = 0; mode < 3; ++mode )
        {
            cue.CanLift = mode != 0;
            cue.Percussion = mode == 1;
            cue.HasStand = mode != 2;
            Performer::Pose pose;
            const auto stand = VocalMotion::Perform( pose, cue );
            CHECK( glm::length( pose.Offset ) < 0.001f );
            CHECK( std::abs( LowestTripodFoot( stand ) ) < 0.001f );
        }
    }
    cue.HasStand = true;
    Performer::Pose first, next;
    VocalMotion::Perform( first, cue );
    cue.Beat += 64.;
    VocalMotion::Perform( next, cue );
    CHECK( first.Offset.x > 0.85f );
    CHECK( next.Offset.x < -0.85f );
    CHECK( first.Offset.z == doctest::Approx( next.Offset.z ) );
    for( double beat : { 57., 61. } )
    {
        cue.Beat = beat + 64.;
        Performer::Pose mirrored;
        VocalMotion::Perform( mirrored, cue );
        const float direction = beat == 57. ? -1.f : 1.f;
        CHECK( direction * mirrored.Heading > 50.f );
    }
}


TEST_CASE( "Singer: turn into the walk on both legs of an instrumental break" )
{
    for( float side : { -1.f, 1.f } )
    {
        VocalMotion::Cue cue;
        cue.Away = 0.5f;
        cue.Direction = side;
        Performer::Pose out, back;
        const auto stand = VocalMotion::Perform( out, cue );
        cue.Returning = true;
        const auto parked = VocalMotion::Perform( back, cue );
        CHECK( side * out.Heading > 50.f );
        CHECK( side * back.Heading < -50.f );
        CHECK( out.Offset == back.Offset );
        CHECK( stand.Base == VocalMotion::Stand().Base );
        CHECK( parked.Base == stand.Base );
        const int lead = side > 0.f ? 1 : 0;
        CHECK( out.Legs[lead].Target.y == doctest::Approx( 0.f ) );
        CHECK( back.Legs[lead].Target.y > 0.04f );
    }
}


TEST_CASE( "Singer: a jump loads the knees, tucks the feet, then absorbs the landing" )
{
    const auto sample = []( float seconds ) {
        VocalMotion::Cue cue;
        cue.Away = cue.Power = 1.f;
        cue.JumpTime = seconds;
        Performer::Pose pose;
        VocalMotion::Perform( pose, cue );
        return pose;
    };
    const auto load = sample( -0.14f );
    const auto flight = sample( 0.21f );
    const auto land = sample( 0.55f );
    const auto recovered = sample( 0.92f );
    CHECK( load.Crouch > recovered.Crouch + 0.05f );
    CHECK( flight.Offset.y > 0.1f );
    for( const auto& leg : flight.Legs )
    {
        CHECK( leg.Reach );
        CHECK( leg.Target.y > 0.1f );
    }
    CHECK( land.Offset.y == doctest::Approx( 0.f ) );
    CHECK( land.Crouch > recovered.Crouch + 0.05f );
    CHECK( recovered.Offset.y == doctest::Approx( 0.f ) );
}


TEST_CASE( "Singer: overhead claps meet on the beat and the finale lands once" )
{
    VocalMotion::Cue cue;
    cue.Away = 1.f;
    cue.Contact = 1.f;
    for( int beat = 0; beat < 4; ++beat )
    {
        cue.Beat = beat;
        Performer::Pose pose;
        const auto stand = VocalMotion::Perform( pose, cue );
        CHECK( stand.Base == VocalMotion::Stand().Base );
        CHECK( stand.Turn == VocalMotion::Stand().Turn );
        CHECK( pose.Arms[0].Target.y > 1.85f );
        CHECK( glm::distance( pose.Arms[0].Target, pose.Arms[1].Target ) < 0.04f );
        CHECK( pose.Legs[0].Target.y == doctest::Approx( 0.f ) );
        CHECK( pose.Legs[1].Target.y == doctest::Approx( 0.f ) );
    }
    Performer::Pose flight, salute;
    VocalMotion::Finale( flight, 0.54f );
    VocalMotion::Finale( salute, 1.5f );
    CHECK( flight.Offset.y > 0.15f );
    CHECK( salute.Offset.y == doctest::Approx( 0.f ) );
    for( const auto& leg : salute.Legs ) CHECK( leg.Target.y == doctest::Approx( 0.f ) );
    for( const auto& arm : salute.Arms ) CHECK( arm.Target.y > 1.8f );
}
