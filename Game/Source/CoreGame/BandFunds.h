#pragma once
#include "Config/PlayerProfile.h"
#include "JSON.h"
#include <cstdint>
#include <string>

// What playing pays (Progression.json's Funds block; Docs/Hideout-and-Progression.md → The band
// fund). Every amount is whole dollars.
struct FundsRules
{
    // A song: Base, plus PerNote for each note hit, scaled by how far the accuracy is from
    // AccuracyFloor (nothing at or under it) up to 100.
    double SongBase = 20.0;
    double SongPerNote = 0.08;
    double AccuracyFloor = 30.0;
    // On top of that, as a share of it: a full combo, a song played in a gig or a story set.
    double FullComboBonus = 0.5;
    double GigBonus = 0.5;
    // A run the crowd meter ended is paid this share.
    double FailedShare = 0.25;
    // Flat: the first time a campaign song is beaten, a side gig passed, a story set passed.
    std::int64_t SongBeaten = 100;
    std::int64_t GigPassed = 150;
    std::int64_t SetPassed = 300;
    // A practice lesson: up to Lesson by its accuracy, and LessonPassed the first time it passes.
    std::int64_t Lesson = 10;
    std::int64_t LessonPassed = 50;
};

// One run of a song, as the fund sees it.
struct FundsSongRun
{
    int NotesHit = 0;
    double Accuracy = 0.0;      // 0 to 100
    bool FullCombo = false;
    bool Failed = false;        // the crowd meter ended it
    bool Gig = false;           // part of a gig or a story set
    bool FirstBeaten = false;   // it beat a campaign song for the first time
};

// The band fund (PlayerProfile::Funds): what the band is paid for playing, and the one way money
// goes in or out. The hideout's slot machine stakes it; hideout upgrades will be bought with it
// (Spend is what a shop calls). Nothing here saves the profile: the caller does.
namespace BandFunds
{
    // The rules of a Progression.json root; the defaults where it has no Funds block or a field
    // of it is missing or negative.
    FundsRules LoadRules( const json& inRoot );

    // What a run of a song pays, by the rules. Never negative.
    std::int64_t SongPayout( const FundsRules& inRules, const FundsSongRun& inRun );
    // What a practice lesson's run pays.
    std::int64_t LessonPayout( const FundsRules& inRules, double inAccuracy, bool inFirstPass );

    // Pay for playing: into the fund, counted in FundsEarned and noted in the log. Amounts of 0
    // or less do nothing.
    void Earn( PlayerProfile& ioProfile, std::int64_t inAmount, const std::string& inReason );
    // Money in from anything else (the slot machine's pay): not counted as earned, not logged.
    void Add( PlayerProfile& ioProfile, std::int64_t inAmount );
    bool CanAfford( const PlayerProfile& inProfile, std::int64_t inAmount );
    // Takes inAmount out; false, and nothing changes, when the fund hasn't got it (or the amount
    // is negative). A reason is noted in the log; an empty one (a spin of the machine) isn't.
    bool Spend( PlayerProfile& ioProfile, std::int64_t inAmount, const std::string& inReason = std::string() );
    // A line of the log, the latest first, trimmed to PlayerProfile::kFundsLog.
    void Note( PlayerProfile& ioProfile, std::int64_t inAmount, const std::string& inReason );

    // "$1,240"; "-$35" for a negative amount.
    std::string Format( std::int64_t inAmount );
}
