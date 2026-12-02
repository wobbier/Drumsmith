#pragma once
#include <cstddef>
#include <vector>

// The crowd meter: how a campaign song is failed mid-song (Docs/Gameplay-Note-Highway.md → Crowd
// meter). A value from 0 to 1 that hits raise and misses lower; at 0 the song is failed. It knows
// nothing of the engine, the highway or the UI: it is given the chart's note times once and each
// note's judgement as it is made, and is the same on every machine and at every frame rate.
//
// What moves it is seconds of music, not notes. The chart is cut into moments: notes within
// kChordMs of a moment's first note are one moment (a chord, a flam). A moment stands for the music
// since the moment before it, at most kMaxSpanMs, and its notes share that span equally. So:
//   - a fast fill and a slow groove drain at the same rate for the same share of notes missed
//     (misses spread evenly: the note that ends a gap carries the gap, so always missing that
//     one costs more than its share, and always missing a note of a run costs less);
//   - a missed chord or a missed double-kick run costs the time it lasted, not a miss per note;
//   - a rest costs nothing, since no moment stands for more than kMaxSpanMs of it. The song's
//     first note, and the first after a rest that long, stand for the whole kMaxSpanMs.
// Per note would make dense charts drain several times faster than sparse ones, and per beat needs
// a tempo map many charts don't have.
//
// A moment is settled once all its notes are judged (or skipped), and moments settle in chart
// order, whatever order the judgements arrive in (a hit on a later note often comes before the miss
// of an earlier one is known). A moment's result comes from how many of its notes got each
// judgement, and it is in the grace or out of it by its first note. The value therefore trails the
// song by at most the highway's miss window and a chord's width (kChordMs), as long as every chart
// note is judged exactly once; it waits at a note nobody judges (WaitingAtMs) until SkipTo passes
// it.
//
// Hits beyond the chart (a pad struck with no note in reach) are not the meter's business: the
// highway scores them nothing, and a learner's stray hits shouldn't empty the room.

// One set's tuning (ProgressionStorySet::Meter; "Meter" in Story.json). The four amounts are per
// second of music: a second played all Perfect raises the meter by Perfect, a second with every
// note missed lowers it by Miss.
struct CrowdMeterTuning
{
    double Start = 0.5;         // the value a song starts at
    double Danger = 0.25;       // at or under this the crowd is turning (InDanger)
    double Perfect = 0.09;
    double Great = 0.072;
    double Good = 0.054;
    double Miss = 0.07;
    // From the song's first note: misses cost nothing this long (hits still count).
    double GraceSeconds = 9.0;

    // Brings every field into its range; one that isn't finite goes back to its default.
    void Clamp();
    // Seconds of music with every note missed that empty a full meter (infinite when Miss is 0).
    double DrainSeconds( bool inRelaxed = false ) const;
    // The share of notes to hit (as Greats, the rest missed) for the meter to hold level: under
    // it the meter sinks, over it it climbs. 0 when Miss is 0.
    double BreakEven( bool inRelaxed = false ) const;
};

// What kind of run a song is being given, as far as the meter goes (CrowdMeter::RunsIn).
struct CrowdMeterRun
{
    bool StorySong = false;         // a gig session is playing a story set's song
    bool NoStakes = false;          // song practice: nothing counts
    bool Lesson = false;            // a practice lesson's chart
    bool Calibration = false;       // the delay calibration's chart
    bool NoFail = false;            // the debug panel's no-fail has been on this run
    bool SkippedAhead = false;      // the player seeked forward: the run isn't recorded
};

class CrowdMeter
{
public:
    enum class Judgement { Perfect, Great, Good, Miss };

    // THE RULE for where the meter runs, in one place: a story set's song, in a run that will be
    // recorded. Free play, side gigs, lessons, song practice, the calibration, no-fail, a
    // skipped-ahead run and autoplay that isn't recorded never have one.
    static bool RunsIn( const CrowdMeterRun& inRun );
    // The HUD's danger state, with hysteresis: on at or under the tuning's Danger (InDanger), and
    // off again only kDangerRelease above it, so it doesn't flicker on every note around the mark.
    // inWasShown is what the last call returned. Never on once failed.
    static constexpr double kDangerRelease = 0.06;
    bool ShowsDanger( bool inWasShown ) const;
    // Whether the grace still covers a note at inTimeMs (misses there cost nothing); true before
    // the first note too. False for an empty chart and once failed.
    bool InGrace( double inTimeMs ) const { return !m_failed && !m_moments.empty() && inTimeMs < m_graceEndMs; }

