#include "Components/SlotMachineController.h"

#include "CLog.h"
#include "Config/PlayerProfile.h"
#include "Core/CommandLine.h"
#include "CoreGame/BandFunds.h"
#include "Midi/DrumMenuNav.h"
#include "UI/UIModelUtils.h"
#include <Audio/AudioTypes.h>
#include <Cores/AudioCore.h>
#include <Cores/UI/RmlUiCore.h>
#include <Engine/Engine.h>
#include "Path.h"
#include <RmlUi/Core.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace
{
    constexpr const char* kModel = "slots";
    constexpr const char* kEvents[] = { "spin", "bet", "bet_up", "bet_down", "bet_max", "double", "double_pick", "keep", "info", "leave" };

    using Symbol = SlotMachine::Symbol;
    constexpr int kColumns = SlotMachine::kColumns;
    constexpr int kRows = SlotMachine::kRows;
    constexpr int kCells = SlotMachine::kCells;

    // A cell's pitch on the page, dp (Slots.rcss: .cell is this tall).
    constexpr float kCellDp = 132.f;
    // The playback, seconds at pace 1.
    constexpr float kClearSeconds = 0.16f;
    constexpr float kDropSeconds = 0.30f;
    constexpr float kDropColumnDelay = 0.06f;
    constexpr float kDropRowDelay = 0.025f;
    constexpr float kFlashSeconds = 0.55f;
    constexpr float kPopSeconds = 0.18f;
    constexpr float kFallSeconds = 0.30f;
    constexpr float kRestSeconds = 0.30f;
    constexpr float kSoloRestSeconds = 0.9f;
    constexpr float kDoubleShowSeconds = 1.0f;
    // How many times running a win can be doubled.
    constexpr int kMaxDoubles = 4;


    // A symbol dropping into place: it falls, then settles with a small bounce. 0 at the start, 1 at rest.
    float Land( float inT )
    {
        const float t = std::clamp( inT, 0.f, 1.f );
        if( t < 0.78f )
        {
            const float fall = t / 0.78f;
            return fall * fall;
        }
        return 1.f - 0.05f * std::sin( ( t - 0.78f ) / 0.22f * 3.14159265f );
    }


    const char* Plural( Symbol inSymbol )
    {
        static const char* const kNames[SlotMachine::kSymbols] = { "STICKS", "HI-HATS", "SNARES", "TOMS", "KICKS", "CRASHES", "COWBELLS", "GOLD RECORDS", "WILDS" };
        const int symbol = static_cast<int>( inSymbol );
        return symbol >= 0 && symbol < SlotMachine::kSymbols ? kNames[symbol] : "";
    }


    std::string Image( Symbol inSymbol )
    {
        return std::string( "img/slots/" ) + SlotMachine::Name( inSymbol ) + ".png";
    }


    // A pay as a multiple of the bet: "0.2", "1.5", "30".
    std::string Times( int inPercent )
    {
        char text[24];
        if( inPercent % 100 == 0 )
        {
            std::snprintf( text, sizeof( text ), "%d", inPercent / 100 );
        }
        else if( inPercent % 10 == 0 )
        {
            std::snprintf( text, sizeof( text ), "%.1f", inPercent / 100.0 );
        }
        else
        {
            std::snprintf( text, sizeof( text ), "%.2f", inPercent / 100.0 );
        }
        return text;
    }
}


SlotMachineController::SlotMachineController()
    : Component( "SlotMachineController" )
{
    m_scale.fill( 1.f );
}


void SlotMachineController::OnSerialize( json& )
{
}


void SlotMachineController::OnDeserialize( const json& )
{
}


std::int64_t SlotMachineController::Bet() const
{
    const std::vector<std::int64_t>& bets = SlotMachine::Bets();
    return bets[static_cast<size_t>( std::clamp( m_bet, 0, static_cast<int>( bets.size() ) - 1 ) )];
}


float SlotMachineController::Pace() const
{
    // Each cascade comes a little quicker than the last; Spin pressed again hurries it all.
    const float climb = 1.f + 0.12f * static_cast<float>( std::min( m_combo, 8 ) );
    return ( m_turbo ? 3.5f : 1.f ) * climb;
}


void SlotMachineController::PlaySound( const char* inName, float inPitch, float inVolume ) const
{
    AudioCore* audio = GetEngine().AudioThread;
    if( !audio )
    {
        return;
    }
    AudioPlayParams params;
    params.Bus = AudioBus::UI;
    params.Pitch = inPitch;
    params.Volume = inVolume;
    audio->PlayOneShot( Path( std::string( "Assets/Hideout/Sounds/Slots/" ) + inName + ".wav" ), params );
}


void SlotMachineController::Say( const std::string& inMessage, int inTone )
{
    m_message = inMessage;
    m_messageTone = inTone;
}


