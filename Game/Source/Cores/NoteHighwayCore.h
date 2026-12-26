#pragma once
#include <ECS/Core.h>
#include <Components/Transform.h>
#include "Events/EventReceiver.h"
#include "CoreGame/TrackList.h"
#include "Components/Audio/AudioSource.h"
#include "CoreGame/AudioPack.h"
#include "Editor/PadBindings.h"
#include "Midi/MidiDevice.h"
#include "Venue/VenueShow.h"
#include "CoreGame/Lyrics.h"
#include "CoreGame/ChartAdvice.h"
#include "CoreGame/PracticeSession.h"
#include "CoreGame/CrowdMeter.h"
#include "CoreGame/CreditsPlayback.h"
#include "Cores/GuitarHighway.h"
#include "Engine/DebugPanels.h"
#include <array>
#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class RmlUiCore;

// Plays a chart: spawns its notes on the highway, runs the song clock, judges keyboard and MIDI
// hits per lane, mutes the drum stems on a miss, and keeps score in the "in_game" view model
// (Docs/Gameplay-Note-Highway.md).
class NoteHighwayCore final
	: public Core<NoteHighwayCore>
{
public:
	// Hit windows, either side of the note (ms). Anything outside the widest is not a hit.
	static constexpr float kPerfectWindowMs = 30.f;
	static constexpr float kGreatWindowMs = 60.f;
	static constexpr float kGoodWindowMs = 90.f;
	// Silence before the song starts so the first notes can scroll in (ms).
	static constexpr double kLeadInMs = 2000.0;
	// The countdown shows the last this-many ms before the first note (ms).
	static constexpr double kCountdownMs = 3000.0;
	// Resuming from a pause pulls the song back this far and fades it in over kResumeFadeSeconds,
	// so the player gets a run-up instead of the next note at once.
	static constexpr double kResumeRewindMs = 2000.0;
	static constexpr float kResumeFadeSeconds = 1.5f;
	// A continuous show (GigSession::IsContinuous): the next song's first note gets at least this
	// long on the highway after the hand-off.
	static constexpr double kShowReadMs = 2500.0;
	// A song's tail plays out after its last note, up to this long; then it fades and hands off.
	static constexpr double kShowMaxTailMs = 30000.0;
	static constexpr float kShowTailFadeSeconds = 1.5f;
	// The highway is only up while there are drums to play (UpdateHighwayRests): it fades in before
	// the first note, out kRestLeaveMs after the last, and out through a rest longer than
	// kRestMinMs (ms, last note to next). It is fully back kRestReturnMs before the next note (a
	// note crossing the whole highway).
	static constexpr double kRestMinMs = 9000.0;
	static constexpr double kRestReturnMs = 4500.0;
	static constexpr double kRestLeaveMs = 1000.0;
	static constexpr float kRestFadeSeconds = 1.5f;
	// A campaign song the crowd meter has failed (SongState::Failed): the music winds down over
	// this long, sagging to kFailEndSpeed like a tape stopping and fading out from kFailFadeAfterSeconds
	// in, and then the results come up.
	static constexpr float kFailWindDownSeconds = 1.8f;
	static constexpr float kFailFadeAfterSeconds = 0.5f;
	static constexpr float kFailEndSpeed = 0.25f;

	NoteHighwayCore();
	~NoteHighwayCore();

	virtual void Init() final;

	virtual void OnEntityAdded( Entity& NewEntity ) final;
	virtual void OnEntityRemoved( Entity& InEntity ) final;

	void OnAddedToWorld() override;
	void OnRemovedFromWorld() override;
	void OnStart() override;
	void OnStop() override;

	virtual void Update( const UpdateContext& context ) final;

	// inContinue: a continuous show's next song (GigSession::IsContinuous), played in place of the
	// one whose tail just ended: no countdown or title card, only the silence the first note
	// needs to be read (kShowReadMs), and the score, streak and hit counts carry on.
	void SetupTrack( TrackData& inTrackData, int inTrackIndex, bool inContinue = false );
	// Drops the notes a story song's set leaves out (ProgressionStorySong::NotesUntil).
	void CutStoryNotes( TrackData& ioTrackData );
	// The chart a library song plays (Docs/Songs-and-DLC.md → Chart versions): inRequested (a
	// version id or a chart kind) when given, else the one a story set pins for it, else the
	// player's chart preference and the song's default (TrackDatabase::PlayVersion).
	TrackData& PlayChart( int inTrackIndex, const std::string& inRequested = {} ) const;
	bool CanRetryAtDrums() const;
	// The id of the chart being played (TrackData::VersionId); empty with no library song up.
	// Retry asks for it again, so the same chart plays.
	const std::string& TrackVersion() const { return m_trackVersion; }
	void ShutdownTrack();

	void Pause();
	void Resume();

	// The Track Editor's preview (Docs/Songs-and-DLC.md): the highway and venue of a chart the
	// editor owns, shown at the time the editor gives. No audio, no judging and no input: the
	// editor has the stems, the clock and the MIDI queue. inTrackData must outlive the preview.
	enum PreviewPart : int { PreviewNotes = 1, PreviewBeats = 2, PreviewVenue = 4 };
	void BeginPreview( TrackData& inTrackData );
	void EndPreview();
	bool IsPreviewing() const { return m_songState == SongState::Preview; }
	// Whether the scene's highway has been found (the core has started in a gameplay scene).
	bool CanPreview() const { return static_cast<bool>( TrackMover ); }
	void SetPreviewTime( double inTimeMs );
	// Rebuilds what the editor changed (PreviewPart flags) from the chart as it now stands.
	void RefreshPreview( int inParts );
	void SetPreviewPresentation( VenueShow::Presentation inPresentation ) { m_venueShow.SetPresentation( inPresentation ); }

	// Song practice (Docs/Gameplay-Note-Highway.md, Song practice): a library song slowed down,
	// looping sections, started by a PracticeSession::Request for the track before it launches
	// (or --practice-speed / --practice-sections with --play-track).
	//
	// The run has no stakes: nothing it does is recorded, banked or counted toward a gig, and
	// nothing can fail it. Whatever keeps score beyond the HUD (RecordResult, a show's hand-off,
	// a crowd meter) asks this one question first.
	//
	// It is true for song practice and nothing else. A lesson (TrackData::m_practice) does
	// record; the calibration, no-fail, autoplay and a skipped-ahead run are plays that go
	// unrecorded for their own reasons, each checked where it matters (RecordResult).
	bool HasNoStakes() const { return m_songPractice.IsActive(); }
	// The session: its sections, the loop, the speed, the pass in hand and the passes so far.
	const PracticeSession& SongPractice() const { return m_songPractice; }
	// Changes to a practice run in hand (no effect outside one); each also updates the pending
	// request, so a Retry keeps them. A new speed or loop drops the pass in hand and starts
	// another from the count-in; with no loop the song just carries on at the new speed.
	void SetPracticeSpeed( int inSpeedPercent );
	// Sections inFirst to inLast of SongPractice().Sections(), both included; -1 takes the loop
	// off (the song plays on from where it is, once).
	void SetPracticeLoop( int inFirstSection, int inLastSection );
	void SetPracticeKeepPitch( bool inKeepPitch );
	// The practice panel's changes all at once (InGameMenuController, on resume): one new pass at
	// most, from the count-in, where setting them one by one would start one per setter.
	// inRestartPass starts the loop over even when nothing changed (RESTART LOOP).
	void ApplyPracticeSettings( int inSpeedPercent, int inFirstSection, int inLastSection, bool inKeepPitch, bool inRestartPass );
	// After a campaign song's run that wasn't beaten (the results offer PRACTISE IT): the section
	// to preselect, where the crowd meter emptied, else the worst (PracticeSession::FocusSection),
	// as an index into the song's practice sections; -1 for none. The results' practise_focus
	// line says it.
	const PracticeFocus& PracticeFocusOfRun() const { return m_practiceFocus; }
	// The practice sections the song would have (as BeginPractice builds them), for a run that
	// isn't practice.
	std::vector<PracticeSection> SongSections() const;

	// The crowd meter (Docs/Gameplay-Note-Highway.md, Crowd meter): whether this run has one.
	// THE question for everything the meter does (feeding it, the HUD's widget, failing the
	// song): true exactly for a story set's song in a run that will be recorded
	// (CrowdMeter::RunsIn). Free play, a side gig, a lesson, song practice, the calibration,
	// no-fail, a skipped-ahead run and autoplay that isn't recorded have none.
	bool HasCrowdMeter() const;
	const CrowdMeter& Crowd() const { return m_crowd; }
	// The meter emptied this run: the wind-down (SongState::Failed), and the results after it.
	bool HasFailed() const { return m_meterFailed; }

	std::map<std::string, EntityHandle> m_lanes;
	EntityHandle TrackMover;
	TrackData* m_trackData = nullptr;

private:
#if USING( ME_EDITOR )
	virtual void OnEditorInspect() final;
#endif

	enum class Judgement { None, Perfect, Great, Good, Miss };
	using KickFoot = KickFeet::Foot;

	// A piece drawn on a gem to show its technique (the rim strip, the open hi-hat's hole, the
	// bell dot), placed relative to the gem in its lane.
	struct Decoration
	{
		EntityHandle Piece;
		Vector3 Offset;
		Vector3 Color;
	};

	struct NoteState
	{
		int ChartIndex = -1;
		double TimeMs = 0.0;
		EntityHandle Note;
		bool Judged = false;
		// A note judged before a pause, inside the stretch the resume plays again: it shows as a
		// grey gem and isn't judged twice.
		bool Passed = false;
		// Past the Perfect window and not hit yet: its gem is dimmed, but it can still be hit
		// until the Good window closes.
		bool Late = false;
		// The gem's own colour, to dim it from.
		Vector3 Color;
		// Which foot a double bass kick is for (the bar is drawn on that half of the highway).
		KickFoot Foot = KickFoot::Either;
		PadId Pad = PadId::Invalid;
		Articulation Technique = Articulation::Normal;
		std::vector<Decoration> Decorations;
		// The chart note it was spawned from (a copy: the chart may be edited meanwhile), to spawn
		// it again when the song is scrubbed back.
		NoteData Source;
	};

	// A colour for a spawned mesh. Applied once its model has bound: binding rebuilds the material
	// from the prefab's (Mesh::BindModelMesh), which would undo a colour set at spawn.
	struct PendingTint
	{
		EntityHandle Target;
		Vector3 Color;
		Vector3 Emissive;
	};

	// A lane's target pad at the strike bar; it flashes when the lane is hit.
	struct TargetPad
	{
		int Lane = -1;
		EntityHandle Pad;
		Vector3 Color;
		float Flash = 0.f;
	};

	struct BeatLine
	{
		double TimeMs = 0.0;
		bool Measure = false;
		EntityHandle Line;
	};

	// The stretch of a time-sorted list that has entities: [Begin, End). Only what is on the
	// visible highway is spawned (UpdateWindow).
	struct LiveRange
	{
		size_t Begin = 0;
		size_t End = 0;
	};

	// One lane's notes in time order; Cursor is the first that might still be judged.
	struct LaneNotes
	{
		std::vector<NoteState> Notes;
		size_t Cursor = 0;
		LiveRange Live;
	};

	struct Hit
	{
		PadId Pad = PadId::Invalid;
		Articulation Technique = Articulation::Normal;
		double TimeMs = 0.0;   // Song time the player was hearing when they hit
		// Whether the input says which pad of a shared lane (open vs closed hi-hat) and which
		// stroke it was. A keyboard key knows no stroke; a MIDI note bound to two pads knows
		// neither. Unknown parts are never judged wrong.
		bool PadKnown = true;
		bool TechniqueKnown = true;
		const char* Source = "autoplay";
		int Velocity = -1;
	};

	// Buffered in judgment order. Missing inputs and missing chart notes are independent.
	struct PerformanceEvent
	{
		const char* Kind;
		int ChartIndex;
		Hit Input;
		double SongMs;
		double OffsetMs;
		int Speed;
		int Score;
		int Combo;
	};
	json m_performanceHeader;
	std::vector<PerformanceEvent> m_performanceEvents;
	void BeginPerformance();
	void MarkPerformance( const char* inKind, double inSongMs, const NoteState* inNote = nullptr, const Hit* inHit = nullptr, double inOffsetMs = 0.0 );
	void SavePerformance( const char* inOutcome );
	void ApplyPendingTints();
	void UpdateLyrics( RmlUiCore& inUi );
	void SpawnNote( const NoteData& inNote, NoteState& outState );
	void AddDecoration( NoteState& ioState, Transform* inLane, const Vector3& inGemPosition, const Vector3& inOffset, const Vector3& inScale, const Vector3& inColor );
	void HideNote( NoteState& ioNote );
	// A missed or already-played note: grey. inGlow lifts it off the black highway (the scene has
	// no lights), for the notes a resume replays.
	void GreyOut( NoteState& ioNote, float inGlow = 0.f );
	void DimLate( NoteState& ioNote );
	// Splits double bass between the feet (NoteState::Foot); call once the kick lane is built.
	void AssignKickFeet();
	// Pulls a paused song back kResumeRewindMs and starts it again, fading in.
	void ResumeWithRunUp();
	// One hit per lane among an input's meanings (a MIDI note or key can mean several pads).
	void AddHits( const std::vector<std::pair<PadId, Articulation>>& inMeanings, double inTimeMs, bool inInputKnowsTechnique, int inVelocity, std::vector<Hit>& outHits );
	static std::string TechniqueName( PadId inPad, Articulation inTechnique );
	void Tint( const EntityHandle& inTarget, const Vector3& inColor, const Vector3& inEmissive );
	EntityHandle SpawnBox( const Vector3& inPosition, const Vector3& inScale, const Vector3& inColor, const Vector3& inEmissive, Transform* inParent );
	void BuildHighway();
	void BuildStreakMeter();
	void UpdateStreakMeter( bool inBroken, float inDeltaTime );
	void BuildCrowdMeter();
	// The highway coming apart in a story song (hud_decays, meter_taken; CoreGame/HighwayWreck.h):
	// whether this song's highway is built to come apart (in lengths, BuildHighway), when each
	// piece of it lets go (PlanWreck, once the venue knows when the flags land), and each piece
	// posed from the song clock (UpdateWreck). The score's readout goes with the streak strip.
	bool WreckWanted() const;
	void PlanWreck();
	void UpdateWreck();
	// Whether the crowd meter's strip has been taken (meter_taken): from then the song can't fail.
	bool MeterTaken() const;
	void BuildBeatLines();
	// The chart's notes as lane states and gems, and their removal.
	// inStandIns: unbound crash 2 / splash / china notes play on the crash (off for the Track
	// Editor's preview, which shows the chart as written).
	void BuildNotes( bool inStandIns = true );
	void ClearNotes();
	void ClearBeatLines();
	void BuildVenue();
	void SpawnBeatLine( BeatLine& ioLine );
	// Spawns the notes and beat lines on the highway seen at inTimeMs (plus a margin ahead, so a gem
	// is coloured before it comes into view) and deletes the ones past its back end. inRecheck also
	// spawns notes inside a range that was already live (notes re-armed by a scrub).
	void UpdateWindow( double inTimeMs, bool inRecheck = false );
	void UpdatePreview( float inDeltaTime );
	void UpdateTargetPads( float inDeltaTime );
	void FlashLane( int inLane, float inStrength = 1.f );
	void ApplySpeed();
	float UnitsPerSecond() const;
	void UpdateSongClock( float inDeltaTime );
	void UpdateCredits( float inDeltaTime );
	void GatherHits( std::vector<Hit>& outHits );
	void JudgeHit( const Hit& inHit );
	void JudgeMisses( double inJudgeTimeMs );
	// The delay calibration (CoreGame/Calibration.h): hits are measured against the beat, not judged.
	void CalibrationHits( const std::vector<Hit>& inHits );
	// The Metronome setting: a click stem written from the chart's beat lines, added to the
	// song's stems the first time it is wanted and silenced when it isn't.
	void UpdateMetronome();
	void ApplyJudgement( Judgement inJudgement, double inOffsetMs );
	void LayoutLanes();
	// A lane's width at the strike bar: the lane spacing, slimmer for toms.
	float LaneWidth( PadId inPad ) const;
	// Whether a kit column is drawn: it has notes (toms come as a set of three).
	bool ShowsColumn( PadId inPad ) const;
	void ResetScore();
	// Accuracy so far, 0 to 100: perfect counts whole, great 3/4, good half, a miss nothing. In a
	// continuous show the show's so far; SongAccuracy is this song's alone.
	double Accuracy() const;
	double SongAccuracy() const;
	// A continuous show: the song's notes are done; its tail plays while the next song's audio
	// opens (StartShowTail), then the next song takes over in place (HandOff).
	void StartShowTail();
	void UpdateShowTail();
	void HandOff();
	// Fades the highway in before the first note, out after the last and through a long rest.
	void UpdateHighwayRests( float inDeltaTime );
	// The song or lesson is over: writes its result to PlayerProfile, and what it changed to the
	// results screen. Calibration, no-fail and skipped-ahead runs aren't recorded. Autoplay runs
	// are: give a capture that uses autoplay a scratch --profile.
	void RecordResult();
	// Whether RecordResult would keep this run. Not a calibration, a no-fail or skipped-ahead
	// run; no-fail counts once it has been on at any point of the run, so it can't be switched
	// off before the end to keep a result it helped with. (Song practice is HasNoStakes, asked first.)
	bool RunIsRecorded() const;
	// The crowd meter: given the chart's notes when a story song is set up (BeginCrowdMeter), a
	// judgement per chart note as it is made (FeedCrowdMeter, from JudgeHit and JudgeMisses),
	// and checked once a frame for a note it was never told about (CheckCrowdMeter).
	void BeginCrowdMeter();
	void FeedCrowdMeter( double inNoteTimeMs, Judgement inJudgement );
	void CheckCrowdMeter( double inJudgeTimeMs );
	// The meter emptied: the run is recorded as failed, judging stops and the wind-down starts
	// (FailSong); UpdateFailed runs it and opens the results when it is over.
	void FailSong();
	void UpdateFailed( float inDeltaTime );
	void UpdateCrowdMeter( RmlUiCore& inUi, float inDeltaTime );
	void UpdateHud( float inDeltaTime );
	// The guitarist (CoreGame/BandSession.h, Docs/Guitar.md): a second highway beside the drums
	// for a song that has a guitar part, when a guitarist has joined. SetupGuitar builds it and
	// moves the camera to take both in; ShutdownGuitar puts the camera back. UpdateGuitar judges
	// the controller once a frame.
	void SetupGuitar();
	void ShutdownGuitar();
	void UpdateGuitar( double inJudgeTimeMs );
	void UpdateGuitarHud( RmlUiCore& inUi );
	void SetDrumsAudible( bool inAudible );
	// The debug scrubber: the song, the clock and the notes to inTimeMs (notes before it are
	// cleared without counting, notes after it are armed again).
	void SeekTo( double inTimeMs, bool inDrumStart = false );
	// SeekTo for the debug scrubber and --seek: in song practice it also drops the pass in hand,
	// and a jump out of the loop starts the loop over.
	void ScrubTo( double inTimeMs );
	// After the clock has been moved: every note still ahead of the judge is armed again (in a
	// practice loop, only the loop's; the rest stay grey), the highway is placed and its window
	// spawned afresh, and what the HUD was saying is cleared.
	void RearmNotes();
	double SongLengthMs() const;
	// How fast the song runs against the player's time: 100%, or a practice run's speed. The song
	// clock, note times and the loop are song time; hit windows, input age and the latency
	// settings are the player's time, and cross over through SongMs / PlayerMs.
	int SpeedPercent() const { return m_songPractice.IsActive() ? m_songPractice.SpeedPercent() : 100; }
	double SongMs( double inPlayerMs ) const { return PracticeSession::RealToSongMs( inPlayerMs, SpeedPercent() ); }
	double PlayerMs( double inSongMs ) const { return PracticeSession::SongToRealMs( inSongMs, SpeedPercent() ); }
	// Song practice: starts the session for a library track with a request, applies its speed to
	// the stems, starts a pass (the clock and the stems to the loop's count-in, the score and
	// the loop's notes fresh), and closes one at the loop's end.
	void BeginPractice( const PracticeRequest& inRequest );
	void UpdatePracticeTouchBar();
	void ApplyPracticeSpeed();
	void StartPracticePass();
	void EndPracticePass();
	void ResetPassScore();
	// Carries a mid-run change into the pending request, so a Retry starts with it.
	void SyncPracticeRequest();
	void UpdatePracticeHud( RmlUiCore& inUi );
	double JudgeTimeMs() const;
	double VisualTimeMs() const;
	static int LaneOf( PadId inPad );

	AudioPack m_currentTrackPack;
	int m_trackIndex = -1;
	std::string m_trackVersion;
	bool m_isPaused = false;

	// The song clock: ms into the song, negative during the lead-in. It runs on frame time and is
	// steered toward FMOD's position, which only moves once per mixer block.
	// Failed: the crowd meter emptied; nothing is judged while the music winds down, then Finished.
	// Capture follows the offline finale's frame clock without playing or scoring the chart.
	enum class SongState { Idle, Loading, LeadIn, Playing, Failed, Finished, Preview, Capture };
	SongState m_songState = SongState::Idle;
	CreditsPlayback m_credits;
	double m_songTimeMs = 0.0;
	unsigned int m_lastAudioPositionMs = 0;
	// The gap to FMOD's position still to close, and the smoothed frame step (UpdateSongClock).
	double m_clockErrorMs = 0.0;
	double m_frameStepMs = 0.0;
	std::chrono::steady_clock::time_point m_songClockStamp{};
	double m_lastNoteMs = 0.0;
	double m_firstNoteMs = 0.0;
	double m_drumStartMs = 0.0;
	bool m_drumStartPending = false;
	// What the countdown counts in to: the first note, or the chart's start marker when that
	// comes first (TrackData::m_startTime).
	double m_countInMs = 0.0;

	std::array<LaneNotes, PadId::COUNT> m_laneNotes;
	float m_laneSpacing = 1.8f;
	float m_highwayWidth = 7.2f;
	// Lane divider x positions, left edge to right edge (tom lanes are narrower).
	std::vector<float> m_columnEdges;
	bool m_drumsAudible = true;
	std::vector<PendingTint> m_pendingTints;
	// Highway pieces built per chart: surface, dividers and pads move with the camera; beat lines
	// sit in song space like the notes.
	std::vector<EntityHandle> m_highwayParts;
	// The highway coming apart (PlanWreck, UpdateWreck). A piece, where it rests (local to its
	// parent: the TrackMover), and when it lets go (song seconds; never: 1e9).
	struct WreckPiece
	{
		EntityHandle Entity;
		Vector3 Rest;
		Quaternion RestRotation;
		float LetGo = 1e9f;
		float Seed = 0.f;
		bool Moved = false;
		// Part of the crowd meter's strip (shown only in a run with the meter).
		bool Meter = false;
		// Its glow as it let go (it heats from there on the way: HighwayWreck::kHeat).
		Vector3 Glow;
	};
	std::vector<WreckPiece> m_wreck;
	// Built in lengths for it (BuildHighway): per column, the surface's lengths from the far end
	// to the strike bar (the last is the stretch behind the bar); per edge (m_columnEdges), the
	// rail's or divider's the same way. m_wreckCuts: each length's near end, units ahead of the bar.
	std::vector<std::vector<EntityHandle>> m_wreckSurface;
	std::vector<std::vector<EntityHandle>> m_wreckEdges;
	std::vector<float> m_wreckCuts;
	// Each target pad's column (m_targetPads' order).
	std::vector<int> m_wreckPadColumn;
	// When the score's readout lets go, the crowd meter's strip does (meter_taken), and the last
	// piece is gone (song seconds; never: 1e9, none: -1).
	float m_wreckScore = 1e9f;
	float m_wreckMeter = 1e9f;
	float m_wreckDone = -1.f;
	// The highway speed the plan was made for (UnitsPerSecond).
	float m_wreckSpeed = 0.f;
	// A piece is straining or on its way (UpdateWreck): the highway stays up (UpdateHighwayRests).
	bool m_wreckMoving = false;
	// Where the strike bar rests, to put it back after the song.
	bool m_barMoved = false;
	Vector3 m_barRest;
	Quaternion m_barRestRotation;
	EntityHandle m_streakHousing;
	std::array<EntityHandle, 10> m_streakLights{};
	float m_streakIdleSeconds = 0.f;
	int m_litStreakLights = -1;
	int m_streakTier = -1;
	std::vector<TargetPad> m_targetPads;
	std::vector<BeatLine> m_beatLines;
	LiveRange m_beatLive;
	float m_kickFlash = 0.f;
	// The highway speed the notes were last placed for (chart NoteSpeed x the player's setting).
	float m_appliedSpeed = 0.f;
	// The venue under the highway: stage, band, crowd, lights and cameras (Docs/Venue-and-Band.md).
	VenueShow m_venueShow;
	// The chart's lyrics for the HUD's karaoke line (Settings > Lyrics), and what it shows now.
	Lyrics m_lyrics;
	std::string m_lyricSung;
	std::string m_lyricRest;
	std::string m_lyricNext;
	// This song's lyric and title characters were handed to the UI's text warm-up.
	bool m_lyricsWarmed = false;
	// The story caption the HUD shows (VenueShow::StoryCaption).
	std::string m_storyCaption;
	float m_venueSwapTimer = 0.f;
#if USING( ME_DEBUG_PANELS )
	// F4's Venue/Venues panel: every venue F7 steps through, one click away. A pick is built on
	// the next Update (ApplyVenuePanelPick), not inside the ImGui draw.
	void DrawVenuePanel();
	void ApplyVenuePanelPick();
	DebugPanels::Handle m_venuePanel;
	std::optional<VenueShow::VenueStop> m_venuePanelPick;
	bool m_venuePanelNext = false;
	bool m_venuePanelHidden = false;
	char m_venuePanelFilter[64] = {};
#endif

	// Score
	int m_score = 0;
	int m_combo = 0;
	int m_maxCombo = 0;
	int m_perfect = 0;
	int m_great = 0;
	int m_good = 0;
	int m_missed = 0;
	int m_wrongTechnique = 0;
	int m_totalNotes = 0;
	// The hits' offsets from their notes (ms, late positive), for the results' average timing.
	double m_offsetSumMs = 0.0;
	int m_offsetCount = 0;
	std::string m_lastJudgement;
	// The results screen's line about the profile: a new best, a full combo, a lesson passed, or
	// the standing bests; empty when nothing was recorded.
	std::string m_resultNews;
	std::string m_resultBests;
	// What the run unlocked (Progression::Evaluate), a line each.
	std::string m_resultUnlocks;
	// A gig's last song: how the set went.
	std::string m_resultGig;
	// What the run paid into the band fund (CoreGame/BandFunds.h), for the results.
	std::string m_resultFunds;
	// The player seeked forward this run (the debug scrubber, --seek): its result isn't recorded.
	bool m_skippedAhead = false;
	// No-fail has been on at some point of this run: it isn't recorded, even if it is off again
	// by the end (RunIsRecorded).
	bool m_usedNoFail = false;
	// The crowd meter. Armed: this song was given to it (a story set's song; HasCrowdMeter says
	// whether it still runs). One per song: a continuous show's next song starts it afresh.
	CrowdMeter m_crowd;
	bool m_crowdArmed = false;
	// The meter emptied: set for the wind-down and the results after it.
	bool m_meterFailed = false;
	float m_failAge = 0.f;
	bool m_failFading = false;
	// How far through the song (its audio, else its last note) it was when it failed, 0 to 100 (the results say so).
	double m_failedAtPercent = 0.0;
	// The meter's strip on the right rail (BuildCrowdMeter): the value as drawn (it eases to the
	// meter's), the danger state with its hysteresis (CrowdMeter::ShowsDanger), and the clock its
	// pulse runs on. Then the parts, and what each last showed so only a change is drawn again.
	float m_crowdShown = 0.5f;
	bool m_crowdDanger = false;
	float m_crowdPulse = 0.f;
	EntityHandle m_crowdHousing;
	EntityHandle m_crowdMark;
	std::array<EntityHandle, 10> m_crowdLights{};
	std::array<int, 10> m_crowdLightLooks{};
	int m_crowdStripShown = -1;
	float m_crowdMarkAt = -1.f;
	// The results' verdict on a campaign song's recorded run (GigVerdict as an int; 0 for none),
	// its lines under it, and whether the screen offers practice.
	int m_verdict = 0;
	std::string m_verdictDetail;
	std::string m_verdictNote;
	// Song practice: active for the whole run when the track was launched with a request.
	PracticeSession m_songPractice;
	// A practice loop has yet to make its first jump to the count-in (once the stems are loaded).
	bool m_practiceStartPending = false;
	// The loop finished its passes (PracticeRequest::Passes): the run ends without the song ending.
	bool m_practiceDone = false;
	// A practice loop at the top of the song: the stems were started again for the pass and are
	// held by the group's pause until the lead-in reaches 0.
	bool m_stemsHeld = false;
	// --highway-log: the frames after a pass's jump back still to be timed, and the pass's frame times.
	int m_practiceJumpFrames = 0;
	// A campaign run with a crowd meter: every chart note's time and grade as the meter got it
	// (FeedCrowdMeter), for the section to practise after it (FindPracticeFocus, once, on results
	// that offer PRACTISE IT).
	std::vector<std::pair<double, PracticeSession::Grade>> m_runGrades;
	PracticeFocus m_practiceFocus;
	bool m_practiceFocusFound = false;
	std::string m_practiceFocusLine;
	void FindPracticeFocus();
	int m_passFrames = 0;
	double m_passFrameSumMs = 0.0;
	double m_passFrameMaxMs = 0.0;
	// A continuous show (SetupTrack's inContinue): the counts as this song started, so the song's
	// own result can be told from the show's running total.
	struct Counts
	{
		int Score = 0;
		int Perfect = 0;
		int Great = 0;
		int Good = 0;
		int Missed = 0;
	};
	Counts m_songStart;
	int m_songMaxCombo = 0;
	// This song came in by a hand-off: no countdown or title card.
	bool m_continued = false;
	// Past the last note, the tail playing out (StartShowTail); the next song's audio opening.
	bool m_inShowTail = false;
	AudioPack m_nextPack;
	int m_nextTrack = -1;
	// The tail ran too long: it fades out (kept alive until then) while the next song starts.
	AudioPack m_fadingPack;
	// How much of the highway shows (UpdateHighwayRests, VenueShow::SetHighwayShown).
	float m_highwayShown = 1.f;
	std::string m_lastTiming;
	std::string m_lastHint;
	float m_judgementAge = 10.f;
	// The streak callout ("x3", "100 STREAK") and how long it has been up.
	std::string m_callout;
	float m_calloutAge = 10.f;
	// The meter flashes when a streak breaks. The displayed score runs up to m_score.
	float m_streakBrokeAge = 10.f;
	float m_streakShakeRemaining = 0.f;
	double m_shownScore = 0.0;

	std::unique_ptr<EventSubscription> m_launchTrackSubscription;
	std::unique_ptr<EventSubscription> m_pauseTrackSubscription;
	std::unique_ptr<EventSubscription> m_resumeTrackSubscription;
	std::unique_ptr<EventSubscription> m_seekTrackSubscription;
	// Debug no-fail (the F8 panel, or --no-fail): misses count but cost nothing.
	bool m_noFail = false;
	// The debug panel's Highway toggle: hidden outright, to watch the venue (UpdateHighwayRests).
	bool m_highwayHidden = false;
	bool m_highwayWasHidden = false;
	// Playing the calibration's chart: the latency settings are left out (they are what is being
	// measured), and hits go to Calibration instead of the judge.
	bool m_calibrating = false;
	double m_lastTapMs = -1e9;
	double m_autoTapsToMs = -1e9;
	bool m_metronomeTried = false;
	// Debug autoplay (the F8 panel, or --highway-autoplay): 0 off, 1 perfect, 2 sloppy. Plain:
	// as a kit that only sends plain strokes and one hi-hat note would.
	int m_autoplay = 0;
	bool m_autoplayPlain = false;
	// The guitar part plays itself (the debug panel's own toggle, --guitar-autoplay).
	bool m_guitarAutoplay = false;
	bool m_seekedFromCommandLine = false;
	// The guitarist's highway (SetupGuitar), whether its stem is sounding, and the camera as the
	// scene had it (moved while two highways share the screen).
	GuitarHighway m_guitar;
	bool m_guitarAudible = true;
	bool m_cameraMoved = false;
	Vector3 m_cameraHome;
	float m_cameraHomeFov = 32.f;
	// HUD units (vh) per world unit at the strike line, for placing the readouts beside the rails.
	float m_vhPerUnit = 9.33f;
	// The preview's time last frame, to tell playing on from a scrub.
	double m_previewLastMs = 0.0;
	// The preview's notes need re-arming from the playhead (a fresh build), as after a scrub.
	bool m_previewRearm = true;
};

ME_REGISTER_CORE( NoteHighwayCore )