    // Notes this close to a moment's first note belong to it.
    static constexpr double kChordMs = 20.0;
    // The most music one moment stands for: a note after a rest counts as this much, no more.
    static constexpr double kMaxSpanMs = 1000.0;
    // Relaxed (GameSettings::CrowdMeterMode): a miss costs this share of the tuning's Miss.
    static constexpr double kRelaxedDrain = 0.5;
    // A judgement finds its note by time, this close: the nearest note not judged yet.
    static constexpr double kMatchMs = 1.0;

    // Starts a song: the chart's note times in ms (any order; one entry per note that will be
    // judged, so a chord is several equal times) and the set's tuning. Everything from the song
    // before is forgotten: the value is the tuning's Start again and the grace runs from this
    // chart's first note.
    void Begin( const CrowdMeterTuning& inTuning, const std::vector<double>& inNoteTimesMs, bool inRelaxed = false );
    // A note of the chart was judged: its chart time (the one Begin was given) and how it went.
    // Call it once per chart note. False when it is refused: no note at that time still to be
    // judged (none there, or judged or skipped already, as every note is after a seek back), or
    // the song already failed (so every call after a fail is false). True means it was counted,
    // not that the value moved: read Value().
    bool Judge( double inNoteTimeMs, Judgement inJudgement );
    // The notes before inTimeMs (not at it) that were never judged won't be: a seek past them,
    // or the end of a song that leaves notes unjudged. They count for nothing, what was judged
    // still counts (a chord half judged counts its judged half), and the value catches up.
    // inTimeMs is the earliest chart time a judgement can still come for: after a seek, the time
    // of the earliest note the highway still holds open (the judge time less the miss window).
    // Too late a time only gets a judgement refused; too early leaves the meter waiting on a note
    // until the next skip. Never the song time every frame: a note skipped is refused when its
    // miss arrives, so nothing would ever drain the meter.
    void SkipTo( double inTimeMs );
    // The chart time (its first note's) of the earliest moment still waiting for a judgement; -1
    // when none is (every note judged or skipped, or the song failed). Further behind the judge
    // time than the miss window and kChordMs together means a note was never judged.
    double WaitingAtMs() const;
    // The debug tools' fail on demand: the meter empties now, at chart time inTimeMs, as if the
    // moment there had drained it. False (nothing changes) for an empty chart or a song already
    // failed.
    bool Empty( double inTimeMs );

    // 0 to 1; 0 once failed.
    double Value() const { return m_value; }
    bool Failed() const { return m_failed; }
    // The chart time of the moment that emptied it; -1 until then.
    double FailedAtMs() const { return m_failedAtMs; }
    // At or under the tuning's Danger, and not failed. The bare comparison: it can flip on
    // every note around the mark.
    bool InDanger() const { return !m_failed && m_value <= m_tuning.Danger; }
    // The lowest the value has been this song: Start, until it first goes under that.
    double Lowest() const { return m_lowest; }
    // Misses in moments that start before this chart time cost nothing. 0 for an empty chart.
    double GraceEndMs() const { return m_graceEndMs; }
    bool Relaxed() const { return m_relaxed; }
    const CrowdMeterTuning& Tuning() const { return m_tuning; }

private:
    enum class NoteState : unsigned char { Open, Judged, Skipped };

    struct Moment
    {
        double TimeMs = 0.0;        // its first note
        double Seconds = 0.0;       // the music it stands for
        size_t First = 0;           // its first note in m_times
        int Notes = 0;
        int Judged = 0;
        int Skipped = 0;
        int Counts[4] = { 0, 0, 0, 0 };     // by Judgement
    };

    void Settle();
    void Apply( const Moment& inMoment );

    CrowdMeterTuning m_tuning;
    std::vector<double> m_times;        // every note, in time order
    std::vector<NoteState> m_notes;     // beside m_times
    std::vector<Moment> m_moments;
    size_t m_next = 0;          // the first moment not settled
    double m_value = 0.5;
    double m_lowest = 0.5;
    double m_graceEndMs = 0.0;
    double m_failedAtMs = -1.0;
    bool m_relaxed = false;
    bool m_failed = false;
};