void SlotMachineController::PopulateModel()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui )
    {
        return;
    }
    ui->ModelEnsure( kModel );
    for( const char* event : kEvents )
    {
        ui->ModelRegisterEvent( kModel, event );
    }
    // Every key the page binds, before it loads (a key set later reloads the page).
    ui->ModelSetListCount( kModel, "cells", kCells );
    for( int cell = 0; cell < kCells; ++cell )
    {
        ui->ModelSetItemString( kModel, "cells", cell, "img", Image( Symbol::Sticks ) );
        ui->ModelSetItemString( kModel, "cells", cell, "xf", "translateY(0dp)" );
        ui->ModelSetItemNumber( kModel, "cells", cell, "win", 0 );
        ui->ModelSetItemNumber( kModel, "cells", cell, "dim", 0 );
    }
    // The pay table: a row a symbol, what a cluster of 3 to 9 or more pays as a multiple of the
    // bet ("-" where that many only pop).
    const int paying = static_cast<int>( Symbol::Wild );
    ui->ModelSetListCount( kModel, "pays", paying );
    for( int row = 0; row < paying; ++row )
    {
        // Best first.
        const Symbol symbol = static_cast<Symbol>( paying - 1 - row );
        ui->ModelSetItemString( kModel, "pays", row, "img", Image( symbol ) );
        ui->ModelSetItemString( kModel, "pays", row, "name", Plural( symbol ) );
        for( int size = SlotMachine::kClusterSize; size <= SlotMachine::kClusterSize + 6; ++size )
        {
            const int percent = SlotMachine::PayPercent( symbol, size );
            ui->ModelSetItemString( kModel, "pays", row, "p" + std::to_string( size ), percent > 0 ? Times( percent ) : std::string( "-" ) );
        }
    }
    std::string ladder;
    for( int cascade = 0; cascade < 7; ++cascade )
    {
        ladder += ( ladder.empty() ? "x" : "  x" ) + std::to_string( SlotMachine::ComboMultiplier( cascade ) );
    }
    ui->ModelSetString( kModel, "ladder", ladder );
    // The chain bonus as the rules have it: "4 pays 1 bet, 6 pays 3, 8 pays 10, 10 pays 25".
    std::string bonus;
    std::int64_t last = 0;
    for( int combo = 1; combo <= 40; ++combo )
    {
        const std::int64_t bets = SlotMachine::ChainBonus( combo, 1 );
        if( bets > last )
        {
            bonus += ( bonus.empty() ? "" : ", " ) + std::to_string( combo ) + " pays " + std::to_string( bets ) + ( bets == 1 ? " bet" : "" );
            last = bets;
        }
    }
    ui->ModelSetString( kModel, "bonus", bonus );
    ui->ModelSetString( kModel, "wild_img", Image( Symbol::Wild ) );
    ui->ModelSetString( kModel, "kick_img", Image( Symbol::Kick ) );
    ui->ModelSetString( kModel, "snare_img", Image( Symbol::Snare ) );
    m_modelReady = true;
    FillModel();
}


void SlotMachineController::Open()
{
    if( !m_modelReady )
    {
        PopulateModel();
    }
    PlayerProfile& profile = PlayerProfile::GetInstance();
    static bool seeded = false;
    if( !seeded )
    {
        seeded = true;
        // --slots-seed N: the same run of spins every time (captures).
        const int fixed = CommandLine::GetInt( "--slots-seed", -1 );
        const std::uint64_t seed = fixed >= 0 ? static_cast<std::uint64_t>( fixed )
            : static_cast<std::uint64_t>( std::chrono::steady_clock::now().time_since_epoch().count() ) ^ ( static_cast<std::uint64_t>( profile.Slots.Spins ) << 32 );
        SlotMachine::Seed( m_state, seed );
        m_shown = SlotMachine::Deal( m_state );
    }
    m_state.Fever = std::clamp( CommandLine::GetInt( "--slots-fever", profile.Slots.Fever ), 0, SlotMachine::kFeverFull - 1 );
    m_feverShown = 100.f * static_cast<float>( m_state.Fever ) / static_cast<float>( SlotMachine::kFeverFull );
    // The bet last played, or the nearest the fund can cover.
    const std::vector<std::int64_t>& bets = SlotMachine::Bets();
    m_bet = 1;
    for( int i = 0; i < static_cast<int>( bets.size() ); ++i )
    {
        if( bets[i] == profile.Slots.Bet )
        {
            m_bet = i;
        }
    }
    while( m_bet > 0 && !BandFunds::CanAfford( profile, Bet() ) )
    {
        --m_bet;
    }
    m_open = true;
    m_closeRequested = false;
    m_phase = Phase::Idle;
    m_phaseTime = 0.f;
    m_turbo = false;
    m_offset.fill( 0.f );
    m_scale.fill( 1.f );
    m_winning.fill( false );
    m_combo = 0;
    m_multiplier = 1;
    m_revealed = 0;
    m_winShown = 0.0;
    m_fundsShown = static_cast<double>( profile.Funds );
    m_stake = 0;
    m_doublesLeft = 0;
    m_doubleOpen = false;
    m_sessionNet = 0;
    m_idle = 0.f;
    m_auto = CommandLine::GetInt( "--slots-auto", 0 );
    // --slots-show info | double | pick: the pay table up from the start, or (once --slots-auto's
    // spins are done and a win is on offer) the double panel, with pick calling the kick (captures).
    m_infoOpen = CommandLine::GetString( "--slots-show" ) == "info";
    // The page opens on SPIN; after that a list comes back to the row it left (the pay table to PAYS).
    m_focusSpin = true;
    Say( BandFunds::CanAfford( profile, bets.front() ) ? "HIT SPIN. THREE TOUCHING POP, FOUR PAY." : "THE FUND IS EMPTY. PLAY A SONG: EVERY ONE PAYS THE BAND." );
    INFO_FMT( "[Slots]", "open: fund %s, fever %d, bet %s", BandFunds::Format( profile.Funds ).c_str(), m_state.Fever, BandFunds::Format( Bet() ).c_str() );
}


