#pragma once
#include "Config/PlayerProfile.h"
#include "JSON.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

// The record collection (Docs/Hideout-and-Progression.md → The record collection): which songs
// the player owns, on what, and which they play most. A song the player owns is a tape; a better
// score presses it to vinyl; a full combo makes it a gold pressing. The hideout's rooms show the
// collection in storage units that fill as it grows.
//
// Everything here is worked out from plain inputs, with no engine, track database or files: the
// profile's song records, what the library says about each song, which songs are the campaign's
// and whether each is beaten, and the rules from Progression.json's "Collection" block. A song's
// format is derived from its record every time; nothing here is stored except what was announced.

// What a song is owned on. Each is better than the one before it.
enum class RecordFormat : int { None = 0, Tape, Vinyl, Gold };
constexpr int kRecordFormats = 4;

// What a record has to show for a format. Every condition that is set must hold.
struct RecordFormatRule
{
    double Accuracy = 0.0;      // a best accuracy of at least this, 0 to 100; 0 asks for none
    bool FullCombo = false;     // a full combo

    // Whether there is an accuracy to reach: one that rounds to 0.0 asks for none.
    bool AsksAccuracy() const;
    // Whether the rule asks for anything at all.
    bool Asks() const { return AsksAccuracy() || FullCombo; }
    // Accuracies are compared rounded to one decimal, as the results screen prints them: a best
    // of 89.96 reads 90.0% and meets a mark of 90. A rule that asks for no accuracy doesn't look
    // at the record's.
    bool Holds( const PlayerProfile::SongRecord& inRecord ) const;
};

// Somewhere in the hideout that holds records: a shoebox of tapes, a crate of vinyl. It is in the
// room once the hideout has reached Tier and the player has Appears records of its format or
// better (RecordCounts::Reached), and then holds up to Capacity of them (RecordCounts::Stored).
struct RecordStorageUnit
{
    std::string Id;
    std::string Name;
    RecordFormat Stores = RecordFormat::Tape;
    int Capacity = 1;
    int Appears = 1;    // 0: there from the start, empty
    int Tier = 0;       // the first room that has it (an index into Progression's tiers)
};

// Progression.json's "Collection" block. Nothing orders the three rules: a song is on the best
// format whose rule it meets, so a Vinyl mark under the Tape's gives vinyl to a song no tape rule
// would take.
struct RecordRules
{
    RecordFormatRule Tape{ 60.0, false };   // for a library song; a campaign song is beaten instead
    RecordFormatRule Vinyl{ 90.0, false };
    RecordFormatRule Gold{ 0.0, true };
    // In fill order: of the units storing a format, an earlier one fills before a later one.
    std::vector<RecordStorageUnit> Units;

    // The format's rule; None's asks for nothing.
    const RecordFormatRule& Rule( RecordFormat inFormat ) const;
    const RecordStorageUnit* FindUnit( const std::string& inId ) const;
};

// What the library knows of a song. A song that isn't in the library (its folder is gone) has no
// place in the collection or on the most-played list, whatever its record says.
struct RecordSongInfo
{
    std::string Title;
    std::string Artist;
    // The album art's file; empty for none. From a TrackData that is m_albumArtPath only when
    // m_albumArtFilename isn't empty: with no art file the path is the song's folder.
    std::string ArtPath;
};

// The library by song key (TrackDatabase::FavoriteKey, as PlayerProfile::Songs is keyed).
using RecordLibrary = std::map<std::string, RecordSongInfo>;
// The campaign's songs by song key, each with whether it is beaten. A song not in here is a
// library song. Every chart of a campaign recording can be in here (the real chart, its stand-in,
// a second chart): only the ones with a song record count, so one beaten song is not three tapes.
using RecordCampaign = std::map<std::string, bool>;

// A song in the collection, or on the most-played list.
struct RecordEntry
{
    std::string Key;
    RecordFormat Format = RecordFormat::None;   // None: played but not owned (the most-played list only)
    int Plays = 0;
    std::string ArtPath;
    std::string Title;      // the song's key when the library has no title for it
    std::string Artist;
    double BestAccuracy = 0.0;
    bool FullCombo = false;
    std::int64_t LastPlayed = 0;    // as PlayerProfile::SongRecord's; 0: not known
    bool Campaign = false;
};

// How many records there are of each format. A record counts once, as what it is now.
struct RecordCounts
{
    int Tapes = 0;      // still on tape
    int Vinyls = 0;     // on vinyl, the gold pressings not among them
    int Golds = 0;

    int Owned() const { return Tapes + Vinyls + Golds; }
    // Records of the format or better: every record was a tape once, every gold pressing is a
    // vinyl. It never falls as records are upgraded, so storage appears by it.
    int Reached( RecordFormat inFormat ) const;
    // Records a unit storing the format holds: the tapes not yet pressed, every vinyl (the gold
    // pressings too: they stay on the shelf), the gold pressings.
    int Stored( RecordFormat inFormat ) const;
};

// One storage unit as the room should show it.
struct RecordUnitState
{
    int Unit = 0;           // an index into RecordRules::Units
    bool Unlocked = false;  // in the room
    int Held = 0;           // records in it; 0 while it isn't unlocked
    // Its records are RecordCollection::Stored( collection, its format )[First] onward, Held of them.
    int First = 0;
    int Capacity = 0;

    bool Full() const { return Unlocked && Held >= Capacity; }
};

// Every unit's state, in RecordRules::Units' order.
struct RecordStorage
{
    std::vector<RecordUnitState> Units;
    // Records no unlocked unit has room for, by the format a unit stores (RecordCounts::Stored):
    // owned all the same, and listed by the collection, but not on show in the room.
    std::array<int, kRecordFormats> Loose{};

