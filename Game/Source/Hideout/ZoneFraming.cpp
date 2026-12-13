#include "Hideout/ZoneFraming.h"
#include <glm/geometric.hpp>
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float kRadians = 0.01745329252f;


    // A camera looking along inForward: right and up as the engine has them (left-handed, y up).
    struct Basis
    {
        glm::vec3 Forward;
        glm::vec3 Right;
        glm::vec3 Up;
    };


    Basis BasisOf( const glm::vec3& inForward )
    {
        Basis basis;
        basis.Forward = glm::normalize( inForward );
        const float flat = std::sqrt( basis.Forward.x * basis.Forward.x + basis.Forward.z * basis.Forward.z );
        basis.Right = flat > 1e-4f ? glm::vec3( basis.Forward.z / flat, 0.f, -basis.Forward.x / flat ) : glm::vec3( 1.f, 0.f, 0.f );
        basis.Up = glm::cross( basis.Forward, basis.Right );
        return basis;
    }
}


bool ZoneProject( const ZonePose& inPose, float inAspect, const glm::vec3& inPoint, glm::vec2& outScreen )
{
    const Basis basis = BasisOf( inPose.Target - inPose.Eye );
    const glm::vec3 to = inPoint - inPose.Eye;
    const float depth = glm::dot( to, basis.Forward );
    if( depth <= 0.05f )
    {
        return false;
    }
    const float tanHalf = std::tan( inPose.FieldOfView * 0.5f * kRadians );
    const float x = glm::dot( to, basis.Right ) / depth / ( tanHalf * std::max( inAspect, 0.1f ) );
    const float y = glm::dot( to, basis.Up ) / depth / tanHalf;
    outScreen = glm::vec2( 0.5f + 0.5f * x, 0.5f - 0.5f * y );
    return true;
}


bool FrameZone( const ZonePose& inOverview, const std::vector<glm::vec3>& inPoints, const ZoneScreen& inScreen, ZonePose& outPose )
{
    outPose = inOverview;
    const glm::vec3 eye = inOverview.Eye;
    const glm::vec3 overviewForward = glm::normalize( inOverview.Target - inOverview.Eye );
    // Only what is in front of the overview: something behind the eye can't be turned to as a
    // head turn.
    std::vector<glm::vec3> points;
    glm::vec3 sum( 0.f );
    for( const glm::vec3& point : inPoints )
    {
        const glm::vec3 to = point - eye;
        const float distance = glm::length( to );
        if( distance > 0.1f && glm::dot( to, overviewForward ) > 0.1f )
        {
            points.push_back( point );
            sum += to / distance;
        }
    }
    if( points.empty() || glm::length( sum ) < 1e-4f )
    {
        return false;
    }
    // Turned to the middle of the points' box, a few times over as the box moves with the turn.
    glm::vec3 forward = glm::normalize( sum );
    float spanX = 0.f;
    float spanY = 0.f;
    for( int pass = 0; pass < 4; ++pass )
    {
        const Basis basis = BasisOf( forward );
        float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
        for( const glm::vec3& point : points )
        {
            const glm::vec3 to = point - eye;
            const float depth = std::max( glm::dot( to, basis.Forward ), 0.05f );
            const float x = glm::dot( to, basis.Right ) / depth;
            const float y = glm::dot( to, basis.Up ) / depth;
            minX = std::min( minX, x );
            maxX = std::max( maxX, x );
            minY = std::min( minY, y );
            maxY = std::max( maxY, y );
        }
        spanX = ( maxX - minX ) * 0.5f;
        spanY = ( maxY - minY ) * 0.5f;
        forward = glm::normalize( basis.Forward + basis.Right * ( ( minX + maxX ) * 0.5f ) + basis.Up * ( ( minY + maxY ) * 0.5f ) );
    }
    // Then aimed and widened on what the screen really shows: the turn that puts the points in
    // the free part (right of the list) is wide, and tangents stretch toward the edges, so each
    // pass measures the points' box on the screen, moves it to the free part's middle and scales
    // the view to fit it.
    const float freeWidth = std::max( inScreen.Right - inScreen.Left, 0.05f );
    const float freeHeight = std::max( inScreen.Bottom - inScreen.Top, 0.05f );
    const float aspect = std::max( inScreen.Aspect, 0.1f );
    const float minTan = std::tan( inScreen.MinFieldOfView * 0.5f * kRadians );
    const float maxTan = std::tan( inScreen.MaxFieldOfView * 0.5f * kRadians );
    float tanHalf = std::clamp( std::max( spanX / ( aspect * freeWidth ), spanY / freeHeight ) * 1.05f, minTan, maxTan );
    constexpr float kFill = 0.97f;
    // Where the points land through the pose as it stands: their box on the screen.
    float minX = 0.f, maxX = 0.f, minY = 0.f, maxY = 0.f;
    const auto measure = [&]() {
        outPose.Eye = eye;
        outPose.Target = eye + forward * 10.f;
        outPose.FieldOfView = 2.f * std::atan( tanHalf ) / kRadians;
        minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
        for( const glm::vec3& point : points )
        {
            glm::vec2 at;
            if( !ZoneProject( outPose, aspect, point, at ) )
            {
                return false;
            }
            minX = std::min( minX, at.x );
            maxX = std::max( maxX, at.x );
            minY = std::min( minY, at.y );
            maxY = std::max( maxY, at.y );
        }
        return true;
    };
    for( int sizing = 0; sizing < 30; ++sizing )
    {
        // Aimed until the box sits in the free part's middle (points move right as the camera
        // turns left, down as it tilts up), a little short of each step so it doesn't overshoot.
        // A step that turns a point behind the camera is undone, and the aiming stops there.
        bool seen = true;
        bool aimed = false;
        glm::vec3 good = forward;
        for( int aiming = 0; aiming < 24; ++aiming )
        {
            seen = measure();
            if( !seen )
            {
                if( aimed )
                {
                    forward = good;
                    seen = measure();
                }
                break;
            }
            good = forward;
            aimed = true;
            const float moveX = ( inScreen.Left + inScreen.Right ) * 0.5f - ( minX + maxX ) * 0.5f;
            const float moveY = ( inScreen.Top + inScreen.Bottom ) * 0.5f - ( minY + maxY ) * 0.5f;
            if( std::abs( moveX ) < 0.001f && std::abs( moveY ) < 0.001f )
            {
                break;
            }
            const Basis basis = BasisOf( forward );
            forward = glm::normalize( basis.Forward - basis.Right * ( 1.6f * moveX * tanHalf * aspect ) + basis.Up * ( 1.6f * moveY * tanHalf ) );
        }
        if( !seen )
        {
            // A point fell behind the turned camera: wider, and try again.
            if( tanHalf >= maxTan )
            {
                break;
            }
            tanHalf = std::min( tanHalf * 1.25f, maxTan );
            continue;
        }
        // Then sized to fill the free part (most of it), within the narrowest and widest views.
        const float scale = std::max( ( maxX - minX ) / freeWidth, ( maxY - minY ) / freeHeight ) / kFill;
        if( ( scale <= 1.f && scale > 0.97f ) || ( scale <= 1.f && tanHalf <= minTan * 1.0001f ) || ( scale > 1.f && tanHalf >= maxTan * 0.9999f ) )
        {
            break;
        }
        tanHalf = std::clamp( tanHalf * std::clamp( scale, 0.8f, 1.25f ), minTan, maxTan );
    }
    if( !measure() )
    {
        // Nothing turned this way sees them all: the overview.
        outPose = inOverview;
        return false;
    }
    return true;
}
