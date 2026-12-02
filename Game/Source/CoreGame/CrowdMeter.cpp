#include "CoreGame/CrowdMeter.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    // Under this the meter is empty: a rounding error's worth of crowd is nobody.
    constexpr double kEmpty = 1e-9;


    // inValue within [inMin, inMax]; inDefault when it isn't a number at all.
    double Bounded( double inValue, double inMin, double inMax, double inDefault )
    {
        return std::isfinite( inValue ) ? std::clamp( inValue, inMin, inMax ) : inDefault;
    }
}


void CrowdMeterTuning::Clamp()
{
    const CrowdMeterTuning defaults;
    // A song that starts empty has failed before its first note.
    Start = Bounded( Start, 0.05, 1.0, defaults.Start );
    Danger = Bounded( Danger, 0.0, 1.0, defaults.Danger );
    Perfect = Bounded( Perfect, 0.0, 1.0, defaults.Perfect );
    Great = Bounded( Great, 0.0, 1.0, defaults.Great );
    Good = Bounded( Good, 0.0, 1.0, defaults.Good );
    Miss = Bounded( Miss, 0.0, 1.0, defaults.Miss );
    GraceSeconds = Bounded( GraceSeconds, 0.0, 600.0, defaults.GraceSeconds );
}


double CrowdMeterTuning::DrainSeconds( bool inRelaxed ) const
{
    const double miss = Miss * ( inRelaxed ? CrowdMeter::kRelaxedDrain : 1.0 );
    return miss > 0.0 ? 1.0 / miss : std::numeric_limits<double>::infinity();
}


double CrowdMeterTuning::BreakEven( bool inRelaxed ) const
{
    const double miss = Miss * ( inRelaxed ? CrowdMeter::kRelaxedDrain : 1.0 );
    return miss > 0.0 ? miss / ( Great + miss ) : 0.0;
}


bool CrowdMeter::RunsIn( const CrowdMeterRun& inRun )
{
    if( !inRun.StorySong || inRun.NoStakes || inRun.Lesson || inRun.Calibration )
    {
        return false;
    }
    // The runs RecordResult leaves out: nothing they do can beat the song, so nothing fails it.
    if( inRun.NoFail || inRun.SkippedAhead )
    {
        return false;
    }
    return true;
}


bool CrowdMeter::ShowsDanger( bool inWasShown ) const
{
    if( m_failed )
    {
        return false;
    }
    return m_value <= m_tuning.Danger || ( inWasShown && m_value < m_tuning.Danger + kDangerRelease );
}


void CrowdMeter::Begin( const CrowdMeterTuning& inTuning, const std::vector<double>& inNoteTimesMs, bool inRelaxed )
{
    m_tuning = inTuning;
    m_tuning.Clamp();
    m_relaxed = inRelaxed;
    m_value = m_tuning.Start;
    m_lowest = m_value;
    m_failed = false;
    m_failedAtMs = -1.0;
    m_next = 0;
    m_moments.clear();
    m_times.clear();

    m_times.reserve( inNoteTimesMs.size() );
    for( double time : inNoteTimesMs )
    {
        if( std::isfinite( time ) )
        {
            m_times.push_back( time );
        }
    }
    std::sort( m_times.begin(), m_times.end() );
    m_notes.assign( m_times.size(), NoteState::Open );
    for( size_t i = 0; i < m_times.size(); ++i )
    {
        const double time = m_times[i];
        if( !m_moments.empty() && time - m_moments.back().TimeMs <= kChordMs )
        {
            ++m_moments.back().Notes;
            continue;
        }
        Moment moment;
        moment.TimeMs = time;
        moment.First = i;
        // The music since the moment before; the first note, and one after a rest, the most a
        // moment can stand for.
        moment.Seconds = ( m_moments.empty() ? kMaxSpanMs : std::min( kMaxSpanMs, time - m_moments.back().TimeMs ) ) / 1000.0;
        moment.Notes = 1;
        m_moments.push_back( moment );
    }
    m_graceEndMs = m_moments.empty() ? 0.0 : m_moments.front().TimeMs + m_tuning.GraceSeconds * 1000.0;
}


