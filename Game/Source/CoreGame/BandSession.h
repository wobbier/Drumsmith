#pragma once
#include "Singleton.h"
#include "CoreGame/GuitarChart.h"
#include <cstdint>
#include <string>

// Who is playing beside the drummer (Docs/Guitar.md). Today that is one guitarist on a Guitar
// Hero style controller: the song library offers the seat while such a controller is plugged in,
// its Start button takes it, and NoteHighwayCore then plays the song's guitar part on a second
// highway. The seat lasts until it is given up, the controller is unplugged or the game closes.
class BandSession
{
    ME_SINGLETON_DEFINITION( BandSession );
public:
    // Once a frame, before the pages tick (MenuCore): finds the guitar controller, takes the
    // seat when its Start is pressed while the library is listening for it, and gives the seat
    // up when the controller goes away.
    void Update();

    // A guitar controller is plugged in (Input::GetGamepadKind), or --fake-guitar says so.
    bool GuitarConnected() const { return m_slot >= 0 || m_fake; }
    std::string GuitarName() const;

    // The library's "press Start to join" state: only while it is on does Start take the seat.
    // The page says it is still up every frame (KeepListening); a frame without it ends the
    // listening, so leaving the library by any road takes the offer back.
    void SetListening( bool inListening ) { m_listening = m_keptListening = inListening; }
    void KeepListening() { m_keptListening = true; }
    bool IsListening() const { return m_listening; }

    bool HasGuitarist() const { return m_joined; }
    void Leave();

    // The seat's button, on whichever page shows it (the library, the hideout's gig board):
    // 0 nobody, 1 waiting for Start, 2 joined; what the button says; and a click on it (offer the
    // seat, take the offer back, or give the seat up).
    int SeatState() const { return m_joined ? 2 : m_listening ? 1 : 0; }
    const char* SeatLabel() const;
    void ClickSeat();

    GuitarDifficulty Difficulty() const;
    // The next difficulty round (Expert goes back to Easy); saved with the settings.
    void CycleDifficulty();

    // The controller, this frame. Nothing is held and nothing pressed without a real controller.
    uint8_t HeldFrets() const;
    bool Strummed() const;
    bool StartPressed() const;

    // The guitar is playing a song right now (NoteHighwayCore says so each frame it judges):
    // its frets and strum bar must not also walk the menus (MenuCore reads it).
    void SetPlaying( bool inPlaying ) { m_playing = inPlaying; }
    bool IsPlaying() const { return m_joined && m_playing; }

private:
    BandSession();

    int m_slot = -1;
    bool m_fake = false;
    bool m_listening = false;
    bool m_keptListening = false;
    bool m_joined = false;
    bool m_playing = false;
};
