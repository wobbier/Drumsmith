#include <doctest/doctest.h>
#include "CoreGame/SlotMachine.h"
#include <algorithm>
#include <cstdint>
#include <set>
#include <vector>

namespace
{
    using Symbol = SlotMachine::Symbol;
    using Grid = SlotMachine::Grid;
    constexpr Symbol S = Symbol::Sticks;
    constexpr Symbol H = Symbol::HiHat;
    constexpr Symbol N = Symbol::Snare;
    constexpr Symbol T = Symbol::Tom;
    constexpr Symbol K = Symbol::Kick;
    constexpr Symbol C = Symbol::Crash;
    constexpr Symbol B = Symbol::Cowbell;
    constexpr Symbol G = Symbol::Gold;
    constexpr Symbol W = Symbol::Wild;

    // A grid where nothing touches its own kind: no cluster anywhere.
    constexpr Grid kNothing = {
        S, H, N, T, K,
        H, N, T, K, S,
        N, T, K, S, H,
        T, K, S, H, N,
    };

    SlotMachine::State Seeded( std::uint64_t inSeed )
    {
        SlotMachine::State state;
        SlotMachine::Seed( state, inSeed );
        return state;
    }
}


TEST_CASE( "SlotMachine: three touching are a cluster, two are not, and corners don't touch" )
{
    CHECK( SlotMachine::FindClusters( kNothing ).empty() );
    Grid grid = kNothing;
    // An L of four crashes (kNothing has none): (0,0), (1,0), (2,0), (2,1).
    grid[0] = C;
    grid[5] = C;
    grid[10] = C;
    grid[11] = C;
    std::vector<SlotMachine::Cluster> clusters = SlotMachine::FindClusters( grid );
    REQUIRE( clusters.size() == 1 );
    CHECK( clusters[0].Kind == C );
    CHECK( clusters[0].Cells == std::vector<int>{ 0, 5, 10, 11 } );
    // Take one away: three is still a cluster.
    grid[11] = kNothing[11];
    clusters = SlotMachine::FindClusters( grid );
    REQUIRE( clusters.size() == 1 );
    CHECK( clusters[0].Cells == std::vector<int>{ 0, 5, 10 } );
    // Two are nothing, and a third on the diagonal, (2,1), doesn't join them.
    grid[10] = kNothing[10];
    CHECK( SlotMachine::FindClusters( grid ).empty() );
    grid[11] = C;
    CHECK( SlotMachine::FindClusters( grid ).empty() );
}


TEST_CASE( "SlotMachine: a wild stands in for anything, and can be in two clusters at once" )
{
    Grid grid = kNothing;
    // Three snares in the top row, a wild, three toms after it... a row of five can't hold both,
    // so: snares down column 0 and toms down column 2, a wild between them on each of two rows.
    grid = {
        N, W, T, K, S,
        N, H, T, S, H,
        N, K, T, H, K,
        S, H, K, S, H,
    };
    std::vector<SlotMachine::Cluster> clusters = SlotMachine::FindClusters( grid );
    REQUIRE( clusters.size() == 2 );
    CHECK( clusters[0].Kind == N );
    CHECK( clusters[0].Cells == std::vector<int>{ 0, 1, 5, 10 } );
    CHECK( clusters[1].Kind == T );
    CHECK( clusters[1].Cells == std::vector<int>{ 1, 2, 7, 12 } );
    // Wilds alone are nothing.
    Grid wilds = kNothing;
    wilds[0] = W;
    wilds[1] = W;
    wilds[5] = W;
    wilds[6] = W;
    for( const SlotMachine::Cluster& cluster : SlotMachine::FindClusters( wilds ) )
    {
        // What they join pays as that symbol; no cluster is of wilds.
        CHECK( cluster.Kind != W );
    }
    // A wild that brings each of its neighbours to only two is nothing either.
    const Grid only = {
        S, H, N, T, K,
        N, W, S, H, N,
        T, K, T, K, S,
        H, N, H, N, T,
    };
    CHECK( SlotMachine::FindClusters( only ).empty() );
}


