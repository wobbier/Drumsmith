#pragma once
#include "CoreGame/GuitarChart.h"
#include <cstddef>
#include <cstdint>
#include <vector>

// The rules of the guitar part (Docs/Guitar.md): given the frets held and whether the strum bar
// moved, once a frame, it says which notes were hit and missed and keeps the guitarist's score.
// No engine in it: the highway feeds it the controller and draws what it reports.
//
//   - A note is hit by strumming inside its window with its frets held. Frets below the note's
//     lowest may be held too (a finger left down), nothing above or between.
//   - A hammer-on (GuitarNote::Hopo) needs no strum while the note before it was hit: fretting it
//     inside the window plays it.
//   - A strum that plays nothing breaks the streak.
//   - A sustain scores for as long as its frets stay down; letting go early only ends it.
class GuitarJudge
{
public:
    // Either side of the note, in the player's time (ms). The controller is read once a frame,
    // so this is a little wider than the drums' widest.
    static constexpr double kWindowMs = 100.0;
    static constexpr int kNotePoints = 50;          // per fret of the note, times the multiplier
    static constexpr double kSustainPointsPerSecond = 50.0;
    // A hammer-on that was fretted and then strummed anyway: the strum is let go if it comes
    // this soon after (ms).
    static constexpr double kStrumGraceMs = 150.0;

    enum class NoteState : uint8_t { Pending, Hit, Missed, Skipped };

    struct Event
    {
        enum class Kind { Hit, Miss, Overstrum, SustainEnded };
        Kind What = Kind::Hit;
        size_t Note = 0;            // not for Overstrum
        double OffsetMs = 0.0;      // Hit: how late (negative: early), song time
        bool Dropped = false;       // SustainEnded: let go before its end
    };

    // Whether inHeld plays inFrets: the same frets once those below the note's lowest are ignored.
    static bool Plays( uint8_t inHeld, uint8_t inFrets );
    static int Multiplier( int inStreak );

    // A chart to judge (it must outlive the judge's use of it), everything pending, the score at 0.
    void Begin( const GuitarChart* inChart );
    void ResetScore();
    // After the clock moved (a seek, a practice loop, a rewind): notes whose window has closed at
    // inTimeMs are skipped without counting, the rest are pending again.
    void Rearm( double inTimeMs, double inWindowMs );

    // One frame. inTimeMs is the song time the player is hearing; inWindowMs is the window in
    // song time (kWindowMs at full speed). inStrummed: the strum bar moved this frame.
    void Update( double inTimeMs, double inWindowMs, uint8_t inHeld, bool inStrummed, std::vector<Event>& outEvents );

    // What a perfect player would do at inTimeMs, for autoplay: the frets to hold and whether to strum.
    void Autoplay( double inTimeMs, uint8_t& outHeld, bool& outStrum ) const;

    bool HasChart() const { return m_chart != nullptr && !m_chart->Notes.empty(); }
    NoteState StateOf( size_t inNote ) const { return inNote < m_states.size() ? m_states[inNote] : NoteState::Skipped; }
    // The sustain being held, or -1.
    int Sustaining() const { return m_sustaining; }
    int Score() const { return static_cast<int>( m_score ); }
    int Streak() const { return m_streak; }
    int BestStreak() const { return m_bestStreak; }
    int Hits() const { return m_hits; }
    int Misses() const { return m_misses; }
    int Total() const { return m_chart ? static_cast<int>( m_chart->Notes.size() ) : 0; }
    // Notes hit out of notes judged, 0 to 100.
    double Accuracy() const { return m_hits + m_misses > 0 ? 100.0 * m_hits / ( m_hits + m_misses ) : 0.0; }

private:
    void Hit( size_t inNote, double inTimeMs, bool inByFretting, std::vector<Event>& outEvents );
    void Miss( size_t inNote, std::vector<Event>& outEvents );
    void EndSustain( bool inDropped, std::vector<Event>& outEvents );

    const GuitarChart* m_chart = nullptr;
    std::vector<NoteState> m_states;
    // The first note that might still be judged.
    size_t m_cursor = 0;
    double m_score = 0.0;
    int m_streak = 0;
    int m_bestStreak = 0;
    int m_hits = 0;
    int m_misses = 0;
    int m_sustaining = -1;
    double m_lastTimeMs = 0.0;
    uint8_t m_lastHeld = 0;
    // When the frets last changed, and when a hammer-on was last played by fretting alone.
    double m_fretChangeMs = -1e12;
    double m_frettedHitMs = -1e12;
};
