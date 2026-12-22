#include "Venue/VocalMotion.h"
#include "Venue/VenueTiming.h"
#include <algorithm>
#include <cmath>

namespace VocalMotion
{
    using VenueTiming::Smooth;
    using Pose = Performer::Pose;
    using Arm = Performer::Arm;

    constexpr float kPi = 3.14159265f;

    // The palm stays closed for a couple of frames. The upswing takes longer
    // than the accelerating stroke back in. Short intervals give smaller claps.
    float ClapContact( float inSince, float inUntil )
    {
        const float rebound = Smooth( ( inSince - 0.028f ) / 0.21f );
        const float close = Smooth( ( inUntil - 0.012f ) / 0.145f );
        return 1.f - rebound * close;
    }


    static void Reach( Arm& ioArm, float inWeight, glm::vec3 inTarget, glm::vec3 inFingers, glm::vec3 inPalm, float inGrip )
    {
        ioArm.Reach = true;
        ioArm.FollowReach = true;
        ioArm.Target = glm::mix( ioArm.Target, inTarget, inWeight );
        ioArm.Fingers = glm::mix( ioArm.Fingers, inFingers, inWeight );
        ioArm.Palm = glm::mix( ioArm.Palm, inPalm, inWeight );
        ioArm.Grip = glm::mix( ioArm.Grip, inGrip, inWeight );
    }


    static Stand TipStand( float inForward, float inRight )
    {
        // Rock the whole assembly on its lowest ferrule. These are the three
        // contact points of the 255 mm tripod in InstrumentAssets/build.py.
        Stand stand;
        stand.Turn = glm::angleAxis( glm::radians( -inRight ), glm::vec3( 0.f, 0.f, 1.f ) )
            * glm::angleAxis( glm::radians( inForward ), glm::vec3( 1.f, 0.f, 0.f ) );
        const glm::vec3 feet[] = { { 0.f, 0.f, -0.255f }, { -0.221f, 0.f, 0.1275f }, { 0.221f, 0.f, 0.1275f } };
        for( const glm::vec3& foot : feet )
        {
            stand.Base.y = std::max( stand.Base.y, -( stand.Turn * foot ).y );
        }
        return stand;
    }


    static void HoldPost( Arm& ioArm, const Stand& inStand, float inHeight, float inSide, float inWeight )
    {
        const glm::vec3 grip = inStand.Base + inStand.Turn * glm::vec3( 0.f, inHeight, 0.f );
        Reach( ioArm, inWeight, grip, inStand.Turn * glm::vec3( -0.5f * inSide, 0.22f, 1.f ),
            inStand.Turn * glm::vec3( -inSide, 0.f, 0.f ), 0.92f );
    }


    // A new accent every eight beats, with room to return to the basic pose in
    // between. Stepping through each set keeps a long chorus from repeating a
    // favourite. The phase offset starts the windup ahead of the downbeat.
    int AccentStart( double inBeat )
    {
        return static_cast<int>( std::floor( ( inBeat + 1. ) / 8. ) ) * 8 - 1;
    }

    struct Accent
    {
        uint32_t Index;
        float Phase;
        float Weight;
        float Sway;
        float Dip;

        explicit Accent( const Cue& inCue )
        {
            const int start = AccentStart( inCue.Beat );
            Index = inCue.Seed + static_cast<uint32_t>( ( start + 1 ) / 8 );
            Phase = static_cast<float>( inCue.Beat - start );
            Weight = Smooth( Phase / 1.4f ) * Smooth( ( 7.f - Phase ) / 2.f );
            Sway = std::sin( 0.5f * kPi * Phase );
            Dip = 0.5f + 0.5f * std::cos( 2.f * kPi * ( Phase - 0.13f ) );
        }
    };


    static glm::quat Heading( float inDegrees )
    {
        return glm::angleAxis( glm::radians( inDegrees ), glm::vec3( 0.f, 1.f, 0.f ) );
    }

