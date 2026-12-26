#pragma once
#include "Singleton.h"
#include "CoreGame/Progression.h"
#include "Venue/VenueRegistry.h"
#include <string>
#include <vector>

class PlayerProfile;

// How a run of a song went, as far as beating it goes (GigSession::SongBeaten).
struct GigSongRun
{
    double Accuracy = 0.0;      // 0 to 100
    bool MeterFailed = false;   // the crowd meter emptied before the song was over
};

// What the results screen says of a campaign song's run (GigSession::Verdict).
enum class GigVerdict
{
    None,       // not a campaign song, or a run that isn't recorded
    Beaten,     // survived the crowd meter and reached the set's pass accuracy
    NotEnough,  // finished the song under the pass accuracy
    Failed      // the crowd meter emptied mid-song
};

// A gig being played (Docs/Hideout-and-Progression.md → Gigs): its setlist, song by song, at the
// gig's venue. Each song's best accuracy this gig counts (Retry replaces it); when the last song
// is done, the set's average decides whether the gig is completed. Leaving mid-set abandons it.
//
// A story set (CoreGame/Progression.h) plays the same way, but song by song: a run that beats
// its song (SongBeaten) is kept in the profile and opens the next song, and the set passes when
// every song is beaten, whatever the average. It starts at the first song not beaten, and the
// player may pick any open song instead (JumpTo). Leaving keeps what was beaten. A OneSitting
// set keeps nothing until it passes: every song has to be beaten in the one run, and a run that
// doesn't beat its song ends the sitting.
//
// A Continuous story set is one show: NoteHighwayCore plays each song's tail into the next song in
// the same scene (Advance), with no results screen until the last. A song that isn't beaten stops
// the show there. A song may have a venue of its own (ProgressionStorySong::Venue), forced while
// it plays.
class GigSession
{
    ME_SINGLETON_DEFINITION( GigSession );

public:
    GigSession() = default;

    // Starts the gig with these songs (TrackDatabase indices) and forces its venue. False when the
    // setlist is empty.
    bool Begin( const ProgressionGig& inGig, const std::vector<int>& inSetlist );
    // Starts a story set from inSetlist (Progression::StorySetlist: one per song, none -1) at the
    // profile's next song (Progression::StoryNextSong), with its beaten songs and best
    // accuracies counted. False when a song is missing. inUnlockAll (Progression::UnlockAll)
    // takes the locks off for this session, as a forced JumpTo does.
    bool BeginStory( const ProgressionStorySet& inSet, const std::vector<int>& inSetlist, const PlayerProfile& inProfile, bool inUnlockAll = false );
    // Loads the gameplay scene with the current song. False when there is none.
    bool LaunchCurrent() const;
    // Story mode's venue state for song inSong of inSet (VenueRegistry::Story): the flags of the
    // songs before it from the start, its own at its cue. A song out of range clears it.
    static void StageStory( const ProgressionStorySet& inSet, int inSong );
    // What StageStory stages: the flags set before inSong of inSet, and its own cue and moments.
    static VenueRegistry::StoryStage MakeStage( const ProgressionStorySet& inSet, int inSong, const PlayerProfile* inProfile = nullptr );
    // Plays from song inSong instead (the gig board's song rows). False when there is no such
    // song, or it is a story song that isn't open (SongOpen). inForce skips that check and takes
    // the locks off for the rest of the session (the debug menu's song buttons, --story-song):
    // every song can then be reached, though beating and passing are judged as ever.
    bool JumpTo( int inSong, bool inForce = false );
    // Whether song inSong can be played now. A gig's songs always can. A story set's: the first,
    // one whose song before is beaten, and one that is beaten itself (in the profile when the
    // session began, or since); only the first of a OneSitting set. Every song with the locks off.
    bool SongOpen( int inSong ) const;
    // Whether there is a next song and the player may go on to it (the results' NEXT SONG): a
    // story set's current song has to be beaten, and a OneSitting run not ended by a failed song.
    bool CanGoOn() const;
    // Moves to the next song and launches it. False when it can't go on (CanGoOn).
    bool LaunchNext();
    // A continuous show's hand-off: moves to the next song and stages it (its venue state and
    // venue) without loading anything; the caller plays it in place. Its track index, or -1 after
    // the last song, outside a continuous show, or when the show has stopped (NextTrack).
    int Advance();
    // Abandons or closes the gig: no venue is forced any more.
    void End();

    bool IsActive() const { return m_active; }
    bool IsStory() const { return m_active && m_story; }
    bool IsOneSitting() const { return m_active && m_oneSitting; }
    bool IsContinuous() const { return m_active && m_continuous; }
    // The campaign finale is watched during the booking. Its library chart plays normally.
    static bool IsCreditsSong( const ProgressionStorySet& inSet, int inSong );
    bool IsCreditsSong() const;
    // The story set being played (its pass mark, its crowd meter tuning); null outside one.
    const ProgressionStorySet* StorySet() const { return IsStory() ? &m_storySet : nullptr; }
    // The story song being played (its cues, venue and highway rule); null outside a story set.
    const ProgressionStorySong* CurrentStorySong() const;
    // The chart a story set pins for the song at library index inTrackIndex
    // (ProgressionStorySong::Version): the current song's, else the next one's (a continuous
    // show opens it during the tail). Empty outside a story set, and for a song with no pin.
    std::string StoryVersion( int inTrackIndex ) const;
    const std::string& GigId() const { return m_gigId; }
    const std::string& GigName() const { return m_gigName; }
    int SongIndex() const { return m_song; }
    int SongCount() const { return static_cast<int>( m_setlist.size() ); }
    int CurrentTrack() const;
    // What a continuous show hands off to: the song after this one (a TrackDatabase index). -1
    // after the last, and when the show has stopped: a run of this song was recorded this
    // session and the song still isn't beaten, or a song that wasn't beaten ended a OneSitting
    // run. So a beaten song played worse hands off all the same, and a stopped show goes on once
    // a recorded run beats the song. A run that isn't recorded (autoplay, the debug panel's
    // no-fail, a skip ahead) changes nothing either way, and nothing stops with the locks off.
    int NextTrack() const;
    // The set's last song, wherever the player stands in it (CanGoOn says whether NEXT applies).
    bool IsLastSong() const { return m_song + 1 >= SongCount(); }

