#pragma once
#include "Venue/VenuePlan.h"
#include "Venue/VenueTiming.h"
#include <algorithm>
#include <cmath>

// The credits camera in venue space. Both moves take their marks from the room in play.
// Director adds lead room after composing the shot, as it does on story cameras.
namespace FinaleCamera
{
    struct Frame
    {
        Vector3 Eye;
        Vector3 Target;
        float Fov;
    };

    // Move from a waist-up three-quarter view into a tighter portrait. The arm of the move
    // is on the name's side, so they're facing into the picture. Rise above keys and cymbals,
    // come up from the instrument on strings and hold off-axis to see past the singer's mic.
    inline Frame Portrait( const VenuePlan& inPlan, int inMember, const Vector3& inHead, const Vector3& inChest,
        bool inRight, float inProgress )
    {
        const float u = VenueTiming::Smooth( inProgress );
        const bool drums = inMember == VenueData::Drums;
        const bool keys = inMember == VenueData::Keys;
        const bool singer = inMember == VenueData::Vocals;
        // Strings have a backing microphone directly in front of the player. Keep its
        // capsule outside the face even at the widest end of the arc.
        const float degrees = singer ? 48.f - 9.f * u : drums ? 35.f - 19.f * u : keys ? 14.f + 19.f * u : 32.f + 10.f * u;
        const float turn = ( inRight ? 1.f : -1.f ) * degrees * 0.017453293f;
        // Between the singer and the front row there is barely a metre. Use a shorter
        // lens from just above the mic so the shot never starts in a fan's shoulder.
        const float radius = singer ? 1.56f - 0.23f * u : 2.35f - 0.65f * u;
        const float fov = singer ? 49.f - 7.f * u : 35.f - 3.f * u;
        const float rise = singer ? 0.67f - 0.23f * u : drums ? 0.72f - 0.24f * u : keys ? 0.56f - 0.28f * u : 0.04f + 0.20f * u;
        // Follow the line of the body without copying every nod. Put the eyes around a third
        // of the way down, leaving space for the lower third even at the tight end of the move.
        Vector3 target = inHead + ( inChest - inHead ) * 0.35f;
        target.y = inHead.y - ( 0.27f - 0.1f * u );
        const Vector3 offset( radius * std::sin( turn ), rise, -radius * std::cos( turn ) );
        return { target + inPlan.TurnOffset( inMember, offset ), target, fov };
    }


    // Start on the entire current line-up. Travel back from the stage toward the venue's wide
    // camera, lifting the aim into its authored composition. Widen the lens for a big line-up
    // on a narrow display, then let the room take over as the band recedes.
    inline Frame Pullback( const VenuePlan& inPlan, const Frame& inEnd, float inAspect, float inProgress )
    {
        const float u = VenueTiming::Smooth( inProgress );
        const Vector3 band = inPlan.MemberCentre() + Vector3( 0.f, 1.2f, 0.f );
        Vector3 start = band + ( inEnd.Eye - band ) * 0.6f;
        start.y = std::max( start.y, band.y + 1.45f );
        float width = 0.f;
        for( const auto& member : inPlan.Members )
        {
            if( member.Present ) width = std::max( width, ( member.Feet - band ).Length() );
        }
        const float reach = std::max( 1.f, ( start - band ).Length() );
        const float tanHalf = ( width + 1.f ) / ( reach * std::max( 0.5f, inAspect ) * 0.49f );
        const float startFov = std::clamp( 114.59156f * std::atan( tanHalf ), 33.f, 85.f );
        return { start + ( inEnd.Eye - start ) * u, band + ( inEnd.Target - band ) * u,
            startFov + ( inEnd.Fov - startFov ) * u };
    }
}
