#pragma once
#include "JSON.h"
#include <string>
#include <vector>

// The band-name suggestions (Assets/Progression/BandNames.json): ROLL A NAME on the hideout's BAND
// NAME panel steps through them, and the debug menu's name chip rounds them (Docs/Hideout-and-
// Progression.md → The band's name).
namespace BandNames
{
    static constexpr const char* kFile = "Assets/Progression/BandNames.json";
    // The longest name the bedsheet takes (the panel's field caps typing at this too).
    static constexpr size_t kMaxLetters = 28;

    // The root's "BandNames" list: non-empty strings, trimmed, cut to kMaxLetters, each once.
    std::vector<std::string> Parse( const json& inRoot );
    // kFile, read once; a missing or broken file gives a few built-in names.
    const std::vector<std::string>& All();
    // The name after inCurrent in inNames (any case); the first when inCurrent isn't one of them.
    // After the last: the first again, or "" with inThenNone (the debug chip: round the names, then none).
    std::string Next( const std::vector<std::string>& inNames, const std::string& inCurrent, bool inThenNone = false );
}