    // THE RULE for beating a campaign song, in one place: the run reached the set's PassAccuracy
    // and the crowd meter didn't fail it (NoteHighwayCore reports that in GigSongRun::MeterFailed).
    static bool SongBeaten( const GigSongRun& inRun, const ProgressionStorySet& inSet );
    // The same against the set being played; false outside a story set.
    bool SongBeaten( const GigSongRun& inRun ) const;
    // The same rule as the results screen words it: Beaten exactly when SongBeaten, Failed when
    // the meter emptied (whatever the accuracy), NotEnough for a finished run under the mark.
    static GigVerdict Verdict( const GigSongRun& inRun, const ProgressionStorySet& inSet );
    // A run's accuracy over the whole chart, 0 to 100: perfect counts whole, great 3/4, good half,
    // and every chart note not hit counts as missed, played or not. What a run the meter cut
    // short reports, so one that died a third of the way in can't post the accuracy of that third.
    static double ChartAccuracy( int inPerfect, int inGreat, int inGood, int inChartNotes );

    // A OneSitting set is played from its first song or not at all, so the pause menu's Restart
    // and the results' Retry start the run again instead of replaying one song (which would let
    // a song be restarted until it goes well). Not with the locks off (a debug session).
    bool RetryStartsOver() const { return IsOneSitting() && !m_locksOff; }
    // Starts the story set being played again, as BeginStory did: at the profile's next song (a
    // OneSitting set's first), with nothing of this session counted. False outside a story set.
    bool StartOver( const PlayerProfile& inProfile );

    // The song just played. Keeps its best accuracy this session, and for a story song whether
    // the run beat it. Returns true when that finished the set: a gig's every song played (the
    // average then decides, Passed), or a story set's last unbeaten song beaten just now.
    bool RecordSong( int inTrackIndex, const GigSongRun& inRun );
    // The same for a run with nothing but its accuracy to report.
    bool RecordSong( int inTrackIndex, double inAccuracy );
    // Call only after uninterrupted credits playback. Completes the set if every playable
    // song qualified, without scoring the credits. True only for the first pass. As with
    // Complete, the caller evaluates rewards and saves the profile.
    bool FinishCredits( PlayerProfile& ioProfile );
    // Whether the last recorded run of the current story song beat it; false before any.
    bool RunBeaten() const { return IsStory() && m_runRecorded && !m_runFailed; }
    // Whether the current story song is beaten: before this session, or by a run in it.
    bool CurrentBeaten() const;
    // A OneSitting run ended by a song that wasn't beaten: nothing of it is kept and it can't
    // pass any more, whatever is played next. The set starts over from the gig board.
    bool SittingOver() const { return m_active && m_sittingFailed; }
    // A story set: writes the current song's best accuracy into the profile (a run that didn't
    // beat it counts too) and marks the song beaten once a run has. A OneSitting set, nothing.
    // Doesn't save the profile.
    void Bank( PlayerProfile& ioProfile ) const;
    // A gig: every song played. A story set: every song beaten (Passed).
    bool SetDone() const;
    // The average of each song's best this session (a story set's start from the profile's).
    double AverageAccuracy() const;
    double PassAccuracy() const { return m_passAccuracy; }
    // A gig passes on its average once every song is played. A story set passes when every song
    // is beaten; a OneSitting one, when every song was beaten in this run.
    bool Passed() const;
    // Marks the gig (or story set) completed in the profile when the set passed. True the first
    // time. A OneSitting set's songs are written with it: each beaten, with its best accuracy.
    bool Complete( PlayerProfile& ioProfile ) const;

private:
    // Forces the current song's venue: its own, else the set's.
    void ApplyVenue() const;

    bool m_active = false;
    bool m_story = false;
    bool m_oneSitting = false;
    bool m_continuous = false;
    std::string m_setVenue;
    // The story set being played (a copy: the session outlives a Progression reload).
    ProgressionStorySet m_storySet;
    std::string m_gigId;
    std::string m_gigName;
    std::vector<int> m_setlist;
    std::vector<double> m_accuracy;   // per song, -1 for not played
    // A story set, per song: beaten in the profile as the session began (never, for a OneSitting
    // set) or by a run since.
    std::vector<bool> m_beaten;
    // The current story song's last recorded run: whether there was one, and whether it failed
    // to beat the song. Cleared on moving to another song.
    bool m_runRecorded = false;
    bool m_runFailed = false;
    bool m_sittingFailed = false;
    // Every song reachable: --unlock-all, or a forced JumpTo.
    bool m_locksOff = false;
    int m_song = 0;
    double m_passAccuracy = 70.0;
};
