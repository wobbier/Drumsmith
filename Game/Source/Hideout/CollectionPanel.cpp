#include "Hideout/CollectionPanel.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace
{
    // How the lines name records of a format: one, many, and "your ..." in the next unit's line.
    const char* Plural( RecordFormat inFormat )
    {
        switch( inFormat )
        {
        case RecordFormat::Tape: return "tapes";
        case RecordFormat::Vinyl: return "vinyl";
        case RecordFormat::Gold: return "gold pressings";
        case RecordFormat::None: break;
        }
        return "records";
    }


    const char* Singular( RecordFormat inFormat )
    {
        switch( inFormat )
        {
        case RecordFormat::Tape: return "tape";
        case RecordFormat::Vinyl: return "vinyl";
        case RecordFormat::Gold: return "gold pressing";
        case RecordFormat::None: break;
        }
        return "record";
    }


    // What RecordCounts::Reached counts for a unit storing the format, still to get: "2 more
    // records" (every owned record was a tape once), "2 more on vinyl", "2 more gold pressings".
    std::string ToGoText( RecordFormat inStores, int inToGo )
    {
        const std::string count = std::to_string( inToGo ) + " more ";
        switch( inStores )
        {
        case RecordFormat::Tape: return count + ( inToGo == 1 ? "record" : "records" );
        case RecordFormat::Vinyl: return count + "on vinyl";
        case RecordFormat::Gold: return count + ( inToGo == 1 ? "gold pressing" : "gold pressings" );
        case RecordFormat::None: break;
        }
        return count + ( inToGo == 1 ? "record" : "records" );
    }


    std::string Count( int inCount, RecordFormat inFormat )
    {
        return std::to_string( inCount ) + " " + ( inCount == 1 ? Singular( inFormat ) : Plural( inFormat ) );
    }
}


const char* CollectionPanel::Mark( RecordFormat inFormat )
{
    switch( inFormat )
    {
    case RecordFormat::Tape: return "TAPE";
    case RecordFormat::Vinyl: return "VINYL";
    case RecordFormat::Gold: return "GOLD";
    case RecordFormat::None: break;
    }
    return "";
}


const char* CollectionPanel::MarkClass( RecordFormat inFormat )
{
    switch( inFormat )
    {
    case RecordFormat::Tape: return "tape";
    case RecordFormat::Vinyl: return "vinyl";
    case RecordFormat::Gold: return "gold";
    case RecordFormat::None: break;
    }
    return "";
}


std::string CollectionPanel::Percent( double inAccuracy )
{
    const double tenths = std::round( inAccuracy * 10.0 );
    char text[24];
    if( std::fmod( tenths, 10.0 ) == 0.0 )
    {
        std::snprintf( text, sizeof( text ), "%.0f%%", tenths / 10.0 );
    }
    else
    {
        std::snprintf( text, sizeof( text ), "%.1f%%", tenths / 10.0 );
    }
    return text;
}


std::string CollectionPanel::CountsLine( const RecordRules& inRules, const RecordCounts& inCounts )
{
    const int owned = inCounts.Owned();
    if( owned <= 0 )
    {
        const std::string mark = inRules.Tape.AsksAccuracy() ? " at " + Percent( inRules.Tape.Accuracy ) + " or better" : std::string();
        return "No records yet. Finish a song" + mark + ", or beat a campaign song, for your first tape.";
    }
    std::string parts;
    const auto add = [&parts]( int inCount, const char* inOne, const char* inMany ) {
        if( inCount > 0 )
        {
            parts += ( parts.empty() ? "" : ", " ) + std::to_string( inCount ) + " " + ( inCount == 1 ? inOne : inMany );
        }
    };
    add( inCounts.Tapes, "tape", "tapes" );
    add( inCounts.Vinyls, "vinyl", "vinyl" );
    // "gold" alone reads better in the list than "gold pressings".
    add( inCounts.Golds, "gold", "gold" );
    return std::to_string( owned ) + ( owned == 1 ? " record: " : " records: " ) + parts;
}


CollectionPanel::NextUnit CollectionPanel::Next( const RecordRules& inRules, const RecordCounts& inCounts, const RecordStorage& inStorage, RecordFormat inStores, int inTier )
{
    NextUnit next;
    next.Loose = inStorage.LooseOf( inStores );
    for( size_t i = 0; i < inRules.Units.size(); ++i )
    {
        const RecordStorageUnit& unit = inRules.Units[i];
        if( unit.Stores != inStores )
        {
            continue;
        }
        const bool unlocked = i < inStorage.Units.size() && inStorage.Units[i].Unlocked;
        if( unlocked )
        {
            continue;
        }
        next.Unit = static_cast<int>( i );
        next.ToGo = std::max( 0, unit.Appears - inCounts.Reached( inStores ) );
        next.LaterRoom = unit.Tier > inTier;
        break;
    }
    return next;
}


