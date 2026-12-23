#pragma once
#include <algorithm>
#include <cmath>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace WindMotion
{
    // Soft limit for both highway speeds and a much faster dive. A sheltered spot
    // attenuates the velocity before this step so a breeze still moves the ears.
    inline glm::vec3 Load( const glm::vec3& inVelocity )
    {
        constexpr float kSpeed = 36.f;
        return inVelocity / std::sqrt( kSpeed * kSpeed + glm::dot( inVelocity, inVelocity ) );
    }

    // Turbulence at the performer, quicker than the venue's gusts. Each suit has
    // its own phase, and sampling on the song clock also works when scrubbing.
    inline float Flutter( float inSeconds, float inPhase )
    {
        return 0.6f * std::sin( 19.f * inSeconds + inPhase ) + 0.4f * std::sin( 32.f * inSeconds - 2.f * inPhase );
    }

    // Degrees in head space. A crosswind lays both ears to the same side.
    inline glm::vec3 Ear( const glm::vec3& inWind, float inFlutter, float inSide )
    {
        const float sweep = ( 28.f + 7.f * inFlutter ) * inWind.z;
        const float spread = 7.f * std::abs( inWind.z ) - 10.f * inWind.y;
        return { sweep, -4.f * inWind.x, -24.f * inWind.x - inSide * spread };
    }

    // The brush hangs down and behind the hips. A headwind lifts it, a
    // tailwind fans it out beside the leg instead of folding it through the seat.
    inline glm::vec3 Tail( const glm::vec3& inWind, float inFlutter )
    {
        const float lift = 24.f * inWind.y + 15.f * std::max( -inWind.z, 0.f );
        const float wag = -21.f * inWind.x + 13.f * std::max( inWind.z, 0.f );
        return { lift + 3.f * inFlutter * inWind.z, wag, 0.f };
    }
}
