#pragma once
#include "Math/Random.h"
#include "JSON.h"
#include <string>

class RmlUiCore;
class TrackData;
struct ProgressionCampaignSong;
struct PracticeRequest;

// Who is starting a song (TrackRadioUtils::LaunchTrack). The library and the radio may not start
// a campaign song the player hasn't beaten (Progression::SongPlayable); a gig and practice may.
enum class TrackLaunch
{
    Library,
    Gig,
    Practice,
};

// The menu radio: plays random installed tracks between menus and drives the "track-radio"
// widget of a page's view model (the markup MainMenu.rml and DLC.rml share, styled by Radio.rcss).
// Model values: radio_available, radio_visible, radio_title, radio_artist, radio_art,
// radio_position, radio_duration, radio_progress (0..1000), radio_locked (1: a campaign song not
// beaten, which the widget's Play doesn't start), radio_lock_text (LockedLine) and radio_paused.
// Events: skip, seek(value), radio_show, radio_pause (pauses or resumes the radio), radio_play
// (loads the gameplay scene with the song on the radio).
class TrackRadioUtils
{
public:
    explicit TrackRadioUtils( std::string inModel );

    // Registers the widget's events on the model; call once the model exists.
    void RegisterEvents( RmlUiCore& inUI );
    // Ticks the radio and refreshes the widget.
    void OnUpdate( float dt );
    // Handles one polled model event; true when it was one of the radio's.
    bool HandleEvent( const std::string& inEvent, const json& inArgs );

    void PlayNextRandomTrack();
    void SkipTrack();
    // Pauses the radio, or resumes it when paused.
    void TogglePause();
    // inPosition is a fraction of the track (0..1).
    void SeekToPosition( float inPosition );
    void PlayLatestTrack();
    // Starts the song the radio is playing in the gameplay scene; false when nothing is on, or
    // it is a song the library can't start (CanLaunch).
    bool PlayRadioTrack();
    // Slides the widget in; it hides itself again after a while, like the old page's hover widget.
    void Show();
    // Keeps the widget in for now, as a page showing the radio's own rows does every frame (the
    // hideout's RADIO panel); unlike Show it doesn't work the lock out again.
    void KeepShown();

    // An img src for a track's album art ("/Assets/DLC/..." so RmlUi resolves it through the VFS
    // instead of relative to the document), or the stock placeholder.
    // inMaxSize > 0: a copy no longer than that on its longest side, decoded in the background
    // (the engine's runtime images; Engine/Docs/UI-RmlUi-and-ImGui.md). A page showing many
    // covers, or changing one often, wants that: 0 decodes the whole file on the main thread.
    static std::string ArtSource( const TrackData& inTrack, int inMaxSize = 0 );
    // Stops the radio and loads the gameplay scene with TrackDatabase track inTrackIndex. The one
    // place a menu starts a song, so it is the last guard: a Library launch of a song CanLaunch
    // refuses does nothing and returns false. Anything but a Practice launch drops a waiting
    // practice request (PracticeSession), so it can't turn this play into practice.
    // inVersion names one chart of a song with several (a version id or a chart kind); empty
    // plays the one the player's chart preference and the song's default pick.
    static bool LaunchTrack( int inTrackIndex, TrackLaunch inHow = TrackLaunch::Library, const std::string& inVersion = {}, bool inStartAtDrums = false );
    // Whether the library or the radio may start the track: Progression::SongPlayable, or it is
    // the song a gig in progress is on.
    static bool CanLaunch( int inTrackIndex );
    // Whether the track may be practised (song practice, PracticeSession): any song the library
    // can start, and the campaign's next song before it is beaten (Progression::CampaignNextUp).
    static bool CanPractise( int inTrackIndex );
    // Starts song practice of inRequest.TrackIndex: the request (with Setup, so the practice
    // panel opens before the first pass), then a Practice launch. False, with nothing changed,
    // when the song can't be practised (CanPractise) or a gig is in progress.
    static bool LaunchPractice( const PracticeRequest& inRequest );
    // What a locked song says, in the library and on the radio: "On the radio. Beat it in the
    // campaign to play it: <set>, song N." Empty for a place that isn't a campaign song.
    static std::string LockedLine( const ProgressionCampaignSong& inPlace );

private:
    void UpdateModel();

    std::string m_model;
    Random64 m_random;
    float m_visibleTimer = 0.f;
    int m_displayedTrackIndex = -1;
    // RmlUi raises "change" on the seek slider whenever its value attribute is set, so the
    // position the widget was last given is remembered and echoes of it aren't seeks.
    double m_pushedProgress = -1.0;
    // After a real seek the widget keeps the dragged position until the audio has moved.
    float m_seekHold = 0.f;
    // The track the lock was last worked out for (index and folder: a removal moves indices), and
    // what it was (radio_locked, radio_lock_text). Show forgets it, so it is fresh on screen.
    int m_lockTrackIndex = -2;
    std::string m_lockTrackPath;
    bool m_locked = false;
    std::string m_lockText;
};
