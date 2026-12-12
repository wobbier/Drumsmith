#include <doctest/doctest.h>
#include "Config/PlayerProfile.h"
#include "CoreGame/BandFunds.h"
#include "CoreGame/Progression.h"
#include "JSON.h"
#include <filesystem>
#include <fstream>
#include <string>

namespace
{
    FundsSongRun Run( int inNotesHit, double inAccuracy )
    {
        FundsSongRun run;
        run.NotesHit = inNotesHit;
        run.Accuracy = inAccuracy;
        return run;
    }
}


TEST_CASE( "BandFunds: a better run of a song pays more, and a run at the floor pays nothing" )
{
    const FundsRules rules;
    CHECK( BandFunds::SongPayout( rules, Run( 800, 30.0 ) ) == 0 );
    CHECK( BandFunds::SongPayout( rules, Run( 800, 10.0 ) ) == 0 );
    const std::int64_t fair = BandFunds::SongPayout( rules, Run( 600, 65.0 ) );
    const std::int64_t good = BandFunds::SongPayout( rules, Run( 800, 90.0 ) );
    const std::int64_t perfect = BandFunds::SongPayout( rules, Run( 1000, 100.0 ) );
    CHECK( fair > 0 );
    CHECK( good > fair );
    CHECK( perfect > good );
    // By the defaults: (20 + 0.08 * 1000) at full scale.
    CHECK( perfect == 100 );
    // More notes, more pay; never negative, whatever is passed in.
    CHECK( BandFunds::SongPayout( rules, Run( 2000, 100.0 ) ) > perfect );
    CHECK( BandFunds::SongPayout( rules, Run( -50, 100.0 ) ) == 20 );
    CHECK( BandFunds::SongPayout( rules, Run( 1000, 250.0 ) ) == perfect );
}


TEST_CASE( "BandFunds: a full combo, a gig and a first beaten song pay on top; a failed run a share" )
{
    const FundsRules rules;
    const std::int64_t plain = BandFunds::SongPayout( rules, Run( 1000, 100.0 ) );
    FundsSongRun combo = Run( 1000, 100.0 );
    combo.FullCombo = true;
    CHECK( BandFunds::SongPayout( rules, combo ) == 150 );
    FundsSongRun gig = combo;
    gig.Gig = true;
    CHECK( BandFunds::SongPayout( rules, gig ) == 200 );
    FundsSongRun beaten = Run( 1000, 100.0 );
    beaten.FirstBeaten = true;
    CHECK( BandFunds::SongPayout( rules, beaten ) == plain + rules.SongBeaten );
    // The crowd walked out: a quarter, no full combo bonus, nothing for beating it.
    FundsSongRun failed = combo;
    failed.Failed = true;
    failed.FirstBeaten = true;
    CHECK( BandFunds::SongPayout( rules, failed ) == 25 );
}


TEST_CASE( "BandFunds: a lesson pays a little, and more the first time it passes" )
{
    const FundsRules rules;
    CHECK( BandFunds::LessonPayout( rules, 100.0, false ) == rules.Lesson );
    CHECK( BandFunds::LessonPayout( rules, 0.0, false ) == 0 );
    CHECK( BandFunds::LessonPayout( rules, 90.0, true ) == 9 + rules.LessonPassed );
}


TEST_CASE( "BandFunds: earning adds to the fund, what was earned, and the log" )
{
    PlayerProfile profile( "" );
    CHECK( profile.Funds == PlayerProfile::kStartingFunds );
    CHECK( profile.FundsEarned == 0 );
    BandFunds::Earn( profile, 85, "Song A" );
    BandFunds::Earn( profile, 0, "Nothing" );
    BandFunds::Earn( profile, -10, "Less than nothing" );
    CHECK( profile.Funds == PlayerProfile::kStartingFunds + 85 );
    CHECK( profile.FundsEarned == 85 );
    REQUIRE( profile.FundsLog.size() == 1 );
    CHECK( profile.FundsLog[0].Amount == 85 );
    CHECK( profile.FundsLog[0].Reason == "Song A" );
    CHECK( profile.FundsLog[0].When > 0 );
    // The slot machine's pay is money in, but not earned and not logged.
    BandFunds::Add( profile, 40 );
    CHECK( profile.Funds == PlayerProfile::kStartingFunds + 125 );
    CHECK( profile.FundsEarned == 85 );
    CHECK( profile.FundsLog.size() == 1 );
}