TEST_CASE( "SlotMachine: bigger clusters and better symbols pay more" )
{
    for( int symbol = 0; symbol < static_cast<int>( W ); ++symbol )
    {
        const Symbol kind = static_cast<Symbol>( symbol );
        CHECK( SlotMachine::Pay( kind, 2, 100 ) == 0 );
        // Three may only pop; four always pays.
        CHECK( SlotMachine::Pay( kind, 3, 100 ) < SlotMachine::Pay( kind, 4, 100 ) );
        for( int size = 5; size <= 9; ++size )
        {
            CHECK( SlotMachine::Pay( kind, size, 100 ) > SlotMachine::Pay( kind, size - 1, 100 ) );
        }
        // Past nine it pays as nine.
        CHECK( SlotMachine::Pay( kind, 20, 100 ) == SlotMachine::Pay( kind, 9, 100 ) );
        if( symbol > 0 )
        {
            CHECK( SlotMachine::Pay( kind, 4, 100 ) >= SlotMachine::Pay( static_cast<Symbol>( symbol - 1 ), 4, 100 ) );
        }
    }
    CHECK( SlotMachine::Pay( G, 4, 100 ) > SlotMachine::Pay( S, 4, 100 ) * 5 );
    // The best symbol pays even at three.
    CHECK( SlotMachine::Pay( G, 3, 100 ) > 0 );
    CHECK( SlotMachine::Pay( S, 3, 100 ) == 0 );
    // The pay scales with the bet, and every pay at every bet is a whole number of dollars: no
    // cents are lost to rounding, the smallest bet's smallest win included.
    CHECK( SlotMachine::Pay( K, 5, 250 ) == SlotMachine::Pay( K, 5, 50 ) * 5 );
    CHECK( SlotMachine::Pay( S, 4, SlotMachine::Bets().front() ) >= 1 );
    for( std::int64_t bet : SlotMachine::Bets() )
    {
        for( int symbol = 0; symbol < static_cast<int>( W ); ++symbol )
        {
            for( int size = 3; size <= 9; ++size )
            {
                CHECK( ( bet * SlotMachine::PayPercent( static_cast<Symbol>( symbol ), size ) ) % 100 == 0 );
            }
        }
    }
    CHECK( std::is_sorted( SlotMachine::Bets().begin(), SlotMachine::Bets().end() ) );
}


TEST_CASE( "SlotMachine: a spin with no cluster pays nothing and has no combo" )
{
    SlotMachine::State state = Seeded( 11 );
    const SlotMachine::Spin spin = SlotMachine::PlayGrid( state, 25, kNothing );
    CHECK( spin.Bet == 25 );
    CHECK_FALSE( spin.Free );
    CHECK( spin.Steps.empty() );
    CHECK( spin.Win == 0 );
    CHECK( spin.Combo == 0 );
    CHECK( spin.FeverAfter == 0 );
}


