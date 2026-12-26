#include "Hideout/GigBoardNav.h"


int GigBoardNav::NextUp( const std::vector<Row>& inRows )
{
    if( inRows.empty() )
    {
        return -1;
    }
    const int count = static_cast<int>( inRows.size() );
    for( int i = 0; i < count; ++i )
    {
        if( inRows[i].Kind == RowKind::Audition )
        {
            return i;
        }
    }
    for( int i = 0; i < count; ++i )
    {
        const Row& row = inRows[i];
        if( row.Kind == RowKind::StorySet && row.Booked && !row.Done && row.Complete )
        {
            return i;
        }
    }
    for( int i = 0; i < count; ++i )
    {
        const Row& row = inRows[i];
        if( row.Kind == RowKind::StorySet && row.Booked && !row.Done )
        {
            return i;
        }
    }
    for( int i = 0; i < count; ++i )
    {
        const Row& row = inRows[i];
        if( row.Kind == RowKind::SideGig && row.Booked && !row.Done )
        {
            return i;
        }
    }
    return 0;
}


GigBoardNav::SongAction GigBoardNav::OnSong( bool inCanPlay, bool inCanPractise )
{
    if( inCanPractise )
    {
        return SongAction::Choose;
    }
    return inCanPlay ? SongAction::Play : SongAction::None;
}


void GigBoardNav::Reset( int inRow )
{
    m_set = -1;
    m_song = -1;
    m_rowAt = inRow < 0 ? 0 : inRow;
    m_songAt = 0;
}


void GigBoardNav::OpenSetAt( int inRow, int inSong )
{
    if( inRow < 0 )
    {
        return;
    }
    m_song = -1;
    m_rowAt = inRow;
    if( inRow == m_set )
    {
        m_set = -1;
        return;
    }
    m_set = inRow;
    m_songAt = inSong < 0 ? 0 : inSong;
}


void GigBoardNav::FocusSong( int inSong )
{
    if( Level() == 1 && inSong >= 0 ) m_songAt = inSong;
}


void GigBoardNav::ChooseSong( int inSong )
{
    if( m_set < 0 || inSong < 0 )
    {
        return;
    }
    m_song = inSong;
    m_songAt = inSong;
}


bool GigBoardNav::Back()
{
    if( m_song >= 0 )
    {
        m_songAt = m_song;
        m_song = -1;
        return true;
    }
    if( m_set >= 0 )
    {
        m_rowAt = m_set;
        m_set = -1;
        return true;
    }
    return false;
}