    // Roll off the toe, swing through and come down heel first. Once down,
    // neither the boot position nor its yaw changes until its next footfall.
    static float Step( Performer::Leg& ioLeg, const glm::vec3& inMark, float inYaw, float inTime )
    {
        const float progress = Smooth( inTime );
        const float swing = 4.f * progress * ( 1.f - progress );
        ioLeg.Target = glm::mix( ioLeg.Target, inMark, progress );
        ioLeg.Target.y += 0.072f * swing;
        ioLeg.Yaw = glm::mix( ioLeg.Yaw, inYaw, progress );
        ioLeg.Toe += ( 13.f - 21.f * progress ) * swing;
        return swing;
    }

    static void FaceArms( Pose& ioPose, const glm::quat& inFacing )
    {
        for( Arm& arm : ioPose.Arms )
        {
            arm.Target = inFacing * arm.Target;
            arm.Palm = inFacing * arm.Palm;
            arm.Fingers = inFacing * arm.Fingers;
        }
    }


    // Catch the mic, take the tripod past the rear boot, then drive the body
    // over the leading knee. Only the back heel lifts through the held note.
    static Stand PowerStance( Pose& ioPose, const Accent& inAccent )
    {
        const float u = std::min( inAccent.Phase, 8.f - inAccent.Phase );
        const float catchPost = Smooth( u / 0.6f );
        const float set = Smooth( ( u - 0.5f ) / 1.f );
        const float stride = Smooth( ( u - 1.25f ) / 1.15f );
        const float drive = Smooth( ( u - 1.9f ) / 1.3f );
        const float dip = 0.22f * set + 0.56f * stride + 0.22f * drive;

        auto& back = ioPose.Legs[0];
        auto& front = ioPose.Legs[1];
        back.Target += glm::vec3( 0.065f, 0.f, -0.09f ) * set;
        back.Target.y += 0.24f * set * ( 1.f - set );
        back.Yaw = -17.f * set;
        back.Toe = 26.f * drive;
        front.Target += glm::vec3( 0.055f, 0.f, 0.88f ) * stride;
        front.Target.y += 0.42f * stride * ( 1.f - stride );
        front.Yaw = 8.f * stride;
        front.Pole.x -= 0.16f * stride;

        ioPose.Offset.z = 0.32f * stride + 0.18f * drive;
        ioPose.Crouch += 0.045f * set + 0.12f * stride + 0.10f * drive;
        ioPose.Thrown.x += 0.055f * drive - 0.05f * set * ( 1.f - stride );
        ioPose.Side *= 1.f - dip;
        ioPose.Turn -= 14.f * dip;
        ioPose.Lean = glm::mix( ioPose.Lean, 12.f, catchPost );
        ioPose.Bow += 34.f * dip;
        ioPose.HeadTurn += 5.f * dip;
        ioPose.Nod = glm::mix( ioPose.Nod, -12.f, catchPost ) - 42.f * dip;
        ioPose.HeadTilt *= 1.f - dip;

        // Once the tripod touches down, roll around the same front ferrule.
        const float sweep = 4.f * set * ( 1.f - set );
        Stand stand = TipStand( 24.f * set + 22.f * stride + 9.f * drive, 18.f * set + 6.f * sweep );
        stand.Turn = Heading( 4.5f * stride ) * stand.Turn;
        const glm::vec3 foot( 0.221f, 0.f, 0.1275f );
        const glm::vec3 pivot = foot - stand.Turn * foot;
        stand.Base.x += pivot.x - 0.48f * set - 0.23f * sweep;
        stand.Base.z += pivot.z - 0.535f * set;
        stand.Base.y += 0.035f * sweep;

        Stand local = stand;
        local.Base -= ioPose.Offset;
        const glm::vec3 brace = local.Base + local.Turn * glm::vec3( 0.f, 1.08f - 0.25f * dip, 0.f );
        const glm::vec3 fingers = glm::mix( glm::vec3( 0.35f, -0.35f, 1.f ), glm::vec3( 0.21f, -0.82f, 0.68f ), stride );
        Reach( ioPose.Arms[0], catchPost, brace, fingers, { 1.f, 0.f, 0.05f }, 0.93f );
        HoldPost( ioPose.Arms[1], local, 1.29f, 1.f, 1.f );
        const glm::vec3 mic = local.Base + local.Turn * glm::vec3( 0.f, 1.5f, -0.058f );
        Reach( ioPose.Arms[1], catchPost, mic, { -1.f, 0.55f, 0.25f }, { -0.5f, -0.8f, 0.f }, 0.92f );
        ioPose.Arms[1].Pole = glm::mix( ioPose.Arms[1].Pole, glm::vec3( -0.35f, -5.f, 0.f ), catchPost );
        return stand;
    }


