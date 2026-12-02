#include "Hideout/RecordDisplayPlan.h"
#include <algorithm>
#include <map>

namespace
{
    // How many a display takes from what is left: its capacity, or all of it (0), never more
    // than kMaxRecords.
    int Takes( int inCapacity, int inLeft )
    {
        const int room = inCapacity > 0 ? std::min( inCapacity, RecordDisplayPlanner::kMaxRecords ) : RecordDisplayPlanner::kMaxRecords;
        return std::max( 0, std::min( room, inLeft ) );
    }
}


std::vector<RecordDisplayPlan> RecordDisplayPlanner::Plan( const RecordRules& inRules, const std::vector<RecordEntry>& inCollection, const RecordStorage& inStorage,
    const std::vector<RecordEntry>& inMostPlayed, const std::vector<RecordDisplaySpec>& inSpecs )
{
    std::vector<RecordDisplayPlan> plans( inSpecs.size() );

    // A wall's list: the most played that are owned, the gold pressings first if it asks.
    std::vector<RecordEntry> owned;
    for( const RecordEntry& entry : inMostPlayed )
    {
        if( entry.Format != RecordFormat::None )
        {
            owned.push_back( entry );
        }
    }
    std::vector<RecordEntry> goldFirst = owned;
    std::stable_partition( goldFirst.begin(), goldFirst.end(), []( const RecordEntry& inEntry ) { return inEntry.Format == RecordFormat::Gold; } );

    // How far into its records each unit's runs have got.
    std::map<std::string, int> dealt;
    for( size_t i = 0; i < inSpecs.size(); ++i )
    {
        const RecordDisplaySpec& spec = inSpecs[i];
        RecordDisplayPlan& plan = plans[i];
        const RecordUnitState* state = nullptr;
        const RecordStorageUnit* unit = nullptr;
        if( !spec.Unit.empty() )
        {
            unit = inRules.FindUnit( spec.Unit );
            state = unit ? inStorage.Find( inRules, spec.Unit ) : nullptr;
            if( !unit || !state )
            {
                plan.UnknownUnit = true;
                continue;
            }
            if( !state->Unlocked )
            {
                plan.Shown = false;
                continue;
            }
        }
        switch( spec.Shows )
        {
        case RecordDisplaySpec::Kind::Turntable:
            break;
        case RecordDisplaySpec::Kind::Wall:
        {
            const std::vector<RecordEntry>& list = spec.GoldFirst ? goldFirst : owned;
            const int first = std::clamp( spec.Rank, 0, static_cast<int>( list.size() ) );
            const int left = static_cast<int>( list.size() ) - first;
            const int count = Takes( spec.Capacity, left );
            plan.Records.assign( list.begin() + first, list.begin() + first + count );
            break;
        }
        case RecordDisplaySpec::Kind::Run:
        {
            if( !unit )
            {
                // The whole collection, in shelf order, from Rank.
                const int first = std::clamp( spec.Rank, 0, static_cast<int>( inCollection.size() ) );
                const int count = Takes( spec.Capacity, static_cast<int>( inCollection.size() ) - first );
                plan.Records.assign( inCollection.begin() + first, inCollection.begin() + first + count );
                break;
            }
            // The unit's records, after what its runs before this one took.
            const std::vector<int> stored = RecordCollection::Stored( inCollection, unit->Stores );
            int& taken = dealt[spec.Unit];
            const int first = state->First + taken;
            const int end = std::min( state->First + state->Held, static_cast<int>( stored.size() ) );
            const int count = Takes( spec.Capacity, end - first );
            for( int k = first; k < first + count; ++k )
            {
                plan.Records.push_back( inCollection[static_cast<size_t>( stored[static_cast<size_t>( k )] )] );
            }
            taken += count;
            break;
        }
        }
    }
    return plans;
}


bool RecordDisplayPlanner::HasWall( const std::vector<RecordDisplaySpec>& inSpecs )
{
    return std::any_of( inSpecs.begin(), inSpecs.end(), []( const RecordDisplaySpec& inSpec ) { return inSpec.Shows == RecordDisplaySpec::Kind::Wall; } );
}
