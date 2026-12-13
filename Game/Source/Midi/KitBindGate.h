#pragma once

// Binding a pad from the kit itself (the settings' DRUM KIT section; Docs/MIDI-and-Pads.md → Binding
// from the kit): while a bind is armed the kit's hits are the page's, not the menus'. The crash is a
// bindable pad, so nothing on the kit can cancel: an armed bind times out instead. Plain timing, no
// MIDI or UI, so the tests can hold it to its rules. Times are seconds on any one clock.
class KitBindGate
{
public:
    // How long an armed bind waits for a hit.
    static constexpr double kTimeout = 5.0;
    // Hits this soon after arming are the tail of the stroke that armed it (the snare's Accept, a
    // neighbour ringing): never the answer.
    static constexpr double kSettle = 0.2;

    void Arm( double inNow );
    void Disarm();
    bool Armed() const { return m_armed; }
    // A hit at inArrival may bind: armed, and not part of the arming stroke.
    bool Accepts( double inArrival ) const;
    // Armed and waited the whole time-out.
    bool TimedOut( double inNow ) const;
    // Whole seconds left to wait, rounded up (the row's countdown); 0 when not armed.
    int SecondsLeft( double inNow ) const;

private:
    bool m_armed = false;
    double m_armedAt = 0.0;
};