void SlotMachineController::Close()
{
    if( !m_open )
    {
        return;
    }
    m_open = false;
    PlayerProfile& profile = PlayerProfile::GetInstance();
    // A solo walked away from still pays: its free spins are played out unseen.
    while( m_state.SoloLeft > 0 )
    {
        const SlotMachine::Spin spin = SlotMachine::Play( m_state, 0 );
        BandFunds::Add( profile, spin.Win );
        profile.Slots.Paid += spin.Win;
        profile.Slots.BiggestWin = std::max( profile.Slots.BiggestWin, spin.Win );
        m_sessionNet += spin.Win;
    }
    m_inSolo = false;
    m_soloWin = 0;
    m_phase = Phase::Idle;
    profile.Slots.Fever = m_state.Fever;
    if( m_sessionNet != 0 )
    {
        BandFunds::Note( profile, m_sessionNet, "DRUM ROLL" );
    }
    profile.Save();
    INFO_FMT( "[Slots]", "closed: the visit came to %s, fund %s", BandFunds::Format( m_sessionNet ).c_str(), BandFunds::Format( profile.Funds ).c_str() );
    m_sessionNet = 0;
}


bool SlotMachineController::TakeCloseRequest()
{
    const bool requested = m_closeRequested;
    m_closeRequested = false;
    return requested;
}


void SlotMachineController::ChangeBet( int inBy )
{
    if( m_phase != Phase::Idle || m_state.SoloLeft > 0 )
    {
        return;
    }
    const int last = static_cast<int>( SlotMachine::Bets().size() ) - 1;
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    int bet = std::clamp( m_bet + inBy, 0, last );
    // Never past what the fund covers (the smallest bet stays, to show what it takes).
    while( bet > 0 && !BandFunds::CanAfford( profile, SlotMachine::Bets()[static_cast<size_t>( bet )] ) )
    {
        --bet;
    }
    if( bet != m_bet )
    {
        m_bet = bet;
        PlaySound( "Click", 0.9f + 0.08f * static_cast<float>( bet ) );
    }
}


void SlotMachineController::StartSpin()
{
    if( m_phase != Phase::Idle )
    {
        return;
    }
    PlayerProfile& profile = PlayerProfile::GetInstance();
    const bool free = m_state.SoloLeft > 0;
    const std::int64_t bet = Bet();
    if( !free )
    {
        if( !BandFunds::Spend( profile, bet ) )
        {
            Say( bet > SlotMachine::Bets().front() ? "THE FUND CAN'T COVER THAT BET. LOWER IT." : "THE FUND IS EMPTY. PLAY A SONG: EVERY ONE PAYS THE BAND.", 3 );
            PlaySound( "Lose" );
            m_auto = 0;
            return;
        }
        ++profile.Slots.Spins;
        profile.Slots.Wagered += bet;
        profile.Slots.Bet = bet;
        m_sessionNet -= bet;
    }
    // The spin is settled here and now; what follows only shows it.
    m_spin = SlotMachine::Play( m_state, bet );
    BandFunds::Add( profile, m_spin.Win );
    profile.Slots.Paid += m_spin.Win;
    profile.Slots.BiggestWin = std::max( profile.Slots.BiggestWin, m_spin.Win );
    profile.Slots.BestCombo = std::max( profile.Slots.BestCombo, m_spin.Combo );
    profile.Slots.Fever = m_state.Fever;
    if( m_spin.SoloStarted )
    {
        ++profile.Slots.Solos;
    }
    m_sessionNet += m_spin.Win;
    profile.Save();
    if( CommandLine::Has( "--slots-log" ) )
    {
        INFO_FMT( "[Slots]", "spin: bet %s%s, combo %d, x%d, won %s, fever %d%s, fund %s", BandFunds::Format( m_spin.Bet ).c_str(), free ? " (free)" : "", m_spin.Combo, m_spin.Multiplier,
            BandFunds::Format( m_spin.Win ).c_str(), m_spin.FeverAfter, m_spin.SoloStarted ? ", SOLO" : "", BandFunds::Format( profile.Funds ).c_str() );
    }

    m_stake = 0;
    m_doublesLeft = 0;
    m_doubleOpen = false;
    m_doubleShown = -1;
    m_doubleResult = 0;
    m_step = -1;
    m_revealed = 0;
    if( !free )
    {
        m_winShown = 0.0;
    }
    m_turbo = false;
    m_winning.fill( false );
    m_landed.fill( false );
    // Outside a solo the combo starts over with each spin; a solo's starts with its first free
    // spin and runs through them all.
    if( !free || m_spin.SoloLeft == SlotMachine::kSoloSpins - 1 )
    {
        m_combo = 0;
        m_multiplier = 1;
    }
    m_phase = Phase::Clear;
    m_phaseTime = 0.f;
    Say( free ? "SOLO!" : "" );
    PlaySound( "Spin" );
}


