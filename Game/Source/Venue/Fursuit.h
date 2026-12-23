#pragma once
#include "Config/SkinColors.h"
#include "Venue/FursuitSkins.generated.h"
#include "Venue/People.generated.h"
#include <algorithm>
#include <iterator>
#include <vector>

// The fox uses the People skeleton, with a fixed muzzle and its own UV palette.
// It has no rigid crowd pieces and stays outside MakeCrowdPieces' Town list.
namespace Fursuit
{
    inline constexpr int kBody = People::kCount;
    inline constexpr const char* kModel = "Assets/Models/People/Fursuits/BodyType1_Fursuit_01.fbx";
    // The first choice follows the preset. Named swatches stay selected across skins.
    // Irises have a brighter shade to keep them visible against the pupil.
    struct Swatch
    {
        const char* Name;
        uint32_t Color;
        uint32_t Fold;
        uint32_t Iris;
    };
    inline constexpr Swatch kSwatches[] = {
        { "",       0,        0,        0        },
        { "Mint",   0x46edc2, 0x159296, 0x1fdfc3 },
        { "Sky",    0x49bcff, 0x2364bc, 0x39c6ff },
        { "Indigo", 0x3d41b8, 0x212461, 0x657dff },
        { "Lilac",  0xb289ff, 0x6645bf, 0xc18bff },
        { "Rose",   0xff4a9c, 0xa01e68, 0xff63af },
        { "Ruby",   0xe42245, 0x8f1835, 0xff4050 },
        { "Amber",  0xff941f, 0xd54a27, 0xffad27 },
        { "Lime",   0xc0ed39, 0x679023, 0xb7f72b },
        { "Snow",   0xfff9ed, 0xb6bed4, 0xc1d6eb },
        { "Ink",    0x24203d, 0x131124, 0x554969 },
    };

    inline int SwatchIndex( const std::string& inName )
    {
        for( int i = 1; i < static_cast<int>( std::size( kSwatches ) ); ++i )
        {
            if( inName == kSwatches[i].Name ) return i;
        }
        return 0;
    }

    inline SkinColors ValidColors( const SkinColors& inColors )
    {
        return { kSwatches[SwatchIndex( inColors.Hair )].Name, kSwatches[SwatchIndex( inColors.Eyes )].Name,
            kSwatches[SwatchIndex( inColors.Scarf )].Name };
    }

    // No attachment ID means the original costume. Keep unrelated IDs intact.
    struct Option
    {
        const char* Name;
        const char* Id;
        uint32_t Metal = 0;
        bool Visible = true;
    };
    inline constexpr Option kNeckwear[] = {
        { "Scarf + bolt", "" }, { "Plain scarf", "fox-neck-plain" }, { "None", "fox-neck-off", 0, false }
    };
    inline constexpr Option kCuffs[] = {
        { "Match skin", "" }, { "Gold", "fox-cuffs-gold", 0xffbe35 }, { "Silver", "fox-cuffs-silver", 0xc6d9f2 },
        { "Rose gold", "fox-cuffs-rose", 0xff9686 }, { "Black", "fox-cuffs-black", 0x201d30 }, { "None", "fox-cuffs-off", 0, false }
    };
    struct Glasses
    {
        const char* Name;
        const char* Id;
        const char* Model;
    };
    inline constexpr Glasses kGlasses[] = {
        { "None",      "",                      nullptr },
        { "Flat top",  "fox-glasses-flat",      "Assets/Models/People/Fursuits/GlassesFlat.obj" },
        { "Round",     "fox-glasses-round",     "Assets/Models/People/Fursuits/GlassesRound.obj" },
        { "Browline",  "fox-glasses-browline",  "Assets/Models/People/Fursuits/GlassesBrowline.obj" },
        { "Aviator",   "fox-glasses-aviator",   "Assets/Models/People/Fursuits/GlassesAviator.obj" },
        { "Rectangle", "fox-glasses-rectangle", "Assets/Models/People/Fursuits/GlassesRectangle.obj" }
    };

    template<typename T, size_t N>
    int Selected( const T (&options)[N], const std::vector<std::string>& ids )
    {
        for( size_t i = 1; i < N; ++i )
        {
            if( std::find( ids.begin(), ids.end(), options[i].Id ) != ids.end() ) return static_cast<int>( i );
        }
        return 0;
    }

    template<typename T, size_t N>
    void Select( const T (&options)[N], int index, std::vector<std::string>& ids )
    {
        for( size_t i = 1; i < N; ++i ) std::erase( ids, options[i].Id );
        if( index > 0 && index < static_cast<int>( N ) ) ids.push_back( options[index].Id );
    }

    inline bool IsAccessory( const std::string& id )
    {
        return id.starts_with( "fox-neck-" ) || id.starts_with( "fox-cuffs-" ) || id.starts_with( "fox-glasses-" );
    }

    inline Palette Customize( const Skin& inSkin, const SkinColors& inColors, const std::vector<std::string>& inAttachments = {} )
    {
        Palette result = inSkin.Colors;
        if( const int hair = SwatchIndex( inColors.Hair ) ) result[kHair] = kSwatches[hair].Color;
        if( const int eyes = SwatchIndex( inColors.Eyes ) ) result[kIris] = kSwatches[eyes].Iris;
        if( const int scarf = SwatchIndex( inColors.Scarf ) )
        {
            result[kScarf] = kSwatches[scarf].Color;
            result[kFold] = kSwatches[scarf].Fold;
        }
        const auto metal = kCuffs[Selected( kCuffs, inAttachments )].Metal;
        if( metal ) result[kGold] = metal;
        return result;
    }

    // Padded belly and scarf, sampled like People::Person::Front in MakeCrowdPieces.py.
    inline constexpr float kFront[] = {
        0.1983f, 0.2030f, 0.2015f, 0.1670f, 0.1653f, 0.1628f, 0.1550f, 0.1480f, 0.1440f, 0.1905f, 0.1960f, 0.1960f
    };
}
