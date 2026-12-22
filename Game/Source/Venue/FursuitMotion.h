#pragma once
#include <algorithm>
#include <cmath>
#include <glm/vec3.hpp>
#include <glm/geometric.hpp>

namespace Fursuit
{
    // The padded chin swings about a hinge just behind the smile. Follow the
    // vocal note's attack quickly and let the jaw close a little more slowly.
    struct JawMotion
    {
        float Target = 0.f;
        float Open = -1.f;

        float Pitch( float inSeconds, bool inReset )
        {
            const float goal = std::clamp( Target, 0.f, 1.f );
            if( Open < 0.f || inReset || inSeconds > 0.2f )
            {
                Open = goal;
            }
            else if( inSeconds > 0.f )
            {
                const float rate = goal > Open ? 48.f : 30.f;
                Open += ( goal - Open ) * ( 1.f - std::exp( -rate * inSeconds ) );
                if( std::fabs( goal - Open ) < 0.001f ) Open = goal;
            }
            return 22.f * Open;
        }
    };

    // Follow an animated point in performer space. Substeps interpolate the input too,
    // so a slow frame doesn't look like one sudden kick followed by a stationary pose.
    struct Spring
    {
        glm::vec3 Last{ 0.f };
        glm::vec3 Position{ 0.f };
        glm::vec3 Velocity{ 0.f };
        bool Started = false;

        glm::vec3 Follow( const glm::vec3& inTarget, float inSeconds, float inFrequency, bool inReset )
        {
            if( !Started || inReset || inSeconds > 0.2f || glm::distance( Last, inTarget ) > 0.42f )
            {
                Last = Position = inTarget;
                Velocity = glm::vec3( 0.f );
                Started = true;
            }
            if( inSeconds <= 0.f || inSeconds > 0.2f ) return Position - Last;
            const int steps = std::max( 1, static_cast<int>( std::ceil( inSeconds * 120.f ) ) );
            const float dt = inSeconds / steps;
            const float omega = 6.2831853f * inFrequency;
            for( int i = 1; i <= steps; ++i )
            {
                const glm::vec3 goal = Last + ( inTarget - Last ) * ( static_cast<float>( i ) / steps );
                Velocity += dt * ( ( goal - Position ) * ( omega * omega ) - Velocity * ( 1.16f * omega ) );
                Position += dt * Velocity;
            }
            Last = inTarget;
            return Position - Last;
        }
    };
}
