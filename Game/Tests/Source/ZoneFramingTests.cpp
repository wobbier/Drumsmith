#include <doctest/doctest.h>
#include "Hideout/ZoneFraming.h"
#include <glm/geometric.hpp>
#include <cmath>
#include <vector>

namespace
{
    // An overview like the rooms': eye at head height near the front wall, looking into the room
    // (+z) and a little down.
    ZonePose Overview()
    {
        ZonePose pose;
        pose.Eye = glm::vec3( 0.f, 1.7f, -3.f );
        pose.Target = glm::vec3( 0.f, 1.1f, 3.f );
        pose.FieldOfView = 60.f;
        return pose;
    }


    void CheckInside( const ZonePose& inPose, const ZoneScreen& inScreen, const std::vector<glm::vec3>& inPoints )
    {
        for( const glm::vec3& point : inPoints )
        {
            glm::vec2 at;
            REQUIRE( ZoneProject( inPose, inScreen.Aspect, point, at ) );
            CHECK( at.x >= inScreen.Left - 0.002f );
            CHECK( at.x <= inScreen.Right + 0.002f );
            CHECK( at.y >= inScreen.Top - 0.002f );
            CHECK( at.y <= inScreen.Bottom + 0.002f );
        }
    }
}


TEST_CASE( "ZoneFraming: a projection puts the target in the middle, right on the right, up at the top" )
{
    const ZonePose pose = Overview();
    glm::vec2 at;
    REQUIRE( ZoneProject( pose, 16.f / 9.f, pose.Target, at ) );
    CHECK( at.x == doctest::Approx( 0.5f ).epsilon( 0.001 ) );
    CHECK( at.y == doctest::Approx( 0.5f ).epsilon( 0.001 ) );
    // Looking along +z in a left-handed room, +x is to the right.
    REQUIRE( ZoneProject( pose, 16.f / 9.f, pose.Target + glm::vec3( 1.f, 0.f, 0.f ), at ) );
    CHECK( at.x > 0.5f );
    REQUIRE( ZoneProject( pose, 16.f / 9.f, pose.Target + glm::vec3( 0.f, 1.f, 0.f ), at ) );
    CHECK( at.y < 0.5f );
    CHECK_FALSE( ZoneProject( pose, 16.f / 9.f, pose.Eye - glm::vec3( 0.f, 0.f, 2.f ), at ) );
}


TEST_CASE( "ZoneFraming: the eye stays, and every point lands in the free part of the screen" )
{
    const ZonePose overview = Overview();
    const std::vector<std::vector<glm::vec3>> zones = {
        // A wall's worth of props on the left of the room.
        { { -3.5f, 1.4f, 0.5f }, { -3.6f, 1.2f, 2.f }, { -3.2f, 1.6f, 3.2f } },
        // Spread across the room, near and far.
        { { -2.5f, 1.0f, 0.f }, { 2.8f, 1.5f, 3.5f }, { 0.5f, 0.6f, 1.f } },
        // One prop.
        { { 2.f, 1.2f, 2.f } },
        // Low and close on the right.
        { { 1.5f, 0.4f, -1.2f }, { 2.2f, 0.9f, -0.5f } },
    };
    for( float aspect : { 16.f / 9.f, 32.f / 9.f, 4.f / 3.f } )
    {
        ZoneScreen screen;
        screen.Aspect = aspect;
        screen.MaxFieldOfView = 90.f;
        for( const auto& points : zones )
        {
            ZonePose pose;
            REQUIRE( FrameZone( overview, points, screen, pose ) );
            CHECK( glm::length( pose.Eye - overview.Eye ) < 1e-4f );
            CHECK( pose.FieldOfView >= screen.MinFieldOfView - 0.01f );
            CHECK( pose.FieldOfView <= screen.MaxFieldOfView + 0.01f );
            // Every point in front of the camera, whatever the view.
            for( const glm::vec3& point : points )
            {
                glm::vec2 seen;
                CHECK( ZoneProject( pose, aspect, point, seen ) );
            }
            // At the widest view a spread that can't fit is allowed out (the spread zone at 4:3).
            if( pose.FieldOfView < screen.MaxFieldOfView - 0.01f )
            {
                CheckInside( pose, screen, points );
            }
            else
            {
                CHECK( aspect < 1.5f );
            }
        }
    }
}


TEST_CASE( "ZoneFraming: points behind the eye are left out; none in front keeps the overview" )
{
    const ZonePose overview = Overview();
    ZoneScreen screen;
    ZonePose pose;
    CHECK_FALSE( FrameZone( overview, {}, screen, pose ) );
    CHECK_FALSE( FrameZone( overview, { { 0.f, 1.5f, -5.f } }, screen, pose ) );
    CHECK( glm::length( pose.Target - overview.Target ) < 1e-4f );
    CHECK( pose.FieldOfView == overview.FieldOfView );
    // A record wall behind the camera doesn't drag the view round; the prop in front is framed.
    const std::vector<glm::vec3> mixed = { { 0.f, 1.5f, -5.f }, { 1.f, 1.2f, 2.f } };
    REQUIRE( FrameZone( overview, mixed, screen, pose ) );
    CheckInside( pose, screen, { mixed[1] } );
}


TEST_CASE( "ZoneFraming: a single prop is not zoomed past the narrowest view, and a wide spread caps at the widest" )
{
    const ZonePose overview = Overview();
    ZoneScreen screen;
    ZonePose pose;
    REQUIRE( FrameZone( overview, { { 1.f, 1.2f, 2.f } }, screen, pose ) );
    CHECK( pose.FieldOfView == doctest::Approx( screen.MinFieldOfView ).epsilon( 0.001 ) );
    // Two props nearly either side of the eye can't both fit: the widest view, still returned.
    const std::vector<glm::vec3> wide = { { -6.f, 1.2f, -2.5f }, { 6.f, 1.2f, -2.5f } };
    if( FrameZone( overview, wide, screen, pose ) )
    {
        CHECK( pose.FieldOfView == doctest::Approx( screen.MaxFieldOfView ).epsilon( 0.001 ) );
        // Never a view with one of them behind it.
        glm::vec2 at;
        for( const glm::vec3& point : wide )
        {
            CHECK( ZoneProject( pose, screen.Aspect, point, at ) );
        }
    }
    else
    {
        CHECK( glm::length( pose.Target - overview.Target ) < 1e-4f );
    }
}


TEST_CASE( "ZoneFraming: the props sit right of the list, so the aim is left of them" )
{
    const ZonePose overview = Overview();
    ZoneScreen screen;
    const std::vector<glm::vec3> points = { { 0.f, 1.2f, 2.f }, { 0.4f, 1.2f, 2.2f } };
    ZonePose pose;
    REQUIRE( FrameZone( overview, points, screen, pose ) );
    glm::vec2 a, b;
    REQUIRE( ZoneProject( pose, screen.Aspect, points[0], a ) );
    REQUIRE( ZoneProject( pose, screen.Aspect, points[1], b ) );
    // Their middle is near the free part's middle, right of the screen's.
    CHECK( ( a.x + b.x ) * 0.5f == doctest::Approx( ( screen.Left + screen.Right ) * 0.5f ).epsilon( 0.05 ) );
    CHECK( ( a.x + b.x ) * 0.5f > 0.55f );
}
