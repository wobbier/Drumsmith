#include "CoreGame/GuitarJudge.h"
#include <algorithm>
#include <cmath>

namespace
{
    int FretCount( uint8_t inFrets )
    {
        int count = 0;
        for( ; inFrets; inFrets &= static_cast<uint8_t>( inFrets - 1 ) )
        {
            ++count;
        }
        return count;
    }
}


bool GuitarJudge::Plays( uint8_t inHeld, uint8_t inFrets )
{
    if( inFrets == 0 )
    {
        return false;
    }
    const uint8_t lowest = static_cast<uint8_t>( inFrets & ( ~inFrets + 1 ) );
    const uint8_t below = static_cast<uint8_t>( lowest - 1 );
    return static_cast<uint8_t>( inHeld & ~below ) == inFrets;
}


int GuitarJudge::Multiplier( int inStreak )
{
    return std::min( 4, 1 + inStreak / 10 );
}


void GuitarJudge::Begin( const GuitarChart* inChart )
{
    m_chart = inChart;
    m_states.assign( inChart ? inChart->Notes.size() : 0, NoteState::Pending );
    m_cursor = 0;
    m_sustaining = -1;
    m_lastTimeMs = 0.0;
    m_lastHeld = 0;
    m_fretChangeMs = -1e12;
    m_frettedHitMs = -1e12;
    ResetScore();
}


void GuitarJudge::ResetScore()
{
    m_score = 0.0;
    m_streak = m_bestStreak = m_hits = m_misses = 0;
}


void GuitarJudge::Rearm( double inTimeMs, double inWindowMs )
{
    m_sustaining = -1;
    m_cursor = m_states.size();
    for( size_t i = 0; i < m_states.size(); ++i )
    {
        const bool passed = m_chart->Notes[i].TimeMs + inWindowMs < inTimeMs;
        m_states[i] = passed ? NoteState::Skipped : NoteState::Pending;
        if( !passed )
        {
            m_cursor = std::min( m_cursor, i );
        }
    }
    m_lastTimeMs = inTimeMs;
    m_fretChangeMs = -1e12;
    m_frettedHitMs = -1e12;
}


void GuitarJudge::Hit( size_t inNote, double inTimeMs, bool inByFretting, std::vector<Event>& outEvents )
{
    const GuitarNote& note = m_chart->Notes[inNote];
    // The sustain before it ends where the next note is played.
    if( m_sustaining >= 0 )
    {
        EndSustain( false, outEvents );
    }
    m_states[inNote] = NoteState::Hit;
    m_score += static_cast<double>( kNotePoints * FretCount( note.Frets ) * Multiplier( m_streak ) );
    ++m_streak;
    m_bestStreak = std::max( m_bestStreak, m_streak );
    ++m_hits;
    if( note.SustainMs > 0.0 )
    {
        m_sustaining = static_cast<int>( inNote );
    }
    if( inByFretting )
    {
        m_frettedHitMs = inTimeMs;
    }
    Event event;
    event.What = Event::Kind::Hit;
    event.Note = inNote;
    event.OffsetMs = inTimeMs - note.TimeMs;
    outEvents.push_back( event );
}


void GuitarJudge::Miss( size_t inNote, std::vector<Event>& outEvents )
{
    m_states[inNote] = NoteState::Missed;
    m_streak = 0;
    ++m_misses;
    Event event;
    event.What = Event::Kind::Miss;
    event.Note = inNote;
    outEvents.push_back( event );
}


void GuitarJudge::EndSustain( bool inDropped, std::vector<Event>& outEvents )
{
    Event event;
    event.What = Event::Kind::SustainEnded;
    event.Note = static_cast<size_t>( m_sustaining );
    event.Dropped = inDropped;
    outEvents.push_back( event );
    m_sustaining = -1;
}


