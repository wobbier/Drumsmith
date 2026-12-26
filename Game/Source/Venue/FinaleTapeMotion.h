#pragma once
#include "Venue/FinaleTape.h"
#include "Venue/Performer.h"
#include "Venue/VenueTiming.h"
#include <optional>

namespace FinaleTape
{
    inline float Ramp( float t, float from, float to )
    {
        return VenueTiming::Smooth( ( t - from ) / ( to - from ) );
    }

    // The singer stretches an arm across the sofa, nearly drops it laughing, gets it back.
    // This is also the target for the camera hand, just under the lens.
    inline Vector3 SelfieEye( float t )
    {
        const float stretch = Ramp( t, 0.16f, 0.48f );
        const float slip = Ramp( t, 0.66f, 0.73f ) - Ramp( t, 0.73f, 0.86f );
        return { -0.18f - 0.23f * stretch + 0.025f * std::sin( 12.f * t ),
            1.16f + 0.18f * stretch - 0.13f * slip + 0.018f * std::sin( 19.f * t ),
            0.68f + 0.07f * stretch - 0.05f * slip };
    }

    // The camera follows the drummer down the entrance hall, catches both
    // reactions and then follows the pointing hand through the open doors.
    inline float HallRun( float t )
    {
        const float u = std::clamp( t / 0.34f, 0.f, 1.f );
        return ( 1.f - u ) * ( 1.f - u * u );
    }

