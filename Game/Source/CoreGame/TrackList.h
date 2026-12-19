#pragma once
#include <map>
#include <memory>
#include "Config.h"
#include "Editor/PadBindings.h"
#include <array>
#include <string>
#include <vector>

struct NoteData
{
    //"EditorLane": 1,
    //    "TriggerTime" : 4.6472392082214359,
    //    "NoteName" : "snare1",
    //    "NoteObject" : {
    //    "instanceID": -53520
    //}

    PadId m_editorLane = PadId::Invalid;
    float   m_triggerTime = 0.f;
    uint32_t   m_triggerTimeMS = 0u;
    // delete this
    std::string m_noteName;
    // How the pad is struck (rim, bell, ...), and how hard: 0-127, 100 when the chart doesn't say.
    // Ghost notes are quiet (<= 40), accents loud (>= 120).
    Articulation m_articulation = Articulation::Normal;
    uint8_t m_velocity = 100;
    // A kick the chart marks for the second bass pedal (Rock Band's 2x kick note, MIDI 95).
    bool m_secondPedal = false;

    bool operator==( const NoteData& other ) const
    {
        return m_triggerTime == other.m_triggerTime && m_editorLane == other.m_editorLane;
    }
};

// A drum chart's difficulty (Rock Band's PART DRUMS: Easy notes 60-64, Medium 72-76, Hard 84-88,
// Expert 95-100). Expert is TrackData::m_noteData; the others are imported beside it.
enum class ChartDifficulty : int
{
    Easy = 0,
    Medium,
    Hard,
    Expert,
    Count
};

namespace ChartDifficulties
{
    // "Easy", "Medium", "Hard", "Expert"; empty for Count.
    const char* Name( ChartDifficulty inDifficulty );
    // A name back to its difficulty, any case ("easy", "EXPERT"); false for anything else.
    bool Parse( const std::string& inName, ChartDifficulty& outDifficulty );
}

// A beat of the chart's tempo map, for the highway's beat and measure lines.
struct BeatData
{
    float m_time = 0.f;
    bool m_measure = false;
};

// A timed text event from the chart's VENUE or EVENTS track: a lighting cue ("strobe_fast"; empty
// for the default look), a section name ("chorus_1") or a crowd state ("intense").
struct TimedCueData
{
    float m_time = 0.f;
    std::string m_name;
};

// The light show a Rock Band chart carries beside its notes (Docs/Stage-Lighting.md). Times are
// seconds into the song. Every list is empty for charts without a VENUE / EVENTS track.
struct VenueData
{
    enum class Keyframe : int { Next = 0, Previous = 1, First = 2 };
    struct KeyframeData { float m_time = 0.f; Keyframe m_step = Keyframe::Next; };
    struct FogData { float m_time = 0.f; bool m_on = false; };
    // A spotlight on one band member (VENUE notes 37-41 give the slot, 0-4) while the note is held.
    struct SpotlightData { float m_start = 0.f; float m_end = 0.f; int m_slot = 0; };

    std::vector<TimedCueData> m_lighting;     // "[lighting (x)]", and RB2's "[verse]" / "[chorus]"
    std::vector<KeyframeData> m_keyframes;    // notes 48 / 49 / 50: step the manual cues
    std::vector<FogData> m_fog;               // "[FogOn]" / "[FogOff]"
    std::vector<float> m_bonusFx;             // "[bonusfx]" / "[bonusfx_optional]": pyro
    std::vector<SpotlightData> m_spotlights;
    std::vector<TimedCueData> m_sections;     // EVENTS "[section x]"
    std::vector<TimedCueData> m_crowd;        // EVENTS "[crowd_x]"
    // Story mode: when a set's moments land in this chart, each named by its story flag (the Track
    // Editor's Story track). One named here lands at this time instead of at the set's own cue
    // (VenueShow::StoryMomentTime); the rest keep the set's.
    std::vector<TimedCueData> m_story;

