#include "Midi/DrumMenuNav.h"

#include "CLog.h"
#include "Config/GameSettings.h"
#include "Midi/MidiDevice.h"
#include <Engine/Engine.h>
#include <Engine/Input.h>
#include <algorithm>
#include <chrono>

namespace
{
    using SteadyClock = std::chrono::steady_clock;

    // After an action, nothing counts for this long: the tail of the same strike (a double
    // trigger, a neighbour ringing a frame later).
    constexpr auto kSameStrike = std::chrono::milliseconds( 70 );
    // After the menus take the kit over (a song ending, a pause), nothing counts for this long.
    constexpr auto kTakeOver = std::chrono::milliseconds( 1500 );
    // A hit that waited longer than this (a scene loading) is not acted on.
    constexpr auto kStale = std::chrono::milliseconds( 250 );

    bool s_enabled = false;
    bool s_deviceAsked = false;
    SteadyClock::time_point s_quietUntil{};
    bool s_bindArmed = false;
    float s_strikeStrength = 0.f;
}

float DrumMenuNav::StrikeStrength()
{
    return s_strikeStrength;
}


bool DrumMenuNav::ActionFor( PadId inPad, UiNavAction& outAction )
{
    switch( inPad )
    {
    case PadId::Snare: outAction = UiNavAction::Accept; return true;
    case PadId::HighTom: outAction = UiNavAction::Up; return true;
    case PadId::MidTom: outAction = UiNavAction::Down; return true;
    case PadId::OpenHiHat:
    case PadId::ClosedHiHat: outAction = UiNavAction::Left; return true;
    case PadId::FloorTom: outAction = UiNavAction::Right; return true;
    case PadId::Crash1:
    case PadId::Crash2: outAction = UiNavAction::Back; return true;
    default: return false;
    }
}


bool DrumMenuNav::Loudest( const std::vector<Hit>& inHits, UiNavAction& outAction )
{
    int loudest = 0;
    for( const Hit& hit : inHits )
    {
        UiNavAction action;
        if( hit.velocity > loudest && ActionFor( hit.pad, action ) )
        {
            loudest = hit.velocity;
            outAction = action;
        }
    }
    return loudest > 0;
}


void DrumMenuNav::Update( bool inEnabled )
{
    s_strikeStrength = 0.f;
    // Until now only a song or the settings opened the kit, so a fresh launch had none in the
    // menus. Asked once: MidiDevice::Poll then keeps it across unplugging.
    if( !s_deviceAsked )
    {
        s_deviceAsked = true;
        MidiDevice::GetInstance().OpenMidiDevice( GameSettings::GetInstance().PreferredMidiDevice );
    }
    const SteadyClock::time_point now = SteadyClock::now();
    if( inEnabled && !s_enabled )
    {
        s_quietUntil = now + kTakeOver;
    }
    s_enabled = inEnabled;
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !inEnabled || ui == nullptr )
    {
        return;
    }

    std::vector<Hit> hits;
    std::vector<PadMappingStorage::Resolved> resolved;
    for( const MidiMessageNew& message : MidiDevice::GetInstance().PumpMessages() )
    {
        if( !message.IsOnType() || message.m_arrival < s_quietUntil || now - message.m_arrival > kStale )
        {
            continue;
        }
        resolved.clear();
        PadMappingStorage::GetInstance().Resolve( message.m_data1, resolved );
        if( !resolved.empty() )
        {
            s_strikeStrength = std::max( s_strikeStrength, message.m_data2 / 127.f );
        }
        // A note bound to several pads counts as the first of them that does something.
        for( const PadMappingStorage::Resolved& meaning : resolved )
        {
            UiNavAction action;
            if( ActionFor( meaning.pad, action ) )
            {
                hits.push_back( { meaning.pad, message.m_data2 } );
                break;
            }
        }
    }
    UiNavAction action;
    if( Loudest( hits, action ) )
    {
        static constexpr const char* kNames[6] = { "up", "down", "left", "right", "accept", "back" };
        INFO_FMT( "[DrumMenuNav]", "%s", kNames[static_cast<int>( action )] );
        ui->InjectUiNav( action );
        s_quietUntil = now + kSameStrike;
    }
}


void DrumMenuNav::SetBindArmed( bool inArmed )
{
    if( inArmed != s_bindArmed )
    {
        INFO_FMT( "[DrumMenuNav]", "%s", inArmed ? "bind armed: the kit's hits are the page's" : "bind over: the kit navigates again" );
    }
    s_bindArmed = inArmed;
}


bool DrumMenuNav::IsBindArmed()
{
    return s_bindArmed;
}


void DrumMenuNav::Quiet( int inMilliseconds )
{
    s_quietUntil = std::max( s_quietUntil, SteadyClock::now() + std::chrono::milliseconds( inMilliseconds ) );
}


bool DrumMenuNav::BackPressed()
{
    const RmlUiCore* ui = GetEngine().RmlUi;
    return GetEngine().GetInput().WasKeyPressed( KeyCode::Escape ) || ( ui != nullptr && ui->WasUiBackPressed() );
}