    inline View Sample( const Cue& cue, float t )
    {
        View shot;
        shot.Recording = &cue;
        switch( cue.Bit )
        {
        case Action::KneeDrums:
        {
            // The drummer notices someone stealing their job. Follow the hands first,
            // catch the look up late, then flinch away from the hand coming at us.
            const float lift = Ramp( t, 0.32f, 0.52f );
            const float dodge = Ramp( t, 0.73f, 0.86f );
            shot.Eye = { -0.22f + 0.32f * dodge, 0.92f + 0.36f * lift, 1.11f - 0.18f * lift + 0.33f * dodge };
            shot.Target = { 0.04f + 0.17f * dodge, 0.64f + 0.51f * lift - 0.14f * dodge, 0.31f - 0.18f * lift };
            shot.Fov = 56.f;
            shot.Lead = 0.70f;
            shot.Roll = -4.f + 5.f * lift + 7.f * dodge - 6.f * Ramp( t, 0.87f, 1.f );
            break;
        }
        case Action::PileIn:
        {
            const float swing = Ramp( t, 0.23f, 0.42f );
            const float recover = Ramp( t, 0.43f, 0.60f );
            shot.Eye = SelfieEye( t );
            shot.Target = { -0.04f - 0.61f * swing + 0.18f * recover, 1.16f - 0.10f * swing + 0.09f * recover, 0.08f };
            shot.Fov = 68.f;
            shot.Lead = 0.06f;
            shot.Roll = 3.f - 10.f * swing + 6.f * recover + 6.f * ( Ramp( t, 0.66f, 0.73f ) - Ramp( t, 0.73f, 0.86f ) );
            break;
        }
        case Action::PoolDare:
        {
            // The camera is IN the pool. We see the shoe start to come up, look
            // for the culprit, get splashed and pop back up on their laugh.
            const float lift = Ramp( t, 0.10f, 0.33f );
            const float recoil = Ramp( t, 0.47f, 0.57f );
            const float dip = recoil - Ramp( t, 0.59f, 0.84f );
            shot.Eye = { 6.00f + 0.26f * lift + 0.25f * dip, 0.21f + 0.28f * lift - 0.42f * dip,
                -8.68f - 0.11f * lift + 0.27f * recoil };
            shot.Target = { 6.34f - 0.11f * dip, 0.10f + 0.61f * lift - 0.39f * dip, -9.40f };
            shot.Roll = -6.f + 8.f * lift - 12.f * dip;
            shot.Fov = 68.f;
            shot.Lead = 0.57f;
            break;
        }
        case Action::LastCup:
        {
            // An earnest close-up of the tournament is interrupted by a toast.
            const float pan = Ramp( t, 0.16f, 0.42f );
            const float clink = Ramp( t, 0.60f, 0.71f ) - Ramp( t, 0.72f, 0.90f );
            shot.Eye = { -9.63f + 0.21f * pan, 1.24f + 0.29f * pan + 0.07f * clink,
                -11.72f - 0.31f * pan + 0.20f * clink };
            shot.Target = { -10.38f + 0.86f * pan, 0.93f + 0.57f * pan - 0.09f * clink, -12.88f };
            shot.Roll = 5.f - 10.f * pan + 11.f * clink + 4.f * Ramp( t, 0.84f, 1.f );
            shot.Fov = 61.f;
            shot.Lead = 0.62f;
            break;
        }
        case Action::CrashIn:
        {
            // A drummer trying to jump out of the top of the picture. The
            // operator follows late and then catches the landing too close.
            const float up = Ramp( t, 0.29f, 0.48f ) - Ramp( t, 0.59f, 0.80f );
            const float bump = Ramp( t, 0.69f, 0.77f ) - Ramp( t, 0.78f, 0.94f );
            const float close = Ramp( t, 0.59f, 0.94f );
            shot.Eye = { 9.96f - 0.30f * close, 1.64f + 0.48f * up - 0.19f * bump + 0.30f * close,
                -15.12f - 0.86f * close };
            shot.Target = { 9.66f, 1.94f + 1.26f * up + 0.20f * close - 0.36f * bump, -16.75f };
            shot.Fov = 67.f;
            shot.Roll = 4.f - 9.f * up + 7.f * bump - 7.f * close;
            shot.Lead = 0.48f;
            break;
        }
        case Action::Soundcheck:
        {
            // Walk in from the picking side, linger down at the strings, miss a little
            // high on the way back up. Stay on one side of the backing mic.
            const float step = Ramp( t, 0.f, 0.66f );
            const float lift = Ramp( t, 0.35f, 0.59f );
            const float settle = Ramp( t, 0.60f, 0.78f );
            shot.Eye = { 0.92f - 0.35f * step, 1.09f + 0.40f * lift, 0.97f - 0.12f * step };
            shot.Target = { 0.02f + 0.11f * lift, 0.94f + 0.68f * lift - 0.22f * settle, 0.24f - 0.16f * lift };
            shot.Fov = 59.f;
            shot.Lead = 0.53f;
            shot.Exposure = -2.1f;
            shot.Glance = Ramp( t, 0.48f, 0.64f ) - Ramp( t, 0.84f, 0.97f );
            shot.Roll = 4.f - 9.f * lift + 6.f * settle;
            break;
        }
        case Action::StickCheck:
        {
            // Lean over the drummer's shoulder from behind the stool. Let the lot
            // open up beyond the sticks as the operator stands up again.
            const float rise = Ramp( t, 0.17f, 0.89f );
            shot.Eye = { 0.64f + 0.11f * rise, 1.49f + 0.34f * rise, -0.45f - 0.19f * rise };
            shot.Target = { 0.14f, 0.94f + 0.40f * rise, 0.58f + 0.53f * rise };
            shot.Fov = 66.f;
            shot.Lead = 0.19f;
            shot.Exposure = -1.65f;
            shot.Glance = Ramp( t, 0.14f, 0.36f ) - Ramp( t, 0.54f, 0.85f );
            shot.Roll = -5.f + 8.f * rise;
            break;
        }
        case Action::Doorway:
        {
            const float run = HallRun( t );
            const float step = 20.f * run;
            const float bounce = 1.f - Ramp( t, 0.23f, 0.36f );
            const float arrive = Ramp( t, 0.16f, 0.46f );
            const float push = Ramp( t, 0.58f, 0.92f );
            shot.Eye = { -0.38f * run + 0.08f * bounce * std::sin( step ) + 0.05f * push,
                1.36f + 0.11f * bounce * std::cos( 2.f * step ) + 0.16f * arrive,
                3.80f + 5.9f * run - 1.34f * arrive - 1.89f * push };
            shot.Target = { 0.52f * run - 0.08f * arrive + 0.08f * push,
                1.08f + 0.40f * arrive + 0.14f * push, -1.12f + 6.f * run };
            shot.Fov = 60.f + 6.f * arrive - 15.f * push;
            shot.Roll = 5.f * bounce * std::sin( step ) - 4.f * arrive + 5.f * push;
            shot.Lead = 0.16f;
            break;
        }
        case Action::HoodSelfie:
        {
            // In the phone's frame, +Z looks back at the singer. Start low on the
            // mic, find the face, then lose the horizon for a beat in the wind.
            const float lift = Ramp( t, 0.03f, 0.18f );
            const float gust = Ramp( t, 0.54f, 0.59f ) - Ramp( t, 0.60f, 0.74f );
            const float settle = Ramp( t, 0.74f, 0.93f );
            shot.Eye = { 0.f, 0.f, 0.f };
            shot.Target = { -0.14f + 0.03f * lift - 0.06f * gust, -0.13f + 0.16f * lift + 0.12f * gust, 0.64f };
            shot.Roll = 5.f - 8.f * lift + 12.f * gust + 5.f * settle;
            shot.Fov = 68.f;
            shot.Lead = 0.55f;
            shot.Exposure = -1.25f;
            break;
        }
        }
        // Small changes of grip under the bigger gestures. No accumulated time or noise
        // state. A seek straight into the laugh must find the hand under the same lens.
        const float phase = 2.7f * static_cast<int>( cue.Bit );
        const float seconds = cue.Bit == Action::Doorway ? 6.41f : cue.Bit == Action::HoodSelfie ? 9.4f :
            cue.Bit == Action::StickCheck ? 1.6f : cue.Bit == Action::Soundcheck ? 3.21f
            : cue.Bit == Action::CrashIn ? 2.3f : cue.Bit == Action::PoolDare || cue.Bit == Action::LastCup ? 2.9f : 4.5f;
        const float s = t * seconds;
        if( cue.Bit != Action::PileIn && cue.Bit != Action::HoodSelfie && cue.Bit != Action::Doorway )
            shot.Eye += Vector3( 0.025f * std::sin( 4.5f * s + phase ), 0.018f * std::sin( 8.7f * s ), 0.f );
        shot.Target += Vector3( 0.024f * std::sin( 5.2f * s + phase ), 0.019f * std::sin( 7.4f * s + phase ), 0.f );
        shot.Roll += 1.18f * std::sin( 3.8f * s + phase ) + 0.36f * std::sin( 11.2f * s );
        return shot;
    }