void GuitarJudge::Update( double inTimeMs, double inWindowMs, uint8_t inHeld, bool inStrummed, std::vector<Event>& outEvents )
{
    if( !HasChart() )
    {
        return;
    }
    const std::vector<GuitarNote>& notes = m_chart->Notes;
    if( inHeld != m_lastHeld )
    {
        m_fretChangeMs = inTimeMs;
    }
    while( m_cursor < notes.size() && m_states[m_cursor] != NoteState::Pending )
    {
        ++m_cursor;
    }

    // The sustain in hand: it scores while its frets are down, up to its end.
    if( m_sustaining >= 0 )
    {
        const GuitarNote& held = notes[static_cast<size_t>( m_sustaining )];
        const double end = held.TimeMs + held.SustainMs;
        const double from = std::max( m_lastTimeMs, held.TimeMs );
        const double to = std::min( inTimeMs, end );
        const bool down = Plays( inHeld, held.Frets );
        if( down && to > from )
        {
            m_score += ( to - from ) / 1000.0 * kSustainPointsPerSecond * Multiplier( m_streak );
        }
        if( !down || inTimeMs >= end )
        {
            EndSustain( !down && inTimeMs < end, outEvents );
        }
    }

    bool played = false;
    if( inStrummed )
    {
        // The first note in its window that these frets play; the ones skipped over are missed.
        for( size_t i = m_cursor; i < notes.size() && notes[i].TimeMs - inWindowMs <= inTimeMs; ++i )
        {
            if( m_states[i] != NoteState::Pending || !Plays( inHeld, notes[i].Frets ) )
            {
                continue;
            }
            for( size_t skipped = m_cursor; skipped < i; ++skipped )
            {
                if( m_states[skipped] == NoteState::Pending )
                {
                    Miss( skipped, outEvents );
                }
            }
            Hit( i, inTimeMs, false, outEvents );
            played = true;
            break;
        }
        // A strum that played nothing breaks the streak, unless it only followed a hammer-on the
        // fretting hand had already played.
        if( !played )
        {
            if( inTimeMs - m_frettedHitMs <= kStrumGraceMs )
            {
                m_frettedHitMs = -1e12;
            }
            else
            {
                m_streak = 0;
                Event event;
                event.What = Event::Kind::Overstrum;
                outEvents.push_back( event );
            }
        }
    }
    else if( m_cursor < notes.size() )
    {
        // A hammer-on: the note before it was hit, and the frets changed to it inside its window.
        const GuitarNote& next = notes[m_cursor];
        const bool chained = m_cursor > 0 && m_states[m_cursor - 1] == NoteState::Hit;
        if( next.Hopo && chained && std::fabs( inTimeMs - next.TimeMs ) <= inWindowMs && Plays( inHeld, next.Frets ) && m_fretChangeMs >= next.TimeMs - inWindowMs )
        {
            Hit( m_cursor, inTimeMs, true, outEvents );
        }
    }

    // Whatever the window has closed on is missed.
    for( size_t i = m_cursor; i < notes.size() && notes[i].TimeMs + inWindowMs < inTimeMs; ++i )
    {
        if( m_states[i] == NoteState::Pending )
        {
            Miss( i, outEvents );
        }
    }
    m_lastTimeMs = inTimeMs;
    m_lastHeld = inHeld;
}


void GuitarJudge::Autoplay( double inTimeMs, uint8_t& outHeld, bool& outStrum ) const
{
    outHeld = m_lastHeld;
    outStrum = false;
    if( !HasChart() )
    {
        return;
    }
    const std::vector<GuitarNote>& notes = m_chart->Notes;
    size_t next = m_cursor;
    while( next < notes.size() && m_states[next] != NoteState::Pending )
    {
        ++next;
    }
    if( next < notes.size() && notes[next].TimeMs <= inTimeMs )
    {
        outHeld = notes[next].Frets;
        outStrum = true;
    }
    else if( m_sustaining >= 0 )
    {
        outHeld = notes[static_cast<size_t>( m_sustaining )].Frets;
    }
}
