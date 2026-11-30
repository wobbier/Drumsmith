#include "CoreGame/BandSession.h"
#include "Config/GameSettings.h"
#include "Core/CommandLine.h"
#include "Engine/Engine.h"
#include "Engine/Input.h"
#include "CLog.h"
#include <algorithm>

namespace
{
    // A guitar controller's frets, green to orange, as the pad buttons they arrive on.
    constexpr GamepadButton kFretButtons[GuitarFret::Count] = { GamepadButton::South, GamepadButton::East, GamepadButton::North, GamepadButton::West, GamepadButton::LeftShoulder };
}


BandSession::BandSession()
{
    // --fake-guitar: the library behaves as if a guitar were plugged in. --band-guitar: a
    // guitarist has already joined (headless runs see no controllers; pair it with
    // --guitar-autoplay to have the part played).
    m_joined = CommandLine::Has( "--band-guitar" );
    m_fake = m_joined || CommandLine::Has( "--fake-guitar" );
}


void BandSession::Update()
{
    Input& input = GetEngine().GetInput();
    int slot = -1;
    for( int i = 0; i < kMaxGamepads && slot < 0; ++i )
    {
        if( input.IsGamepadConnected( i ) && input.GetGamepadKind( i ) == GamepadKind::Guitar )
        {
            slot = i;
        }
    }
    if( slot != m_slot )
    {
        m_slot = slot;
        if( slot < 0 && !m_fake )
        {
            // Unplugged: the seat goes with it.
            Leave();
            m_listening = false;
        }
    }
    if( !m_keptListening )
    {
        m_listening = false;
    }
    m_keptListening = false;
    if( m_listening && !m_joined && StartPressed() )
    {
        m_joined = true;
        m_listening = false;
        CLog::Log( CLog::LogType::Info, "Band: a guitarist joined on " + GuitarName() );
    }
}


std::string BandSession::GuitarName() const
{
    if( m_slot >= 0 )
    {
        return GetEngine().GetInput().GetGamepadName( m_slot );
    }
    return m_fake ? "Guitar" : std::string();
}


void BandSession::Leave()
{
    m_joined = false;
    m_playing = false;
}


const char* BandSession::SeatLabel() const
{
    return m_joined ? "GUITARIST JOINED (LEAVE)" : m_listening ? "PRESS START ON THE GUITAR TO JOIN" : "ROCK BAND";
}


void BandSession::ClickSeat()
{
    if( m_joined )
    {
        Leave();
    }
    else
    {
        SetListening( !m_listening );
    }
}


GuitarDifficulty BandSession::Difficulty() const
{
    return static_cast<GuitarDifficulty>( std::clamp( GameSettings::GetInstance().GuitarDifficulty, 0, 3 ) );
}


void BandSession::CycleDifficulty()
{
    GameSettings& settings = GameSettings::GetInstance();
    settings.GuitarDifficulty = ( std::clamp( settings.GuitarDifficulty, 0, 3 ) + 1 ) % 4;
    settings.Save();
}


uint8_t BandSession::HeldFrets() const
{
    uint8_t held = 0;
    if( m_slot >= 0 )
    {
        const Input& input = GetEngine().GetInput();
        for( int fret = 0; fret < GuitarFret::Count; ++fret )
        {
            if( input.IsGamepadButtonDown( kFretButtons[fret], m_slot ) )
            {
                held |= static_cast<uint8_t>( 1 << fret );
            }
        }
    }
    return held;
}


bool BandSession::Strummed() const
{
    if( m_slot < 0 )
    {
        return false;
    }
    // Either direction of the strum bar.
    const Input& input = GetEngine().GetInput();
    return input.WasGamepadButtonPressed( GamepadButton::DPadUp, m_slot ) || input.WasGamepadButtonPressed( GamepadButton::DPadDown, m_slot );
}


bool BandSession::StartPressed() const
{
    return m_slot >= 0 && GetEngine().GetInput().WasGamepadButtonPressed( GamepadButton::Start, m_slot );
}