std::string CollectionPanel::NextLine( const RecordRules& inRules, const NextUnit& inNext, RecordFormat inStores, const std::vector<std::string>& inTierNames )
{
    const bool any = std::any_of( inRules.Units.begin(), inRules.Units.end(), [inStores]( const RecordStorageUnit& inUnit ) { return inUnit.Stores == inStores; } );
    if( !any )
    {
        return std::string();
    }
    std::string line;
    if( inNext.Unit < 0 || inNext.Unit >= static_cast<int>( inRules.Units.size() ) )
    {
        line = std::string( "Every " ) + Singular( inStores ) + " unit is in the room.";
        if( inNext.Loose > 0 )
        {
            line += " " + Count( inNext.Loose, inStores ) + ( inNext.Loose == 1 ? " has" : " have" ) + " nowhere to go.";
        }
        return line;
    }
    const RecordStorageUnit& unit = inRules.Units[static_cast<size_t>( inNext.Unit )];
    line = std::string( "Next for your " ) + Plural( inStores ) + ": " + unit.Name;
    if( inNext.LaterRoom )
    {
        const bool named = unit.Tier >= 0 && unit.Tier < static_cast<int>( inTierNames.size() ) && !inTierNames[static_cast<size_t>( unit.Tier )].empty();
        line += ", in " + ( named ? inTierNames[static_cast<size_t>( unit.Tier )] : std::string( "a later room" ) );
        line += inNext.ToGo > 0 ? " (" + ToGoText( inStores, inNext.ToGo ) + " to go)." : std::string( " (you have enough)." );
    }
    else
    {
        line += inNext.ToGo > 0 ? ", " + ToGoText( inStores, inNext.ToGo ) + " to go." : std::string( "." );
    }
    if( inNext.Loose > 0 )
    {
        line += " " + Count( inNext.Loose, inStores ) + ( inNext.Loose == 1 ? " has" : " have" ) + " nowhere to go yet.";
    }
    return line;
}


std::string CollectionPanel::UpgradeLine( const RecordRules& inRules, const RecordEntry& inEntry )
{
    const std::string best = "your best is " + Percent( inEntry.BestAccuracy ) + ".";
    if( inEntry.Format == RecordFormat::Tape )
    {
        const RecordFormatRule& rule = inRules.Vinyl;
        if( rule.AsksAccuracy() && rule.FullCombo )
        {
            return Percent( rule.Accuracy ) + " and a full combo to press this to vinyl; " + best;
        }
        if( rule.AsksAccuracy() )
        {
            return Percent( rule.Accuracy ) + " to press this to vinyl; " + best;
        }
        return rule.FullCombo ? "A full combo presses this to vinyl." : std::string();
    }
    if( inEntry.Format == RecordFormat::Vinyl )
    {
        const RecordFormatRule& rule = inRules.Gold;
        if( rule.AsksAccuracy() && rule.FullCombo )
        {
            return "A full combo at " + Percent( rule.Accuracy ) + " makes this a gold pressing; " + best;
        }
        if( rule.AsksAccuracy() )
        {
            return Percent( rule.Accuracy ) + " makes this a gold pressing; " + best;
        }
        return rule.FullCombo ? "A full combo makes this a gold pressing." : std::string();
    }
    return std::string();
}


std::vector<int> CollectionPanel::Strip( const std::vector<RecordEntry>& inCollection, const std::vector<RecordEntry>& inMostPlayed, int inCount )
{
    std::map<std::string, int> byKey;
    for( int i = 0; i < static_cast<int>( inCollection.size() ); ++i )
    {
        byKey.emplace( inCollection[static_cast<size_t>( i )].Key, i );
    }
    std::vector<int> strip;
    for( const RecordEntry& entry : inMostPlayed )
    {
        if( static_cast<int>( strip.size() ) >= inCount )
        {
            break;
        }
        const auto found = byKey.find( entry.Key );
        if( entry.Format == RecordFormat::None || found == byKey.end() )
        {
            continue;
        }
        strip.push_back( found->second );
    }
    return strip;
}