    // Walk to the next mark, turn through the audience and walk home. Positions
    // are absolute so the supporting shoe stays fixed as the other foot passes.
    static Stand Carry( Pose& ioPose, const Accent& inAccent )
    {
        const float side = ( inAccent.Index / 8u ) % 2u ? -1.f : 1.f;
        const float phase = inAccent.Phase;
        const float u = std::min( phase, 8.f - phase );
        const float lift = Smooth( ( u - 0.46f ) / 0.42f );
        const float step = ( phase - 0.8f ) / 0.8f;
        const float out = Smooth( step / 3.65f );
        const float home = Smooth( ( step - 3.65f ) / 3.65f );
        ioPose.Offset.x = side * 1.15f * ( out - home );
        ioPose.Offset.z = -0.05f * lift;
        const auto turn = []( float t ) {
            return Smooth( ( t + 0.32f ) / 1.35f ) - 2.f * Smooth( ( t - 2.28f ) / 2.23f )
                + Smooth( ( t - 5.98f ) / 1.62f );
        };
        ioPose.Heading = side * 77.f * turn( step );
        ioPose.HeadTurn = side * 58.f * ( turn( step + 0.34f ) - turn( step ) );
        const glm::quat facing = Heading( ioPose.Heading );

        struct Footfall { float X, Z, Yaw; };
        constexpr Footfall marks[] = {
            { 0.45f, -0.18f, 76.f }, { 0.86f, 0.085f, 64.f },
            { 1.35f, 0.005f, 18.f }, { 0.94f, -0.15f, -68.f },
            { 0.49f, 0.10f, -74.f }, { 0.015f, -0.12f, -46.f },
            { 0.18f, -0.037f, 0.f }, { -0.18f, -0.037f, 0.f },
        };
        float weight = 0.f;
        for( int i = 0; i < 2; ++i )
        {
            const float s = i ? 1.f : -1.f;
            auto& leg = ioPose.Legs[i];
            for( int j = s == side ? 0 : 1; j < 8; j += 2 )
            {
                const auto& mark = marks[j];
                weight -= s * Step( leg, { side * mark.X, 0.f, mark.Z }, side * mark.Yaw, step - j );
            }
            leg.Pole = Heading( 0.55f * ioPose.Heading + 0.45f * leg.Yaw ) * leg.Pole;
        }
        ioPose.Thrown += facing * glm::vec3( 0.038f * weight, 0.f, 0.f );
        ioPose.Turn += 6.f * weight;
        ioPose.Side += 2.5f * weight;
        ioPose.Crouch += 0.046f * ( Smooth( u / 0.45f ) - lift ) + 0.032f * lift * ( 1.f - std::abs( weight ) );
        ioPose.Nod -= 7.f * lift;

        // Hold the pole in front of the chest throughout the turn. Keep the
        // tripod off the deck until the last foot lands.
        Stand stand = TipStand( -3.f * lift, ( 24.f + 3.f * weight ) * lift );
        stand.Base += glm::vec3( -0.59f, 0.09f + 0.018f * std::abs( weight ), 0.079f ) * lift;
        HoldPost( ioPose.Arms[1], stand, 1.29f - 0.06f * lift, 1.f, 1.f );
        HoldPost( ioPose.Arms[0], stand, 1.035f, -1.f, Smooth( u / 0.46f ) );
        FaceArms( ioPose, facing );
        stand.Turn = facing * stand.Turn;
        stand.Base = facing * stand.Base + ioPose.Offset;
        return stand;
    }