TEST_CASE( "SlotMachine: a paying cluster clears, what was over it falls and the top refills" )
{
    Grid grid = kNothing;
    // Four gold records along the bottom row.
    grid[15] = G;
    grid[16] = G;
    grid[17] = G;
    grid[18] = G;
    SlotMachine::State state = Seeded( 5 );
    const SlotMachine::Spin spin = SlotMachine::PlayGrid( state, 100, grid );
    REQUIRE( spin.Steps.size() >= 1 );
    const SlotMachine::Step& first = spin.Steps[0];
    CHECK( first.Before == grid );
    REQUIRE( first.Clusters.size() == 1 );
    CHECK( first.Clusters[0].Kind == G );
    CHECK( first.Multiplier == 1 );
    CHECK( first.Win == SlotMachine::Pay( G, 4, 100 ) );
    CHECK( first.Clusters[0].Pay == first.Win );
    // Columns 0 to 3 lost their bottom cell: each survivor is a row lower, a new symbol on top.
    for( int column = 0; column < 4; ++column )
    {
        for( int row = 1; row < SlotMachine::kRows; ++row )
        {
            const int cell = row * SlotMachine::kColumns + column;
            CHECK( first.After[cell] == grid[cell - SlotMachine::kColumns] );
            CHECK( first.Fall[cell] == 1 );
        }
        CHECK( first.Fall[column] == 1 );
    }
    // Column 4 is as it was.
    for( int row = 0; row < SlotMachine::kRows; ++row )
    {
        const int cell = row * SlotMachine::kColumns + 4;
        CHECK( first.After[cell] == grid[cell] );
        CHECK( first.Fall[cell] == 0 );
    }
    // The spin's win is its steps', its combo their count, and each step starts where the last ended.
    std::int64_t total = 0;
    for( size_t i = 0; i < spin.Steps.size(); ++i )
    {
        total += spin.Steps[i].Win;
        if( i > 0 )
        {
            CHECK( spin.Steps[i].Before == spin.Steps[i - 1].After );
        }
    }
    CHECK( spin.Win == total + spin.Bonus );
    CHECK( spin.Bonus == SlotMachine::ChainBonus( spin.Combo, 100 ) );
    CHECK( spin.Combo == static_cast<int>( spin.Steps.size() ) );
    CHECK( SlotMachine::FindClusters( spin.Steps.back().After ).empty() );
}


TEST_CASE( "SlotMachine: the combo's multiplier climbs with each cascade and cowbells add to it" )
{
    CHECK( SlotMachine::ComboMultiplier( 0 ) == 1 );
    for( int cascade = 1; cascade < 7; ++cascade )
    {
        CHECK( SlotMachine::ComboMultiplier( cascade ) > SlotMachine::ComboMultiplier( cascade - 1 ) );
    }
    CHECK( SlotMachine::ComboMultiplier( 40 ) == SlotMachine::ComboMultiplier( 6 ) );

    // Four cowbells in a square: the first step is already at 1 + 4.
    Grid grid = kNothing;
    grid[0] = B;
    grid[1] = B;
    grid[5] = B;
    grid[6] = B;
    SlotMachine::State state = Seeded( 3 );
    const SlotMachine::Spin spin = SlotMachine::PlayGrid( state, 100, grid );
    REQUIRE( spin.Steps.size() >= 1 );
    CHECK( spin.Steps[0].Cowbells == 4 );
    CHECK( spin.Steps[0].Multiplier == 5 );
    CHECK( spin.Steps[0].Win == SlotMachine::Pay( B, 4, 100 ) * 5 );
    CHECK( spin.Steps[0].Win > 0 );

    // Over many spins: every step's multiplier is the ladder's plus the cowbells so far, and
    // never under the step before it.
    SlotMachine::State long_run = Seeded( 99 );
    int deepest = 0;
    for( int i = 0; i < 20000; ++i )
    {
        long_run.Fever = 0;     // no solos here: each spin's combo starts over
        const SlotMachine::Spin played = SlotMachine::Play( long_run, 100 );
        int cowbells = 0;
        for( size_t step = 0; step < played.Steps.size(); ++step )
        {
            cowbells += played.Steps[step].Cowbells;
            CHECK( played.Steps[step].Multiplier == std::min( SlotMachine::ComboMultiplier( static_cast<int>( step ) ) + cowbells, SlotMachine::kMaxMultiplier ) );
        }
        deepest = std::max( deepest, played.Combo );
    }
    // Chains are the point: over 20,000 spins some run seven deep or more.
    CHECK( deepest >= 7 );
}


