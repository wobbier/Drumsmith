#include "CoreGame/RecordCollection.h"
#include <algorithm>
#include <cmath>

namespace
{
    // The ranges the data is brought into.
    constexpr int kRecordMaxCapacity = 100000;
    constexpr int kRecordMaxAppears = 1000000;
    constexpr int kRecordMaxTier = 64;


    // An accuracy as the results screen shows it ("%.1f"), in tenths of a percent.
    double RecordTenths( double inAccuracy )
    {
        return std::floor( inAccuracy * 10.0 + 0.5 );
    }


    // inText with its ASCII letters in lower case, for sorting and for names in any case.
    std::string RecordLower( const std::string& inText )
    {
        std::string lower = inText;
        for( char& letter : lower )
        {
            if( letter >= 'A' && letter <= 'Z' )
            {
                letter = static_cast<char>( letter - 'A' + 'a' );
            }
        }
        return lower;
    }


    // The object's number under inKey within [inMin, inMax]; inDefault when there is none.
    double RecordNumber( const json& inObject, const char* inKey, double inDefault, double inMin, double inMax )
    {
        const auto value = inObject.find( inKey );
        if( value == inObject.end() || !value->is_number() )
        {
            return inDefault;
        }
        const double number = value->get<double>();
        return std::isfinite( number ) ? std::clamp( number, inMin, inMax ) : inDefault;
    }


    int RecordWholeNumber( const json& inObject, const char* inKey, int inDefault, int inMin, int inMax )
    {
        return static_cast<int>( std::floor( RecordNumber( inObject, inKey, inDefault, inMin, inMax ) ) );
    }


    std::string RecordText( const json& inObject, const char* inKey, const std::string& inDefault )
    {
        const auto value = inObject.find( inKey );
        return value != inObject.end() && value->is_string() ? value->get<std::string>() : inDefault;
    }


    // A format's rule from "Formats" (its name in any case, as "Stores" takes one): what the
    // object sets, over what ioRule already holds.
    void ReadRecordRule( const json& inFormats, RecordFormat inFormat, RecordFormatRule& ioRule )
    {
        for( const auto& [name, rule] : inFormats.items() )
        {
            RecordFormat named = RecordFormat::None;
            if( !rule.is_object() || !RecordCollection::FormatFromName( name, named ) || named != inFormat )
            {
                continue;
            }
            ioRule.Accuracy = RecordNumber( rule, "Accuracy", ioRule.Accuracy, 0.0, 100.0 );
            const auto fullCombo = rule.find( "FullCombo" );
            if( fullCombo != rule.end() && fullCombo->is_boolean() )
            {
                ioRule.FullCombo = fullCombo->get<bool>();
            }
        }
    }


    RecordEntry MakeRecordEntry( const RecordRules& inRules, const std::string& inKey, const PlayerProfile::SongRecord& inRecord, const RecordSongInfo& inSong,
        bool inCampaign, bool inBeaten )
    {
        RecordEntry entry;
        entry.Key = inKey;
        entry.Format = RecordCollection::FormatOf( inRules, inRecord, inCampaign, inBeaten );
        entry.Plays = std::max( inRecord.Plays, 0 );
        entry.ArtPath = inSong.ArtPath;
        entry.Title = inSong.Title.empty() ? inKey : inSong.Title;
        entry.Artist = inSong.Artist;
        entry.BestAccuracy = inRecord.BestAccuracy;
        entry.FullCombo = inRecord.FullCombo;
        entry.LastPlayed = inRecord.LastPlayed;
        entry.Campaign = inCampaign;
        return entry;
    }


    // "1 new tape", "3 new tapes": inCount of something, with its plural.
    std::string RecordCounted( int inCount, const char* inOne, const char* inMany )
    {
        return std::to_string( inCount ) + " " + ( inCount == 1 ? inOne : inMany );
    }
}


bool RecordFormatRule::AsksAccuracy() const
{
    return RecordTenths( Accuracy ) > 0.0;
}


bool RecordFormatRule::Holds( const PlayerProfile::SongRecord& inRecord ) const
{
    if( FullCombo && !inRecord.FullCombo )
    {
        return false;
    }
    // A rule with no accuracy to reach takes any record, one whose accuracy is nonsense too.
    return !AsksAccuracy() || RecordTenths( inRecord.BestAccuracy ) >= RecordTenths( Accuracy );
}