    // The band (Docs/Venue-and-Band.md). Members in the order of m_bandStates.
    enum Member : int { Drums = 0, Guitar, Bass, Vocals, Keys, MemberCount };
    // A held span, of one member where it matters (singalong notes 85-87, sung vocal notes).
    struct SpanData { float m_start = 0.f; float m_end = 0.f; int m_member = 0; };
    // A drummer's stroke from PART DRUMS animation notes 24-51: which limb hits which piece.
    // Note 32 (mounted percussion: the kit has none) isn't a stroke; 40 and 41 (crash chokes)
    // are plain right-hand crash hits.
    enum class Limb : int { LeftHand = 0, RightHand, LeftFoot, RightFoot };
    enum class DrumPiece : int { Kick = 0, HiHat, Snare, Tom1, Tom2, FloorTom, Crash1, Crash2, Ride, HiHatPedal };
    struct DrumHitData { float m_time = 0.f; Limb m_limb = Limb::RightHand; DrumPiece m_piece = DrumPiece::Snare; bool m_soft = false; };

    // Camera cuts, VENUE's and the music video's (MV VENUE). A cut is a shot name the director
    // frames: RB3 and directed cuts keep theirs ("coop_g_near", "directed_guitar_cls"), RB2 note
    // cuts become "auto" plus the constraints held with them ("auto only_close focus_drums").
    std::vector<TimedCueData> m_cameras;
    std::vector<TimedCueData> m_mvCameras;
    // Post-processing looks (RB2 notes 96-110, RB3 "[name.pp]"): "ProFilm_a", "film_b+w", ...
    std::vector<TimedCueData> m_postFx;
    std::vector<TimedCueData> m_mvPostFx;
    std::vector<SpanData> m_singalong;        // VENUE notes 85-87: bass, drums, guitar sing along
    // Each member's animation state from its PART track: "idle", "play", "mellow", "intense",
    // "idle_realtime", "idle_intense", "play_solo".
    std::array<std::vector<TimedCueData>, MemberCount> m_bandStates;
    std::vector<DrumHitData> m_drumHits;
    // PART DRUMS animation note 25: the hi-hat pedal is up, so hi-hat hits inside a span are
    // open ones. The only place a Rock Band chart says "open hi-hat".
    std::vector<SpanData> m_hiHatOpen;
    // Expert gem times (a chord is one strum) for the guitarist, bassist and keyboardist.
    std::vector<float> m_guitarStrums;
    std::vector<float> m_bassStrums;
    std::vector<float> m_keysStrums;
    std::vector<SpanData> m_vocalNotes;       // PART VOCALS sung notes (36-84)
    // The fretting hand's place on the neck from PART GUITAR / BASS notes 40-59 (0 at the nut, 19
    // high up the neck): [time, position] in m_time / m_member.
    std::vector<SpanData> m_guitarFrets;
    std::vector<SpanData> m_bassFrets;
    // PART GUITAR note 103: the guitar solos, for the director's neck camera.
    std::vector<SpanData> m_guitarSolos;
    // Expert gems played on the open strings (Phase Shift SysEx open-note phrases over the green
    // gem): [start, end] of each held gem, the member (Guitar / Bass) in m_member.
    std::vector<SpanData> m_guitarOpenNotes;
    std::vector<SpanData> m_bassOpenNotes;
    // PART KEYS_ANIM_LH / _RH: each key a hand of the keyboardist holds, [start, end], the key in
    // m_member as MIDI note - kKeysLowKey (0 is C3, 24 is C5). A chord is several at one start.
    static constexpr int kKeysLowKey = 48;
    static constexpr int kKeysRange = 25;
    std::vector<SpanData> m_keysLeftHand;
    std::vector<SpanData> m_keysRightHand;
    // PART VOCALS (Docs/Venue-and-Band.md → Lyrics): each syllable's lyric event as charted, Rock
    // Band's markers and all ("Hel-", "+", "lo#"; CoreGame/Lyrics turns them into lines), the
    // phrases (notes 105/106, a lyric line each), percussion hits (notes 96/97) and the
    // percussion cues ("tambourine_start", "cowbell_end", ...).
    std::vector<TimedCueData> m_lyrics;
    std::vector<SpanData> m_vocalPhrases;
    std::vector<float> m_vocalPercussion;
    std::vector<TimedCueData> m_vocalCues;
    // HARM1-3 (or PART HARM1-3): the harmony parts' sung notes and lyrics. HARM1 is the lead.
    static constexpr int kHarmonyParts = 3;
    std::array<std::vector<SpanData>, kHarmonyParts> m_harmonyNotes;
    std::array<std::vector<TimedCueData>, kHarmonyParts> m_harmonyLyrics;
    // PART GUITAR / BASS "[map ...]": hand maps ("HandMap_Chord", "HandMap_Solo", ...) and strum
    // maps ("StrumMap_SlapBass", "StrumMap_Pick", ...), in one list per instrument.
    std::vector<TimedCueData> m_guitarMaps;
    std::vector<TimedCueData> m_bassMaps;
    // EVENTS markers: "music_start", "music_end", "end", "coda".
    std::vector<TimedCueData> m_songEvents;