void SlotMachineController::StartStep()
{
    ++m_step;
    if( m_step >= static_cast<int>( m_spin.Steps.size() ) )
    {
        EndSpin();
        return;
    }
    const SlotMachine::Step& step = m_spin.Steps[static_cast<size_t>( m_step )];
    m_winning.fill( false );
    const SlotMachine::Cluster* best = nullptr;
    for( const SlotMachine::Cluster& cluster : step.Clusters )
    {
        for( int cell : cluster.Cells )
        {
            m_winning[static_cast<size_t>( cell )] = true;
        }
        if( !best || cluster.Pay > best->Pay || ( cluster.Pay == best->Pay && cluster.Cells.size() > best->Cells.size() ) )
        {
            best = &cluster;
        }
    }
    ++m_combo;
    m_multiplier = step.Multiplier;
    m_bump = 0.f;
    m_revealed += step.Win;
    char text[160];
    if( step.Win <= 0 )
    {
        // Too few to pay: they pop, and what lands next is worth more for it.
        const int cowbells = step.Multiplier - SlotMachine::ComboMultiplier( m_combo - 1 );
        const int next = std::min( SlotMachine::ComboMultiplier( m_combo ) + std::max( cowbells, 0 ), SlotMachine::kMaxMultiplier );
        if( step.Clusters.size() == 1 && best )
        {
            std::snprintf( text, sizeof( text ), "%d %s POP  NEXT x%d", static_cast<int>( best->Cells.size() ), Plural( best->Kind ), next );
        }
        else
        {
            std::snprintf( text, sizeof( text ), "%d CLUSTERS POP  NEXT x%d", static_cast<int>( step.Clusters.size() ), next );
        }
    }
    else if( step.Clusters.size() == 1 && best )
    {
        std::snprintf( text, sizeof( text ), "%d %s  x%d  %s", static_cast<int>( best->Cells.size() ), Plural( best->Kind ), step.Multiplier, BandFunds::Format( step.Win ).c_str() );
    }
    else
    {
        std::snprintf( text, sizeof( text ), "%d CLUSTERS  x%d  %s", static_cast<int>( step.Clusters.size() ), step.Multiplier, BandFunds::Format( step.Win ).c_str() );
    }
    std::string message = text;
    if( step.Cowbells > 0 )
    {
        message += "   MORE COWBELL +" + std::to_string( step.Cowbells );
    }
    Say( message, step.Win >= m_spin.Bet * 10 ? 2 : step.Win > 0 ? 1 : 0 );
    // Each cascade rings a step higher.
    PlaySound( "Win", std::pow( 2.f, static_cast<float>( std::min( m_combo - 1, 14 ) ) / 12.f * 2.f ) );
    if( step.Cowbells > 0 )
    {
        PlaySound( "Cowbell" );
    }
    m_phase = Phase::Flash;
    m_phaseTime = 0.f;
}