const RecordFormatRule& RecordRules::Rule( RecordFormat inFormat ) const
{
    static const RecordFormatRule kNothing;
    switch( inFormat )
    {
    case RecordFormat::Tape: return Tape;
    case RecordFormat::Vinyl: return Vinyl;
    case RecordFormat::Gold: return Gold;
    default: return kNothing;
    }
}


const RecordStorageUnit* RecordRules::FindUnit( const std::string& inId ) const
{
    const auto unit = std::find_if( Units.begin(), Units.end(), [&inId]( const RecordStorageUnit& inUnit ) { return inUnit.Id == inId; } );
    return unit != Units.end() ? &*unit : nullptr;
}


int RecordCounts::Reached( RecordFormat inFormat ) const
{
    switch( inFormat )
    {
    case RecordFormat::Tape: return Tapes + Vinyls + Golds;
    case RecordFormat::Vinyl: return Vinyls + Golds;
    case RecordFormat::Gold: return Golds;
    default: return 0;
    }
}


int RecordCounts::Stored( RecordFormat inFormat ) const
{
    switch( inFormat )
    {
    case RecordFormat::Tape: return Tapes;
    case RecordFormat::Vinyl: return Vinyls + Golds;
    case RecordFormat::Gold: return Golds;
    default: return 0;
    }
}


const RecordUnitState* RecordStorage::Find( const RecordRules& inRules, const std::string& inId ) const
{
    for( const RecordUnitState& state : Units )
    {
        if( state.Unit >= 0 && state.Unit < static_cast<int>( inRules.Units.size() ) && inRules.Units[static_cast<size_t>( state.Unit )].Id == inId )
        {
            return &state;
        }
    }
    return nullptr;
}


const char* RecordCollection::FormatName( RecordFormat inFormat )
{
    switch( inFormat )
    {
    case RecordFormat::Tape: return "Tape";
    case RecordFormat::Vinyl: return "Vinyl";
    case RecordFormat::Gold: return "Gold";
    default: return "None";
    }
}


bool RecordCollection::FormatFromName( const std::string& inName, RecordFormat& outFormat )
{
    const std::string name = RecordLower( inName );
    for( const RecordFormat format : { RecordFormat::None, RecordFormat::Tape, RecordFormat::Vinyl, RecordFormat::Gold } )
    {
        if( name == RecordLower( FormatName( format ) ) )
        {
            outFormat = format;
            return true;
        }
    }
    return false;
}


RecordRules RecordCollection::LoadRules( const json& inRoot )
{
    RecordRules rules;
    if( !inRoot.is_object() )
    {
        return rules;
    }
    const auto block = inRoot.find( "Collection" );
    if( block == inRoot.end() || !block->is_object() )
    {
        return rules;
    }
    const auto formats = block->find( "Formats" );
    if( formats != block->end() && formats->is_object() )
    {
        const RecordRules defaults;
        ReadRecordRule( *formats, RecordFormat::Tape, rules.Tape );
        ReadRecordRule( *formats, RecordFormat::Vinyl, rules.Vinyl );
        ReadRecordRule( *formats, RecordFormat::Gold, rules.Gold );
        // A tape may ask for nothing (any library song finished is one). A better format that
        // asks for nothing would be given to every record.
        if( !rules.Vinyl.Asks() )
        {
            rules.Vinyl = defaults.Vinyl;
        }
        if( !rules.Gold.Asks() )
        {
            rules.Gold = defaults.Gold;
        }
    }
    const auto storage = block->find( "Storage" );
    if( storage != block->end() && storage->is_array() )
    {
        for( const json& entry : *storage )
        {
            if( !entry.is_object() )
            {
                continue;
            }
            RecordStorageUnit unit;
            unit.Id = RecordText( entry, "Id", std::string() );
            RecordFormat stores = RecordFormat::None;
            if( unit.Id.empty() || rules.FindUnit( unit.Id ) || !FormatFromName( RecordText( entry, "Stores", std::string() ), stores ) || stores == RecordFormat::None )
            {
                continue;
            }
            unit.Name = RecordText( entry, "Name", unit.Id );
            unit.Stores = stores;
            unit.Capacity = RecordWholeNumber( entry, "Capacity", 1, 1, kRecordMaxCapacity );
            unit.Appears = RecordWholeNumber( entry, "Appears", 1, 0, kRecordMaxAppears );
            unit.Tier = RecordWholeNumber( entry, "Tier", 0, 0, kRecordMaxTier );
            rules.Units.push_back( unit );
        }
    }
    return rules;
}


