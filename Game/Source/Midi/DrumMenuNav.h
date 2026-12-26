#pragma once
#include "Editor/PadBindings.h"
#include <Cores/UI/RmlUiCore.h>
#include <vector>

// The menus, driven from the kit (Docs/MIDI-and-Pads.md): a pad hit becomes one step of UI
// navigation, through the same path the engine gives a gamepad (RmlUiCore::InjectUiNav).
//
//   snare        accept          hi-hat       left
//   high tom     up              floor tom    right
//   mid tom      down            crash        back
//
// The kick, the hi-hat pedal, the ride, the splash and the china do nothing, so a resting foot
// doesn't walk the menu.
namespace DrumMenuNav
{
    // What a pad does in a menu; false for a pad that does nothing.
    bool ActionFor( PadId inPad, UiNavAction& outAction );

    struct Hit
    {
        PadId pad = PadId::Invalid;
        int velocity = 0;
    };
    // One strike can set off its neighbours (crosstalk), so of the hits that arrived together
    // only the loudest one that does something counts. False when none does.
    bool Loudest( const std::vector<Hit>& inHits, UiNavAction& outAction );

    // Once a frame, before the pages tick (MenuCore). While inEnabled it empties the MIDI queue
    // and sends at most one action to the UI; otherwise it leaves the queue to whoever owns it
    // (the song, the kit page). Hits from before it was enabled never count: the last notes of a
    // song must not press a button on its results.
    void Update( bool inEnabled );

    // Strongest mapped strike this frame (0..1), including pads like the kick
    // that have no menu action. Observers don't take messages from the kit.
    float StrikeStrength();

    // A pad is being bound from the kit (the settings' DRUM KIT section, Midi/KitBindGate.h): its
    // hits are the page's, so MenuCore leaves the kit off the menus while this is set.
    void SetBindArmed( bool inArmed );
    bool IsBindArmed();
    // Nothing navigates for this long from now (on top of the usual quiet times): after a bind,
    // the binding hit's own tail and any crosstalk in the next moments are not menu presses.
    void Quiet( int inMilliseconds );

    // A page's "back": the Escape key, or the UI's back signal (the crash, a gamepad's East).
    bool BackPressed();
}
