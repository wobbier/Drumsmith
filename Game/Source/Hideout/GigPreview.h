#pragma once
#include "Math/Random.h"
#include <vector>

// The radio list has the same slots as the setlist. -1 is a missing recording
// or a stand-in. A preview never changes the song the gig will start from.
class GigPreview
{
public:
    // Roll once on entering a finished poster, never on a frame or a repeated
    // focus event. Prefer a different recording if the radio is already on one.
    static int PosterSong( const std::vector<int>& inTracks, int inNext, bool inFinished, int inPlaying )
    {
        if( !inFinished )
        {
            return inNext >= 0 && inNext < static_cast<int>( inTracks.size() ) && inTracks[inNext] >= 0 ? inNext : -1;
        }
        std::vector<int> choices;
        int fallback = -1;
        for( int i = 0; i < static_cast<int>( inTracks.size() ); ++i )
        {
            if( inTracks[i] < 0 ) continue;
            if( inTracks[i] == inPlaying ) fallback = i;
            else choices.push_back( i );
        }
        if( choices.empty() ) return fallback;
        static Random64 random;
        return choices[random( 0, choices.size() - 1 )];
    }

    // Match the library's 250 ms dwell. Passing -1 cancels a pending change.
    // Returning a track only once lets the radio pause, finish or skip normally.
    int Update( int inTrack, float inSeconds )
    {
        if( inTrack != m_track )
        {
            m_track = inTrack;
            m_delay = 0.25f;
        }
        if( m_track < 0 || m_delay <= 0.f ) return -1;
        m_delay -= inSeconds;
        return m_delay <= 0.f ? m_track : -1;
    }

private:
    int m_track = -1;
    float m_delay = 0.f;
};