    bool HasLighting() const { return !m_lighting.empty(); }
    bool IsEmpty() const
    {
        bool bandEmpty = true;
        for( const auto& states : m_bandStates ) bandEmpty = bandEmpty && states.empty();
        return m_lighting.empty() && m_keyframes.empty() && m_fog.empty() && m_bonusFx.empty() && m_spotlights.empty() && m_sections.empty() && m_crowd.empty()
            && m_cameras.empty() && m_mvCameras.empty() && m_postFx.empty() && m_mvPostFx.empty() && m_singalong.empty() && bandEmpty && m_drumHits.empty() && m_hiHatOpen.empty()
            && m_guitarStrums.empty() && m_bassStrums.empty() && m_keysStrums.empty() && m_vocalNotes.empty()
            && m_guitarFrets.empty() && m_bassFrets.empty() && m_guitarSolos.empty() && m_songEvents.empty()
            && m_guitarOpenNotes.empty() && m_bassOpenNotes.empty() && m_keysLeftHand.empty() && m_keysRightHand.empty()
            && m_lyrics.empty() && m_vocalPhrases.empty() && m_vocalPercussion.empty() && m_vocalCues.empty() && m_harmonyNotes[0].empty() && m_harmonyNotes[1].empty()
            && m_harmonyNotes[2].empty() && m_guitarMaps.empty() && m_bassMaps.empty() && m_story.empty();
    }
    static const char* MemberName( int inMember );
    void Clear() { *this = VenueData(); }
    void Save( json& outJson ) const;
    void Load( const json& inJson );
};

class TrackData
{
public:
    TrackData() = default;
    TrackData( const Path& inPath );

    void Save();
    // Writes NoteData.txt only (notes and beats), leaving TrackData.txt alone.
    void SaveNoteData();
    void Load();

    void OnSaveTrackData( json& outJson );
    void OnSaveNoteData( json& outJson );

    void OnLoadTrackData( const json& inJson );
    void OnLoadNoteData( const json& inJson );

    void LoadNoteData();

