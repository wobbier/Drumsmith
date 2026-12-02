#pragma once
#include "CoreGame/RecordCollection.h"
#include <string>
#include <vector>

// The words and picks of the records station's panel (Docs/Hideout-and-Progression.md → The
// records station): the counts, how far the next storage unit is, what it takes to press a tape
// to vinyl, and the most-played strip. Plain data in, text out: no engine, no UI, so the tests can
// hold it to its rules. Hideout::FillCollection puts the results on the page.
namespace CollectionPanel
{
    // How many records the most-played strip shows.
    constexpr int kStripRecords = 6;

    // "TAPE", "VINYL", "GOLD"; empty for None.
    const char* Mark( RecordFormat inFormat );
    // "tape", "vinyl", "gold": the page's class for the mark; empty for None.
    const char* MarkClass( RecordFormat inFormat );
    // An accuracy as the panel prints it: one decimal, dropped when it is ".0" ("84%", "84.5%").
    std::string Percent( double inAccuracy );
    // "16 records: 12 tapes, 3 vinyl, 1 gold" (a format with none is left out; "1 record: 1 tape").
    // With nothing owned, how to get the first tape, from the rules' tape mark.
    std::string CountsLine( const RecordRules& inRules, const RecordCounts& inCounts );

    // The next storage unit for one format (the units storing inStores, in the rules' order):
    // the first that isn't in the room yet.
    struct NextUnit
    {
        int Unit = -1;          // an index into RecordRules::Units; -1: every unit is in
        int ToGo = 0;           // records of the format (RecordCounts::Reached) still to get; 0: enough
        bool LaterRoom = false; // it first belongs to a later room than the hideout's (its Tier)
        int Loose = 0;          // records of the format with no room in the units that are in
    };
    NextUnit Next( const RecordRules& inRules, const RecordCounts& inCounts, const RecordStorage& inStorage, RecordFormat inStores, int inTier );
    // The line for it, inTierNames being the rooms' names by tier ("the Garage"):
    //   "Next for your tapes: Shoebox of tapes, 2 more to go."
    //   "Next for your vinyl: Record cabinet, in the Garage (3 more to go)." / "(you have enough)"
    //   "Every tape unit is in the room." and, with records left over, "4 tapes have nowhere to go."
    // A format whose rules have no unit gets no line.
    std::string NextLine( const RecordRules& inRules, const NextUnit& inNext, RecordFormat inStores, const std::vector<std::string>& inTierNames );

    // What the record needs for the next format up, against what it has:
    //   a tape:  "90% to press this to vinyl; your best is 84%." (with the vinyl rule's full combo:
    //            "90% and a full combo to press this to vinyl; ...", a full combo only: "A full
    //            combo presses this to vinyl.")
    //   a vinyl: "A full combo makes this a gold pressing." (an accuracy too: "A full combo at 95%
    //            makes this a gold pressing; your best is 92%.")
    //   gold, or a record not owned: empty.
    std::string UpgradeLine( const RecordRules& inRules, const RecordEntry& inEntry );

    // The most-played strip: the owned records of inMostPlayed (RecordCollection::MostPlayed, which
    // lists unowned songs too) in its order, as indices into inCollection, at most inCount.
    std::vector<int> Strip( const std::vector<RecordEntry>& inCollection, const std::vector<RecordEntry>& inMostPlayed, int inCount = kStripRecords );
}
