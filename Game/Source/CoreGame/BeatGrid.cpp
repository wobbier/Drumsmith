#include "CoreGame/BeatGrid.h"
#include "Venue/VenueTiming.h"
#include <algorithm>
#include <cmath>

namespace
{
    float SafeBpm( float inBpm )
    {
        return inBpm > 1.f ? inBpm : 120.f;
    }


    bool IsMeasure( const std::vector<BeatData>& inBeats, long long inBeat )
    {
        if( inBeats.size() >= 2 )
        {
            return inBeat >= 0 && inBeat < static_cast<long long>( inBeats.size() ) && inBeats[static_cast<size_t>( inBeat )].m_measure;
        }
        return ( ( inBeat % 4 ) + 4 ) % 4 == 0;
    }
}


double BeatGrid::DrumStart( const TrackData& inTrack )
{
    if( inTrack.m_noteData.empty() )
    {
        return 0.0;
    }
    const auto first = std::min_element( inTrack.m_noteData.begin(), inTrack.m_noteData.end(),
        []( const NoteData& a, const NoteData& b ) { return a.m_triggerTime < b.m_triggerTime; } );
    const double hit = first->m_triggerTime;
    if( hit < 15.0 || !std::isfinite( hit ) )
    {
        return 0.0;
    }
    // Ignore a downbeat on the hit itself, including rounding in imported beat maps.
    // Keep at least three seconds to read the first notes even at a very fast tempo.
    int measures = 0;
    for( auto it = inTrack.m_beats.rbegin(); it != inTrack.m_beats.rend(); ++it )
    {
        if( it->m_measure && it->m_time < hit - 0.01 && ++measures >= 2 && hit - it->m_time >= 3.0 )
        {
            return std::max( 0.0, static_cast<double>( it->m_time ) );
        }
    }
    // No bar markers. Count back eight beats using the tempo map or the song BPM.
    const double beat = BeatOfTime( inTrack.m_beats, inTrack.m_bpm, hit );
    return std::clamp( TimeOfBeat( inTrack.m_beats, inTrack.m_bpm, beat - 8.0 ), 0.0, hit - 3.0 );
}


double BeatGrid::BeatOfTime( const std::vector<BeatData>& inBeats, float inBpm, double inSeconds )
{
    double beat = 0.0;
    int measureBeat = 0;
    VenueTiming::BeatAt( inBeats, SafeBpm( inBpm ), inSeconds, beat, measureBeat );
    return beat;
}


double BeatGrid::TimeOfBeat( const std::vector<BeatData>& inBeats, float inBpm, double inBeat )
{
    if( inBeats.size() >= 2 )
    {
        const double last = static_cast<double>( inBeats.size() - 2 );
        const size_t index = static_cast<size_t>( std::clamp( std::floor( inBeat ), 0.0, last ) );
        const double span = std::max( 0.01, static_cast<double>( inBeats[index + 1].m_time - inBeats[index].m_time ) );
        return static_cast<double>( inBeats[index].m_time ) + ( inBeat - static_cast<double>( index ) ) * span;
    }
    return inBeat * 60.0 / SafeBpm( inBpm );
}


double BeatGrid::Snap( const std::vector<BeatData>& inBeats, float inBpm, double inSeconds, int inDivision )
{
    const double division = static_cast<double>( std::max( 1, inDivision ) );
    const double beat = std::round( BeatOfTime( inBeats, inBpm, inSeconds ) * division ) / division;
    return std::max( 0.0, TimeOfBeat( inBeats, inBpm, beat ) );
}


void BeatGrid::GridLines( const std::vector<BeatData>& inBeats, float inBpm, double inStart, double inEnd, int inDivision, std::vector<Line>& outLines )
{
    outLines.clear();
    if( inEnd < inStart )
    {
        return;
    }
    const int division = std::max( 1, inDivision );
    const long long first = static_cast<long long>( std::floor( BeatOfTime( inBeats, inBpm, inStart ) * division ) );
    const long long last = static_cast<long long>( std::ceil( BeatOfTime( inBeats, inBpm, inEnd ) * division ) );
    // A sane ceiling: a zoomed-out view asks for fewer divisions, not a million lines.
    if( last - first > 20000 )
    {
        return;
    }
    for( long long step = first; step <= last; ++step )
    {
        const double time = TimeOfBeat( inBeats, inBpm, static_cast<double>( step ) / division );
        if( time < inStart || time > inEnd || time < 0.0 )
        {
            continue;
        }
        Line line;
        line.Time = time;
        if( step % division != 0 )
        {
            line.Level = 2;
        }
        else
        {
            line.Level = IsMeasure( inBeats, step / division ) ? 0 : 1;
        }
        outLines.push_back( line );
    }
}


std::vector<BeatData> BeatGrid::Generate( float inBpm, int inBeatsPerMeasure, double inStart, double inEnd )
{
    std::vector<BeatData> beats;
    const double step = 60.0 / SafeBpm( inBpm );
    const int perMeasure = std::max( 1, inBeatsPerMeasure );
    for( int beat = 0; beat < 20000; ++beat )
    {
        const double time = inStart + step * beat;
        if( time > inEnd )
        {
            break;
        }
        beats.push_back( BeatData{ static_cast<float>( time ), beat % perMeasure == 0 } );
    }
    return beats;
}