void SlotMachineController::EndSpin()
{
    m_winning.fill( false );
    m_scale.fill( 1.f );
    m_offset.fill( 0.f );
    const std::int64_t win = m_spin.Win;
    // The chain bonus lands with the last cascade.
    m_revealed = win;
    if( m_spin.Bonus > 0 )
    {
        PlaySound( "Double", 1.f + 0.1f * static_cast<float>( std::min( m_spin.Combo, 10 ) ) );
    }
    if( m_spin.Free )
    {
        m_soloWin += win;
    }
    if( m_spin.SoloStarted )
    {
        m_inSolo = true;
        m_soloWin = 0;
        Say( "DRUM SOLO!  " + std::to_string( m_spin.SoloLeft ) + " FREE SPINS. THE COMBO NEVER DROPS.", 2 );
        PlaySound( "Solo" );
    }
    else if( m_inSolo && m_state.SoloLeft == 0 )
    {
        m_inSolo = false;
        m_stake = m_soloWin;
        Say( "THE SOLO PAID " + BandFunds::Format( m_soloWin ), m_soloWin > 0 ? 2 : 0 );
        if( m_soloWin > 0 )
        {
            PlaySound( "Big" );
        }
    }
    else if( !m_inSolo )
    {
        m_stake = win;
        const std::string combo = std::to_string( m_spin.Combo );
        if( win <= 0 )
        {
            Say( m_spin.Combo + 1 == SlotMachine::kBonusCombo ? "A " + combo + " COMBO, NOTHING PAID. ONE MORE AND IT'S A BONUS."
                : m_spin.Combo > 0 ? "A " + combo + " COMBO AND NOTHING PAID. HIT IT AGAIN." : "NOTHING. HIT IT AGAIN.", 0 );
        }
        else if( win >= m_spin.Bet * 25 )
        {
            Say( "HUGE!  " + BandFunds::Format( win ) + "  ON A " + combo + " COMBO", 2 );
            PlaySound( "Big" );
        }
        else if( m_spin.Bonus > 0 )
        {
            Say( combo + " COMBO!  BONUS " + BandFunds::Format( m_spin.Bonus ) + "   WON " + BandFunds::Format( win ), m_spin.Bonus >= m_spin.Bet * 3 ? 2 : 1 );
        }
        else
        {
            Say( "WON " + BandFunds::Format( win ) + ( m_spin.Combo >= 2 ? "  ON A " + combo + " COMBO" : std::string() ), 1 );
        }
    }
    m_doublesLeft = m_stake > 0 ? kMaxDoubles : 0;
    m_phase = Phase::Rest;
    m_phaseTime = 0.f;
    m_turbo = false;
}


void SlotMachineController::PickDouble( int inPick )
{
    if( !m_doubleOpen || m_phase != Phase::Idle || m_stake <= 0 || m_doublesLeft <= 0 )
    {
        return;
    }
    PlayerProfile& profile = PlayerProfile::GetInstance();
    const int pick = inPick == 1 ? 1 : 0;
    if( !BandFunds::Spend( profile, m_stake ) )
    {
        // The win was spent somewhere else in the meantime: there is nothing to stake.
        CloseDouble();
        m_stake = 0;
        return;
    }
    profile.Slots.Wagered += m_stake;
    m_sessionNet -= m_stake;
    m_doubleFrom = m_stake;
    const bool doubled = SlotMachine::Flip( m_state );
    if( doubled )
    {
        const std::int64_t back = m_stake * 2;
        BandFunds::Add( profile, back );
        profile.Slots.Paid += back;
        m_sessionNet += back;
        m_stake = back;
        --m_doublesLeft;
        m_doubleShown = pick;
        m_doubleResult = 1;
        Say( "CALLED IT!  " + BandFunds::Format( back ), 2 );
        PlaySound( "Double", 1.f + 0.12f * static_cast<float>( kMaxDoubles - m_doublesLeft ) );
    }
    else
    {
        m_stake = 0;
        m_doublesLeft = 0;
        m_doubleShown = 1 - pick;
        m_doubleResult = -1;
        Say( "WRONG DRUM. IT'S GONE.", 3 );
        PlaySound( "Lose" );
    }
    // The WIN counter follows what the win has become.
    m_revealed = m_stake;
    m_soloWin = m_stake;
    profile.Save();
    if( CommandLine::Has( "--slots-log" ) )
    {
        INFO_FMT( "[Slots]", "double: %s, fund %s", doubled ? "doubled" : "lost", BandFunds::Format( profile.Funds ).c_str() );
    }
    m_phase = Phase::DoubleShow;
    m_phaseTime = 0.f;
}


void SlotMachineController::CloseDouble()
{
    m_doubleOpen = false;
    m_doubleShown = -1;
    m_doubleResult = 0;
}


void SlotMachineController::HandleEvent( const std::string& inEvent, const json& inArgs )
{
    if( inEvent == "spin" )
    {
        if( m_phase == Phase::Idle )
        {
            CloseDouble();
            m_infoOpen = false;
            StartSpin();
        }
        else if( m_phase != Phase::DoubleShow )
        {
            m_turbo = true;
        }
    }
    else if( inEvent == "bet" )
    {
        // The BET row's adjust event (nav-adjust): +1 / -1 from Up / Down while grabbed, Right / Left any time.
        const double delta = UIModel::ArgNumber( inArgs, 0, 0.0 );
        ChangeBet( delta > 0.0 ? 1 : ( delta < 0.0 ? -1 : 0 ) );
    }
    else if( inEvent == "bet_up" )
    {
        ChangeBet( 1 );
    }
    else if( inEvent == "bet_down" )
    {
        ChangeBet( -1 );
    }
    else if( inEvent == "bet_max" )
    {
        ChangeBet( static_cast<int>( SlotMachine::Bets().size() ) );
    }
    else if( inEvent == "double" )
    {
        if( m_phase == Phase::Idle && m_stake > 0 && m_doublesLeft > 0 && m_state.SoloLeft == 0 )
        {
            m_doubleOpen = true;
            m_doubleShown = -1;
            m_doubleResult = 0;
            m_infoOpen = false;
            Say( "KICK OR SNARE? CALL THE NEXT DRUM.", 1 );
            PlaySound( "Click" );
        }
    }
    else if( inEvent == "double_pick" )
    {
        PickDouble( static_cast<int>( UIModel::ArgNumber( inArgs, 0, 0.0 ) ) );
    }
    else if( inEvent == "keep" )
    {
        if( m_phase == Phase::Idle )
        {
            CloseDouble();
            // Kept: the win isn't on offer again.
            m_stake = 0;
            m_doublesLeft = 0;
        }
    }
    else if( inEvent == "info" )
    {
        m_infoOpen = !m_infoOpen;
        PlaySound( "Click" );
    }
    else if( inEvent == "leave" )
    {
        m_closeRequested = true;
    }
}


