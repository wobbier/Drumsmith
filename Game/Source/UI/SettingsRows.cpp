#include "UI/SettingsRows.h"
#include "Config/GameSettings.h"
#include <algorithm>
#include <cmath>
#include <iterator>


namespace
{
    // The model keys are percents and milliseconds as the pages show them.
    const SettingsRows::Range kRanges[] = {
        { "highway_speed", 50.0, 200.0, 5.0 },
        { "radio_volume", 0.0, 100.0, 5.0 },
        { "master_volume", 0.0, 100.0, 5.0 },
        { "audio_delay", 0.0, static_cast<double>( GameSettings::kMaxLatencyMs ), 1.0 },
        { "video_delay", 0.0, static_cast<double>( GameSettings::kMaxLatencyMs ), 1.0 },
        { "Graphics.RenderScale", 0.5, 1.0, 0.1 },
    };
}


const SettingsRows::Range* SettingsRows::Find( const std::string& inKey )
{
    for( const Range& range : kRanges )
    {
        if( inKey == range.Key )
        {
            return &range;
        }
    }
    return nullptr;
}


double SettingsRows::Step( const Range& inRange, double inCurrent, double inDelta )
{
    const double direction = inDelta < 0.0 ? -1.0 : inDelta > 0.0 ? 1.0 : 0.0;
    // Onto the grid first (a value set by a mouse slider or calibration may sit between steps):
    // a step from between two marks lands on the next mark that way.
    const double steps = ( inCurrent - inRange.Min ) / inRange.Step;
    const double onGrid = direction > 0.0 ? std::floor( steps + 1e-6 ) : direction < 0.0 ? std::ceil( steps - 1e-6 ) : std::round( steps );
    const double next = inRange.Min + ( onGrid + direction ) * inRange.Step;
    // Rounded so ten steps of 0.1 land on 1 rather than 0.9999999.
    return std::clamp( std::round( next * 1000.0 ) / 1000.0, inRange.Min, inRange.Max );
}