    std::string m_trackName;
    std::string m_artistName;
    std::string m_albumName;
    std::string m_genre;
    std::string m_icon;
    int m_year = 1994;
    std::string m_albumArtPath;
    std::string m_albumArtFilename;
    std::string m_trackSourcePath;
    std::string m_trackFileName;
    std::string m_dlcSource;
    float m_noteSpeed = 1.f;
    float m_duration = 1.f;
    float m_durationMS = 1.f;
    float m_previewPercent = 0.f;
    // The start marker (seconds; 0 when the chart has none): where the song's first measure
    // begins. A steady beat grid is laid from it (Track Editor > Generate Beats from BPM) and the
    // countdown counts in to it when it comes before the first note.
    float m_startTime = 0.f;
    // The song on the streaming services (UI/MusicLinks.h), by service: "Links" in TrackData.txt.
    std::map<std::string, std::string> m_links;
    // The venue this song asks for (a registry id or Arena/Club/Festival), when the player's
    // "Song venues" setting is on: "Venue" in TrackData.txt, empty for none.
    std::string m_venueId;
    int m_bpm = 69;
    int m_noteCount = 0;
    bool m_proDrums = false;

    std::vector<NoteData> m_noteData;
    // Empty when the chart has no tempo map (native charts; conversions before beats were kept).
    std::vector<BeatData> m_beats;
    VenueData m_venue;
    // Drum phrases from PART DRUMS (Docs/Songs-and-DLC.md): star power (note 116), fills that
    // activate it (notes 120-124) and drum solos (note 103). Charted and editable; gameplay
    // doesn't score them yet.
    std::vector<VenueData::SpanData> m_starPower;
    std::vector<VenueData::SpanData> m_drumFills;
    std::vector<VenueData::SpanData> m_drumSolos;
    // The big rock ending: the freestyle outro's 120-124 span (the fill at EVENTS' [coda]), kept
    // apart from m_drumFills. Roll lanes: note 126 marks a single-lane roll, 127 a roll between
    // two lanes; the gems under a lane say which pads. Imported only; gameplay doesn't use them yet.
    std::vector<VenueData::SpanData> m_bigRockEndings;
    std::vector<VenueData::SpanData> m_drumRolls;
    std::vector<VenueData::SpanData> m_drumDoubleRolls;
    // The Easy, Medium and Hard drum charts (index by ChartDifficulty), each in the form of
    // m_noteData; empty when the chart has none (and in files saved before they were imported).
    // The phrases above are Expert's. "EasyNotes" / "MediumNotes" / "HardNotes" in NoteData.txt.
    static constexpr int kReducedDifficulties = static_cast<int>( ChartDifficulty::Expert );
    std::array<std::vector<NoteData>, kReducedDifficulties> m_reducedNotes;
    // Whether the chart has notes for a difficulty (Expert: m_noteData).
    bool HasDifficulty( ChartDifficulty inDifficulty ) const;
    // The notes to play at a difficulty: its own list, or Expert's (m_noteData) when the chart has
    // none for it.
    const std::vector<NoteData>& NotesFor( ChartDifficulty inDifficulty ) const;
    // Practice mode's assist samples (Rock Band's EVENTS notes 24 kick, 25 snare, 26 hi-hat): the
    // times a practice run may play each drum sample to guide the player. Imported only; nothing
    // plays them yet. "PracticeAssist" in NoteData.txt.
    enum class AssistSample : int { Kick = 0, Snare, HiHat, Count };
    std::array<std::vector<float>, static_cast<int>( AssistSample::Count )> m_practiceAssist;
    // Saved from the Track Editor: converting from notes.mid again leaves the chart alone.
    bool m_authored = false;
    // What the chart asks of the player's kit (ChartAdvice::For fills it on first use; not saved).
    std::vector<std::string> m_advice;
    bool m_adviceKnown = false;
    // A practice lesson's chart (CoreGame/Practice.h): not a library song, never saved; it plays
    // without the venue and shows its sticking on the HUD's lyric line.
    bool m_practice = false;
    // The delay calibration's chart (CoreGame/Calibration.h): built in memory like a lesson's;
    // the highway measures the hits against it instead of judging them.
    bool m_calibration = false;
    // A story stand-in (DLCSource "story-stub") whose song the library also has as a real chart
    // (TrackDatabase::MarkStandIns): left out of the song list, the radio and the collection.
    // Story mode finds the real chart on its own (Progression::StorySetlist).
    bool m_supersededStandIn = false;