void SlotMachineController::Advance( float inDeltaTime )
{
    m_bump += inDeltaTime;
    if( m_phase == Phase::Idle )
    {
        m_idle += inDeltaTime;
        // A solo's free spins, and a capture's --slots-auto, press Spin by themselves.
        if( m_state.SoloLeft > 0 || ( m_auto > 0 && m_idle > 0.4f && !m_doubleOpen ) )
        {
            if( m_state.SoloLeft == 0 )
            {
                --m_auto;
            }
            StartSpin();
        }
        else if( m_auto == 0 && m_idle > 0.4f && m_stake > 0 && m_doublesLeft == kMaxDoubles )
        {
            static const std::string kShow = CommandLine::GetString( "--slots-show" );
            if( !m_doubleOpen && ( kShow == "double" || kShow == "pick" ) )
            {
                HandleEvent( "double", json::array() );
            }
            else if( m_doubleOpen && kShow == "pick" && m_idle > 1.0f )
            {
                PickDouble( 0 );
            }
        }
        return;
    }
    m_idle = 0.f;
    m_phaseTime += inDeltaTime * ( m_phase == Phase::DoubleShow ? 1.f : Pace() );
    switch( m_phase )
    {
    case Phase::Clear:
    {
        // The old grid drops out of the bottom.
        const float t = std::clamp( m_phaseTime / kClearSeconds, 0.f, 1.f );
        m_offset.fill( t * t * static_cast<float>( kRows + 1 ) );
        if( t >= 1.f )
        {
            m_shown = m_spin.Start;
            m_offset.fill( -static_cast<float>( kRows + 1 ) );
            m_scale.fill( 1.f );
            m_phase = Phase::Drop;
            m_phaseTime = 0.f;
        }
        break;
    }
    case Phase::Drop:
    {
        // The new one drops in a column at a time, each column's bottom symbol first.
        bool done = true;
        for( int cell = 0; cell < kCells; ++cell )
        {
            const int row = cell / kColumns;
            const int column = cell % kColumns;
            const float delay = kDropColumnDelay * static_cast<float>( column ) + kDropRowDelay * static_cast<float>( kRows - 1 - row );
            const float t = ( m_phaseTime - delay ) / kDropSeconds;
            m_offset[static_cast<size_t>( cell )] = -static_cast<float>( kRows + 1 ) * ( 1.f - Land( t ) );
            done = done && t >= 1.f;
            if( row == kRows - 1 && t >= 0.78f && !m_landed[static_cast<size_t>( column )] )
            {
                m_landed[static_cast<size_t>( column )] = true;
                PlaySound( "Land", 0.9f + 0.05f * static_cast<float>( column ), 0.7f );
            }
        }
        if( done )
        {
            m_offset.fill( 0.f );
            StartStep();
        }
        break;
    }
    case Phase::Flash:
    {
        // The paying clusters throb.
        const float throb = 1.f + 0.07f * std::sin( m_phaseTime * 22.f );
        for( int cell = 0; cell < kCells; ++cell )
        {
            m_scale[static_cast<size_t>( cell )] = m_winning[static_cast<size_t>( cell )] ? throb : 1.f;
        }
        if( m_phaseTime >= kFlashSeconds )
        {
            m_phase = Phase::Pop;
            m_phaseTime = 0.f;
            PlaySound( "Pop", 1.f + 0.06f * static_cast<float>( std::min( m_combo, 10 ) ), 0.8f );
        }
        break;
    }
    case Phase::Pop:
    {
        // ...swell and are gone.
        const float t = std::clamp( m_phaseTime / kPopSeconds, 0.f, 1.f );
        const float size = t < 0.3f ? 1.f + 0.3f * ( t / 0.3f ) : 1.3f * ( 1.f - ( t - 0.3f ) / 0.7f );
        for( int cell = 0; cell < kCells; ++cell )
        {
            if( m_winning[static_cast<size_t>( cell )] )
            {
                m_scale[static_cast<size_t>( cell )] = std::max( size, 0.f );
            }
        }
        if( t >= 1.f )
        {
            const SlotMachine::Step& step = m_spin.Steps[static_cast<size_t>( m_step )];
            m_shown = step.After;
            m_winning.fill( false );
            m_scale.fill( 1.f );
            for( int cell = 0; cell < kCells; ++cell )
            {
                m_offset[static_cast<size_t>( cell )] = -static_cast<float>( step.Fall[static_cast<size_t>( cell )] );
            }
            m_phase = Phase::Fall;
            m_phaseTime = 0.f;
        }
        break;
    }
    case Phase::Fall:
    {
        // What was over them falls, new symbols behind it.
        const SlotMachine::Step& step = m_spin.Steps[static_cast<size_t>( m_step )];
        const float t = m_phaseTime / kFallSeconds;
        for( int cell = 0; cell < kCells; ++cell )
        {
            m_offset[static_cast<size_t>( cell )] = -static_cast<float>( step.Fall[static_cast<size_t>( cell )] ) * ( 1.f - Land( t ) );
        }
        if( t >= 1.f )
        {
            m_offset.fill( 0.f );
            PlaySound( "Land", 1.1f, 0.6f );
            StartStep();
        }
        break;
    }
    case Phase::Rest:
        if( m_phaseTime >= ( m_spin.SoloStarted ? kSoloRestSeconds * Pace() : m_spin.Win > 0 ? kRestSeconds : 0.08f ) )
        {
            m_phase = Phase::Idle;
            m_phaseTime = 0.f;
        }
        break;
    case Phase::DoubleShow:
        if( m_phaseTime >= kDoubleShowSeconds )
        {
            m_phase = Phase::Idle;
            m_phaseTime = 0.f;
            if( m_doubleResult < 0 || m_doublesLeft <= 0 )
            {
                CloseDouble();
                if( m_doublesLeft <= 0 && m_stake > 0 )
                {
                    Say( "THAT'S THE LIMIT. " + BandFunds::Format( m_stake ) + " IS YOURS.", 2 );
                    m_stake = 0;
                }
            }
            else
            {
                m_doubleShown = -1;
                m_doubleResult = 0;
            }
        }
        break;
    case Phase::Idle:
        break;
    }
}


