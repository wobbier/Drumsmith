#pragma once
#include "Config/SkinColors.h"
#include "Singleton.h"
#include "JSON.h"
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

struct PracticeLesson;

// What the player has done (Docs/Game-Architecture.md → Player profile): each song's bests, each practice
// lesson's results, and the hideout's progress. Written to Profile.json the moment a result
// lands, so a crash loses nothing. Settings live in GameSettings; this is only the record.
class PlayerProfile
{
    ME_SINGLETON_DEFINITION( PlayerProfile );

public:
    // The format ToJson writes. An older file is brought up to it on load, one step a version
    // (PlayerProfile.cpp, kMigrations); a file with no Version is version 1.
    //   1: the first format.
    //   2: Story records gain Beaten, song records gain LastPlayed.
    //   3: MemberLooks and PlayerLook, the band's and the player's own looks and names as the player changed them.
    //   4: song records gain Versions, the bests of each chart of a song that has several.
    //   5: Funds, the band fund (CoreGame/BandFunds.h), with its log and the slot machine's record.
    //   6: Event Horizon's banked songs follow the new set list, ending in Tonight, Tonight.
    static constexpr int kVersion = 6;

    // How one play of a song went, as the results screen shows it.
    struct SongResult
    {
        int Score = 0;
        double Accuracy = 0.0;  // 0 to 100
        int MaxCombo = 0;
        int Missed = 0;
        int TotalNotes = 0;
    };

    // A chart's bests across every play. Each best is kept on its own: the best score and the best
    // accuracy can come from different plays.
    struct ChartRecord
    {
        int Plays = 0;
        int BestScore = 0;
        double BestAccuracy = 0.0;
        int BestCombo = 0;
        bool FullCombo = false;
        // When it was last played: seconds since the Unix epoch, UTC. 0: not known (a record from
        // before version 2 that hasn't been played since).
        std::int64_t LastPlayed = 0;
    };

    // A song's record: its bests over every chart it has (what the collection, the radio and the
    // stats read), and for a song with several charts (TrackData::m_versions) each chart's own
    // in Versions, by version id (kRootVersion for the song's primary chart). Versions is empty
    // for a song only ever played as one chart; the record itself is then that chart's.
    struct SongRecord : ChartRecord
    {
        std::map<std::string, ChartRecord> Versions;
    };
    // The song's primary chart in SongRecord::Versions (TrackData::kRootVersion).
    static constexpr const char* kRootVersion = "root";

    // A song folder that was merged into another (TrackDatabase::FormerKeyMoves): what was kept
    // under From belongs to To's chart Version now.
    struct SongMove
    {
        std::string From;
        std::string To;
        std::string Version;
        // False when From's chart was dropped: its place in RecentSongs moves, its record stays
        // where it is (nothing reads it, nothing is thrown away).
        bool Records = true;
    };

    // A practice lesson's results: the best accuracy, and the fastest tempo it passed at.
    struct LessonRecord
    {
        int Plays = 0;
        double BestAccuracy = 0.0;
        int BestBpm = 0;        // The fastest tempo played at the pass accuracy, 0 for none
        bool Passed = false;
    };

    // A story set's progress (CoreGame/Progression.h): each song's banked best accuracy (0 to 100,
    // -1 for not banked yet), whether each song has been beaten, and whether the set has passed.
    // Banked and Beaten are both by the song's place in the set and are the same length in a
    // loaded or saved profile; in between either may be the shorter one (a song past the end of
    // Banked is not banked, one past the end of Beaten is not beaten), so read Beaten through
    // IsBeaten. The profile doesn't know how many songs a set has, and Passed says nothing about
    // Beaten here: a OneSitting set banks nothing, so one passed before version 2 has Passed set
    // and no song beaten. Nothing below saves; the caller does.
    struct StoryRecord
    {
        std::vector<double> Banked;
        std::vector<bool> Beaten;
        bool Passed = false;

        // False for a song outside Beaten, so any index is safe to ask about.
        bool IsBeaten( int inSong ) const;
        // Marks a song beaten (growing Beaten to reach it) or not beaten. A negative song does nothing.
        void SetBeaten( int inSong, bool inBeaten = true );
        // How many flags are set, wherever they are: one past the set's last song (a set that
        // lost a song, a file changed by hand) counts too, so ask AllBeaten whether a set is done.
        int BeatenCount() const;
        // Whether each of the set's first inSongCount songs is beaten; false for a set of none.
        bool AllBeaten( int inSongCount ) const;
    };