bool CrowdMeter::Judge( double inNoteTimeMs, Judgement inJudgement )
{
    const int kind = static_cast<int>( inJudgement );
    if( m_failed || m_moments.empty() || !std::isfinite( inNoteTimeMs ) || kind < 0 || kind > static_cast<int>( Judgement::Miss ) )
    {
        return false;
    }
    // The nearest note in reach that is still open. The caller gives the chart's own times, so
    // that is the note itself, or another of its chord.
    const size_t from = static_cast<size_t>( std::lower_bound( m_times.begin(), m_times.end(), inNoteTimeMs - kMatchMs ) - m_times.begin() );
    size_t note = m_times.size();
    for( size_t i = from; i < m_times.size() && m_times[i] <= inNoteTimeMs + kMatchMs; ++i )
    {
        if( m_notes[i] == NoteState::Open && ( note == m_times.size() || std::fabs( m_times[i] - inNoteTimeMs ) < std::fabs( m_times[note] - inNoteTimeMs ) ) )
        {
            note = i;
        }
    }
    if( note == m_times.size() )
    {
        return false;
    }
    // Its moment: the last one that starts at or before it.
    const auto after = std::upper_bound( m_moments.begin(), m_moments.end(), note,
        []( size_t inNote, const Moment& inMoment ) { return inNote < inMoment.First; } );
    const size_t index = static_cast<size_t>( after - m_moments.begin() ) - 1;
    if( index < m_next )
    {
        return false;
    }
    Moment& moment = m_moments[index];
    m_notes[note] = NoteState::Judged;
    ++moment.Judged;
    ++moment.Counts[kind];
    Settle();
    return true;
}


void CrowdMeter::SkipTo( double inTimeMs )
{
    while( m_next < m_moments.size() && m_moments[m_next].TimeMs < inTimeMs )
    {
        Moment& moment = m_moments[m_next];
        for( size_t i = moment.First; i < moment.First + static_cast<size_t>( moment.Notes ) && m_times[i] < inTimeMs; ++i )
        {
            if( m_notes[i] == NoteState::Open )
            {
                m_notes[i] = NoteState::Skipped;
                ++moment.Skipped;
            }
        }
        if( moment.Judged + moment.Skipped < moment.Notes )
        {
            // The time falls inside it, and its later notes can still be judged.
            break;
        }
        if( !m_failed )
        {
            // What was judged of it still counts; the rest of its notes are nobody's.
            Apply( moment );
        }
        ++m_next;
    }
    Settle();
}


double CrowdMeter::WaitingAtMs() const
{
    return !m_failed && m_next < m_moments.size() ? m_moments[m_next].TimeMs : -1.0;
}


bool CrowdMeter::Empty( double inTimeMs )
{
    if( m_failed || m_moments.empty() || !std::isfinite( inTimeMs ) )
    {
        return false;
    }
    m_value = 0.0;
    m_lowest = 0.0;
    m_failed = true;
    m_failedAtMs = inTimeMs;
    return true;
}


void CrowdMeter::Settle()
{
    while( !m_failed && m_next < m_moments.size() && m_moments[m_next].Judged + m_moments[m_next].Skipped >= m_moments[m_next].Notes )
    {
        Apply( m_moments[m_next] );
        ++m_next;
    }
}


void CrowdMeter::Apply( const Moment& inMoment )
{
    // From the counts, not a running sum, so the order the notes of a chord were judged in can't
    // change the result by a rounding error.
    const double miss = inMoment.TimeMs < m_graceEndMs ? 0.0 : m_tuning.Miss * ( m_relaxed ? kRelaxedDrain : 1.0 );
    const double perSecond = m_tuning.Perfect * inMoment.Counts[static_cast<int>( Judgement::Perfect )]
        + m_tuning.Great * inMoment.Counts[static_cast<int>( Judgement::Great )]
        + m_tuning.Good * inMoment.Counts[static_cast<int>( Judgement::Good )]
        - miss * inMoment.Counts[static_cast<int>( Judgement::Miss )];
    m_value = std::min( 1.0, m_value + perSecond * inMoment.Seconds / inMoment.Notes );
    if( m_value <= kEmpty )
    {
        m_value = 0.0;
        m_failed = true;
        m_failedAtMs = inMoment.TimeMs;
    }
    m_lowest = std::min( m_lowest, m_value );
}
