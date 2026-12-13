#pragma once
#include <ECS/Component.h>
#include <ECS/ComponentDetail.h>
#include "CoreGame/SlotMachine.h"
#include <array>
#include <cstdint>
#include <string>

class RmlUiCore;

// Drives Assets/UI/Slots.rml through the "slots" view model: DRUM ROLL, the hideout's slot
// machine (Docs/Hideout-and-Progression.md → The slot machine), on the cabinet's own screen (a
// UISurface page the main menu opens and closes, as it does the laptop's store). The rules are
// SlotMachine's and the money is the band fund's (BandFunds): a spin is worked out and paid the
// moment it is pressed, and this plays it back: the drop, each cascade's flash, pop and fall, the
// combo climbing, the fever meter, a drum solo's free spins, and double or nothing on a win.
class SlotMachineController final
    : public Component<SlotMachineController>
{
public:
    SlotMachineController();

    void Update( float inDeltaTime );

    // The page is up.
    void Open();
    // Away from the machine: a drum solo still running is played out and paid, and the visit's
    // net goes in the fund's log.
    void Close();
    bool IsOpen() const { return m_open; }
    // Back asked the menu to close the page; true once.
    bool TakeCloseRequest();

    virtual void OnSerialize( json& outJson ) final;
    virtual void OnDeserialize( const json& inJson ) final;

private:
    // What the screen is doing.
    enum class Phase { Idle, Clear, Drop, Flash, Pop, Fall, Rest, DoubleShow };

    void PopulateModel();
    void HandleEvent( const std::string& inEvent, const json& inArgs );
    // Stakes the bet (or takes a solo's free spin), works the spin out, pays it and starts the playback.
    void StartSpin();
    void StartStep();
    void EndSpin();
    void Advance( float inDeltaTime );
    void ChangeBet( int inBy );
    void PickDouble( int inPick );
    void CloseDouble();
    // The values the page binds, from the state.
    void FillModel();
    void FillCells();
    void Say( const std::string& inMessage, int inTone = 0 );
    void PlaySound( const char* inName, float inPitch = 1.f, float inVolume = 1.f ) const;
    std::int64_t Bet() const;
    // How fast the playback runs: a little faster each cascade, much faster once Spin is pressed again.
    float Pace() const;

    bool m_modelReady = false;
    bool m_open = false;
    bool m_closeRequested = false;

    SlotMachine::State m_state;
    SlotMachine::Spin m_spin;
    Phase m_phase = Phase::Idle;
    float m_phaseTime = 0.f;
    int m_step = -1;
    bool m_turbo = false;
    // The grid as shown: each cell's symbol, how many rows above its place it is, its size, and
    // whether it is part of a paying cluster.
    SlotMachine::Grid m_shown{};
    std::array<float, SlotMachine::kCells> m_offset{};
    std::array<float, SlotMachine::kCells> m_scale{};
    std::array<bool, SlotMachine::kCells> m_winning{};
    std::array<bool, SlotMachine::kColumns> m_landed{};
    // The spin's win as revealed so far, and what the counters show on their way to it.
    std::int64_t m_revealed = 0;
    double m_winShown = 0.0;
    double m_fundsShown = 0.0;
    int m_combo = 0;
    int m_multiplier = 1;
    float m_bump = 0.f;             // seconds since the combo last went up
    float m_feverShown = 0.f;
    std::string m_message;
    int m_messageTone = 0;          // 0 plain, 1 a win, 2 a big one, 3 a loss
    // A drum solo under way: what it has paid so far.
    bool m_inSolo = false;
    std::int64_t m_soloWin = 0;
    // Double or nothing: the win at stake, how many doubles are left, the panel and its last call.
    std::int64_t m_stake = 0;
    int m_doublesLeft = 0;
    bool m_doubleOpen = false;
    int m_doubleShown = -1;         // the drum the machine played: 0 kick, 1 snare; -1 none yet
    int m_doubleResult = 0;         // 1 doubled, -1 lost
    std::int64_t m_doubleFrom = 0;  // what was at stake when the last call was made
    bool m_infoOpen = false;
    bool m_focusSpin = false;       // the page just opened: SPIN takes the focus once it is shown
    int m_bet = 0;                  // an index into SlotMachine::Bets()
    // The visit so far: what came back less what went in.
    std::int64_t m_sessionNet = 0;
    // --slots-auto N: spins left to press by itself (captures).
    int m_auto = 0;
    float m_idle = 0.f;
};

ME_REGISTER_COMPONENT( SlotMachineController )