    // A band member as the player has dressed and named them (CoreGame/BandRoster.h), by candidate
    // id in MemberLooks. Only what the player changed is kept: an empty field is the candidate's
    // own (Story.json), so a member nobody touched follows the candidate if that changes, and a
    // body or skin that is no longer there falls back to it (BandRoster::Find).
    struct MemberLook
    {
        std::string Name;       // what the player calls them; empty: the candidate's name
        std::string Body;       // a People model name ("BodyType1_Mother_02"); empty: the candidate's
        std::string Skin;       // a skin name ("PolygonTown_03_B"); empty: the candidate's
        // Accessory IDs in the order added. The fox uses these for glasses, neckwear and ear cuffs.
        // Keep unfamiliar IDs intact when editing the look.
        std::vector<std::string> Attachments;
        SkinColors Colors;

        // Nothing changed: the candidate as they came.
        bool Empty() const { return Name.empty() && Body.empty() && Skin.empty() && Attachments.empty() && Colors.Empty(); }
        bool operator==( const MemberLook& inOther ) const = default;
    };

    // One movement of the band fund (CoreGame/BandFunds.h): what came in (or, negative, went
    // out), why, and when (seconds since the Unix epoch, UTC; 0: not known).
    struct FundsEntry
    {
        std::int64_t Amount = 0;
        std::string Reason;
        std::int64_t When = 0;

        bool operator==( const FundsEntry& inOther ) const = default;
    };

    // The slot machine's record (CoreGame/SlotMachine.h; Hideout → The slot machine).
    struct SlotsRecord
    {
        std::int64_t Spins = 0;         // paid spins
        std::int64_t Wagered = 0;
        std::int64_t Paid = 0;          // what it gave back, doubles included
        std::int64_t BiggestWin = 0;    // one spin's
        int BestCombo = 0;
        int Solos = 0;                  // drum solos started
        // What carries between visits: the fever meter (0..SlotMachine::kFeverFull) and the bet last played.
        int Fever = 0;
        std::int64_t Bet = 0;

        bool operator==( const SlotsRecord& inOther ) const = default;
    };

    struct Outcome
    {
        bool NewBestScore = false;
        bool NewBestAccuracy = false;
        bool FirstFullCombo = false;
        bool LessonPassed = false;  // Passed for the first time
    };

    // The game's profile: Profile.json in the working folder, as Settings.json is (--profile <file>
    // names another, for tests and captures).
    PlayerProfile();
    // A profile kept in inFile (tests): read when it exists, written by Save. Empty keeps it in memory only.
    explicit PlayerProfile( const std::string& inFile );

    // Records a play that ended now (the record's LastPlayed is NowUtc()).
    Outcome RecordSong( const std::string& inSongKey, const SongResult& inResult );
    // The same for a play that ended at inPlayedAt (seconds since the Unix epoch, UTC), so a test
    // can name the time. It is the latest play whatever the time says: LastPlayed becomes
    // inPlayedAt even when that is earlier. 0 or less leaves LastPlayed as it was.
    Outcome RecordSong( const std::string& inSongKey, const SongResult& inResult, std::int64_t inPlayedAt );
    // A play of one chart of a song with several: the song's record takes it as RecordSong does,
    // and so does the chart's own in Versions. The outcome is the chart's (a first play of the
    // sheet-music chart is its best, whatever the other charts scored). The first time a song
    // gets a version entry, what it had so far becomes its primary chart's. An empty version id
    // is RecordSong.
    Outcome RecordSongVersion( const std::string& inSongKey, const std::string& inVersionId, const SongResult& inResult );
    Outcome RecordSongVersion( const std::string& inSongKey, const std::string& inVersionId, const SongResult& inResult, std::int64_t inPlayedAt );
    Outcome RecordLesson( const PracticeLesson& inLesson, int inBpm, double inAccuracy );

    const SongRecord* FindSong( const std::string& inSongKey ) const;
    // One chart's record: its entry in Versions, or for the primary chart of a song with no
    // entries yet the song's own. Null when that chart has no plays on record.
    const ChartRecord* FindSongVersion( const std::string& inSongKey, const std::string& inVersionId ) const;
    // Brings merged song folders' records and recents to the songs they are part of now. A moved
    // record folds into To (plays added, bests kept, the later LastPlayed) and into To's Versions
    // entry. True when anything changed; the caller saves. Running it again changes nothing.
    bool RekeySongs( const std::vector<SongMove>& inMoves );
    const LessonRecord* FindLesson( const std::string& inLessonId ) const;
    // A story set's record by set id, or null for a set with none. (Story[id] makes an empty
    // one, so read through this.)
    const StoryRecord* FindStory( const std::string& inSetId ) const;
    const std::map<std::string, SongRecord>& Songs() const { return m_songs; }
    const std::map<std::string, LessonRecord>& Lessons() const { return m_lessons; }

