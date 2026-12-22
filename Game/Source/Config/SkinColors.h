#pragma once
#include <string>

// Optional swatches over a member's skin. Empty follows the selected preset.
struct SkinColors
{
    std::string Hair;
    std::string Eyes;
    std::string Scarf;

    bool Empty() const { return Hair.empty() && Eyes.empty() && Scarf.empty(); }
    bool operator==( const SkinColors& ) const = default;
};
