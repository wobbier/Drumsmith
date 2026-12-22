#include <doctest/doctest.h>

#include "Venue/Director.h"

#include <cmath>

// The glow on a close subject (Docs/Venue-and-Band.md, The glow up close): how much of the
// picture's height a member takes, and how far that takes the director's bloom down.

TEST_CASE( "VenueCloseGlow: the picture's height at a point follows the lens and the distance" )
{
    const Vector3 eye( 0.f, 1.5f, 0.f );
    const Vector3 target( 0.f, 1.5f, 10.f );
    const float aspect = 16.f / 9.f;
    const float half = std::tan( 20.f * 3.14159265f / 180.f );
    CHECK( Director::FramedHeight( eye, target, 40.f, aspect, Vector3( 0.f, 1.5f, 5.f ) ) == doctest::Approx( 10.f * half ) );
    // Twice as far, the picture is twice as tall there.
    CHECK( Director::FramedHeight( eye, target, 40.f, aspect, Vector3( 0.f, 1.5f, 10.f ) ) == doctest::Approx( 20.f * half ) );
    // Off the aim but in the picture, it is the depth that counts.
    CHECK( Director::FramedHeight( eye, target, 40.f, aspect, Vector3( 2.f, 1.f, 5.f ) ) == doctest::Approx( 10.f * half ) );
}


TEST_CASE( "VenueCloseGlow: a member behind the camera or out of the picture isn't in it" )
{
    const Vector3 eye( 0.f, 1.5f, 0.f );
    const Vector3 target( 0.f, 1.5f, 10.f );
    const float aspect = 16.f / 9.f;
    CHECK( Director::FramedHeight( eye, target, 40.f, aspect, Vector3( 0.f, 1.5f, -5.f ) ) < 0.f );
    CHECK( Director::FramedHeight( eye, target, 40.f, aspect, Vector3( 30.f, 1.5f, 5.f ) ) < 0.f );
    CHECK( Director::FramedHeight( eye, target, 40.f, aspect, Vector3( 0.f, 12.f, 5.f ) ) < 0.f );
    // A chest just past the bottom edge is a head and shoulders still in the frame.
    const float edge = 5.f * std::tan( 20.f * 3.14159265f / 180.f );
    CHECK( Director::FramedHeight( eye, target, 40.f, aspect, Vector3( 0.f, 1.5f - edge - 0.5f, 5.f ) ) > 0.f );
    // A camera with nowhere to look frames nothing.
    CHECK( Director::FramedHeight( eye, eye, 40.f, aspect, Vector3( 0.f, 1.5f, 5.f ) ) < 0.f );
}


TEST_CASE( "VenueCloseGlow: the glow comes down as a member fills the frame, and only then" )
{
    // A wide shot keeps all of its glow; a member filling the frame has it taken all the way down.
    CHECK( Director::CloseGlowFor( 25.f, 0.f ) == doctest::Approx( 0.f ) );
    CHECK( Director::CloseGlowFor( 10.f, 0.f ) == doctest::Approx( 0.f ) );
    CHECK( Director::CloseGlowFor( 2.f, 0.f ) == doctest::Approx( 1.f ) );
    CHECK( Director::CloseGlowFor( 0.6f, 0.f ) == doctest::Approx( 1.f ) );
    // In between it only ever grows as the framing tightens.
    float last = 0.f;
    for( float framed = 10.f; framed >= 2.f; framed -= 0.5f )
    {
        const float glow = Director::CloseGlowFor( framed, 0.f );
        CHECK( glow >= last );
        CHECK( glow >= 0.f );
        CHECK( glow <= 1.f );
        last = glow;
    }
    // Nobody in the picture: nothing to take it down for.
    CHECK( Director::CloseGlowFor( -1.f, 0.f ) == doctest::Approx( 0.f ) );
}


TEST_CASE( "VenueCloseGlow: a lens already stopped down for the subject leaves the glow to the stop" )
{
    // The close stop-down is 1.1 stops at its most (Director::ApplyFocus): all of it taken, the
    // glow is left as it was; half of it, half the cut; more than all of it changes nothing.
    CHECK( Director::CloseGlowFor( 1.f, 1.1f ) == doctest::Approx( 0.f ) );
    CHECK( Director::CloseGlowFor( 1.f, 0.55f ) == doctest::Approx( 0.5f ) );
    CHECK( Director::CloseGlowFor( 1.f, 3.f ) == doctest::Approx( 0.f ) );
    CHECK( Director::CloseGlowFor( 1.f, 0.f ) == doctest::Approx( 1.f ) );
}
