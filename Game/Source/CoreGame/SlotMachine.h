#pragma once
#include <array>
#include <cstdint>
#include <vector>

// DRUM ROLL, the hideout's slot machine (Docs/Hideout-and-Progression.md → The slot machine): the
// rules only, no screen and no money. A spin fills a 5 x 4 grid; three or more of a symbol touching
// (side by side or one over the other, a wild standing in for anything) are a cluster. Clusters
// pop: they are cleared, what is above falls, new symbols drop in, and the grid is looked at
// again. Each such cascade is one more on the combo, and the combo multiplies what the clusters
// of that cascade pay: most symbols pay from four touching, so threes mostly build the combo for
// what comes after. Everything a spin does is worked out at once (Play); the page then plays it back.
//
// Std only, and every draw comes from the state's own generator, so a seed replays a session
// (the tests, and --slots-seed for captures).
class SlotMachine
{
public:
    static constexpr int kColumns = 5;
    static constexpr int kRows = 4;
    // A cell is row * kColumns + column, row 0 at the top.
    static constexpr int kCells = kColumns * kRows;
    // The smallest cluster: it pops and counts for the combo, whether or not its symbol pays at that size.
    static constexpr int kClusterSize = 3;

    enum class Symbol : std::uint8_t { Sticks = 0, HiHat, Snare, Tom, Kick, Crash, Cowbell, Gold, Wild, Count };
    static constexpr int kSymbols = static_cast<int>( Symbol::Count );
    using Grid = std::array<Symbol, kCells>;

    // Symbols of one kind (and the wilds among them) that touch.
    struct Cluster
    {
        Symbol Kind = Symbol::Sticks;
        std::vector<int> Cells;     // ascending
        std::int64_t Pay = 0;       // at its step's multiplier
    };

    // One look at the grid that found something: what popped, what it paid at what multiplier
    // (nothing, when every cluster was too small for its symbol), and the grid the fall and the
    // refill left.
    struct Step
    {
        Grid Before{};
        std::vector<Cluster> Clusters;
        int Multiplier = 1;
        int Cowbells = 0;           // cowbells cleared in this step: each is one more on the multiplier from here on
        std::int64_t Win = 0;
        Grid After{};
        // How many rows each cell of After fell to get where it is (0: it stayed). A new symbol
        // fell from above the grid.
        std::array<int, kCells> Fall{};
    };

    struct Spin
    {
        std::int64_t Bet = 0;
        bool Free = false;          // a drum solo's spin: it cost nothing
        Grid Start{};
        std::vector<Step> Steps;    // empty: nothing popped
        std::int64_t Win = 0;       // every step's, and the chain bonus
        // What the length of the chain paid on top (ChainBonus): a long combo is worth something
        // even when it was all threes.
        std::int64_t Bonus = 0;
        int Combo = 0;              // cascades (Steps.size())
        int Multiplier = 1;         // the highest it reached
        int FeverBefore = 0;
        int FeverAfter = 0;         // 0..kFeverFull
        bool SoloStarted = false;   // this spin filled the meter: free spins follow
        int SoloLeft = 0;           // free spins left after this one
    };

    // What carries from spin to spin.
    struct State
    {
        std::uint64_t Rng = 0x9E3779B97F4A7C15ull;
        // The fever meter: every symbol cleared adds to it; full, it starts a drum solo.
        int Fever = 0;
        // The drum solo: free spins at the bet that started it, the combo carried from each to the next.
        int SoloLeft = 0;
        std::int64_t SoloBet = 0;
        int SoloCombo = 0;          // cascades so far this solo
        int SoloCowbells = 0;
    };

    static constexpr int kFeverFull = 370;
    static constexpr int kSoloSpins = 5;
    // The most a multiplier reaches, cowbells included.
    static constexpr int kMaxMultiplier = 99;

    // The bets the machine takes.
    static const std::vector<std::int64_t>& Bets();
    // The combo's multiplier for a cascade (0: the first), before cowbells.
    static int ComboMultiplier( int inCascade );
    // What a spin's chain pays on top of its clusters, by how many cascades it ran to: nothing
    // under kBonusCombo.
    static std::int64_t ChainBonus( int inCombo, std::int64_t inBet );
    static constexpr int kBonusCombo = 4;
    // What a cluster of inSize of a symbol pays on a bet at multiplier 1; 0 under kClusterSize,
    // and for most symbols at kClusterSize itself.
    static std::int64_t Pay( Symbol inSymbol, int inSize, std::int64_t inBet );
    // A cluster's pay in hundredths of the bet (the pay table the page shows).
    static int PayPercent( Symbol inSymbol, int inSize );
    static const char* Name( Symbol inSymbol );

    // Every cluster of a grid (Pay left 0). A wild can be part of more than one.
    static std::vector<Cluster> FindClusters( const Grid& inGrid );

    // One spin at inBet, or the solo's next free spin when one is running (inBet is then ignored).
    static Spin Play( State& ioState, std::int64_t inBet );
    // A spin over a given first grid (tests): the refills still come from the generator.
    static Spin PlayGrid( State& ioState, std::int64_t inBet, const Grid& inStart );
    // Double or nothing: true doubles.
    static bool Flip( State& ioState );
    // A grid as the machine deals one (the attract screen, Play's first).
    static Grid Deal( State& ioState );

    static void Seed( State& ioState, std::uint64_t inSeed );
};