    static Stand AtMic( Pose& ioPose, const Cue& inCue, const Accent& inAccent )
    {
        Arm& left = ioPose.Arms[0];
        Arm& right = ioPose.Arms[1];
        const float here = 1.f - Smooth( inCue.Away * 4.f );
        const float voice = inCue.Voiced * here;
        const float weight = inCue.Percussion ? 0.f : inAccent.Weight * here * ( 1.f - inCue.Clap );
        const float singing = weight * inCue.Voiced;
        const float resting = weight * ( 1.f - inCue.Voiced );
        const float sway = inAccent.Sway;
        const float dip = inAccent.Dip;
        const float side = ( inAccent.Index / 8u ) % 2u ? 1.f : -1.f;
        const float swell = std::sin( 0.25f * kPi * inAccent.Phase );

        // Settle onto a hip between lines. The head counters the shoulders
        // during a line to keep the lips by the grille.
        ioPose.Lean = 3.f + 8.f * voice + 2.f * dip;
        ioPose.Nod = -ioPose.Lean + ( 1.f - voice ) * ( 7.f * dip - 2.f );
        ioPose.Side = ( 4.f - 2.f * voice ) * sway;
        ioPose.HeadTilt = -2.f * sway;
        ioPose.Thrown.x = -0.025f * sway;
        ioPose.Crouch = ( 0.034f - 0.021f * voice ) * dip;
        Reach( left, voice, { -0.39f, 1.24f + 0.16f * swell, 0.37f }, { -0.3f, 0.4f, 1.f }, { 0.65f, 0.8f, 0.f }, 0.16f );

        const uint32_t move = inAccent.Index % 8u;
        if( inCue.CanLift && inCue.HasStand && inCue.Away == 0.f && !inCue.Percussion && inCue.Clap == 0.f )
        {
            if( move == 6u ) return PowerStance( ioPose, inAccent );
            if( move == 7u ) return Carry( ioPose, inAccent );
        }

        float forward = 0.f, across = 0.f, brace = 0.f;
        float grip = 1.29f;
        // Between lines, listen to the house, check in with the band or roll
        // a shoulder and settle both hands on the stand.
        switch( inAccent.Index % 3u )
        {
        case 0:
            forward = 8.f * resting;
            ioPose.HeadTurn -= 28.f * resting;
            ioPose.HeadTilt -= 12.f * resting;
            ioPose.Lean += 8.f * resting;
            ioPose.Thrown.z += 0.045f * resting;
            Reach( left, resting, { -0.205f, 1.67f, 0.135f }, { 0.f, 1.f, -0.3f }, { 0.7f, 0.f, 0.8f }, 0.25f );
            left.Target.x -= 0.18f * std::sin( kPi * resting );
            left.Target.z += 0.24f * std::sin( kPi * resting );
            left.Fingers.z += 0.65f * std::sin( kPi * resting );
            break;
        case 1:
            ioPose.Turn -= 24.f * resting;
            ioPose.HeadTurn -= 36.f * resting;
            ioPose.Nod += ( 9.f * dip - 3.f ) * resting;
            grip -= 0.19f * resting;
            Reach( left, resting, { -0.42f, 0.98f + 0.12f * dip, -0.04f }, { -0.3f, -1.f, 0.f }, { 0.7f, 0.f, 1.f }, 0.38f );
            break;
        case 2:
            brace = Smooth( resting / 0.55f );
            across = 7.f * side * Smooth( ( resting - 0.55f ) / 0.45f );
            ioPose.Side += 9.f * side * resting;
            ioPose.Thrown.x += 0.06f * side * resting;
            ioPose.Nod += 14.f * resting;
            ioPose.Crouch += 0.047f * resting;
            break;
        }

        switch( move % 6u )
        {
        case 0: // Drive the stand into the note, lifting the chin as the knees give.
            forward += ( 3.3f + 0.7f * dip ) * singing;
            ioPose.Bow += 7.f * singing;
            ioPose.Lean += 4.f * singing;
            ioPose.Nod -= 28.f * singing;
            ioPose.Crouch += 0.032f * singing;
            ioPose.Mouth = std::min( 1.f, ioPose.Mouth * ( 1.f + 0.45f * singing ) );
            Reach( left, singing, { -0.42f, 0.98f, -0.14f }, { 0.f, -1.f, 0.4f }, { 1.f, 0.f, 0.f }, 0.95f );
            break;
        case 1: // Reach high, then gather the fingers into a fist.
            ioPose.Turn -= 12.f * singing;
            ioPose.HeadTurn += 12.f * singing;
            Reach( left, singing, { -0.41f, 1.94f + 0.08f * swell, 0.17f }, { 0.f, 1.f, 0.f }, { 0.3f, 0.f, 1.f }, Smooth( ( inAccent.Phase - 2.f ) / 2.f ) );
            break;
        case 2: // Catch the lower post first and carry it to the side with both hands.
        {
            brace = Smooth( weight / 0.55f );
            const float rock = side * Smooth( ( singing - 0.55f ) / 0.45f ) * ( 1.f - 1.7f * Smooth( ( inAccent.Phase - 1.7f ) / 3.f ) );
            across += 6.8f * rock;
            ioPose.Side += 13.f * rock;
            ioPose.Thrown.x += 0.085f * rock;
            ioPose.HeadTilt -= 9.f * rock;
            ioPose.Nod -= 6.f * singing;
            break;
        }
        case 3: // Fold the free hand across the heart.
            ioPose.HeadTilt -= 12.f * singing;
            ioPose.Side -= 4.f * singing;
            ioPose.Thrown.x += 0.027f * singing;
            Reach( left, singing, { -0.06f, 1.31f, 0.18f }, { 1.f, 0.38f, 0.f }, { 0.f, 0.f, -1.f }, 0.08f );
            break;
        case 4: // Pull the grille back with the shoulders and fan the other arm out.
            forward -= 4.8f * singing;
            ioPose.Lean -= 17.f * singing;
            ioPose.Nod += 8.f * singing;
            ioPose.Thrown.z -= 0.032f * singing;
            ioPose.HeadTilt += 9.f * singing;
            Reach( left, singing, { -0.77f, 1.37f + 0.18f * swell, 0.05f }, { -1.f, 0.2f, 0.f }, { 0.f, 0.8f, 0.5f }, 0.04f );
            break;
        case 5: // Let go and open both arms to the crowd.
            ioPose.Nod -= 8.f * singing;
            Reach( left, singing, { -0.72f, 1.58f, 0.24f }, { -1.f, 0.4f, 0.2f }, { 0.f, 0.6f, 1.f }, 0.04f );
            break;
        }

        Stand stand;
        if( inCue.HasStand )
        {
            stand = TipStand( forward, across );
            // Let the fingers open first, then peel the wrist away from the shaft.
            HoldPost( right, stand, grip, 1.f, here );
            right.Grip *= 1.f - Smooth( inCue.Away * 10.f ) * here;
            HoldPost( left, stand, 1.05f + 0.04f * sway, -1.f, brace );
        }
        if( move == 5u )
        {
            Reach( right, singing, { 0.75f, 1.54f, 0.24f }, { 1.f, 0.3f, 0.2f }, { 0.f, 0.6f, 1.f }, 0.04f );
            right.Target.z += 0.14f * std::sin( kPi * singing );
            right.Grip *= 1.f - Smooth( 4.f * singing );
        }
        return stand;
    }


