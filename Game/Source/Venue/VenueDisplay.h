#pragma once
#include "Components/Transform.h"
#include "ECS/Entity.h"

namespace VenueDisplay
{
    // Only change this runtime prop's own state. Its parent can hide the entire set independently.
    inline void SetShown( const EntityHandle& inRoot, bool inShown )
    {
        if( inRoot && inRoot->IsActiveSelf() != inShown ) inRoot->SetActive( inShown );
    }

    // Some props visibly shrink during flight. At the endpoint remove the draw and its shadow.
    inline void SetSize( Transform& ioRoot, float inAmount, const Vector3& inBase = Vector3( 1.f ) )
    {
        SetShown( ioRoot.Parent, inAmount > 0.f );
        if( inAmount > 0.f ) ioRoot.SetScale( inBase * inAmount );
    }
}