    inline void DoorwayPose( int member, float t, Performer::Pose& pose )
    {
        if( member == VenueData::Drums )
        {
            // Six footfalls. Derive the stride from distance so the feet slow
            // with the body. Pivot toward the phone on the last footfall.
            const float remaining = HallRun( t ) * 5.48f;
            const float phase = glm::radians( 1080.f ) * remaining / 5.48f;
            const float stride = 1.f - Ramp( t, 0.24f, 0.35f );
            const float turn = Ramp( t, 0.29f, 0.43f );
            const float gasp = Ramp( t, 0.36f, 0.46f );
            const float yaw = -180.f + 136.f * turn;
            const float angle = glm::radians( yaw );
            const float wave = std::cos( phase );
            pose.Heading = yaw;
            pose.Offset = { 0.f, 0.065f * stride * wave * wave, remaining };
            pose.Crouch = 0.12f * stride + 0.08f * gasp;
            pose.Lean = 18.f * stride + 14.f * gasp;
            pose.HeadTurn = 34.f * ( Ramp( t, 0.22f, 0.30f ) - turn ) + 9.f * gasp;
            pose.Nod = -pose.Lean - 6.f * gasp;
            pose.HeadTilt = 5.f * gasp;
            pose.Mouth = 0.3f + 0.68f * gasp;
            for( int i : { 0, 1 } )
            {
                const float s = i ? 1.f : -1.f;
                const float lift = std::max( 0.f, s * wave ) * stride;
                const float swing = s * std::sin( phase ) * stride;
                auto& foot = pose.Legs[i];
                foot.Reach = true;
                foot.Yaw = yaw;
                foot.Target = { s * 0.15f * std::cos( angle ), 0.27f * lift,
                    remaining + 0.37f * swing - s * 0.15f * std::sin( angle ) };
                foot.Pole = { std::sin( angle ), 0.4f, std::cos( angle ) };
                foot.Toe = 32.f * lift;
                pose.Arms[i] = { 6.f + 41.f * swing, 12.f + 14.f * gasp, 24.f + 58.f * stride };
            }
        }
        else if( member == VenueData::Bass )
        {
            // Turn to the late arrival with an open mouth. Leave the finger
            // pointing out into the street even when the head turns back.
            const float notice = Ramp( t, 0.10f, 0.32f );
            const float point = Ramp( t, 0.24f, 0.40f ) - Ramp( t, 0.63f, 0.74f );
            const float glance = Ramp( t, 0.52f, 0.65f );
            pose.Lean = 8.f + 11.f * point;
            pose.HeadTurn = 54.f - 67.f * notice + 65.f * glance;
            pose.HeadTilt = 12.f * point;
            pose.Nod = -10.f - pose.Lean;
            pose.Mouth = 0.14f + 0.86f * notice;
            auto& hand = pose.Arms[1];
            hand.Reach = hand.FollowReach = true;
            hand.Grip = 0.93f;
            hand.Point = true;
            hand.Pole = { 0.f, -1.f, 0.3f };
            hand.Target = { 0.37f + 0.44f * point, 0.94f + 0.38f * point, 0.25f - 0.30f * point };
            hand.Fingers = { 1.f, 0.25f, -0.10f };
            hand.Palm = { 0.f, -1.f, 0.f };
        }
        else if( member == VenueData::Vocals || member == -1 )
        {
            const bool singer = member == VenueData::Vocals;
            const float close = Ramp( t, singer ? 0.58f : 0.64f, 0.96f );
            pose.Bow = 11.f * close;
            pose.Lean = 4.f + 12.f * close;
            pose.HeadTilt = 12.f * close;
            pose.Nod = ( singer ? 4.f : -7.f ) - pose.Bow - pose.Lean;
            // Their palms meet halfway across the 76 cm gap. Anchor the
            // clasp in front of the couple as their shoulders come forward.
            auto& hand = pose.Arms[singer ? 0 : 1];
            const float side = singer ? -1.f : 1.f;
            hand.Reach = true;
            hand.Target = { side * 0.23f, 1.04f + 0.14f * close - side * 0.035f, 0.365f };
            hand.Pole = { side * 0.4f, -1.f, 0.f };
            hand.Fingers = { 0.f, 0.f, 1.f };
            hand.Palm = { 0.f, side, 0.f };
            hand.Grip = 0.4f;
        }
    }

