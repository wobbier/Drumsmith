#include <doctest/doctest.h>
#include "UI/SettingsRows.h"
#include "Config/GameSettings.h"

TEST_CASE( "SettingsRows: each value row steps by its own amount and stays in range" )
{
    const SettingsRows::Range* speed = SettingsRows::Find( "highway_speed" );
    REQUIRE( speed != nullptr );
    CHECK( SettingsRows::Step( *speed, 100.0, 1.0 ) == 105.0 );
    CHECK( SettingsRows::Step( *speed, 100.0, -1.0 ) == 95.0 );
    CHECK( SettingsRows::Step( *speed, 200.0, 1.0 ) == 200.0 );
    CHECK( SettingsRows::Step( *speed, 50.0, -1.0 ) == 50.0 );
    // Between marks (a mouse slider left it there): to the next mark that way.
    CHECK( SettingsRows::Step( *speed, 102.0, 1.0 ) == 105.0 );
    CHECK( SettingsRows::Step( *speed, 102.0, -1.0 ) == 100.0 );

    const SettingsRows::Range* delay = SettingsRows::Find( "audio_delay" );
    REQUIRE( delay != nullptr );
    CHECK( SettingsRows::Step( *delay, 0.0, -1.0 ) == 0.0 );
    CHECK( SettingsRows::Step( *delay, 37.0, 1.0 ) == 38.0 );
    CHECK( SettingsRows::Step( *delay, static_cast<double>( GameSettings::kMaxLatencyMs ), 1.0 ) == static_cast<double>( GameSettings::kMaxLatencyMs ) );

    const SettingsRows::Range* scale = SettingsRows::Find( "Graphics.RenderScale" );
    REQUIRE( scale != nullptr );
    double value = 0.5;
    for( int i = 0; i < 5; ++i )
    {
        value = SettingsRows::Step( *scale, value, 1.0 );
    }
    CHECK( value == 1.0 );
    CHECK( SettingsRows::Step( *scale, 1.0, 1.0 ) == 1.0 );
    CHECK( SettingsRows::Step( *scale, 0.75, -1.0 ) == doctest::Approx( 0.7 ) );

    CHECK( SettingsRows::Find( "technique" ) == nullptr );
    CHECK( SettingsRows::Find( "radio_volume" ) != nullptr );
    CHECK( SettingsRows::Find( "master_volume" ) != nullptr );
    CHECK( SettingsRows::Find( "video_delay" ) != nullptr );
}
