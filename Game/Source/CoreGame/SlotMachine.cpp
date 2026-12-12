#include "CoreGame/SlotMachine.h"

#include <algorithm>
#include <iterator>

namespace
{
    using Symbol = SlotMachine::Symbol;
    using Grid = SlotMachine::Grid;

    // How often each symbol is dealt, out of their sum.
    constexpr int kWeights[SlotMachine::kSymbols] = { 18, 18, 15, 15, 12, 9, 6, 4, 3 };

    // A cluster's pay in hundredths of the bet, by size: 3, 4, 5, 6, 7, 8, 9 or more. Every one is
    // a multiple of 20, so every pay is whole dollars at the smallest bet ($5). Tuned with the
    // weights, the combo's ladder, the chain bonus and the fever meter's length so the machine
    // gives back about 96% of what goes in (SlotMachineTests).
    constexpr int kSizes = 7;
    constexpr int kPays[SlotMachine::kSymbols][kSizes] = {
        { 0, 20, 40, 60, 120, 240, 600 },               // Sticks
        { 0, 20, 40, 60, 120, 240, 600 },               // HiHat
        { 0, 20, 40, 80, 160, 300, 800 },               // Snare
        { 0, 20, 40, 80, 160, 300, 800 },               // Tom
        { 0, 20, 40, 100, 240, 500, 1200 },             // Kick
        { 0, 20, 80, 160, 320, 700, 1800 },             // Crash
        { 0, 40, 120, 240, 500, 1000, 2400 },           // Cowbell
        { 40, 120, 300, 600, 1200, 2400, 6000 },        // Gold
        { 0, 0, 0, 0, 0, 0, 0 },                        // Wild: pays as what it stands in for
    };

    constexpr int kCombo[] = { 1, 2, 3, 4, 6, 9, 15 };

    // The chain bonus, in bets: a spin whose combo reached 4, 6, 8 or 10.
    struct BonusStep
    {
        int Combo;
        int Bets;
    };
    constexpr BonusStep kBonus[] = { { 10, 25 }, { 8, 10 }, { 6, 3 }, { 4, 1 } };

    // What a cleared symbol adds to the fever meter.
    constexpr int kFeverPerCell = 1;


    std::uint64_t Next( std::uint64_t& ioState )
    {
        // splitmix64
        std::uint64_t z = ( ioState += 0x9E3779B97F4A7C15ull );
        z = ( z ^ ( z >> 30 ) ) * 0xBF58476D1CE4E5B9ull;
        z = ( z ^ ( z >> 27 ) ) * 0x94D049BB133111EBull;
        return z ^ ( z >> 31 );
    }


    Symbol Draw( std::uint64_t& ioState )
    {
        int total = 0;
        for( int weight : kWeights )
        {
            total += weight;
        }
        int pick = static_cast<int>( ( Next( ioState ) >> 11 ) % static_cast<std::uint64_t>( total ) );
        for( int i = 0; i < SlotMachine::kSymbols; ++i )
        {
            pick -= kWeights[i];
            if( pick < 0 )
            {
                return static_cast<Symbol>( i );
            }
        }
        return Symbol::Sticks;
    }
}


const std::vector<std::int64_t>& SlotMachine::Bets()
{
    static const std::vector<std::int64_t> kBets = { 5, 10, 25, 50, 100, 250 };
    return kBets;
}


int SlotMachine::ComboMultiplier( int inCascade )
{
    const int last = static_cast<int>( std::size( kCombo ) ) - 1;
    return kCombo[std::clamp( inCascade, 0, last )];
}


int SlotMachine::PayPercent( Symbol inSymbol, int inSize )
{
    const int symbol = static_cast<int>( inSymbol );
    if( inSize < kClusterSize || symbol < 0 || symbol >= kSymbols )
    {
        return 0;
    }
    return kPays[symbol][std::min( inSize - kClusterSize, kSizes - 1 )];
}


std::int64_t SlotMachine::ChainBonus( int inCombo, std::int64_t inBet )
{
    for( const BonusStep& step : kBonus )
    {
        if( inCombo >= step.Combo )
        {
            return inBet * step.Bets;
        }
    }
    return 0;
}


std::int64_t SlotMachine::Pay( Symbol inSymbol, int inSize, std::int64_t inBet )
{
    return inBet * PayPercent( inSymbol, inSize ) / 100;
}


const char* SlotMachine::Name( Symbol inSymbol )
{
    static const char* const kNames[kSymbols] = { "Sticks", "HiHat", "Snare", "Tom", "Kick", "Crash", "Cowbell", "Gold", "Wild" };
    const int symbol = static_cast<int>( inSymbol );
    return symbol >= 0 && symbol < kSymbols ? kNames[symbol] : "";
}


