#pragma once
#include <algorithm>

// Only a booked finale owns this clock. Free play scores the whole chart as usual.
// Pausing suspends both the film and the delay on its last frame.
struct CreditsPlayback
{
    static constexpr double kContinueDelay = 2.0;
    bool Active = false;
    bool Holding = false;
    double HeldSeconds = 0.0;

    bool CanContinue() const { return Holding && HeldSeconds >= kContinueDelay; }

    // The last drum hit, the end of the music and the end of the credit edit can
    // all differ. Never cut off a longer recording or a short recording's album.
    bool Finish( double nowMs, double editMs, double outroEndMs, double audioMs, bool playing )
    {
        if( !Active || Holding || nowMs < std::max( { editMs, outroEndMs, audioMs } ) ) return false;
        if( playing && nowMs < audioMs + 2000.0 ) return false;
        Holding = true;
        return true;
    }

    void Hold( double delta )
    {
        if( Holding ) HeldSeconds = std::min( kContinueDelay, HeldSeconds + delta );
    }
};
