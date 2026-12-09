#pragma once
#include <string>
#include <utility>
#include <vector>

// Song practice: a library song played slowed down, looping the sections the player picks, with
// no stakes and no record (Docs/Gameplay-Note-Highway.md → Song practice). Everything here is
// plain maths and bookkeeping, with no engine, audio or profile in it: NoteHighwayCore asks it
// the questions and does what it says. Not the lesson system (CoreGame/Practice.h): that plays
// patterns over a click; this plays the song itself.

// A stretch of the song the player can loop: a chart section, or an even chunk of bars where the
// chart names none. Times are song time (ms into the recording), [StartMs, EndMs).
struct PracticeSection
{
    std::string Name;
    double StartMs = 0.0;
    double EndMs = 0.0;
    int Notes = 0;
};

struct PracticeBeat
{
    double TimeMs = 0.0;
    bool Measure = false;
};

// What to practise. The practice UI fills one in and hands it over with PracticeSession::Request
// before launching the track; the highway picks it up in SetupTrack.
struct PracticeRequest
{
    int TrackIndex = -1;        // the library index it is for
    int SpeedPercent = 100;     // 50 to 100 in steps of 5 (PracticeSession::SnapSpeed)
    int FirstSection = -1;      // the loop, as indices into the song's sections; -1: no loop, the
    int LastSection = -1;       // whole song plays once
    bool KeepPitch = true;      // slowed audio is pitch-corrected; false: slow means lower
    int Passes = 0;             // stop after this many passes of the loop (0: until the player leaves)
    // The practice UI (InGameMenuController): Setup opens the practice panel before the first
    // pass (cleared once the player starts); ReturnToHideout sends the way out to the hideout,
    // not the library (practice started from a gig); Reason says why the loop was preselected.
    bool Setup = false;
    bool ReturnToHideout = false;
    std::string Reason;
    // The chart version to practise (LaunchPlayTrackEvent::Version); empty for the song's usual one.
    std::string Version;
};

// The section the practice UI preselects after an unbeaten campaign run
// (PracticeSession::FocusSection), and why.
struct PracticeFocus
{
    int Section = -1;           // -1: nothing to point at
    bool WhereFailed = false;   // the crowd meter emptied in it; else it had the worst accuracy
    double Accuracy = -1.0;     // the section's accuracy in the run (0 to 100); -1 with no notes judged
};

// One pass of the loop (or the whole song, with no loop), as it was judged.
struct PracticePass
{
    int Number = 0;             // 1 for the first
    int SpeedPercent = 100;
    int FirstSection = -1;
    int LastSection = -1;
    int Perfect = 0;
    int Great = 0;
    int Good = 0;
    int Missed = 0;

    int Judged() const { return Perfect + Great + Good + Missed; }
    // 0 to 100, weighed as the highway weighs it; 0 for a pass with no notes.
    double Accuracy() const;
};

class PracticeSession
{
public:
    static constexpr int kMinSpeedPercent = 50;
    static constexpr int kMaxSpeedPercent = 100;
    static constexpr int kSpeedStepPercent = 5;
    // The run-up before each pass, in the player's time: about kCountInRealMs, on a beat (a bar
    // line where one is in reach) between kCountInMinRealMs and kCountInMaxRealMs before the loop.
    static constexpr double kCountInRealMs = 3000.0;
    static constexpr double kCountInMinRealMs = 2250.0;
    static constexpr double kCountInMaxRealMs = 4500.0;
    // A chart with no sections is cut into chunks of this many bars, or, with no beat grid
    // either, chunks this long.
    static constexpr int kChunkBars = 8;
    static constexpr double kChunkMs = 20000.0;

    enum class Grade { Perfect, Great, Good, Miss };

    // --- Speed -------------------------------------------------------------------------------
    // The nearest step of 5 between 50 and 100.
    static int SnapSpeed( int inPercent );
    // inSteps steps of 5 up (or down) from inPercent, held at the ends.
    static int StepSpeed( int inPercent, int inSteps );

    // --- Song time and the player's time -----------------------------------------------------
    // At 70% a second of song takes 1/0.7 s to play. Note times, the song clock and the loop are
    // song time; hit windows, input age and the latency settings are the player's (real) time.
    static double SongToRealMs( double inSongMs, int inSpeedPercent );
    static double RealToSongMs( double inRealMs, int inSpeedPercent );
    // How far off a hit was, in the player's ms (late positive), from two song times. This is
    // what the hit windows are held against, so they stay the same width at any speed.
    static double RealOffsetMs( double inHitSongMs, double inNoteSongMs, int inSpeedPercent );
    // perfect counts whole, great 3/4, good half, a miss nothing; inEmpty when nothing was judged.
    static double Accuracy( int inPerfect, int inGreat, int inGood, int inMissed, double inEmpty = 100.0 );

    // --- Sections ----------------------------------------------------------------------------
    // The song's loopable stretches, in order and back to back up to inEndMs: the chart's
    // sections (inMarks: start in ms and name, any order) when it names at least two stretches,
    // else chunks of kChunkBars bars from the beat grid, else chunks of kChunkMs. inNoteTimesMs
    // must be sorted. Notes before the first section mark get a "Start" section of their own.
    // The chart's sections are used when at least two of them have notes.
    static std::vector<PracticeSection> BuildSections( const std::vector<std::pair<double, std::string>>& inMarks, const std::vector<PracticeBeat>& inBeats,
        const std::vector<double>& inNoteTimesMs, double inEndMs );
    // A chart's section name made readable: "chorus_1" becomes "Chorus 1"; an empty one "Section 3".
    static std::string SectionTitle( const std::string& inName, int inIndex );
    // How long before inSpanStartMs a pass starts, in song ms at that speed (see kCountInRealMs).
    static double CountInMs( double inSpanStartMs, const std::vector<PracticeBeat>& inBeats, int inSpeedPercent );

