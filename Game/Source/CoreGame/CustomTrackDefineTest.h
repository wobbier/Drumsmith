#pragma once
#include <iostream>
#include <fstream>
#include <map>
#include <vector>
#include <sstream>
#include "Singleton.h"
#include "Path.h"
#include "TrackList.h"

namespace smf { class MidiFile; }

struct SyncTrack
{
    int time;
    std::string value;
};

struct DrumEvent
{
    int time;
    char typeCode;
    std::vector<int> values;
};

struct LegacySongMetaData
{
    std::string m_name;
    std::string m_artist;
    std::string m_album;
    std::string m_genre;
    std::string m_year;
    std::string m_icon;
    int m_songLength = 0;
    bool m_proDrums = false;
    std::string m_charter;
    int m_previewStartTime = -1;
    std::string m_flavorText;
};

struct Song
{
    std::string name;
    std::string artist;
    std::string musicStream;
    std::string albumArtName;
    int noteCount = 0;
    int offset = 0;
    std::map<int, SyncTrack> syncTracks;
    std::map<int, std::vector<DrumEvent>> easyDrums;
};

class CustomTrackDefineTest
{
    ME_SINGLETON_DEFINITION( CustomTrackDefineTest );
public:
    CustomTrackDefineTest() = default;

    // Reads the [song] section of a song.ini. Line endings (LF or CRLF) and missing, empty or
    // non-numeric values don't throw: numbers fall back to their defaults.
    LegacySongMetaData readSongMetaData( const std::string& filePath );
    Song readSongFile( const std::string& filePath );
    bool ParseMidi( Path& inFilePath, TrackData& outTrackData, LegacySongMetaData& inLegacyData );
    // Reads a MIDI file (tolerating running status after meta events) and time-analyses it.
    static bool ReadMidi( smf::MidiFile& outMidi, const std::string& inPath );
    // The beat grid of a MIDI file, up to inEndSeconds: its BEAT track when it has one (notes 12
    // and 13, ReadMidiBeatTrack), else laid from the tempo map and time signatures.
    static std::vector<BeatData> ReadMidiBeats( smf::MidiFile& inMidi, double inEndSeconds );
    // The BEAT track's grid (12 downbeat, 13 other beats), continued past its last beat at its
    // last spacing. False, and no beats, when the file has no BEAT track with two beats.
    static bool ReadMidiBeatTrack( smf::MidiFile& inMidi, double inEndSeconds, std::vector<BeatData>& outBeats );
    static std::vector<BeatData> ReadMidiBeats( const std::string& inPath, double inEndSeconds );
    // The light show of a Rock Band chart: VENUE lighting cues, keyframes, fog, pyro and
    // spotlights, plus the EVENTS track's sections and crowd states.
    static VenueData ReadMidiVenue( smf::MidiFile& inMidi );
    // PART GUITAR / BASS Expert green gems under a Phase Shift open-note SysEx phrase (type 1):
    // played on the open strings. Part of ReadMidiVenue.
    static void ReadMidiOpenNotes( smf::MidiFile& inMidi, VenueData& ioVenue );
    // PART KEYS_ANIM_LH / _RH (notes 48-72): the keys each of the keyboardist's hands holds.
    // Part of ReadMidiVenue.
    static void ReadMidiKeysHands( smf::MidiFile& inMidi, VenueData& ioVenue );
    // PART DRUMS Expert notes appended to the track: 95-100 as Rock Band's gems (cymbals unless a
    // tom marker covers them, or all toms without pro drums) and 102 as the hi-hat pedal.
    static void ReadMidiDrumNotes( smf::MidiFile& inMidi, int inDrumTrack, bool inProDrums, TrackData& outTrackData );
    // One difficulty's PART DRUMS notes, read as ReadMidiDrumNotes reads Expert's: Easy 60-64,
    // Medium 72-76, Hard 84-88, Expert 95-100 and 102. Tom markers count for every difficulty, a
    // Phase Shift technique for its own difficulty (SysEx byte 0-3) and for all (FF).
    static std::vector<NoteData> ReadMidiDrumChart( smf::MidiFile& inMidi, int inDrumTrack, bool inProDrums, ChartDifficulty inDifficulty );
    // EVENTS notes 24 / 25 / 26: practice mode's kick, snare and hi-hat assist samples, into
    // TrackData::m_practiceAssist. Part of ParseMidi.
    static void ReadMidiPracticeAssist( smf::MidiFile& inMidi, TrackData& outTrackData );
    // Beatles: Rock Band's member tracks: RINGO's limb notes into m_drumHits, PAUL's and GEORGE's
    // fret positions (40-59) into m_bassFrets / m_guitarFrets, each only when the PART track
    // gave none. Part of ReadMidiVenue.
    static void ReadMidiMemberTracks( smf::MidiFile& inMidi, VenueData& ioVenue );
    // PART DRUMS phrases into the track: star power (116), drum solos (103), fills (120-124; the
    // one at or after EVENTS' [coda], or under another part's 120-124, is the big rock ending),
    // single-lane rolls (126) and two-lane rolls (127).
    static void ReadMidiDrumPhrases( smf::MidiFile& inMidi, int inDrumTrack, TrackData& outTrackData );
};
