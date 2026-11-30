#include "Components/TrackStatsMenuController.h"

#include "Midi/DrumMenuNav.h"
#include <Engine/Engine.h>
#include <Engine/Input.h>
#include <Events/SceneEvents.h>


TrackStatsMenuController::TrackStatsMenuController()
    : Component( "TrackStatsMenuController" )
{
}


void TrackStatsMenuController::Update( float inDeltaTime )
{
    if( DrumMenuNav::BackPressed() )
    {
        LoadSceneEvent event;
        event.Level = "Assets/TrackList.lvl";
        event.Queue();
    }
}
