#include "Midi/KitBindGate.h"
#include <algorithm>
#include <cmath>


void KitBindGate::Arm( double inNow )
{
    m_armed = true;
    m_armedAt = inNow;
}


void KitBindGate::Disarm()
{
    m_armed = false;
}


bool KitBindGate::Accepts( double inArrival ) const
{
    return m_armed && inArrival >= m_armedAt + kSettle;
}


bool KitBindGate::TimedOut( double inNow ) const
{
    return m_armed && inNow - m_armedAt >= kTimeout;
}


int KitBindGate::SecondsLeft( double inNow ) const
{
    if( !m_armed )
    {
        return 0;
    }
    return std::max( 0, static_cast<int>( std::ceil( kTimeout - ( inNow - m_armedAt ) - 1e-9 ) ) );
}