    static void Clap( Pose& ioPose, float inWeight, float inContact, float inSway, bool inOverhead )
    {
        // Aim both palms at a common point. Open on an arc, leading slightly
        // with the striking hand. Keep the lower clap behind the mic post.
        const float open = 1.f - inContact;
        const float arc = open * inContact * 4.f;
        const glm::vec3 centre = inOverhead
            ? glm::vec3( 0.065f * inSway, 1.96f - 0.085f * open, 0.23f + 0.055f * arc )
            : glm::vec3( -0.07f + 0.04f * inSway, 1.26f - 0.06f * open, 0.285f - 0.033f * open );
        for( int side = 0; side < 2; ++side )
        {
            Arm& arm = ioPose.Arms[side];
            const float s = side ? 1.f : -1.f;
            const glm::vec3 separation( s * open * ( side ? 0.34f : 0.26f ), s * 0.025f * arc, s * 0.012f );
            const glm::vec3 fingers( -s * 0.12f * open, 1.f, inOverhead ? 0.22f : 0.68f );
            Reach( arm, inWeight, centre + separation, fingers, { -s, 0.f, 0.25f * open }, 0.02f + 0.1f * open );
            if( inOverhead ) arm.Target.z += 0.25f * std::sin( kPi * inWeight );
            arm.Pole = glm::mix( arm.Pole, glm::vec3( s, inOverhead ? -0.68f : -1.25f, 0.1f ), inWeight );
        }
        ioPose.Turn += inWeight * ( 9.f * open - 4.f );
        ioPose.Side += 4.f * inWeight * inSway;
        ioPose.Nod += inWeight * ( 6.f * inContact - ( inOverhead ? 11.f : 3.f ) );
        ioPose.Crouch += 0.025f * inContact * inWeight;
    }