    // Chart versions (Docs/Songs-and-DLC.md → Chart versions). A song folder is its primary chart
    // (the root); more charts of the same song sit in its Versions/<id>/ folders, each a converted
    // chart of its own (TrackData.txt, NoteData.txt, notes.mid) with audio only when it differs from
    // the song's. A version is a TrackData too, so whatever plays a TrackData plays a version.
    static constexpr const char* kRootVersion = "root";
    static constexpr const char* kVersionsFolder = "Versions";
    // What made the chart: "original" (a charter's), "chartgen" (generated drums) or "sheetmusic"
    // (drums from a tab). "ChartKind" in TrackData.txt; read from the folder's marker files when
    // the file doesn't say (InferChartKind).
    std::string m_chartKind;
    // song.ini's charter, "Charter" in TrackData.txt; empty when nobody recorded one.
    std::string m_charter;
    // Root only: the version the song plays by default ("DefaultVersion", kRootVersion for its own
    // chart); empty for the sheet-music chart where there is one, else the root.
    std::string m_defaultVersion;
    // Folder names this chart had as a song of its own before it was merged in here. FormerKeys
    // bring their records, favourites and recents along (PlayerProfile::RekeySongs); RetiredKeys
    // are folders whose chart was dropped, so only the favourite and recent entries follow.
    std::vector<std::string> m_formerKeys;
    std::vector<std::string> m_retiredKeys;
    // The song's other charts, in folder-name order (root only; never saved from here).
    std::vector<std::shared_ptr<TrackData>> m_versions;
    // A version's id (its folder under Versions/); kRootVersion for the song's own chart.
    const char* VersionId() const { return m_versionId.empty() ? kRootVersion : m_versionId.c_str(); }
    bool IsVersion() const { return !m_versionId.empty(); }
    // The root and its versions, the root first.
    int ChartCount() const { return 1 + static_cast<int>( m_versions.size() ); }
    TrackData& Chart( int inIndex ) { return inIndex <= 0 ? *this : *m_versions[inIndex - 1]; }
    const TrackData& Chart( int inIndex ) const { return inIndex <= 0 ? *this : *m_versions[inIndex - 1]; }
    // The chart with this id: the root for kRootVersion or its own id; nullptr for one the song
    // doesn't have.
    TrackData* FindVersion( const std::string& inId );
    const TrackData* FindVersion( const std::string& inId ) const;
    // A version takes the song's own details (title, artist, art, links, venue, key) from its
    // root, and the root's audio when its folder holds none.
    void AdoptSong( const TrackData& inSong, const std::string& inVersionId );
    // Reads the Versions/ folders again (Load does; a version has none of its own).
    void LoadVersions();
    // The ids under a song folder's Versions/, sorted: every folder holding a TrackData.txt.
    static std::vector<std::string> VersionFolders( const std::string& inSongDirectory );
    // A chart folder's kind from its marker files: score.json is a sheet-music chart,
    // chartgen.json or drums-merged.json generated drums, anything else a charter's original.
    static std::string InferChartKind( const std::string& inDirectory );

    // The song's folder as the loader recorded it: an absolute disk path (maybe with a trailing
    // slash), where its own Venue/ folder would sit.
    const std::string& GetDirectory() const { return m_directory; }
    void SetDirectory( const std::string& inDirectory ) { m_directory = inDirectory; }
    // The song's own folder: a version's root folder (where Venue/ and the art are), else its own.
    const std::string& SongDirectory() const { return m_songDirectory.empty() ? m_directory : m_songDirectory; }
    // The key the song is kept under (TrackDatabase::FavoriteKey): set on versions, whose audio
    // path may not name the song's folder.
    const std::string& SongKey() const { return m_songKey; }

private:
    std::string m_directory;
    std::string m_songDirectory;
    std::string m_songKey;
    std::string m_versionId;
};

