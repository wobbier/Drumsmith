#include "Hideout/HangoutMotion.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float kPi = 3.14159265f;

    glm::quat Yaw( float inDegrees )
    {
        return glm::angleAxis( glm::radians( inDegrees ), glm::vec3( 0.f, 1.f, 0.f ) );
    }

    void Reach( Performer::Arm& outArm, const glm::vec3& inTarget, const glm::vec3& inPole,
        const glm::vec3& inFingers, const glm::vec3& inPalm, float inGrip )
    {
        outArm.Reach = true;
        outArm.Target = inTarget;
        outArm.Pole = inPole;
        outArm.Fingers = inFingers;
        outArm.Palm = inPalm;
        outArm.Grip = inGrip;
    }

    // After a few seconds of playing the bassist gets to their feet for a
    // phrase. Give the next run some room before they get up again.
    float GetUp( HangoutMotion::State& ioState, float dt, bool inPreview )
    {
        constexpr float cooldown = 9.f;
        if( ioState.JamLeft > 0.f )
        {
            ioState.JamLeft = std::max( 0.f, ioState.JamLeft - dt );
            if( inPreview || ioState.Energy < 0.14f ) ioState.JamLeft = std::min( ioState.JamLeft, cooldown );
        }
        else
        {
            ioState.PlayingFor = !inPreview && ioState.Energy > 0.38f ? ioState.PlayingFor + dt : 0.f;
            if( ioState.PlayingFor >= 3.5f )
            {
                ioState.PlayingFor = 0.f;
                ioState.JamLeft = cooldown + 6.f;
            }
        }
        const float rate = ioState.JamLeft > cooldown ? 1.05f : inPreview ? -2.2f : -0.95f;
        ioState.Rise = std::clamp( ioState.Rise + dt * rate, 0.f, 1.f );
        return ioState.Rise;
    }
}


