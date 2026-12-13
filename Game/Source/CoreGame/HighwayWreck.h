#pragma once
#include <Math/Quaternion.h>
#include <Math/Vector3.h>
#include <algorithm>
#include <cmath>

// The note highway coming apart in a story song (the hud_decays and meter_taken story flags;
// Docs/Gameplay-Note-Highway.md → The highway falls in). Each piece of it (a stretch of a lane,
// a divider, a pad, a meter's housing and lights, the strike bar) is torn off once nothing more
// will come down it: it strains and rattles, lets go, and falls toward where what pulls at the
// venue is on the picture, spinning, swirling in and speeding up, drawn out toward it.
//
// All of it is a function of the song clock (when each piece lets go, and how long ago that
// was), so a pause holds it and a seek back puts the pieces back.
namespace HighwayWreck
{
    // How long a piece strains and rattles before it lets go (s), and how far it shakes (units).
    constexpr float kStrainSeconds = 0.45f;
    constexpr float kStrainShake = 0.05f;
    // How long a piece is on its way once it has let go (s): this, up to kFlightSpread more.
    constexpr float kFlightSeconds = 1.7f;
    constexpr float kFlightSpread = 0.9f;
    // How far out from the highway's camera it is going (units): far enough that the camera's
    // fog has it before it gets there.
    constexpr float kReach = 110.f;
    // A lane's stretch lets go this long after its last note has passed it (s); its pad this long
    // after its last note (past the Good window, so the note can still be hit).
    constexpr float kAfterPass = 0.12f;
    constexpr float kAfterLast = 0.22f;
    // What has nothing left to carry when the flag lands goes first: a lane at a time, from this
    // long after it, this far apart, each crumbling from its far end to the strike bar over
    // kCrumbleSeconds.
    constexpr float kIdleFirst = 0.6f;
    constexpr float kIdleApart = 0.55f;
    constexpr float kCrumbleSeconds = 0.5f;
    // The stretches a lane is cut into, in units ahead of the strike bar (the last runs to the
    // far end): the near highway in short lengths, the fogged far end in one.
    constexpr float kCutLength = 4.f;
    constexpr float kCutReach = 40.f;
    // The glow a piece has gained by the end of its way (added to its own): the disk's light.
    inline const Vector3 kHeat = Vector3( 0.9f, 0.45f, 0.16f );

    // A piece's own number, 0..1, from its index: what makes each one fly its own way.
    inline float Seed( int inIndex )
    {
        const float s = std::sin( static_cast<float>( inIndex ) * 12.9898f + 4.1414f ) * 43758.5453f;
        return s - std::floor( s );
    }


    inline float FlightSeconds( float inSeed )
    {
        return kFlightSeconds + kFlightSpread * inSeed;
    }


    // When a stretch of a lane inNear units ahead of the strike bar lets go: once the lane's last
    // note (inLastNote, song s) has passed it, and not before the flag landed (inLands) and this
    // lane's turn has come (inTurn: when its crumbling starts). inShare is where the stretch is
    // along the lane, 0 at the far end to 1 at the strike bar: the far end crumbles first.
    inline float LetGoAt( float inLastNote, float inNear, float inUnitsPerSecond, float inTurn, float inShare )
    {
        const float passed = inLastNote - std::max( inNear, 0.f ) / std::max( inUnitsPerSecond, 0.01f ) + kAfterPass;
        return std::max( passed, inTurn + kCrumbleSeconds * std::clamp( inShare, 0.f, 1.f ) );
    }


    struct Pose
    {
        Vector3 Position;
        Quaternion Rotation;
        // How far it is drawn out toward where it is going (StandardMaterial::SetStretch's amount).
        float Stretch = 0.f;
        // Off its rest: straining or on its way.
        bool Moved = false;
        // Gone: past the end of its flight.
        bool Gone = false;
    };


    // Where a piece is inSince seconds after it let go (negative: before; it strains for the last
    // kStrainSeconds of that), resting at inRest / inRestRotation and falling toward inTarget (the
    // same space as inRest).
    inline Pose PoseAt( const Vector3& inRest, const Quaternion& inRestRotation, const Vector3& inTarget, float inSince, float inSeed )
    {
        Pose pose;
        pose.Position = inRest;
        pose.Rotation = inRestRotation;
        if( inSince < -kStrainSeconds )
        {
            return pose;
        }
        pose.Moved = true;
        const Vector3 toward = inTarget - inRest;
        const float distance = std::max( toward.Length(), 0.001f );
        const Vector3 along = toward * ( 1.f / distance );
        // An axis of its own to spin and rattle about.
        const float a = inSeed * 6.2831853f;
        const Vector3 spinAxis = Vector3( std::cos( a ), 0.6f + inSeed, std::sin( a * 1.7f ) ).Normalized();
        if( inSince < 0.f )
        {
            // Straining: a shake that grows, and a lean toward the pull.
            const float s = 1.f + inSince / kStrainSeconds;
            const float shake = kStrainShake * s * s;
            const float t = inSince + inSeed * 10.f;
            pose.Position = inRest + Vector3( std::sin( t * 67.f ), 0.6f * std::sin( t * 59.f + 1.3f ), std::sin( t * 73.f + 2.1f ) ) * shake + along * ( 0.08f * s * s );
            pose.Rotation = Quaternion::AngleAxis( 0.06f * s * s * std::sin( t * 61.f ), spinAxis ) * inRestRotation;
            return pose;
        }
        const float flight = FlightSeconds( inSeed );
        const float u = inSince / flight;
        if( u >= 1.f )
        {
            pose.Gone = true;
            return pose;
        }
        // A kick off the deck (up, and out to its own side), then pulled in, faster and faster.
        const Vector3 side = along.Cross( Vector3::Up ).Length() > 0.01f ? along.Cross( Vector3::Up ).Normalized() : Vector3( 1.f, 0.f, 0.f );
        const Vector3 lift = along.Cross( side ).Normalized();
        const Vector3 pop = ( Vector3::Up * 0.7f + side * ( ( inSeed - 0.5f ) * 1.4f ) ) * ( 1.f - std::exp( -inSince * 5.f ) );
        const float f = std::pow( u, 2.2f );
        const Vector3 straight = inRest + pop + ( inTarget - inRest - pop ) * f;
        // It swirls in round the line to the pull, widest halfway.
        const float turn = a + 6.2831853f * ( 1.2f + inSeed ) * f;
        const float radius = 3.2f * 4.f * f * ( 1.f - f );
        pose.Position = straight + ( side * std::cos( turn ) + lift * std::sin( turn ) ) * radius;
        const float spin = ( 2.5f + 4.f * inSeed ) * ( inSince + 1.4f * inSince * inSince );
        pose.Rotation = Quaternion::AngleAxis( spin, spinAxis ) * inRestRotation;
        pose.Stretch = 3.5f * u * u;
        return pose;
    }
}