    inline void Pose( Action bit, int member, float t, Performer::Pose& pose, std::optional<float> vocalMouth = {} )
    {
        if( bit == Action::Doorway )
        {
            DoorwayPose( member, t, pose );
        }
        else if( bit == Action::HoodSelfie && member == VenueData::Vocals )
        {
            // Catch the lens, check the road on the bump, then sing straight
            // back at the phone. Keep the moving body's stance and both grips.
            const float look = Ramp( t, 0.05f, 0.22f ) - Ramp( t, 0.48f, 0.56f ) + Ramp( t, 0.67f, 0.80f );
            pose.HeadTurn = -6.f - 37.f * look;
            pose.Nod -= 13.f * look;
            pose.HeadTilt = 6.f * look - 11.f * ( Ramp( t, 0.53f, 0.58f ) - Ramp( t, 0.59f, 0.72f ) );
            pose.Mouth = vocalMouth.value_or( 0.46f + 0.23f * look + 0.18f * std::sin( 47.f * t ) );
        }
        else if( bit == Action::KneeDrums && member == VenueData::Bass )
        {
            const float caught = Ramp( t, 0.27f, 0.38f );
            const float swat = Ramp( t, 0.64f, 0.77f ) - Ramp( t, 0.79f, 0.96f );
            const float laugh = std::sin( 38.f * t ) * caught;
            pose.Lean = 14.f - 10.f * caught + 18.f * swat + 3.f * laugh;
            pose.HeadTurn = -7.f - 10.f * caught + 18.f * swat;
            pose.Nod = 23.f - 32.f * caught - 9.f * swat;
            pose.HeadTilt = 9.f * caught;
            pose.Mouth = caught * 0.38f + 0.16f * laugh;
            for( int i : { 0, 1 } )
            {
                auto& arm = pose.Arms[i];
                const float tap = 0.5f + ( i ? 0.5f : -0.5f ) * std::cos( 54.f * t );
                arm.Target.y += 0.135f * tap * ( 1.f - caught );
            }
            auto& hand = pose.Arms[0];
            hand.Target = glm::mix( hand.Target, glm::vec3( -0.11f, 1.18f, 0.83f ), swat );
            hand.Palm = { 0.f, swat - 1.f, swat };
            hand.Fingers = { 0.f, swat, 1.f - swat };
            hand.FollowReach = true;
        }
        else if( bit == Action::PileIn )
        {
            const float doubleTake = Ramp( t, 0.12f, 0.31f );
            const float laugh = Ramp( t, 0.46f, 0.61f );
            const float bounce = laugh * std::sin( 39.f * t );
            if( member == VenueData::Vocals )
            {
                pose.Lean = 7.f + 9.f * doubleTake + 2.f * bounce;
                pose.Turn = -9.f * doubleTake;
                pose.HeadTurn = -14.f - 33.f * doubleTake + 24.f * laugh;
                pose.HeadTilt = -8.f + 5.f * bounce;
                pose.Nod = -6.f - 17.f * doubleTake;
                pose.Mouth = vocalMouth.value_or( 0.12f + 0.41f * laugh + 0.16f * bounce );
                auto& grip = pose.Arms[0];
                grip.FollowReach = true;
                grip.Target = SelfieEye( t ).InternalVector - glm::vec3( 0.f, 0.19f, 0.f );
                grip.Pole = { -0.6f, -1.f, 0.f };
                grip.Grip = 0.82f;
                grip.Palm = { 1.f, 0.f, 0.f };
                grip.Fingers = { 0.f, 0.f, 1.f };
            }
            else if( member == VenueData::Guitar || member == VenueData::Bass )
            {
                // The guitarist steals the frame first. The bassist arrives late and
                // throws a hand in the air from the far end of the couch.
                const bool bass = member == VenueData::Bass;
                const float in = bass ? Ramp( t, 0.39f, 0.58f ) : doubleTake;
                pose.Side = ( bass ? 17.f : 9.f ) * in;
                pose.Lean = -9.f + ( bass ? 23.f : 32.f ) * in - 4.f * bounce;
                pose.HeadTurn = ( bass ? 46.f : 24.f ) - 11.f * in;
                pose.HeadTilt = ( bass ? -7.f : 12.f ) * in;
                pose.Nod = -pose.Lean - 12.f * in;
                pose.Mouth = ( bass ? 0.38f : 0.62f ) * in - 0.14f * bounce;
                if( bass )
                {
                    auto& wave = pose.Arms[0];
                    wave.Target = glm::mix( wave.Target, glm::vec3( -0.19f + 0.12f * bounce, 1.58f, 0.24f ), in );
                    wave.FollowReach = true;
                    wave.Fingers = { 0.f, in, 1.f - in };
                    wave.Palm = { 0.f, in - 1.f, in };
                }
            }
        }
    }
}