    static void Jump( Pose& ioPose, float inTime, float inPower, float inSide )
    {
        // Take off on the beat. Use seconds for gravity and landing even if
        // the chart changes tempo during the flight.
        constexpr float kFlight = 0.45f;
        const float air = std::clamp( inTime, 0.f, kFlight );
        const float height = 4.905f * air * ( kFlight - air ) * inPower;
        const float tuck = std::sin( kPi * air / kFlight ) * inPower;
        const float load = Smooth( ( inTime + 0.32f ) / 0.18f ) * Smooth( -inTime / 0.14f ) * inPower;
        const float land = Smooth( ( inTime - kFlight ) / 0.15f ) * Smooth( ( 0.84f - inTime ) / 0.30f ) * inPower;
        const float drive = Smooth( ( inTime + 0.13f ) / 0.24f ) * Smooth( ( 0.61f - inTime ) / 0.32f ) * inPower;
        // The fist follows the push from the knees and peaks near the apex.
        const float pull = Smooth( ( inTime + 0.32f ) / 0.18f ) * Smooth( ( 0.50f - inTime ) / 0.30f ) * inPower;
        const float thrust = Smooth( ( inTime + 0.14f ) / 0.34f ) * Smooth( ( 0.64f - inTime ) / 0.36f ) * inPower;

        ioPose.Offset.y += height;
        ioPose.Crouch += 0.17f * load + 0.14f * land;
        ioPose.Bow += 15.f * load + 12.f * land - 5.f * drive;
        ioPose.Thrown.z -= 0.075f * ( load + land );
        ioPose.Nod += 6.f * land - 12.f * drive;
        ioPose.Turn += inSide * ( 15.f * drive - 9.f * load );
        for( int side = 0; side < 2; ++side )
        {
            const float s = side ? 1.f : -1.f;
            const bool lead = s == inSide;
            auto& leg = ioPose.Legs[side];
            leg.Target += glm::vec3( s * 0.055f * tuck, height + ( lead ? 0.24f : 0.085f ) * tuck, ( lead ? 0.15f : -0.24f ) * tuck );
            leg.Toe += ( lead ? 16.f : 31.f ) * tuck + 12.f * drive;
            Arm& arm = ioPose.Arms[side];
            Reach( arm, pull, { s * 0.38f, 0.87f, -0.08f }, { 0.f, -1.f, 0.02f }, { -s, 0.f, 0.f }, 0.67f );
            // Sweep through the front as the wrist turns over in the windup.
            arm.Target.z += pull * ( 1.f - pull );
            arm.Fingers.z += 2.6f * pull * ( 1.f - pull );
            Reach( arm, thrust, { s * ( lead ? 0.33f : 0.68f ), lead ? 2.03f : 1.38f, 0.12f },
                { s * 0.4f, 1.f, 0.f }, { -s, 0.f, 0.6f }, lead ? 1.f : 0.24f );
            arm.Target.z += 1.45f * pull * thrust * ( 1.f - thrust );
            arm.Fingers.z += 3.55f * pull * thrust * ( 1.f - thrust );
            Reach( arm, land, { s * 0.47f, 1.12f, 0.38f }, { 0.f, -0.6f, 1.f }, { -s, -0.6f, 0.f }, 0.33f );
        }
    }