void SlotMachineController::FillCells()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    const bool flashing = m_phase == Phase::Flash || m_phase == Phase::Pop;
    char transform[64];
    for( int cell = 0; cell < kCells; ++cell )
    {
        const size_t at = static_cast<size_t>( cell );
        ui->ModelSetItemString( kModel, "cells", cell, "img", Image( m_shown[at] ) );
        std::snprintf( transform, sizeof( transform ), "translateY(%.1fdp) scale(%.3f)", m_offset[at] * kCellDp, m_scale[at] );
        ui->ModelSetItemString( kModel, "cells", cell, "xf", transform );
        ui->ModelSetItemNumber( kModel, "cells", cell, "win", flashing && m_winning[at] ? 1 : 0 );
        ui->ModelSetItemNumber( kModel, "cells", cell, "dim", flashing && !m_winning[at] ? 1 : 0 );
    }
}


void SlotMachineController::FillModel()
{
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui || !m_modelReady )
    {
        return;
    }
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const std::vector<std::int64_t>& bets = SlotMachine::Bets();
    const bool idle = m_phase == Phase::Idle;
    const bool solo = m_inSolo || m_state.SoloLeft > 0;
    FillCells();
    ui->ModelSetString( kModel, "funds", BandFunds::Format( static_cast<std::int64_t>( std::llround( m_fundsShown ) ) ) );
    ui->ModelSetString( kModel, "bet", BandFunds::Format( solo && m_state.SoloBet > 0 ? m_state.SoloBet : Bet() ) );
    ui->ModelSetNumber( kModel, "bet_down", idle && !solo && m_bet > 0 ? 1 : 0 );
    ui->ModelSetNumber( kModel, "bet_up", idle && !solo && m_bet + 1 < static_cast<int>( bets.size() ) && BandFunds::CanAfford( profile, bets[static_cast<size_t>( m_bet + 1 )] ) ? 1 : 0 );
    // A spin playing back (Spin hurries it); a double's result being shown is neither that nor idle.
    const bool calling = m_phase == Phase::DoubleShow;
    const bool busy = !idle && !calling;
    ui->ModelSetNumber( kModel, "idle", idle ? 1 : 0 );
    ui->ModelSetNumber( kModel, "busy", busy ? 1 : 0 );
    ui->ModelSetNumber( kModel, "can_spin", !calling && ( busy || solo || BandFunds::CanAfford( profile, Bet() ) ) ? 1 : 0 );
    ui->ModelSetString( kModel, "spin_label", solo ? "SOLO" : busy ? "FASTER" : calling || BandFunds::CanAfford( profile, Bet() ) ? "SPIN" : "NO FUNDS" );
    ui->ModelSetString( kModel, "win", BandFunds::Format( static_cast<std::int64_t>( std::llround( m_winShown ) ) ) );
    ui->ModelSetNumber( kModel, "win_on", m_winShown >= 0.5 ? 1 : 0 );
    ui->ModelSetNumber( kModel, "combo", m_combo );
    ui->ModelSetString( kModel, "mult", "x" + std::to_string( m_multiplier ) );
    ui->ModelSetNumber( kModel, "bump", m_bump < 0.22f && m_combo > 0 ? 1 : 0 );
    ui->ModelSetNumber( kModel, "hot", m_combo >= 3 ? 1 : 0 );
    char fever[24];
    std::snprintf( fever, sizeof( fever ), "%.1f%%", std::clamp( m_feverShown, 0.f, 100.f ) );
    ui->ModelSetString( kModel, "fever", fever );
    ui->ModelSetNumber( kModel, "solo", solo ? 1 : 0 );
    ui->ModelSetNumber( kModel, "solo_left", m_state.SoloLeft );
    ui->ModelSetString( kModel, "message", m_message );
    ui->ModelSetNumber( kModel, "tone", m_messageTone );
    ui->ModelSetNumber( kModel, "can_double", idle && !solo && !m_doubleOpen && m_stake > 0 && m_doublesLeft > 0 ? 1 : 0 );
    ui->ModelSetNumber( kModel, "double_open", m_doubleOpen ? 1 : 0 );
    // On offer: the win and what it would become. Once called: what was staked and what came of it.
    ui->ModelSetString( kModel, "double_stake", BandFunds::Format( m_doubleResult != 0 ? m_doubleFrom : m_stake ) );
    ui->ModelSetString( kModel, "double_to", BandFunds::Format( m_doubleResult != 0 ? m_stake : m_stake * 2 ) );
    ui->ModelSetString( kModel, "double_keep", BandFunds::Format( m_stake ) );
    ui->ModelSetNumber( kModel, "double_left", m_doublesLeft );
    ui->ModelSetNumber( kModel, "double_shown", m_doubleShown );
    ui->ModelSetNumber( kModel, "double_result", m_doubleResult );
    ui->ModelSetNumber( kModel, "info_open", m_infoOpen ? 1 : 0 );
    if( m_focusSpin )
    {
        for( const auto& loaded : ui->GetLoadedDocuments() )
        {
            Rml::Element* spin = loaded.Document ? loaded.Document->GetElementById( "slots-spin" ) : nullptr;
            if( spin != nullptr && spin->IsVisible( true ) )
            {
                m_focusSpin = !spin->Focus( true );
                break;
            }
        }
    }
    ui->ModelSetString( kModel, "best_win", BandFunds::Format( profile.Slots.BiggestWin ) );
    ui->ModelSetNumber( kModel, "best_combo", profile.Slots.BestCombo );
}