std::vector<SlotMachine::Cluster> SlotMachine::FindClusters( const Grid& inGrid )
{
    std::vector<Cluster> clusters;
    for( int kind = 0; kind < static_cast<int>( Symbol::Wild ); ++kind )
    {
        const Symbol symbol = static_cast<Symbol>( kind );
        std::array<bool, kCells> seen{};
        for( int start = 0; start < kCells; ++start )
        {
            // Each cluster is grown from one of its own symbols, so wilds alone are nothing.
            if( seen[start] || inGrid[start] != symbol )
            {
                continue;
            }
            Cluster cluster;
            cluster.Kind = symbol;
            std::vector<int> open = { start };
            seen[start] = true;
            while( !open.empty() )
            {
                const int cell = open.back();
                open.pop_back();
                cluster.Cells.push_back( cell );
                const int row = cell / kColumns;
                const int column = cell % kColumns;
                const int around[4] = { row > 0 ? cell - kColumns : -1, row < kRows - 1 ? cell + kColumns : -1, column > 0 ? cell - 1 : -1, column < kColumns - 1 ? cell + 1 : -1 };
                for( int next : around )
                {
                    if( next >= 0 && !seen[next] && ( inGrid[next] == symbol || inGrid[next] == Symbol::Wild ) )
                    {
                        seen[next] = true;
                        open.push_back( next );
                    }
                }
            }
            if( static_cast<int>( cluster.Cells.size() ) >= kClusterSize )
            {
                std::sort( cluster.Cells.begin(), cluster.Cells.end() );
                clusters.push_back( std::move( cluster ) );
            }
        }
    }
    return clusters;
}


SlotMachine::Grid SlotMachine::Deal( State& ioState )
{
    Grid grid{};
    for( Symbol& cell : grid )
    {
        cell = Draw( ioState.Rng );
    }
    return grid;
}


SlotMachine::Spin SlotMachine::Play( State& ioState, std::int64_t inBet )
{
    const Grid start = Deal( ioState );
    return PlayGrid( ioState, inBet, start );
}


SlotMachine::Spin SlotMachine::PlayGrid( State& ioState, std::int64_t inBet, const Grid& inStart )
{
    Spin spin;
    spin.Free = ioState.SoloLeft > 0;
    spin.Bet = spin.Free ? ioState.SoloBet : inBet;
    spin.Start = inStart;
    spin.FeverBefore = ioState.Fever;
    // A solo's combo and cowbells run on from its last spin.
    int cascade = spin.Free ? ioState.SoloCombo : 0;
    int cowbells = spin.Free ? ioState.SoloCowbells : 0;
    int cleared = 0;
    Grid grid = inStart;
    for( ;; )
    {
        std::vector<Cluster> clusters = FindClusters( grid );
        if( clusters.empty() )
        {
            break;
        }
        Step step;
        step.Before = grid;
        std::array<bool, kCells> gone{};
        for( const Cluster& cluster : clusters )
        {
            for( int cell : cluster.Cells )
            {
                gone[cell] = true;
            }
        }
        for( int cell = 0; cell < kCells; ++cell )
        {
            if( gone[cell] )
            {
                ++cleared;
                if( grid[cell] == Symbol::Cowbell )
                {
                    ++step.Cowbells;
                }
            }
        }
        cowbells += step.Cowbells;
        step.Multiplier = std::min( ComboMultiplier( cascade ) + cowbells, kMaxMultiplier );
        for( Cluster& cluster : clusters )
        {
            cluster.Pay = Pay( cluster.Kind, static_cast<int>( cluster.Cells.size() ), spin.Bet ) * step.Multiplier;
            step.Win += cluster.Pay;
        }
        step.Clusters = std::move( clusters );
        // The fall: each column's survivors drop to its floor, new symbols come in over them.
        for( int column = 0; column < kColumns; ++column )
        {
            int write = kRows - 1;
            for( int row = kRows - 1; row >= 0; --row )
            {
                const int cell = row * kColumns + column;
                if( !gone[cell] )
                {
                    const int to = write * kColumns + column;
                    step.After[to] = grid[cell];
                    step.Fall[to] = write - row;
                    --write;
                }
            }
            const int fresh = write + 1;
            for( int row = write; row >= 0; --row )
            {
                const int to = row * kColumns + column;
                step.After[to] = Draw( ioState.Rng );
                step.Fall[to] = fresh;
            }
        }
        grid = step.After;
        spin.Win += step.Win;
        spin.Multiplier = std::max( spin.Multiplier, step.Multiplier );
        spin.Steps.push_back( std::move( step ) );
        ++cascade;
    }
    spin.Combo = static_cast<int>( spin.Steps.size() );
    spin.Bonus = ChainBonus( spin.Combo, spin.Bet );
    spin.Win += spin.Bonus;
    if( spin.Free )
    {
        ioState.SoloCombo = cascade;
        ioState.SoloCowbells = cowbells;
        if( --ioState.SoloLeft == 0 )
        {
            ioState.SoloCombo = 0;
            ioState.SoloCowbells = 0;
            ioState.SoloBet = 0;
        }
    }
    else
    {
        ioState.Fever = std::min( ioState.Fever + cleared * kFeverPerCell, kFeverFull );
        if( ioState.Fever >= kFeverFull )
        {
            ioState.Fever = 0;
            ioState.SoloLeft = kSoloSpins;
            ioState.SoloBet = spin.Bet;
            ioState.SoloCombo = 0;
            ioState.SoloCowbells = 0;
            spin.SoloStarted = true;
        }
    }
    spin.FeverAfter = spin.SoloStarted ? kFeverFull : ioState.Fever;
    spin.SoloLeft = ioState.SoloLeft;
    return spin;
}


bool SlotMachine::Flip( State& ioState )
{
    return ( Next( ioState.Rng ) >> 33 ) & 1ull;
}


void SlotMachine::Seed( State& ioState, std::uint64_t inSeed )
{
    // The generator steps its state by a constant, so the state itself is scrambled from the
    // seed: seeds one apart would otherwise deal the same run one draw apart.
    std::uint64_t seed = inSeed ^ 0xD1B54A32D192ED03ull;
    ioState.Rng = Next( seed );
}