    static void WorkCrowd( Pose& ioPose, const Cue& inCue, const Accent& inAccent )
    {
        const float out = Smooth( ( inCue.Away - 0.55f ) / 0.45f ) * ( 1.f - inCue.Clap );
        const float power = out * inCue.Power;
        const float loose = out * ( 1.f - inCue.Power ) * inAccent.Weight;
        const float sway = inAccent.Sway;
        Arm& left = ioPose.Arms[0];
        Arm& right = ioPose.Arms[1];
        switch( inAccent.Index % 4u )
        {
        case 0:
            Clap( ioPose, out * ( 1.f - inCue.Power ) * Smooth( inAccent.Weight / 0.8f ), inCue.Contact, sway, true );
            break;
        case 1: // Sweep the house from one side to the other.
            ioPose.Turn += 24.f * loose * sway;
            ioPose.HeadTurn += 18.f * loose * sway;
            Reach( right, loose, { 0.28f + 0.22f * sway, 1.47f, 0.39f }, { -0.3f, 0.3f, 1.f }, { -0.8f, 0.5f, 0.f }, 0.12f );
            break;
        case 2: // Lean over to hear the response with a hand behind the ear.
            ioPose.Side -= 14.f * loose;
            ioPose.HeadTurn -= 22.f * loose;
            ioPose.HeadTilt -= 10.f * loose;
            Reach( left, loose, { -0.32f, 1.63f, 0.115f }, { 0.f, 1.f, 0.f }, { 0.8f, 0.f, 0.6f }, 0.24f );
            left.Target.z += 0.19f * std::sin( kPi * loose );
            left.Fingers.z += 0.52f * std::sin( kPi * loose );
            Reach( right, loose, { 0.27f, 0.96f, 0.06f }, { 0.f, -1.f, 0.2f }, { -1.f, 0.f, 0.f }, 0.34f );
            break;
        case 3: // Shoulder groove, trading weight from one foot to the other.
            ioPose.Thrown.x += 0.085f * loose * sway;
            ioPose.Turn += 19.f * loose * sway;
            ioPose.Crouch += 0.054f * loose * inAccent.Dip;
            Reach( left, loose, { -0.3f, 1.16f - 0.13f * sway, 0.34f }, { 0.f, 0.65f, 1.f }, { 1.f, 0.f, 0.f }, 0.77f );
            Reach( right, loose, { 0.3f, 1.16f + 0.13f * sway, 0.34f }, { 0.f, 0.65f, 1.f }, { -1.f, 0.f, 0.f }, 0.77f );
            break;
        }

        // A bent-elbow pump between jumps. Trade the leading fist each time.
        const float lead = std::sin( ( inAccent.Phase - 0.5f ) * kPi * 0.25f );
        for( int i = 0; i < 2; ++i )
        {
            const float s = i ? 1.f : -1.f;
            const float pump = Smooth( 0.5f + s * lead ) * ( 1.f - 0.48f * inAccent.Dip );
            Reach( ioPose.Arms[i], power, { s * 0.36f, 1.22f + 0.7f * pump, 0.35f - 0.16f * pump },
                { 0.f, 1.f, 0.4f }, { -s, 0.f, 0.f }, 0.98f );
        }
        if( power > 0.f ) Jump( ioPose, inCue.JumpTime, power, inAccent.Phase < 4.f ? 1.f : -1.f );
    }