TEST_CASE( "SlotMachine: a long chain pays a bonus on top, however little its clusters paid" )
{
    CHECK( SlotMachine::ChainBonus( 0, 100 ) == 0 );
    CHECK( SlotMachine::ChainBonus( SlotMachine::kBonusCombo - 1, 100 ) == 0 );
    CHECK( SlotMachine::ChainBonus( SlotMachine::kBonusCombo, 100 ) == 100 );
    for( int combo = SlotMachine::kBonusCombo; combo < 30; ++combo )
    {
        CHECK( SlotMachine::ChainBonus( combo + 1, 100 ) >= SlotMachine::ChainBonus( combo, 100 ) );
    }
    CHECK( SlotMachine::ChainBonus( 10, 100 ) > SlotMachine::ChainBonus( 6, 100 ) );
    CHECK( SlotMachine::ChainBonus( 6, 250 ) == SlotMachine::ChainBonus( 6, 50 ) * 5 );

    // Over many spins: every spin's win is its steps' and its bonus, and a spin that chained
    // four or more never comes back with nothing.
    SlotMachine::State state = Seeded( 404 );
    int bonuses = 0;
    for( int i = 0; i < 20000; ++i )
    {
        const SlotMachine::Spin spin = SlotMachine::Play( state, 10 );
        std::int64_t steps = 0;
        for( const SlotMachine::Step& step : spin.Steps )
        {
            steps += step.Win;
        }
        CHECK( spin.Win == steps + spin.Bonus );
        CHECK( spin.Bonus == SlotMachine::ChainBonus( spin.Combo, spin.Bet ) );
        if( spin.Combo >= SlotMachine::kBonusCombo )
        {
            CHECK( spin.Win >= spin.Bet );
            ++bonuses;
        }
    }
    CHECK( bonuses > 1000 );
}


TEST_CASE( "SlotMachine: clearing symbols fills the fever meter, and a full one starts a drum solo" )
{
    SlotMachine::State state = Seeded( 21 );
    Grid grid = kNothing;
    grid[15] = G;
    grid[16] = G;
    grid[17] = G;
    grid[18] = G;
    const SlotMachine::Spin spin = SlotMachine::PlayGrid( state, 50, grid );
    CHECK( spin.FeverBefore == 0 );
    CHECK( spin.FeverAfter >= 4 );
    CHECK( state.Fever == spin.FeverAfter );
    CHECK_FALSE( spin.SoloStarted );

    // Nearly full: the next paying spin tips it over.
    state.Fever = SlotMachine::kFeverFull - 1;
    const SlotMachine::Spin tipped = SlotMachine::PlayGrid( state, 50, grid );
    CHECK( tipped.SoloStarted );
    CHECK( tipped.FeverAfter == SlotMachine::kFeverFull );
    CHECK( tipped.SoloLeft == SlotMachine::kSoloSpins );
    CHECK( state.Fever == 0 );
    CHECK( state.SoloBet == 50 );

    // The solo: free spins at the bet that started it, whatever is asked for; its combo only climbs.
    int combo = 0;
    for( int i = 0; i < SlotMachine::kSoloSpins; ++i )
    {
        const SlotMachine::Spin free = SlotMachine::Play( state, 250 );
        CHECK( free.Free );
        CHECK( free.Bet == 50 );
        CHECK( free.SoloLeft == SlotMachine::kSoloSpins - 1 - i );
        CHECK_FALSE( free.SoloStarted );
        for( const SlotMachine::Step& step : free.Steps )
        {
            CHECK( step.Multiplier >= SlotMachine::ComboMultiplier( combo ) );
            ++combo;
        }
        // A solo doesn't feed the meter.
        CHECK( state.Fever == 0 );
    }
    CHECK( state.SoloLeft == 0 );
    // And the next spin is paid for again, from the bottom of the ladder.
    const SlotMachine::Spin after = SlotMachine::PlayGrid( state, 10, grid );
    CHECK_FALSE( after.Free );
    CHECK( after.Bet == 10 );
    REQUIRE( after.Steps.size() >= 1 );
    CHECK( after.Steps[0].Multiplier == 1 );
}


