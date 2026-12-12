#include <doctest/doctest.h>

#include "Venue/Director.h"

#include <cmath>

// The traced black hole of a VenueLens (Docs/Venue-Authoring.md): how much of the sky its black
// takes for a camera hovering at a distance, and the distance a story's cross_ flag asks for.

TEST_CASE( "VenueLens: a hole's black is half the sky from its photon sphere and all of it at the horizon" )
{
    const float pi = 3.14159265f;
    // From far off: sqrt(27)/2 horizon radii across, as an angle.
    CHECK( Director::HoleShadowAngle( 100.f ) == doctest::Approx( std::asin( 2.5980762f / 100.f * std::sqrt( 0.99f ) ) ) );
    CHECK( Director::HoleShadowAngle( 1.5f ) == doctest::Approx( pi * 0.5f ).epsilon( 0.001 ) );
    CHECK( Director::HoleShadowAngle( 1.f ) == doctest::Approx( pi ).epsilon( 0.001 ) );
    // It only grows on the way down.
    float last = 0.f;
    for( float distance = 60.f; distance >= 1.f; distance *= 0.97f )
    {
        const float angle = Director::HoleShadowAngle( distance );
        CHECK( angle > last );
        last = angle;
    }
}


TEST_CASE( "VenueLens: the distance for an angle gives that angle back" )
{
    for( float degrees = 2.f; degrees < 179.f; degrees += 7.f )
    {
        const float angle = degrees * 3.14159265f / 180.f;
        const float distance = Director::HoleDistanceFor( angle );
        CHECK( distance >= 1.f );
        CHECK( Director::HoleShadowAngle( distance ) == doctest::Approx( angle ).epsilon( 0.002 ) );
    }
    // Outside the photon sphere under a right angle, inside it over one.
    CHECK( Director::HoleDistanceFor( 1.f ) > 1.5f );
    CHECK( Director::HoleDistanceFor( 2.f ) < 1.5f );
}