    // --- The hand-off from the UI ------------------------------------------------------------
    // The request stays until ClearRequest, so a Retry of the same track practises again; the
    // highway drops it when any other track starts, and never takes it for a gig's song.
    // Whoever leaves practice must clear it, or the next play of that track from the library is
    // practice too (and isn't recorded).
    static void Request( const PracticeRequest& inRequest );
    static void ClearRequest();
    static bool HasRequest();
    // The request, if there is one and it is for inTrackIndex. The first time it is taken it is
    // tied to inTrackKey (the song's key, TrackDatabase::FavoriteKey: the same whichever of its
    // charts plays); asked for again with another key (the library
    // was reloaded and the index is another song's) it is dropped.
    static const PracticeRequest* RequestFor( int inTrackIndex, const std::string& inTrackKey );
    // The pending request whatever track it is for (null with none), for the practice UI.
    static const PracticeRequest* CurrentRequest();
    // Replaces the pending request's settings and keeps its tie to the track (RequestFor); false
    // (and nothing changes) when no request is pending for inRequest.TrackIndex.
    static bool AmendRequest( const PracticeRequest& inRequest );

    // --- The practice UI ---------------------------------------------------------------------
    // A section needs this many judged notes to be called the worst (FocusSection); with none
    // that many, any section with a judged note will do.
    static constexpr int kFocusMinNotes = 8;
    // Where a campaign run that wasn't beaten went wrong: the section holding inFailedAtMs (where
    // the crowd meter emptied; negative: it didn't), else the one with the worst accuracy over
    // inJudged (each chart note's time and grade; ties go to the earlier section).
    static PracticeFocus FocusSection( const std::vector<PracticeSection>& inSections, const std::vector<std::pair<double, Grade>>& inJudged, double inFailedAtMs );
    // The loop after the player picks section inPicked in the practice panel's list, from the
    // loop inFirst..inLast (-1: none). No loop: just that section. Outside the loop: the loop
    // stretches to it. Its first or last section: the loop gives it up (the only one: no loop).
    // Inside: a new loop of that section alone.
    static std::pair<int, int> PickSection( int inFirst, int inLast, int inPicked );

    // --- A session ---------------------------------------------------------------------------
    // inNoteTimesMs: every chart note's time, sorted.
    void Begin( std::vector<PracticeSection> inSections, std::vector<PracticeBeat> inBeats, std::vector<double> inNoteTimesMs, const PracticeRequest& inRequest );
    void End();
    bool IsActive() const { return m_active; }

    int SpeedPercent() const { return m_speedPercent; }
    double Speed() const { return static_cast<double>( m_speedPercent ) / 100.0; }
    bool KeepPitch() const { return m_keepPitch; }
    // Each returns whether anything changed.
    bool SetSpeed( int inPercent );
    bool SetKeepPitch( bool inKeepPitch );
    // The loop: sections inFirst to inLast, both included (swapped if the wrong way round, held
    // to the list). A negative inFirst takes the loop off.
    bool SetLoop( int inFirstSection, int inLastSection );

    const std::vector<PracticeSection>& Sections() const { return m_sections; }
    bool IsLooping() const { return m_active && m_first >= 0; }
    int FirstSection() const { return m_first; }
    int LastSection() const { return m_last; }
    // "Verse 1", "Verse 1 to Chorus 1"; empty with no loop.
    std::string SpanTitle() const;
    // The loop in song ms; with no loop, the whole song (0 to the last section's end).
    double SpanStartMs() const;
    double SpanEndMs() const;
    // Whether a note at inSongMs is part of the pass: inside the loop, or anywhere with no loop.
    bool InSpan( double inSongMs ) const;
    // The loop's notes as a range of the note times given to Begin: [first, second).
    std::pair<size_t, size_t> SpanNotes() const;
    // The first note of the loop (what the countdown counts to); the loop's start if it has none.
    double FirstSpanNoteMs() const;
    // The run-up before the loop at the current speed (song ms), and where a pass starts:
    // SpanStartMs - CountInMs, which is negative for a loop at the very start of the song.
    double CountInMs() const;
    double RestartMs() const;
    // The pass is over: the judge (the song time the player hears) has reached the loop's end and
    // the loop's last note is out of reach (inWindowRealMs: the widest hit window, the player's ms).
    bool ShouldWrap( double inJudgeSongMs, double inWindowRealMs ) const;

    // --- Passes ------------------------------------------------------------------------------
    // Starts counting a pass afresh (also drops one in hand: a speed or loop change mid-pass).
    void BeginPass();
    void Count( Grade inGrade );
    // Closes the pass in hand into the history and returns it.
    PracticePass EndPass();
    const PracticePass& CurrentPass() const { return m_current; }
    const std::vector<PracticePass>& History() const { return m_history; }
    // 1 for the first pass.
    int PassNumber() const { return static_cast<int>( m_history.size() ) + 1; }
    // The request's pass count has been played.
    bool Done() const;
    // Over the passes that judged anything; -1 (null) when there are none.
    double BestAccuracy() const;
    const PracticePass* BestPass() const;
    double LastAccuracy() const;
    // The last pass against the one before it, in points; 0 with fewer than two.
    double LastChange() const;

private:
    bool m_active = false;
    int m_speedPercent = 100;
    bool m_keepPitch = true;
    int m_first = -1;
    int m_last = -1;
    int m_passes = 0;
    std::vector<PracticeSection> m_sections;
    std::vector<PracticeBeat> m_beats;
    std::vector<double> m_noteTimesMs;
    PracticePass m_current;
    std::vector<PracticePass> m_history;
};