    // The short walk between the stand and the crowd mark also turns into
    // the stride. Lead with the opposite boot on the way back.
    static void WalkToMark( Pose& ioPose, const Cue& inCue )
    {
        const float side = inCue.Returning ? -inCue.Direction : inCue.Direction;
        const glm::vec3 mark( 0.72f * inCue.Direction, 0.f, -0.28f );
        const glm::vec3 from = inCue.Returning ? mark : glm::vec3( 0.f );
        const glm::vec3 to = inCue.Returning ? glm::vec3( 0.f ) : mark;
        const float t = inCue.Returning ? 1.f - inCue.Away : inCue.Away;
        const float turn = Smooth( t / 0.4f ) * Smooth( ( 1.f - t ) / 0.4f );
        ioPose.Heading = side * ( inCue.Returning ? 62.f : 94.f ) * turn;
        ioPose.Offset = inCue.Away * mark;
        for( int i = 0; i < 2; ++i )
        {
            const float s = i ? 1.f : -1.f;
            auto& leg = ioPose.Legs[i];
            const glm::vec3 home = leg.Target;
            leg.Target += from;
            if( s == side )
            {
                const auto halfway = ( from + to ) * 0.5f + glm::vec3( 0.f, 0.f, -0.16f );
                Step( leg, halfway, side * 78.f, t * 3.f );
                Step( leg, to + home, 0.f, t * 3.f - 2.f );
            }
            else
            {
                Step( leg, to + home, 0.f, t * 3.f - 1.f );
            }
            leg.Pole = Heading( 0.55f * ioPose.Heading + 0.45f * leg.Yaw ) * leg.Pole;
        }
        FaceArms( ioPose, Heading( ioPose.Heading ) );
    }


    Stand Perform( Pose& ioPose, const Cue& inCue )
    {
        const Accent accent( inCue );
        const float away = inCue.Away;
        ioPose.Offset = glm::vec3( 0.f );
        ioPose.HeadTurn = 17.f * away * accent.Sway;
        for( int side = 0; side < 2; ++side )
        {
            const float s = side ? 1.f : -1.f;
            auto& leg = ioPose.Legs[side];
            leg.Reach = true;
            leg.Target = { 0.18f * s, 0.f, -0.037f };
            leg.Pole = { 0.25f * s, 0.f, 1.f };

            // Start with an easy arm swing. All hand targets stay relative
            // to the mark until the arms and body have finished blending.
            Arm& arm = ioPose.Arms[side];
            const float swing = s * away * std::cos( kPi * accent.Phase );
            arm.Pole = { 0.72f * s, -1.f, -0.15f };
            Reach( arm, 1.f, { 0.33f * s, 0.83f + 0.05f * swing, 0.13f + 0.11f * swing },
                { 0.f, -1.f, 0.45f }, { -s, 0.f, 0.f }, 0.31f );
        }

        if( away > 0.f ) WalkToMark( ioPose, inCue );
        const Stand stand = AtMic( ioPose, inCue, accent );
        if( away > 0.f && !inCue.Percussion ) WorkCrowd( ioPose, inCue, accent );
        if( inCue.Clap > 0.f ) Clap( ioPose, inCue.Clap, inCue.Contact, accent.Sway, false );
        for( Arm& arm : ioPose.Arms ) arm.Target += ioPose.Offset;
        return stand;
    }


    void Finale( Pose& ioPose, float inSeconds )
    {
        // One last leap, then hold the salute with both feet down.
        const float lift = Smooth( ( inSeconds - 0.17f ) / 0.36f );
        ioPose.Nod = -12.f * lift;
        ioPose.HeadTurn = 22.f * std::sin( inSeconds * 1.7f ) * lift;
        for( int side = 0; side < 2; ++side )
        {
            const float s = side ? 1.f : -1.f;
            ioPose.Legs[side].Reach = true;
            ioPose.Legs[side].Target = { 0.2f * s, 0.f, -0.037f };
            Arm& arm = ioPose.Arms[side];
            arm.Pole = { s, -1.f, 0.f };
            Reach( arm, 1.f, { s * 0.45f, 1.03f + 0.87f * lift, 0.25f }, { s * 0.4f, lift, 0.3f }, { 0.f, 0.f, 1.f }, 0.04f );
        }
        Jump( ioPose, inSeconds - 0.32f, 1.f, 1.f );
        for( Arm& arm : ioPose.Arms ) arm.Target += ioPose.Offset;
    }
}