void SlotMachineController::Update( float inDeltaTime )
{
    if( !m_modelReady )
    {
        PopulateModel();
    }
    RmlUiCore* ui = GetEngine().RmlUi;
    if( !ui || !m_modelReady || !m_open )
    {
        return;
    }
    // Back closes the pay table, then a double on offer, then the machine. A Back that only let
    // go of the grabbed BET row (RmlUiCore::WasUiBackConsumed) closes nothing.
    if( DrumMenuNav::BackPressed() && !ui->WasUiBackConsumed() )
    {
        if( m_infoOpen )
        {
            m_infoOpen = false;
        }
        else if( m_doubleOpen && m_phase == Phase::Idle )
        {
            CloseDouble();
        }
        else
        {
            m_closeRequested = true;
        }
    }
    for( std::string event; !( event = ui->ModelPollEvent( kModel ) ).empty(); )
    {
        HandleEvent( event, UIModel::LastEventArgs( *ui, kModel ) );
    }
    const float step = std::clamp( inDeltaTime, 0.f, 0.1f );
    Advance( step );

    // The counters run up to what they are showing: the win as each cascade lands, the fund
    // behind it (the whole spin is already in the fund; what hasn't been shown yet is held back).
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const bool playing = m_phase != Phase::Idle && m_phase != Phase::DoubleShow && m_phase != Phase::Rest;
    const double fundsTarget = static_cast<double>( profile.Funds - ( playing ? m_spin.Win - m_revealed : 0 ) );
    const auto run = [step]( double& ioShown, double inTarget ) {
        const double gap = inTarget - ioShown;
        const double move = gap * ( 1.0 - std::exp( -static_cast<double>( step ) * 9.0 ) );
        ioShown = std::abs( gap ) < 0.6 ? inTarget : ioShown + ( std::abs( move ) < 1.0 ? ( gap > 0.0 ? 1.0 : -1.0 ) : move );
    };
    run( m_fundsShown, fundsTarget );
    // (A solo's tally runs across its free spins: what the finished ones paid, and this one so far.)
    run( m_winShown, static_cast<double>( m_spin.Free ? m_soloWin + ( playing ? m_revealed : 0 ) : m_revealed ) );
    // The fever meter: where the spin left it once its last cascade is in, full through a solo.
    const float feverTarget = m_inSolo || m_state.SoloLeft > 0 ? 100.f
        : 100.f * static_cast<float>( playing ? m_spin.FeverBefore : m_state.Fever ) / static_cast<float>( SlotMachine::kFeverFull );
    m_feverShown += ( feverTarget - m_feverShown ) * ( 1.f - std::exp( -step * 6.f ) );
    FillModel();
}
