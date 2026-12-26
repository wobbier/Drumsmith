#include "Cores/MenuCore.h"

#include <Components/UI/UIDocument.h>
#include "Components/DLCMenuController.h"
#include "Components/InGameMenuController.h"
#include "Components/MainMenuController.h"
#include "Components/TrackListMenuController.h"
#include "Components/TrackStatsMenuController.h"
#include "Components/PracticeMenuController.h"
#include "Components/SlotMachineController.h"
#include "Midi/DrumMenuNav.h"
#include "Midi/MidiDevice.h"
#include "CoreGame/BandSession.h"
#include <Cores/UI/RmlUiCore.h>
#include <Engine/Engine.h>
#include "Global/TrackRadio.h"

namespace
{
    template<typename Controller>
    void Tick( Entity& inEntity, float inDeltaTime )
    {
        if( inEntity.HasComponent<Controller>() )
        {
            inEntity.GetComponent<Controller>().Update( inDeltaTime );
        }
    }
}


MenuCore::MenuCore()
    : Base( ComponentFilter().Requires<UIDocument>() )
{
}


void MenuCore::Update( const UpdateContext& inUpdateContext )
{
    const float deltaTime = inUpdateContext.GetDeltaTime();
    // Every scene has a page, so this is where MIDI devices coming and going are noticed.
    MidiDevice::GetInstance().Poll();
    // The band: a guitar controller coming, going and joining (CoreGame/BandSession.h). While
    // it is playing a song its frets and strum bar are not the menu's: they are the pad buttons
    // the engine navigates with.
    BandSession::GetInstance().Update();
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        ui->SetGamepadNavEnabled( !BandSession::GetInstance().IsPlaying() );
    }
    // The kit drives the menus (DrumMenuNav), before the pages tick so a Back reaches them this
    // frame. Not while its hits belong to something else: the song (this core runs before the
    // highway, so reading the queue during play would take its notes; paused or finished, the
    // kit is the menu's), and a pad being bound from the kit in the settings' DRUM KIT section
    // (DrumMenuNav::SetBindArmed): the next hit is the bind's.
    bool drumsNavigate = true;
    if( RmlUiCore* ui = GetEngine().RmlUi )
    {
        for( Entity& entity : GetEntities() )
        {
            if( entity.HasComponent<InGameMenuController>() )
            {
                // Hand over as the photos arrive, so the kit's quiet period runs
                // before Continue appears. The title-only fallback has no album.
                drumsNavigate = ui->ModelGetNumber( "in_game", "paused" ) != 0 || ui->ModelGetNumber( "in_game", "finished" ) != 0
                    || ( ui->ModelGetNumber( "in_game", "credits_playing" ) != 0
                        && ( ui->ModelGetNumber( "in_game", "album_shown" ) != 0 || ui->ModelGetNumber( "in_game", "credits_continue" ) != 0 ) );
            }
            else if( entity.HasComponent<MainMenuController>() )
            {
                drumsNavigate = !DrumMenuNav::IsBindArmed();
            }
        }
    }
    DrumMenuNav::Update( drumsNavigate );
    // The radio ticks here, once, whatever page is up: a page without the radio widget (the
    // library, the stats page) still fades, loads and finishes its songs.
    TrackRadio::GetInstance().Update( deltaTime );
    // The song library is a second page in the main menu's scene, driven by its controller.
    TrackListMenuController* library = nullptr;
    // So is the song store, on the room's laptop screen (not DLC.lvl's page of its own).
    DLCMenuController* store = nullptr;
    // And the slot machine, on its cabinet's screen.
    SlotMachineController* slots = nullptr;
    for( Entity& entity : GetEntities() )
    {
        if( entity.HasComponent<TrackListMenuController>() )
        {
            library = &entity.GetComponent<TrackListMenuController>();
        }
        if( entity.HasComponent<SlotMachineController>() )
        {
            slots = &entity.GetComponent<SlotMachineController>();
        }
        if( entity.HasComponent<DLCMenuController>() && !entity.GetComponent<DLCMenuController>().IsStandAlone() )
        {
            store = &entity.GetComponent<DLCMenuController>();
        }
    }
    for( Entity& entity : GetEntities() )
    {
        if( entity.HasComponent<MainMenuController>() )
        {
            entity.GetComponent<MainMenuController>().SetLibrary( library );
            entity.GetComponent<MainMenuController>().SetStore( store );
            entity.GetComponent<MainMenuController>().SetSlots( slots );
        }
        Tick<MainMenuController>( entity, deltaTime );
        Tick<DLCMenuController>( entity, deltaTime );
        Tick<SlotMachineController>( entity, deltaTime );
        Tick<InGameMenuController>( entity, deltaTime );
        Tick<TrackStatsMenuController>( entity, deltaTime );
        Tick<PracticeMenuController>( entity, deltaTime );
    }
}