RecordFormat RecordCollection::FormatOf( const RecordRules& inRules, const PlayerProfile::SongRecord& inRecord, bool inCampaign, bool inBeaten )
{
    RecordFormat best = RecordFormat::None;
    if( inRules.Gold.Holds( inRecord ) )
    {
        best = RecordFormat::Gold;
    }
    else if( inRules.Vinyl.Holds( inRecord ) )
    {
        best = RecordFormat::Vinyl;
    }
    if( inCampaign )
    {
        // Beating it is what owns a campaign song; its record only says how well.
        return inBeaten ? std::max( best, RecordFormat::Tape ) : RecordFormat::None;
    }
    // A library song has to have been finished at least once.
    if( inRecord.Plays <= 0 )
    {
        return RecordFormat::None;
    }
    return best == RecordFormat::None && inRules.Tape.Holds( inRecord ) ? RecordFormat::Tape : best;
}


std::vector<RecordEntry> RecordCollection::Songs( const RecordRules& inRules, const std::map<std::string, PlayerProfile::SongRecord>& inSongs,
    const RecordLibrary& inLibrary, const RecordCampaign& inCampaign )
{
    std::vector<RecordEntry> entries;
    for( const auto& [key, record] : inSongs )
    {
        const auto song = inLibrary.find( key );
        if( song == inLibrary.end() )
        {
            continue;
        }
        const auto campaign = inCampaign.find( key );
        entries.push_back( MakeRecordEntry( inRules, key, record, song->second, campaign != inCampaign.end(), campaign != inCampaign.end() && campaign->second ) );
    }
    return entries;
}


std::vector<RecordEntry> RecordCollection::Collect( const RecordRules& inRules, const std::map<std::string, PlayerProfile::SongRecord>& inSongs,
    const RecordLibrary& inLibrary, const RecordCampaign& inCampaign )
{
    std::vector<RecordEntry> entries = Songs( inRules, inSongs, inLibrary, inCampaign );
    entries.erase( std::remove_if( entries.begin(), entries.end(), []( const RecordEntry& inEntry ) { return inEntry.Format == RecordFormat::None; } ), entries.end() );
    // Lower-cased once each: the comparison runs many times a song.
    std::vector<std::pair<std::array<std::string, 2>, size_t>> order;
    order.reserve( entries.size() );
    for( size_t i = 0; i < entries.size(); ++i )
    {
        order.push_back( { { RecordLower( entries[i].Artist ), RecordLower( entries[i].Title ) }, i } );
    }
    std::sort( order.begin(), order.end(), [&entries]( const auto& inA, const auto& inB ) {
        if( inA.first != inB.first )
        {
            return inA.first < inB.first;
        }
        return entries[inA.second].Key < entries[inB.second].Key;
    } );
    std::vector<RecordEntry> shelved;
    shelved.reserve( entries.size() );
    for( const auto& place : order )
    {
        shelved.push_back( std::move( entries[place.second] ) );
    }
    return shelved;
}


std::vector<RecordEntry> RecordCollection::MostPlayed( const RecordRules& inRules, const std::map<std::string, PlayerProfile::SongRecord>& inSongs,
    const RecordLibrary& inLibrary, const RecordCampaign& inCampaign, int inCount )
{
    if( inCount <= 0 )
    {
        return {};
    }
    std::vector<RecordEntry> entries = Songs( inRules, inSongs, inLibrary, inCampaign );
    entries.erase( std::remove_if( entries.begin(), entries.end(), []( const RecordEntry& inEntry ) { return inEntry.Plays <= 0; } ), entries.end() );
    std::sort( entries.begin(), entries.end(), []( const RecordEntry& inA, const RecordEntry& inB ) {
        if( inA.Plays != inB.Plays )
        {
            return inA.Plays > inB.Plays;
        }
        if( inA.LastPlayed != inB.LastPlayed )
        {
            return inA.LastPlayed > inB.LastPlayed;
        }
        const std::string titleA = RecordLower( inA.Title );
        const std::string titleB = RecordLower( inB.Title );
        if( titleA != titleB )
        {
            return titleA < titleB;
        }
        return inA.Key < inB.Key;
    } );
    if( entries.size() > static_cast<size_t>( inCount ) )
    {
        entries.resize( static_cast<size_t>( inCount ) );
    }
    return entries;
}