    // The hideout's progress (filled in by the progression rules, Phase 1).
    int HideoutTier = 0;
    // What the player called the band (the bedsheet, the kick head); empty: "BAND NAME TBD".
    std::string BandName;
    std::set<std::string> CompletedGigs;
    // Story mode, by set id.
    std::map<std::string, StoryRecord> Story;
    // The band: who sits in each seat ("bass" -> a candidate id), chosen at the auditions.
    std::map<std::string, std::string> BandMembers;
    // Each member's look as the player changed it, by candidate id (a member not in here is the
    // candidate as they came). Kept for a candidate who has left the band too, so taking them
    // back brings their look back. No entry is Empty in a loaded profile.
    std::map<std::string, MemberLook> MemberLooks;
    // The player's own drummer as they changed them (BandRoster's "drums" seat): empty fields are
    // the drummer as the game first shows them.
    MemberLook PlayerLook;
    // Every unlock so far, by kind and id ("item:practice-pad", "venue:club", "tier:garage"...;
    // CoreGame/Progression.h). An id in here was already announced.
    std::set<std::string> UnlockedItems;
    // Unlocks not shown yet: the hideout shows them on its next visit and clears them.
    std::vector<std::string> Notices;
    // Items unlocked but not shown yet: the hideout's camera visits each once, then clears them.
    std::vector<std::string> NewItems;
    // The highest room the hideout has shown: a room above it is being moved into (its first
    // visit plays the way in and leaves the boxes out). -1 before the first visit.
    int SeenTier = -1;
    // The songs finished most recently, by song key, the latest first (the setlist taped to the
    // hideout's floor reads them).
    std::vector<std::string> RecentSongs;
    static constexpr size_t kRecentSongs = 12;
    // The band fund, in dollars (CoreGame/BandFunds.h is the way in and out: BandFunds::Earn,
    // BandFunds::Spend). Never negative. A new band starts with a little pocket money.
    static constexpr std::int64_t kStartingFunds = 50;
    // What a profile from before the fund is paid for each song it has played, plus a dollar a
    // point of that song's best accuracy (PlayerProfile.cpp, MigrateV4ToV5).
    static constexpr std::int64_t kBackPayPerSong = 25;
    std::int64_t Funds = kStartingFunds;
    // Everything the band has been paid for playing (songs, lessons, gigs): never goes down,
    // and nothing the slot machine pays counts.
    std::int64_t FundsEarned = 0;
    // The fund's latest movements, the latest first.
    std::vector<FundsEntry> FundsLog;
    static constexpr size_t kFundsLog = 20;
    SlotsRecord Slots;
    int SongsPlayed() const { return static_cast<int>( m_songs.size() ); }
    int FullCombos() const;
    int SongsAtAccuracy( double inAccuracy ) const;
    int LessonsPassed() const;
    bool LessonPassed( const std::string& inLessonId ) const;

    // Marks a lesson passed (or not) without playing it: the hideout's debug menu.
    void SetLessonPassed( const std::string& inLessonId, bool inPassed );

    // The time now as LastPlayed keeps it: seconds since the Unix epoch, UTC.
    static std::int64_t NowUtc();

    // The profile in the current format (Version is kVersion).
    json ToJson() const;
    // Replaces the profile with inRoot's, migrating an older format first (inRoot itself is not
    // changed). A newer format than kVersion is read for the keys this build knows; only loading
    // the profile's own file keeps a copy of a newer one (Save).
    void FromJson( const json& inRoot );
    // The Version of what FromJson last read, before any migration: 1 for a root with none (an
    // empty object too), kVersion for a profile that has read nothing.
    int LoadedVersion() const { return m_loadedVersion; }
    // Writes the profile to its file, in this build's format. A file from a newer build was
    // copied beside itself when it was loaded (<file>.v<its version>, never over another copy),
    // since this drops what the newer build added. Nothing is written for a profile kept in
    // memory, or when that copy couldn't be made.
    void Save() const;
    // Where Save writes; empty for a profile kept in memory.
    const std::string& File() const { return m_file; }

private:
    void Load();
    // Reads a root already in the current format.
    void Read( const json& inRoot );

    std::string m_file;
    int m_loadedVersion = kVersion;
    // A newer build's file that couldn't be copied aside (Load): Save leaves it alone.
    bool m_saveBlocked = false;
    std::map<std::string, SongRecord> m_songs;
    std::map<std::string, LessonRecord> m_lessons;
};