    int LooseOf( RecordFormat inFormat ) const { return Loose[static_cast<size_t>( inFormat )]; }
    // The unit's state by id, or null.
    const RecordUnitState* Find( const RecordRules& inRules, const std::string& inId ) const;
};

// A song that is on something better than it was.
struct RecordChange
{
    std::string Key;
    std::string Title;
    RecordFormat From = RecordFormat::None;
    RecordFormat To = RecordFormat::None;
    // "New tape: X", "X pressed to vinyl" or "Gold pressing: X": one line, for the best format
    // reached (a song going from nothing straight to gold has only the gold line).
    std::string Text;
};

namespace RecordCollection
{
    // More changes than this in one go (an old profile's first look at its collection) are told
    // as one line instead of one each.
    constexpr int kMaxNoticeLines = 6;

    // "None", "Tape", "Vinyl", "Gold": as the data names a format.
    const char* FormatName( RecordFormat inFormat );
    // The format of that name in any case; false for a name that isn't one.
    bool FormatFromName( const std::string& inName, RecordFormat& outFormat );

    // The rules from Progression.json's root: its "Collection" object. A missing block, key or
    // value of the wrong type keeps the default; numbers are brought into range; a Vinyl or Gold
    // rule that asks for nothing goes back to its default (every tape would be gold); a storage
    // unit with no Id, an Id already used, or no format to store is left out. Format names
    // ("Formats"' keys, a unit's "Stores") are read in any case; every other key is as written.
    RecordRules LoadRules( const json& inRoot );

    // What the song is owned on.
    //   A library song: the best format whose rule its record meets. Meeting only the Vinyl or
    //   the Gold rule owns it too: a full combo with every hit a "Good" is 50% accurate and still
    //   a gold pressing.
    //   A campaign song: nothing until it is beaten, whatever its record says; then the best of
    //   Vinyl and Gold its record meets, or a tape (with no plays on its record too).
    RecordFormat FormatOf( const RecordRules& inRules, const PlayerProfile::SongRecord& inRecord, bool inCampaign, bool inBeaten );

    // Every song with a record that the library still has; owned or not, in song key order. A
    // song with no record is not in it, a beaten campaign song included (RecordCampaign).
    std::vector<RecordEntry> Songs( const RecordRules& inRules, const std::map<std::string, PlayerProfile::SongRecord>& inSongs,
        const RecordLibrary& inLibrary, const RecordCampaign& inCampaign );
    // The collection: the songs the player owns, in shelf order (by artist, then title, then song
    // key; ASCII letters in either case sort together, anything else by its bytes).
    std::vector<RecordEntry> Collect( const RecordRules& inRules, const std::map<std::string, PlayerProfile::SongRecord>& inSongs,
        const RecordLibrary& inLibrary, const RecordCampaign& inCampaign );
    // The songs played most, at most inCount of them: by plays, then by the latest played (a song
    // whose time isn't known last), then by title, then by song key. Any song played at least
    // once that the library still has, owned or not.
    std::vector<RecordEntry> MostPlayed( const RecordRules& inRules, const std::map<std::string, PlayerProfile::SongRecord>& inSongs,
        const RecordLibrary& inLibrary, const RecordCampaign& inCampaign, int inCount );

    RecordCounts Count( const std::vector<RecordEntry>& inEntries );
    // The storage units for those counts with the hideout at inTier. A format's records fill its
    // unlocked units in order; what is left over is Loose.
    RecordStorage Store( const RecordRules& inRules, const RecordCounts& inCounts, int inTier );
    // The entries a unit storing inStores holds, as indices into inEntries, in its order. With
    // Collect's list and Store's states this says which record sits in which unit.
    std::vector<int> Stored( const std::vector<RecordEntry>& inEntries, RecordFormat inStores );
    // What the room's radio plays from: the songs on show in the room (each unlocked unit's
    // records, in Units' order, tapes and vinyl alike), then every favourite (inFavourites, song
    // keys) the room doesn't show. Each key once. Empty when nothing is on show and there are no
    // favourites: the radio plays the whole library then. Better storage puts more on the radio;
    // a loose record isn't on it unless it is a favourite.
    std::vector<std::string> RadioKeys( const RecordRules& inRules, const std::vector<RecordEntry>& inCollection,
        const RecordStorage& inStorage, const std::set<std::string>& inFavourites );

    // Announcing. A change is announced once by keeping "<kind>:<song key>" in
    // PlayerProfile::UnlockedItems, as every other unlock is: Kind is "tape", "vinyl" or "gold"
    // (empty for None).
    const char* Kind( RecordFormat inFormat );
    // The best format already announced for each song, from PlayerProfile::UnlockedItems.
    std::map<std::string, RecordFormat> Announced( const std::set<std::string>& inUnlockedItems );
    // Each entry's format by song key: a collection as Changes' "before".
    std::map<std::string, RecordFormat> Formats( const std::vector<RecordEntry>& inEntries );
    // The songs of inAfter on something better than inBefore has them (a song not in inBefore had
    // nothing), in inAfter's order. A song that is no better, or gone, is no change.
    std::vector<RecordChange> Changes( const std::map<std::string, RecordFormat>& inBefore, const std::vector<RecordEntry>& inAfter );
    // The lines to show for those changes: each one's Text, or a single line counting them when
    // there are more than inMaxLines ("The collection grew: 12 new tapes, 3 pressed to vinyl,
    // 1 gold pressing"). None for no changes.
    std::vector<std::string> NoticeLines( const std::vector<RecordChange>& inChanges, int inMaxLines = kMaxNoticeLines );
}