TEST_CASE( "BandFunds: spending takes only what the fund has" )
{
    PlayerProfile profile( "" );
    profile.Funds = 100;
    CHECK( BandFunds::CanAfford( profile, 100 ) );
    CHECK_FALSE( BandFunds::CanAfford( profile, 101 ) );
    CHECK_FALSE( BandFunds::CanAfford( profile, -1 ) );
    CHECK_FALSE( BandFunds::Spend( profile, 101, "Too much" ) );
    CHECK_FALSE( BandFunds::Spend( profile, -5, "Backwards" ) );
    CHECK( profile.Funds == 100 );
    CHECK( profile.FundsLog.empty() );
    // A purchase is noted; a spin of the machine (no reason) isn't.
    CHECK( BandFunds::Spend( profile, 60, "A lava lamp" ) );
    CHECK( BandFunds::Spend( profile, 25 ) );
    CHECK( profile.Funds == 15 );
    REQUIRE( profile.FundsLog.size() == 1 );
    CHECK( profile.FundsLog[0].Amount == -60 );
    CHECK( profile.FundsLog[0].Reason == "A lava lamp" );
    CHECK( BandFunds::Spend( profile, 15 ) );
    CHECK( profile.Funds == 0 );
    CHECK_FALSE( BandFunds::Spend( profile, 1 ) );
}


TEST_CASE( "BandFunds: the log keeps the latest movements, the latest first" )
{
    PlayerProfile profile( "" );
    for( int i = 0; i < static_cast<int>( PlayerProfile::kFundsLog ) + 5; ++i )
    {
        BandFunds::Earn( profile, i + 1, "Song " + std::to_string( i ) );
    }
    REQUIRE( profile.FundsLog.size() == PlayerProfile::kFundsLog );
    CHECK( profile.FundsLog.front().Reason == "Song " + std::to_string( PlayerProfile::kFundsLog + 4 ) );
    CHECK( profile.FundsLog.back().Reason == "Song 5" );
}


TEST_CASE( "BandFunds: amounts read as money" )
{
    CHECK( BandFunds::Format( 0 ) == "$0" );
    CHECK( BandFunds::Format( 5 ) == "$5" );
    CHECK( BandFunds::Format( 999 ) == "$999" );
    CHECK( BandFunds::Format( 1240 ) == "$1,240" );
    CHECK( BandFunds::Format( 1000000 ) == "$1,000,000" );
    CHECK( BandFunds::Format( -35 ) == "-$35" );
    CHECK( BandFunds::Format( -12345 ) == "-$12,345" );
}


TEST_CASE( "BandFunds: the fund, its log and the machine's record are saved and read back" )
{
    PlayerProfile profile( "" );
    BandFunds::Earn( profile, 340, "Club Night" );
    CHECK( BandFunds::Spend( profile, 90, "A neon sign" ) );
    profile.Slots.Spins = 12;
    profile.Slots.Wagered = 300;
    profile.Slots.Paid = 275;
    profile.Slots.BiggestWin = 150;
    profile.Slots.BestCombo = 4;
    profile.Slots.Solos = 1;
    profile.Slots.Fever = 37;
    profile.Slots.Bet = 25;
    const json written = profile.ToJson();
    CHECK( written["Version"] == PlayerProfile::kVersion );
    CHECK( written["Funds"] == PlayerProfile::kStartingFunds + 250 );

    PlayerProfile again( "" );
    again.FromJson( written );
    CHECK( again.Funds == profile.Funds );
    CHECK( again.FundsEarned == 340 );
    CHECK( again.FundsLog == profile.FundsLog );
    CHECK( again.Slots == profile.Slots );
}


TEST_CASE( "BandFunds: a fund that isn't a whole amount of 0 or more reads as the starting money" )
{
    PlayerProfile profile( "" );
    json root = profile.ToJson();
    root["Funds"] = -500;
    root["FundsEarned"] = "lots";
    root["FundsLog"] = "none";
    root["Slots"] = 7;
    profile.FromJson( root );
    CHECK( profile.Funds == PlayerProfile::kStartingFunds );
    CHECK( profile.FundsEarned == 0 );
    CHECK( profile.FundsLog.empty() );
    CHECK( profile.Slots == PlayerProfile::SlotsRecord() );
}


