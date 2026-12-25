#pragma once
#include "Components/Transform.h"
#include "ECS/Entity.h"
#include <algorithm>

namespace VenueDisplay
{
    // The director can take an incoming room in the same update that wakes its root.
    // Until World::Simulate the cached hierarchy still describes the outgoing frame.
    inline bool Active( const EntityHandle& inMarker, bool inPendingChanges )
    {
        if( !inMarker ) return false;
        if( !inPendingChanges ) return inMarker->IsActiveInHierarchy();
        if( !inMarker->IsActiveSelf() ) return false;
        auto* transform = inMarker->TryGetComponent<Transform>();
        for( auto* parent = transform ? transform->GetParentTransform() : nullptr; parent; parent = parent->GetParentTransform() )
        {
            if( !parent->Parent || !parent->Parent->IsActiveSelf() ) return false;
        }
        return true;
    }


    // Only change this runtime prop's own state. Its parent can hide the entire set independently.
    inline void SetShown( const EntityHandle& inRoot, bool inShown )
    {
        if( inRoot && inRoot->IsActiveSelf() != inShown ) inRoot->SetActive( inShown );
    }

    // Regular shows grow a group from its pivot. A camera cut or seek must show the
    // incoming scene at its authored size, even on the first frame of a new cue.
    inline float StepVisibility( float inPrevious, bool inVisible, float inDeltaTime, float inFadeSeconds, bool inCut )
    {
        if( inCut || inPrevious < 0.f || inFadeSeconds <= 0.f ) return inVisible ? 1.f : 0.f;
        const float step = std::clamp( inDeltaTime, 0.f, 0.25f ) / inFadeSeconds;
        return inVisible ? std::min( 1.f, inPrevious + step ) : std::max( 0.f, inPrevious - step );
    }

    // Some props visibly shrink during flight. At the endpoint remove the draw and its shadow.
    inline void SetSize( Transform& ioRoot, float inAmount, const Vector3& inBase = Vector3( 1.f ) )
    {
        SetShown( ioRoot.Parent, inAmount > 0.f );
        if( inAmount > 0.f ) ioRoot.SetScale( inBase * inAmount );
    }
}