class TrackList
    : public ConfigFile
{
public:
    TrackList();

    void OnSave( json& outJson ) override;
    void OnLoadConfig( const json& outJson ) override;

    std::vector<TrackData> m_tracks;
};

enum class TrackListSort : uint32_t
{
    None = 0,
    Title,
    Artist,
    Year,
};

enum class TrackListFilter : uint32_t
{
    // This isn't gonna work
    None = 0,
    Drumsmith = 1,
    RockBand,
    RockBand2,
    RockBand3,
    RockBand4,
    RockBandBlitz,
    GuitarHero,
    GuitarHero2,
    GuitarHero3,
    GuitarHero4,
    GuitarHero5,
    GuitarHero5DLC,
    GreenDayRockBand,
    GuitarHeroWorldTour,
    GuitarHeroWorldTourDLC, // maybe group this?
    LegoRockBand,
    Other,
    Count
};

class TrackDatabase
{
    ME_SINGLETON_DEFINITION( TrackDatabase );
public:
    TrackDatabase();

    // Assets/DLC's song folders, and those in its Story folder.
    void Reload();
    // Looks at Assets/DLC again without restarting: new song folders are appended (indices
    // already held stay good) and songs whose folder is gone are dropped (the radio is told, as
    // RemoveTrack does). Songs already listed aren't re-read, unless their chart versions changed.
    struct RescanResult
    {
        int Added = 0;
        int Removed = 0;
        // Songs read again because their Versions/ folders changed.
        int Updated = 0;
    };
    RescanResult Rescan();
    bool RegisterNewTrack( const std::string& inDirectory );
    // The folder under Assets/DLC holding story mode's stand-in songs (Tools/Story/make_stub_songs.py).
    static constexpr const char* kStoryFolder = "Story";
    // Every song folder Reload and Rescan load: Assets/DLC's own, then those in its Story folder.
    static std::vector<std::string> SongFolders();
    // Marks each story stand-in that a real chart of the same song makes redundant
    // (TrackData::m_supersededStandIn), matched as story mode matches them: the recording's
    // Spotify link, else artist and title. Reload, Rescan, RegisterNewTrack, RemoveTrack and
    // ReloadTrack call it, so a chart arriving or going shows or hides its stand-in.
    void MarkStandIns();
    // Converts every notes.mid song folder, and the notes.mid charts in its Versions/ folders. A
    // chart edited in the Track Editor (TrackData::m_authored) is kept unless inForce.
    void ExportMidiTrackMetaData( bool inForce = false );

    std::vector<unsigned int>& SortTracks( TrackListSort inSortBy, TrackListFilter inFilterBy );
    std::vector<unsigned int>& FilterTracks( TrackListFilter inFilterBy );

    void GatherFilterCounts();

    std::string GetFilterName( TrackListFilter inFilter );
    // The filter a song's DLCSource tag belongs to (any case): the one tag table the library and
    // the DLC catalogue share. A tag nobody knows, or none, is Other.
    static TrackListFilter FilterForSource( const std::string& inSource );
    // A few letters for a source's badge beside a song ("DS", "RB2", "GH5"); empty for Other.
    static const char* SourceBadge( TrackListFilter inFilter );

    // Deletes a song's folder under Assets/DLC and drops it from the list. Every index after it
    // moves down one: callers holding indices re-resolve them (the radio is told here).
    bool RemoveTrack( int inIndex );
    // Reads a song's TrackData.txt again after its files changed (a DLC update).
    void ReloadTrack( int inIndex );

    // Favorites live in GameSettings, keyed by the song's folder name; SetFavorite saves them.
    // A version answers with its song's key.
    static std::string FavoriteKey( const TrackData& inTrack );

