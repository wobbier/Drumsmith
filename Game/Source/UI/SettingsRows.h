#pragma once
#include <string>

// Settings as lists (Docs/UI-and-Menus.md → Settings): the value rows (nav-adjust sliders) of the
// main menu's settings panel and the in-song Options, as data. A row's adjust event carries +1 or
// -1; this says what that step is for each setting and keeps the value in its range, so both pages
// step the same way. No engine, no UI: the tests hold it to its numbers.
namespace SettingsRows
{
    struct Range
    {
        const char* Key;    // the model key (main_menu / in_game), or a player setting's dotted key
        double Min;
        double Max;
        double Step;        // one press
    };

    // The range for a key; null for a key that isn't a value row.
    const Range* Find( const std::string& inKey );
    // inCurrent moved inDelta steps (its sign only counts: +1 or -1), onto the step grid from Min,
    // and kept in [Min, Max].
    double Step( const Range& inRange, double inCurrent, double inDelta );
}
