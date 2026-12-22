#pragma once
#include <glm/gtc/quaternion.hpp>

// Both calculations use the chest's axes. Side is -1 for the left arm, +1 for the right.
namespace ArmReach
{
    // Travel from the resting shoulder socket to the palm, in metres. The collarbone
    // rolls forward on an extended reach and lifts as the hand passes the shoulder.
    inline glm::quat Collar( float inSide, const glm::vec3& inReach )
    {
        const float high = glm::smoothstep( -0.19f, 0.56f, inReach.y );
        const float forward = glm::smoothstep( 0.03f, 0.57f, inReach.z );
        const float back = glm::smoothstep( 0.05f, 0.32f, -inReach.z );
        const float lift = 30.f * high + 5.f * forward - 4.f * glm::smoothstep( 0.25f, 0.6f, -inReach.y );
        const float roll = 23.f * forward - 10.f * back;
        return glm::angleAxis( glm::radians( -inSide * roll ), glm::vec3( 0.f, 1.f, 0.f ) )
            * glm::angleAxis( glm::radians( inSide * lift ), glm::vec3( 0.f, 0.f, 1.f ) );
    }

    // Carry the elbow's preferred outward/downward bend from a forward reach to
    // the wrist direction. A fixed pole can flip when a hand swings past it.
    inline glm::vec3 Bend( float inSide, const glm::vec3& inReach, const glm::vec3& inPole )
    {
        const glm::vec3 ahead( 0.f, 0.f, 1.f );
        const glm::vec3 direction = glm::dot( inReach, inReach ) > 1e-8f ? glm::normalize( inReach ) : ahead;
        const float high = glm::smoothstep( 0.f, 0.85f, direction.y );
        const glm::vec3 bend( inPole.x + inSide * 0.6f * high, inPole.y * ( 1.f - 0.85f * high ), 0.f );
        // Shortest rotation from +z, applied to a vector in its perpendicular plane.
        if( direction.z < -0.999f ) return bend;
        return bend - ( ahead + direction ) * ( glm::dot( bend, direction ) / ( 1.f + direction.z ) );
    }
}
