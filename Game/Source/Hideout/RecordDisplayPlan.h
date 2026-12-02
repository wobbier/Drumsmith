#pragma once
#include "CoreGame/RecordCollection.h"
#include <string>
#include <vector>

// Which of the player's records each of a room's record displays shows (Docs/Hideout-and-Progression.md
// → The room's record displays). Plain data in, plain data out: no engine, no scene, so the tests
// can hold it to its rules. Hideout::BuildRecords reads the room's HideoutRecords markers into
// RecordDisplaySpecs, plans them, and builds what the plan says.

// One display as the plan sees it (a HideoutRecords marker without Library).
struct RecordDisplaySpec
{
    enum class Kind : int { Run = 0, Wall, Turntable };

    Kind Shows = Kind::Run;
    // The storage unit it is part of (RecordStorageUnit::Id). A run shows that unit's records;
    // a wall or a turntable naming one is there only once the unit is. Empty: a run shows the
    // whole collection in shelf order, a wall or turntable is always there.
    std::string Unit;
    // Records it holds. 0: a run takes the rest of its unit (or of the collection), a wall the
    // rest of its list; never more than kMaxRecords.
    int Capacity = 0;
    // Where it starts: a wall's first rank (0 the most played), a run without a unit's first
    // record of the collection. A run in a unit always starts where the unit's last display ended.
    int Rank = 0;
    // A wall: the gold pressings first, each kept in its most-played order.
    bool GoldFirst = false;
};

// What a display shows.
struct RecordDisplayPlan
{
    // False when the unit it names isn't in the room (RecordUnitState::Unlocked): the marker and
    // everything under it (the crate, the shelf) goes.
    bool Shown = true;
    // The unit it names isn't one of the rules' (a typo in a room script): it stays, empty.
    bool UnknownUnit = false;
    std::vector<RecordEntry> Records;
};

namespace RecordDisplayPlanner
{
    // No display builds more than this many records.
    constexpr int kMaxRecords = 240;

    // The plan for each spec, in the specs' order.
    //   A run in a unit: the unit's records (RecordCollection::Stored( collection, its format )
    //   from its state's First, Held of them), dealt to the unit's runs in the specs' order, each
    //   taking up to its Capacity. A unit with more room than its runs leaves the rest unshown.
    //   A wall: inMostPlayed (RecordCollection::MostPlayed's order) without the songs not owned,
    //   the gold pressings first with GoldFirst, from Rank, Capacity of them.
    //   A turntable: no records (it plays what the radio plays).
    std::vector<RecordDisplayPlan> Plan( const RecordRules& inRules, const std::vector<RecordEntry>& inCollection, const RecordStorage& inStorage,
        const std::vector<RecordEntry>& inMostPlayed, const std::vector<RecordDisplaySpec>& inSpecs );

    // Whether any of the specs is a wall (only a wall reads the most-played list).
    bool HasWall( const std::vector<RecordDisplaySpec>& inSpecs );
}