HangoutMotion::Frame HangoutMotion::Animate( State& ioState, const Music& inMusic, float inTime, float inDeltaTime,
    std::string_view inSeat, HideoutMember::Rest inHow, float inHeight, bool inPhone, const glm::vec3& inLookAt, bool inPreview )
{
    using Rest = HideoutMember::Rest;
    const bool bass = inSeat == "bass";
    const bool keys = inSeat == "keys";
    const bool singer = inSeat == "vocals";
    const bool floor = inHow == Rest::Floor;
    const bool rocking = floor && !inPhone && inSeat == "guitar";
    const bool perch = inHow == Rest::Perch;
    // Keep their individual timing when a new member joins or the room changes.
    const float phase = bass ? 0.f : keys ? 1.7f : singer ? 3.3f : 4.8f;
    const float t = inTime + 2.3f * phase;
    const float breath = std::sin( 1.45f * t );
    const float shift = std::sin( 0.53f * t + 0.6f * std::sin( 0.87f * t ) );

    // A real strike catches their attention even with the radio paused. Hold
    // the look longer than the physical response, including between hits.
    const float dt = std::max( 0.f, inDeltaTime );
    auto follow = [dt]( float& ioValue, float inTarget, float inRate ) {
        ioValue += ( inTarget - ioValue ) * ( 1.f - std::exp( -dt * inRate ) );
    };
    ioState.Hit = std::max( inMusic.Strike, ioState.Hit * std::exp( -dt * 6.f ) );
    follow( ioState.Attention, ioState.Hit, ioState.Hit > ioState.Attention ? 10.f : 0.95f );
    const float drive = std::clamp( inMusic.Level * 2.f + inMusic.Drums * 0.85f, 0.f, 1.f );
    follow( ioState.Energy, std::max( drive, ioState.Attention ), 3.f );
    const float energy = ioState.Energy;
    // A smooth stroke across the beat boundary. Bass plays in half time,
    // keys anticipate it a little and the singer hangs back.
    const float beat = inMusic.Beat + ( keys ? 0.05f : singer ? -0.08f : 0.f );
    const float pulse = 0.5f + 0.5f * std::cos( beat * kPi * ( bass ? 1.f : 2.f ) );
    follow( ioState.Dip, std::max( drive * pulse, ioState.Hit ), 18.f );
    follow( ioState.Swing, drive * std::sin( beat * kPi * 0.5f + phase ), 9.f );
    const float dip = ioState.Dip;
    const float swing = ioState.Swing;

    const float rise = bass && !inPhone && ( perch || inHow == Rest::Lounge ) ? GetUp( ioState, dt, inPreview ) : 0.f;
    const float up = glm::smoothstep( 0.25f, 1.f, rise );
    const float seatHeight = glm::mix( inHeight, 0.79f - 0.055f * dip, up );
    const float eyes = inHow == Rest::Stand ? 1.65f : seatHeight + 0.82f;
    const bool hasTarget = inLookAt != glm::vec3( 0.f );
    const glm::vec3 toKit = inLookAt - glm::vec3( 0.f, eyes, 0.f );
    const float turn = hasTarget ? std::clamp( glm::degrees( std::atan2( toKit.x, toKit.z ) ), -70.f, 70.f ) : 28.f;
    const float pitch = hasTarget ? std::clamp( glm::degrees( std::atan2( -toKit.y, std::hypot( toKit.x, toKit.z ) ) ), -25.f, 30.f ) : 0.f;
    const float glance = glm::smoothstep( 0.2f, 0.92f, std::sin( t * 0.62f + 0.7f * shift ) );
    const float watch = std::max( glance, std::min( 1.f, ioState.Attention * 1.6f + energy * ( inPhone ? 0.4f : 0.73f ) ) );
    const float clip = glm::smoothstep( 0.54f, 0.95f, std::sin( t * 0.38f + phase ) );
    follow( ioState.Film, inPhone && hasTarget && !inPreview ? clip * glm::smoothstep( 0.17f, 0.65f, energy ) : 0.f, 4.f );
    const float film = ioState.Film;
    const float listen = std::max( watch, film );

    Frame frame;
    Performer::Pose& pose = frame.Pose;
    pose.Seated = inHow != Rest::Stand;
    pose.SeatHeight = floor ? std::min( inHeight, 0.1f ) : seatHeight;
    pose.Side = 3.f * shift + 5.f * swing;
    pose.Turn = turn * ( 0.29f * listen + 0.34f * film ) + 3.f * swing;
    pose.HeadTurn = turn * listen - pose.Turn + 4.f * shift;
    pose.HeadTilt = 4.f * shift - 4.f * swing;
    if( floor )
    {
        pose.Bow = inPhone ? 2.f : -10.f;
        pose.Lean = -6.f + breath + 7.f * listen;
    }
    else if( perch )
    {
        pose.Bow = 13.f - 6.f * listen;
        pose.Lean = 10.f + 2.f * breath;
    }
    else if( pose.Seated )
    {
        pose.Lean = -8.f + 2.f * breath + 12.f * listen;
    }
    else
    {
        pose.Thrown.x = 0.05f * shift;
        pose.Side -= 6.f * shift;
        pose.Lean = breath;
        pose.Crouch = 0.04f * dip;
    }
    if( rise > 0.f )
    {
        // Lean over the knees before pushing up. Keep the hip height explicit
        // throughout so the same two planted foot targets carry the descent.
        const float forward = glm::smoothstep( 0.f, 0.85f, rise );
        pose.Offset.z = forward * ( perch ? 0.34f : 0.40f );
        pose.Offset.x = up * 0.055f * swing;
        pose.Bow = pose.Bow * ( 1.f - forward ) + 29.f * std::sin( rise * kPi );
        pose.Lean = glm::mix( pose.Lean, 3.f, up );
        pose.Side += 6.f * swing * up;
    }
    pose.Lean += ( bass ? 9.f : 5.f ) * dip * ( 1.f - film );
    // Counter the trunk's angle so a reclining member actually looks down at
    // the screen, and someone leaning over their knees can see the drummer.
    const float restPitch = inPhone ? 37.f + 2.f * breath : perch ? 17.f : 6.f;
    pose.Nod = glm::mix( restPitch, pitch, listen ) - pose.Bow - pose.Lean
        + ( 14.f * dip - 4.f * energy ) * ( 1.f - film );
    if( rocking ) pose.Nod += 20.f * dip - 5.f * energy;
    if( singer ) pose.Mouth = energy * listen * ( 0.35f + 0.32f * std::sin( 12.f * t ) );

    const int tappingFoot = keys || rocking ? 0 : 1;
    for( int i = 0; i < 2; ++i )
    {
        const float s = i == 0 ? -1.f : 1.f;
        Performer::Leg& leg = pose.Legs[i];
        if( pose.Seated )
        {
            // On the couch the knees clear the front edge, even at the
            // bottom of the heel tap. Keep the ball of the foot planted.
            leg.Reach = true;
            leg.Target = glm::vec3( s * ( floor ? 0.23f : 0.16f ), 0.f,
                floor ? 0.43f + 0.08f * i : perch ? 0.37f : 0.41f + 0.05f * i );
            leg.Pole = glm::vec3( s * ( floor ? 0.5f : 0.23f ), 1.f, floor ? 0.6f : 1.f );
            leg.Yaw = s * 9.f;
            if( i == tappingFoot && ( !floor || rocking ) ) leg.Toe = 19.f * dip;
        }
        else
        {
            leg.Spread = 5.f - 2.f * shift * s;
        }
        if( inPhone ) continue;

        Performer::Arm& arm = pose.Arms[i];
        if( floor )
        {
            // Lean back on both open hands. Keep the beat in the head and heel.
            Reach( arm, { s * 0.26f, 0.03f, -0.16f }, { s * 0.65f, 0.f, -1.f },
                { s * 0.9f, 0.f, -0.5f }, { 0.f, -1.f, 0.f }, 0.05f );
        }
        else if( pose.Seated )
        {
            // Alternating thigh taps. Keys play close together, bass lifts
            // the picking hand further on the backbeat.
            const float lift = i == 1 ? energy - dip : dip;
            const float tap = std::max( 0.f, lift ) * ( keys ? 0.09f : 0.15f );
            const float height = std::max( seatHeight, 0.43f ) + 0.075f + tap;
            const glm::vec3 hand( s * ( keys ? 0.115f : 0.16f ), height, glm::mix( perch ? 0.36f : 0.26f, 0.15f, up ) );
            Reach( arm, pose.Offset + hand,
                { s * 0.45f, -0.8f, -0.45f }, { -s * 0.28f, -0.25f, 1.f }, { 0.f, -1.f, 0.f }, 0.18f );
            if( bass && i == 0 )
            {
                // Cheer on a busy run. Keep the fist on the outside of the
                // face and bring it down on the same beat as the head.
                const float cheer = std::max( up, glance * glm::smoothstep( 0.38f, 0.78f, energy ) );
                const glm::vec3 raised( -0.24f, seatHeight + 0.85f + 0.13f * up - 0.18f * dip, 0.34f );
                arm.Target = glm::mix( arm.Target, pose.Offset + raised, cheer );
                arm.Fingers = glm::mix( arm.Fingers, glm::vec3( 0.2f, 1.f, 0.1f ), cheer );
                arm.Palm = glm::mix( arm.Palm, glm::vec3( 0.8f, 0.f, -0.6f ), cheer );
                arm.Grip += 0.77f * cheer;
            }
        }
        else
        {
            arm.Raise = 6.f + 2.f * breath + s * swing * 12.f;
            arm.Elbow = 18.f + 32.f * dip;
        }
    }

    if( inPhone )
    {
        const float aim = glm::mix( pose.Turn * 0.6f, turn, film );
        const float tilt = glm::mix( restPitch + 11.f * watch, pitch, film );
        const glm::quat yaw = Yaw( aim );
        frame.Device.Rotation = yaw * glm::angleAxis( glm::radians( tilt ), glm::vec3( 1.f, 0.f, 0.f ) );
        const float read = floor ? 0.02f : -0.055f;
        frame.Device.Centre = yaw * glm::vec3( 0.f, glm::mix( read - 0.105f * watch, 0.195f, film ) + 0.012f * breath, 0.43f );
    }
    return frame;
}


void HangoutMotion::HoldPhone( Frame& ioFrame, const glm::vec3& inShoulderCentre, bool inPaws )
{
    Phone& phone = ioFrame.Device;
    phone.Centre += inShoulderCentre;
    // Grip the lower sides with thumbs on the display and fingers curling
    // around the back. Leave the upper part of the case clear of both hands.
    for( int i = 0; i < 2; ++i )
    {
        const float s = i == 0 ? -1.f : 1.f;
        const float padding = inPaws ? 0.047f : 0.02f;
        const glm::vec3 edge( s * ( kPhoneWidth * 0.5f + padding ), -0.045f, 0.f );
        const glm::quat& q = phone.Rotation;
        Reach( ioFrame.Pose.Arms[i], phone.Centre + q * edge,
            Yaw( ioFrame.Pose.Turn ) * glm::vec3( s * 0.27f, -1.f, -0.18f ),
            q * glm::vec3( -s * 0.26f, 0.76f, 0.86f ), q * glm::vec3( -s * 0.85f, -0.25f, -0.49f ), 0.52f );
    }
}