TEST_CASE( "BandFunds: a profile from before the fund is paid for the songs it has played" )
{
    const char* const kVersion4 = R"({
 "Version": 4,
 "Songs": {
  "Band - Song A": { "Plays": 3, "BestScore": 4200, "BestAccuracy": 88.5, "BestCombo": 120, "FullCombo": false },
  "Band - Song B": { "Plays": 1, "BestScore": 900, "BestAccuracy": 61.0, "BestCombo": 40, "FullCombo": true },
  "Band - Never Played": { "Plays": 0, "BestScore": 0, "BestAccuracy": 0.0, "BestCombo": 0, "FullCombo": false }
 },
 "Notices": [ "Something else" ]
})";
    PlayerProfile profile( "" );
    profile.FromJson( json::parse( kVersion4 ) );
    CHECK( profile.LoadedVersion() == 4 );
    // A song played pays 25 and a dollar a point of its best accuracy, once, however often it was played.
    const std::int64_t backPay = ( PlayerProfile::kBackPayPerSong + 88 ) + ( PlayerProfile::kBackPayPerSong + 61 );
    CHECK( profile.Funds == PlayerProfile::kStartingFunds + backPay );
    CHECK( profile.FundsEarned == backPay );
    REQUIRE( profile.FundsLog.size() == 1 );
    CHECK( profile.FundsLog[0].Amount == backPay );
    // The hideout says so on the next visit, after what was already waiting.
    REQUIRE( profile.Notices.size() == 2 );
    CHECK( profile.Notices[0] == "Something else" );
    CHECK( profile.Notices[1].find( BandFunds::Format( backPay ) ) != std::string::npos );

    // Saved and loaded again, it is not paid twice.
    PlayerProfile again( "" );
    again.FromJson( profile.ToJson() );
    CHECK( again.Funds == profile.Funds );
    CHECK( again.FundsLog.size() == 1 );

    // A band that has played nothing gets the pocket money and no notice.
    PlayerProfile fresh( "" );
    fresh.FromJson( json::parse( R"({ "Version": 4, "Songs": {} })" ) );
    CHECK( fresh.Funds == PlayerProfile::kStartingFunds );
    CHECK( fresh.FundsLog.empty() );
    CHECK( fresh.Notices.empty() );
}


TEST_CASE( "BandFunds: rules come from the Funds block, the defaults where it has none" )
{
    const FundsRules defaults;
    const FundsRules none = BandFunds::LoadRules( json::parse( R"({ "Tiers": [] })" ) );
    CHECK( none.SongBase == defaults.SongBase );
    CHECK( none.SetPassed == defaults.SetPassed );
    const FundsRules some = BandFunds::LoadRules( json::parse( R"({ "Funds": { "SongBase": 50, "SongPerNote": -1, "AccuracyFloor": 100, "FailedShare": 3, "GigPassed": 400, "Lesson": "ten" } })" ) );
    CHECK( some.SongBase == 50.0 );
    CHECK( some.GigPassed == 400 );
    // A negative or non-numeric field keeps its default; a floor of 100 and a share over 1 are pulled in.
    CHECK( some.SongPerNote == defaults.SongPerNote );
    CHECK( some.Lesson == defaults.Lesson );
    CHECK( some.AccuracyFloor == 99.0 );
    CHECK( some.FailedShare == 1.0 );
    CHECK( BandFunds::SongPayout( some, Run( 100, 100.0 ) ) > 0 );
}


TEST_CASE( "BandFunds: the shipped rules pay every kind of run something" )
{
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / "Assets/Progression/Progression.json" ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream file( root / "Assets/Progression/Progression.json" );
    if( !file.is_open() )
    {
        MESSAGE( "Progression.json not reachable from the test's working folder; skipped" );
        return;
    }
    const json shipped = json::parse( file, nullptr, false );
    REQUIRE( shipped.is_object() );
    REQUIRE( shipped.contains( "Funds" ) );
    Progression progression;
    progression.Load( shipped );
    const FundsRules& rules = progression.Funds();
    CHECK( BandFunds::SongPayout( rules, Run( 500, 80.0 ) ) > 0 );
    CHECK( BandFunds::LessonPayout( rules, 80.0, true ) > 0 );
    CHECK( rules.SongBeaten > 0 );
    CHECK( rules.GigPassed > 0 );
    CHECK( rules.SetPassed > 0 );
    // A song is worth a handful of the machine's smallest bets, not thousands of them.
    const std::int64_t song = BandFunds::SongPayout( rules, Run( 1000, 95.0 ) );
    CHECK( song >= 25 );
    CHECK( song <= 1000 );
}