TEST_CASE( "SlotMachine: a seed replays a session, and different seeds part ways" )
{
    SlotMachine::State a = Seeded( 1234 );
    SlotMachine::State b = Seeded( 1234 );
    SlotMachine::State c = Seeded( 1235 );
    bool differs = false;
    for( int i = 0; i < 200; ++i )
    {
        const SlotMachine::Spin first = SlotMachine::Play( a, 25 );
        const SlotMachine::Spin second = SlotMachine::Play( b, 25 );
        const SlotMachine::Spin other = SlotMachine::Play( c, 25 );
        CHECK( first.Start == second.Start );
        CHECK( first.Win == second.Win );
        CHECK( first.Combo == second.Combo );
        differs = differs || first.Start != other.Start;
    }
    CHECK( differs );
    CHECK( SlotMachine::Flip( a ) == SlotMachine::Flip( b ) );
}


TEST_CASE( "SlotMachine: double or nothing is an even call" )
{
    SlotMachine::State state = Seeded( 77 );
    int doubled = 0;
    const int flips = 40000;
    for( int i = 0; i < flips; ++i )
    {
        doubled += SlotMachine::Flip( state ) ? 1 : 0;
    }
    CHECK( doubled > flips * 48 / 100 );
    CHECK( doubled < flips * 52 / 100 );
}


TEST_CASE( "SlotMachine: every symbol is dealt, the better ones less often" )
{
    SlotMachine::State state = Seeded( 8 );
    int counts[SlotMachine::kSymbols] = {};
    for( int i = 0; i < 5000; ++i )
    {
        for( Symbol symbol : SlotMachine::Deal( state ) )
        {
            ++counts[static_cast<int>( symbol )];
        }
    }
    for( int count : counts )
    {
        CHECK( count > 0 );
    }
    CHECK( counts[static_cast<int>( S )] > counts[static_cast<int>( K )] );
    CHECK( counts[static_cast<int>( K )] > counts[static_cast<int>( B )] );
    CHECK( counts[static_cast<int>( B )] > counts[static_cast<int>( G )] );
    CHECK( counts[static_cast<int>( G )] > counts[static_cast<int>( W )] );
}


TEST_CASE( "SlotMachine: over a long run it gives back a little less than it takes" )
{
    // 400,000 paid spins from one seed (the same on every machine), solos included.
    SlotMachine::State state = Seeded( 2026 );
    const std::int64_t bet = 100;
    std::int64_t in = 0;
    std::int64_t out = 0;
    int paid = 0;
    int hits = 0;
    int solos = 0;
    int chains = 0;     // paid spins whose combo reached three
    while( paid < 400000 )
    {
        const SlotMachine::Spin spin = SlotMachine::Play( state, bet );
        if( !spin.Free )
        {
            in += bet;
            ++paid;
            hits += spin.Win > 0 ? 1 : 0;
            chains += spin.Combo >= 3 ? 1 : 0;
        }
        out += spin.Win;
        solos += spin.SoloStarted ? 1 : 0;
    }
    const double back = static_cast<double>( out ) / static_cast<double>( in );
    MESSAGE( "the machine gave back ", back * 100.0, "% over ", paid, " spins; ", solos, " solos" );
    // The house keeps a little: fun to play, and not a way to print the band's money.
    CHECK( back > 0.92 );
    CHECK( back < 0.995 );
    // Something pays about every other spin, and a solo comes round every few dozen.
    CHECK( hits > paid * 44 / 100 );
    CHECK( hits < paid * 55 / 100 );
    CHECK( solos > paid / 60 );
    CHECK( solos < paid / 25 );
    // Combo crazy: about one spin in five chains three or more.
    CHECK( chains > paid * 15 / 100 );
    CHECK( chains < paid * 25 / 100 );
}
