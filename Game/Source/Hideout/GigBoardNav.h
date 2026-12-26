#pragma once
#include <vector>

// The gig board's lists for four pads (Docs/Hideout-and-Progression.md → The hideout's panels from
// the kit): the sets, a set opened to its songs, and a song's PLAY / PRACTISE. Plain state, no UI,
// so the tests can hold it to the navigation rule: Accept drills in, Back goes up one level, and
// coming back lands on the row that was left. Hideout::FillGigs puts it on the page.
class GigBoardNav
{
public:
    // What a board row is, as far as landing on it goes.
    enum class RowKind { Audition, StorySet, SideGig };
    struct Row
    {
        RowKind Kind = RowKind::StorySet;
        bool Booked = false;    // a story set booked, or a side gig open
        bool Done = false;      // a story set passed, or a side gig played
        bool Complete = true;   // every song of the set is in the library
    };
    // The row the board lands on when it opens: a pending audition, else the first booked story
    // set not passed whose songs are all there, else the first booked one not passed, else the
    // first open side gig not played, else the first row. -1 for an empty board.
    static int NextUp( const std::vector<Row>& inRows );

    // What Accept on a song does.
    enum class SongAction
    {
        None,       // nothing can be done with it (locked, no chart)
        Play,       // it can only be played: it starts
        Choose,     // it can be practised (and maybe played): PLAY / PRACTISE as rows
    };
    static SongAction OnSong( bool inCanPlay, bool inCanPractise );

    // The lists: 0 the board's rows, 1 a set's songs, 2 a song's PLAY / PRACTISE.
    int Level() const { return m_song >= 0 ? 2 : m_set >= 0 ? 1 : 0; }
    // The open set (a board row) and the song whose choice is up; -1 none.
    int OpenSet() const { return m_set; }
    int OpenSong() const { return m_song; }
    // Where each list lands when it comes up: the board's row, the open set's song.
    int RowAt() const { return m_rowAt; }
    int SongAt() const { return m_songAt; }

    // The panel opened: the board's rows, landing on inRow (NextUp).
    void Reset( int inRow );
    // A set opened to its songs, landing on inSong (its next song). Opening the set already open
    // closes it again (a second click on its heading).
    void OpenSetAt( int inRow, int inSong );
    // Moving down the running order also moves the radio preview.
    void FocusSong( int inSong );
    // A song's choice up.
    void ChooseSong( int inSong );
    // Back: the choice to its song, the set to its row. False at the board's rows (the panel
    // closes then).
    bool Back();

private:
    int m_set = -1;
    int m_song = -1;
    int m_rowAt = 0;
    int m_songAt = 0;
};