    // Chart versions. The id of the chart a song plays: inRequested when the song has it (matched
    // by id, then by kind: "sheetmusic" finds the sheet-music chart whichever folder holds it),
    // else its chart of inPreferredKind, else its DefaultVersion, else its sheet-music chart, else
    // the root.
    static std::string EffectiveVersion( const TrackData& inSong, const std::string& inRequested, const std::string& inPreferredKind );
    // The chart to play for a library index, by the player's chart preference (GameSettings).
    TrackData& PlayVersion( int inIndex, const std::string& inRequested = {} );
    // "Original", "ChartGen", "Sheet music"; the kind itself for one nobody knows.
    static std::string ChartKindLabel( const std::string& inKind );
    // A chart's name for the screen: its kind, with the charter of a charter's chart
    // ("Original (Harmonix)", "ChartGen drums (Chezy)", "Sheet music").
    static std::string ChartLabel( const TrackData& inChart );
    // Makes a version the song's default by writing DefaultVersion into the root's TrackData.txt
    // (the key alone: the rest of the file is left as it is). The chart the song plays without
    // the key clears it; the root of a song with a sheet-music chart is written as kRootVersion.
    bool SetDefaultVersion( int inIndex, const std::string& inVersionId );
    // Where the records, favourites and recents of merged-away song folders go: one move per
    // FormerKeys / RetiredKeys entry whose old folder is no longer a song here.
    struct KeyMove
    {
        std::string From;
        std::string To;
        std::string Version;
        // False for a retired chart: its favourite and recent entries follow, its record doesn't.
        bool Records = true;
    };
    static std::vector<KeyMove> FormerKeyMoves( const std::vector<TrackData>& inSongs );
    // Applies FormerKeyMoves to the profile and the settings, saving each only when it changed.
    void ApplyFormerKeys();
    bool IsFavorite( const TrackData& inTrack ) const;
    void SetFavorite( const TrackData& inTrack, bool inFavorite );

    TrackListSort m_currentSort = TrackListSort::None;
    TrackListFilter m_currentFilter = TrackListFilter::None;
    bool m_needsSort = true;
    bool m_pendingInitialSort = true;
    TrackList m_trackList;

    int m_sortedSize = 0;
    std::vector<unsigned int> m_sortedIndices;
    std::vector<unsigned int> m_filterMatches;

private:
    // Adds the song in inFolder (a folder holding TrackData.txt) to the list.
    void LoadSongFolder( const std::string& inFolder );
    // Reads again every song whose Versions/ folders differ from what is loaded; how many.
    int RefreshVersions();
};

// What is wrong with a song as content (the library's verification marks). An Error means it
// can't be played properly, a Warning that something a player notices is off, a Note that
// metadata nobody depends on is missing.
struct TrackIssue
{
    enum class Level : int { Note = 0, Warning, Error };
    Level m_level = Level::Note;
    std::string m_code;     // "no-notes", "metronome-stem"...: one per check, for tests and filters
    std::string m_text;     // for the screen
};

struct TrackVerification
{
    std::vector<TrackIssue> m_issues;   // errors first, then warnings, then notes

    int Count( TrackIssue::Level inLevel ) const;
    bool Has( const std::string& inCode ) const;
    // The worst level among the issues; -1 for a clean song.
    int Worst() const;
};

namespace TrackVerify
{
    // Whether an audio file's name says it is a click track ("click.ogg", "Metronome.wav",
    // "count-in.ogg"). By name only: a click mixed into song.ogg can't be seen from here.
    bool IsMetronomeFile( const std::string& inFileName );
    // The stems AudioPack plays beside the song's own file ("drums_1.ogg", "guitar.ogg"...).
    bool IsPlayedStem( const std::string& inFileName );
    // Checks the song's metadata against inFiles, the file names in its folder.
    TrackVerification Check( const TrackData& inTrack, const std::vector<std::string>& inFiles );
    // The same, listing the song's folder (TrackData::GetDirectory).
    TrackVerification Check( const TrackData& inTrack );
}
