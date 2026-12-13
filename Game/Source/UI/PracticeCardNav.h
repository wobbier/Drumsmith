#pragma once
#include <algorithm>

// The lessons page's card rows for the four pads (Assets/UI/Practice.rml): TEMPO steps by the same 5 BPM as
// the page's - 5 / + 5 buttons, and BARS cycles 8, 16, 32 and back.
namespace PracticeCardNav
{
    constexpr int kTempoStep = 5;


    // The tempo after a nudge of inSteps (+1 or -1) steps, kept in [inMin, inMax].
    inline int SteppedTempo( int inBpm, int inSteps, int inMin, int inMax )
    {
        return std::clamp( inBpm + inSteps * kTempoStep, inMin, inMax );
    }


    // The next length in 8, 16, 32 (anything else starts at 8).
    inline int NextBars( int inBars )
    {
        return inBars == 8 ? 16 : inBars == 16 ? 32 : 8;
    }
}
