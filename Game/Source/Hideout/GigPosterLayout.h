#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

// The wall is 1920 x 960. The 1860 x 654 pinning area fits two rows.
// More than twenty bookings scroll in the same order the kit walks them.
namespace GigPosterLayout
{
    constexpr float WallWidth = 1.39f;
    constexpr float WallHeight = WallWidth / 2.f;
    constexpr float PaperWidth = 1.04f;
    constexpr float PaperHeight = 0.65f;
    constexpr float Lift = 0.12f;

    struct Grade
    {
        std::string Percent;
        std::string Paper;
    };

    // Dark ink on the same patch of colour whether the row is selected or not.
    // Keep a near miss below the boundary it would otherwise round up to.
    inline Grade Accuracy( double best, double pass )
    {
        if( !std::isfinite( best ) || best < 0.0 ) return {};
        struct Band { double Below; const char* Paper; };
        const Band bands[] = { { pass, "#ff9487" }, { 80, "#ffc489" }, { 90, "#76e6b3" },
                               { 95, "#80d5ff" }, { 100, "#cfb2ff" } };
        for( const Band& band : bands )
        {
            if( best >= band.Below ) continue;
            char text[16];
            const double ceiling = ( std::ceil( band.Below * 10.0 ) - 1.0 ) / 10.0;
            std::snprintf( text, sizeof( text ), "%.1f%%", std::min( best, ceiling ) );
            return { text, band.Paper };
        }
        return { "100%", "#ffdb46" };
    }

    struct Rect
    {
        int Left, Top, Width, Height;
    };

    inline Rect Place( int index, int count, int printWidth )
    {
        if( index < 0 || index >= count ) return {};
        const int columns = count <= 7 ? count : std::min( 10, ( count + 1 ) / 2 );
        const int row = index / columns;
        const int col = index % columns;
        const int across = std::min( columns, count - row * columns );
        const int pitch = std::min( 300, 1840 / columns );
        const int width = printWidth * ( count <= 7 ? pitch : std::min( 184, pitch ) ) / 184;
        const int height = width * 4 / 3;
        const int x = 930 + ( 2 * col + 1 - across ) * pitch / 2;
        // A few millimetres of scatter, repeatable when returning from a song.
        const int y = ( count <= 7 ? 322 : 158 + 317 * row ) + ( index * 17 % 19 ) - 9;
        return { x - width / 2, y - height / 2, width, height };
    }
}
