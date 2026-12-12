#include "CoreGame/BandFunds.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    // The fund never passes this, so no sum of two amounts can overflow.
    constexpr std::int64_t kMost = 999'999'999'999LL;


    void ReadNumber( const json& inBlock, const char* inKey, double& ioValue )
    {
        const auto found = inBlock.find( inKey );
        if( found != inBlock.end() && found->is_number() && found->get<double>() >= 0.0 )
        {
            ioValue = found->get<double>();
        }
    }


    void ReadAmount( const json& inBlock, const char* inKey, std::int64_t& ioValue )
    {
        double value = static_cast<double>( ioValue );
        ReadNumber( inBlock, inKey, value );
        ioValue = static_cast<std::int64_t>( std::min( value, static_cast<double>( kMost ) ) );
    }
}


FundsRules BandFunds::LoadRules( const json& inRoot )
{
    FundsRules rules;
    if( !inRoot.is_object() )
    {
        return rules;
    }
    const auto block = inRoot.find( "Funds" );
    if( block == inRoot.end() || !block->is_object() )
    {
        return rules;
    }
    ReadNumber( *block, "SongBase", rules.SongBase );
    ReadNumber( *block, "SongPerNote", rules.SongPerNote );
    ReadNumber( *block, "AccuracyFloor", rules.AccuracyFloor );
    ReadNumber( *block, "FullComboBonus", rules.FullComboBonus );
    ReadNumber( *block, "GigBonus", rules.GigBonus );
    ReadNumber( *block, "FailedShare", rules.FailedShare );
    ReadAmount( *block, "SongBeaten", rules.SongBeaten );
    ReadAmount( *block, "GigPassed", rules.GigPassed );
    ReadAmount( *block, "SetPassed", rules.SetPassed );
    ReadAmount( *block, "Lesson", rules.Lesson );
    ReadAmount( *block, "LessonPassed", rules.LessonPassed );
    // A floor of 100 would divide by nothing; a share over 1 would pay a failed run more than a finished one.
    rules.AccuracyFloor = std::min( rules.AccuracyFloor, 99.0 );
    rules.FailedShare = std::min( rules.FailedShare, 1.0 );
    return rules;
}


std::int64_t BandFunds::SongPayout( const FundsRules& inRules, const FundsSongRun& inRun )
{
    const double accuracy = std::clamp( inRun.Accuracy, 0.0, 100.0 );
    const double scale = std::clamp( ( accuracy - inRules.AccuracyFloor ) / ( 100.0 - inRules.AccuracyFloor ), 0.0, 1.0 );
    double pay = ( inRules.SongBase + inRules.SongPerNote * std::max( inRun.NotesHit, 0 ) ) * scale;
    double bonus = 0.0;
    if( inRun.FullCombo && !inRun.Failed )
    {
        bonus += inRules.FullComboBonus;
    }
    if( inRun.Gig )
    {
        bonus += inRules.GigBonus;
    }
    pay *= 1.0 + bonus;
    if( inRun.Failed )
    {
        pay *= inRules.FailedShare;
    }
    std::int64_t total = static_cast<std::int64_t>( std::llround( std::min( pay, static_cast<double>( kMost ) ) ) );
    if( inRun.FirstBeaten && !inRun.Failed )
    {
        total += inRules.SongBeaten;
    }
    return std::max<std::int64_t>( total, 0 );
}


std::int64_t BandFunds::LessonPayout( const FundsRules& inRules, double inAccuracy, bool inFirstPass )
{
    const double share = std::clamp( inAccuracy, 0.0, 100.0 ) / 100.0;
    return static_cast<std::int64_t>( std::llround( static_cast<double>( inRules.Lesson ) * share ) ) + ( inFirstPass ? inRules.LessonPassed : 0 );
}


void BandFunds::Note( PlayerProfile& ioProfile, std::int64_t inAmount, const std::string& inReason )
{
    PlayerProfile::FundsEntry entry;
    entry.Amount = inAmount;
    entry.Reason = inReason;
    entry.When = PlayerProfile::NowUtc();
    ioProfile.FundsLog.insert( ioProfile.FundsLog.begin(), std::move( entry ) );
    if( ioProfile.FundsLog.size() > PlayerProfile::kFundsLog )
    {
        ioProfile.FundsLog.resize( PlayerProfile::kFundsLog );
    }
}


void BandFunds::Add( PlayerProfile& ioProfile, std::int64_t inAmount )
{
    if( inAmount <= 0 )
    {
        return;
    }
    ioProfile.Funds = std::min( std::max<std::int64_t>( ioProfile.Funds, 0 ) + std::min( inAmount, kMost ), kMost );
}


void BandFunds::Earn( PlayerProfile& ioProfile, std::int64_t inAmount, const std::string& inReason )
{
    if( inAmount <= 0 )
    {
        return;
    }
    Add( ioProfile, inAmount );
    ioProfile.FundsEarned = std::min( std::max<std::int64_t>( ioProfile.FundsEarned, 0 ) + std::min( inAmount, kMost ), kMost );
    Note( ioProfile, inAmount, inReason );
}


bool BandFunds::CanAfford( const PlayerProfile& inProfile, std::int64_t inAmount )
{
    return inAmount >= 0 && inProfile.Funds >= inAmount;
}


bool BandFunds::Spend( PlayerProfile& ioProfile, std::int64_t inAmount, const std::string& inReason )
{
    if( !CanAfford( ioProfile, inAmount ) )
    {
        return false;
    }
    ioProfile.Funds -= inAmount;
    if( inAmount > 0 && !inReason.empty() )
    {
        Note( ioProfile, -inAmount, inReason );
    }
    return true;
}


std::string BandFunds::Format( std::int64_t inAmount )
{
    const bool negative = inAmount < 0;
    // (The most negative value has no positive twin; nothing here gets near it.)
    std::string digits = std::to_string( negative ? -std::max( inAmount, -kMost ) : inAmount );
    for( int at = static_cast<int>( digits.size() ) - 3; at > 0; at -= 3 )
    {
        digits.insert( static_cast<size_t>( at ), "," );
    }
    return std::string( negative ? "-$" : "$" ) + digits;
}