RecordCounts RecordCollection::Count( const std::vector<RecordEntry>& inEntries )
{
    RecordCounts counts;
    for( const RecordEntry& entry : inEntries )
    {
        counts.Tapes += entry.Format == RecordFormat::Tape ? 1 : 0;
        counts.Vinyls += entry.Format == RecordFormat::Vinyl ? 1 : 0;
        counts.Golds += entry.Format == RecordFormat::Gold ? 1 : 0;
    }
    return counts;
}


RecordStorage RecordCollection::Store( const RecordRules& inRules, const RecordCounts& inCounts, int inTier )
{
    RecordStorage storage;
    std::array<int, kRecordFormats> left{};
    std::array<int, kRecordFormats> next{};
    std::array<bool, kRecordFormats> hasUnit{};
    for( const RecordFormat format : { RecordFormat::Tape, RecordFormat::Vinyl, RecordFormat::Gold } )
    {
        left[static_cast<size_t>( format )] = std::max( inCounts.Stored( format ), 0 );
    }
    for( size_t i = 0; i < inRules.Units.size(); ++i )
    {
        const RecordStorageUnit& unit = inRules.Units[i];
        const size_t format = static_cast<size_t>( unit.Stores );
        RecordUnitState state;
        state.Unit = static_cast<int>( i );
        state.Capacity = std::max( unit.Capacity, 0 );
        state.Unlocked = inTier >= unit.Tier && inCounts.Reached( unit.Stores ) >= unit.Appears;
        state.First = next[format];
        if( state.Unlocked )
        {
            state.Held = std::clamp( left[format], 0, state.Capacity );
            left[format] -= state.Held;
            next[format] += state.Held;
        }
        hasUnit[format] = true;
        storage.Units.push_back( state );
    }
    storage.Loose = left;
    // A gold pressing's place is with the vinyl. A unit storing Gold is a second showing of them
    // (frames on a wall), so with no such unit none of them is loose.
    if( !hasUnit[static_cast<size_t>( RecordFormat::Gold )] )
    {
        storage.Loose[static_cast<size_t>( RecordFormat::Gold )] = 0;
    }
    return storage;
}


std::vector<int> RecordCollection::Stored( const std::vector<RecordEntry>& inEntries, RecordFormat inStores )
{
    std::vector<int> stored;
    for( size_t i = 0; i < inEntries.size(); ++i )
    {
        const RecordFormat format = inEntries[i].Format;
        const bool held = inStores == RecordFormat::Vinyl ? format >= RecordFormat::Vinyl : ( inStores != RecordFormat::None && format == inStores );
        if( held )
        {
            stored.push_back( static_cast<int>( i ) );
        }
    }
    return stored;
}


std::vector<std::string> RecordCollection::RadioKeys( const RecordRules& inRules, const std::vector<RecordEntry>& inCollection,
    const RecordStorage& inStorage, const std::set<std::string>& inFavourites )
{
    std::vector<std::string> keys;
    std::set<std::string> seen;
    for( const RecordUnitState& state : inStorage.Units )
    {
        if( !state.Unlocked || state.Held <= 0 || state.Unit < 0 || state.Unit >= static_cast<int>( inRules.Units.size() ) )
        {
            continue;
        }
        const std::vector<int> stored = Stored( inCollection, inRules.Units[static_cast<size_t>( state.Unit )].Stores );
        const int end = std::min( state.First + state.Held, static_cast<int>( stored.size() ) );
        for( int i = std::max( state.First, 0 ); i < end; ++i )
        {
            const std::string& key = inCollection[static_cast<size_t>( stored[static_cast<size_t>( i )] )].Key;
            if( seen.insert( key ).second )
            {
                keys.push_back( key );
            }
        }
    }
    for( const std::string& favourite : inFavourites )
    {
        if( !favourite.empty() && seen.insert( favourite ).second )
        {
            keys.push_back( favourite );
        }
    }
    return keys;
}


const char* RecordCollection::Kind( RecordFormat inFormat )
{
    switch( inFormat )
    {
    case RecordFormat::Tape: return "tape";
    case RecordFormat::Vinyl: return "vinyl";
    case RecordFormat::Gold: return "gold";
    default: return "";
    }
}


std::map<std::string, RecordFormat> RecordCollection::Announced( const std::set<std::string>& inUnlockedItems )
{
    std::map<std::string, RecordFormat> announced;
    for( const std::string& unlock : inUnlockedItems )
    {
        // "<kind>:<song key>"; a song key may hold colons of its own.
        const size_t colon = unlock.find( ':' );
        if( colon == std::string::npos || colon + 1 >= unlock.size() )
        {
            continue;
        }
        const std::string kind = unlock.substr( 0, colon );
        for( const RecordFormat format : { RecordFormat::Tape, RecordFormat::Vinyl, RecordFormat::Gold } )
        {
            if( kind == Kind( format ) )
            {
                RecordFormat& best = announced[unlock.substr( colon + 1 )];
                best = std::max( best, format );
            }
        }
    }
    return announced;
}


std::map<std::string, RecordFormat> RecordCollection::Formats( const std::vector<RecordEntry>& inEntries )
{
    std::map<std::string, RecordFormat> formats;
    for( const RecordEntry& entry : inEntries )
    {
        RecordFormat& best = formats[entry.Key];
        best = std::max( best, entry.Format );
    }
    return formats;
}


std::vector<RecordChange> RecordCollection::Changes( const std::map<std::string, RecordFormat>& inBefore, const std::vector<RecordEntry>& inAfter )
{
    std::vector<RecordChange> changes;
    for( const RecordEntry& entry : inAfter )
    {
        const auto before = inBefore.find( entry.Key );
        const RecordFormat from = before != inBefore.end() ? before->second : RecordFormat::None;
        if( entry.Format <= from )
        {
            continue;
        }
        RecordChange change;
        change.Key = entry.Key;
        change.Title = entry.Title;
        change.From = from;
        change.To = entry.Format;
        switch( entry.Format )
        {
        case RecordFormat::Tape: change.Text = "New tape: " + entry.Title; break;
        case RecordFormat::Vinyl: change.Text = entry.Title + " pressed to vinyl"; break;
        default: change.Text = "Gold pressing: " + entry.Title; break;
        }
        changes.push_back( change );
    }
    return changes;
}


std::vector<std::string> RecordCollection::NoticeLines( const std::vector<RecordChange>& inChanges, int inMaxLines )
{
    std::vector<std::string> lines;
    if( inChanges.empty() )
    {
        return lines;
    }
    if( inChanges.size() <= static_cast<size_t>( std::max( inMaxLines, 0 ) ) )
    {
        for( const RecordChange& change : inChanges )
        {
            lines.push_back( change.Text );
        }
        return lines;
    }
    int tapes = 0;
    int vinyls = 0;
    int golds = 0;
    for( const RecordChange& change : inChanges )
    {
        tapes += change.To == RecordFormat::Tape ? 1 : 0;
        vinyls += change.To == RecordFormat::Vinyl ? 1 : 0;
        golds += change.To == RecordFormat::Gold ? 1 : 0;
    }
    std::string line;
    const auto add = [&line]( int inCount, const char* inOne, const char* inMany ) {
        if( inCount > 0 )
        {
            line += ( line.empty() ? "The collection grew: " : ", " ) + RecordCounted( inCount, inOne, inMany );
        }
    };
    add( tapes, "new tape", "new tapes" );
    add( vinyls, "pressed to vinyl", "pressed to vinyl" );
    add( golds, "gold pressing", "gold pressings" );
    if( !line.empty() )
    {
        lines.push_back( line );
    }
    return lines;
}
