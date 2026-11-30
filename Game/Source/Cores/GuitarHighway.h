#pragma once
#include "CoreGame/GuitarChart.h"
#include "CoreGame/GuitarJudge.h"
#include <Components/Transform.h>
#include <ECS/EntityHandle.h>
#include <Math/Vector3.h>
#include <array>
#include <string>
#include <utility>
#include <vector>

class World;

// The guitarist's highway (Docs/Guitar.md): five lanes beside the drum highway, built and driven
// by NoteHighwayCore on its clock and under its camera. It owns the song's guitar chart, the
// judge that scores it and everything it draws: the board, a target pad per fret, a gem per
// fretted note and a tail per sustain. Like the drums, only the stretch of highway in view has
// entities.
class GuitarHighway
{
public:
    static constexpr float kLaneWidth = 1.2f;
    static constexpr float kWidth = kLaneWidth * GuitarFret::Count;

    // Loads the song folder's guitar part and builds the highway centred on inCentreX. inMover
    // is the entity the camera rides (the board and pads go with it; the notes stay in song
    // space). A difficulty the chart doesn't have falls back to the nearest one it does. False,
    // with nothing built, when the song has no guitar part.
    bool Setup( World& inWorld, Transform& inMover, const std::string& inSongFolder, GuitarDifficulty inDifficulty, float inCentreX );
    void Clear();
    bool IsActive() const { return m_world != nullptr; }
    // The song's beats, drawn across the board as the drum highway draws its own (a measure's
    // first beat brighter). Call after Setup.
    void SetBeats( const std::vector<std::pair<double, bool>>& inBeats );

    const GuitarChart& Chart() const { return m_chart; }
    const GuitarJudge& Judge() const { return m_judge; }
    GuitarDifficulty Difficulty() const { return m_difficulty; }
    float CentreX() const { return m_centreX; }
    double FirstNoteMs() const { return m_chart.Empty() ? 0.0 : m_chart.Notes.front().TimeMs; }
    double EndMs() const { return m_endMs; }
    // The notes either side of inTimeMs (their start times); untouched when there is none.
    void NotesAround( double inTimeMs, double& ioPreviousMs, double& ioNextMs ) const;

    // One frame of judging: the frets held and whether the strum bar moved (ignored when
    // inAutoplay, which plays the part itself).
    void JudgeFrame( double inJudgeTimeMs, double inWindowMs, uint8_t inHeld, bool inStrummed, bool inAutoplay );
    // After the clock was moved (GuitarJudge::Rearm), and the score with it when asked.
    void Rearm( double inJudgeTimeMs, double inWindowMs );
    void ResetScore() { m_judge.ResetScore(); }
    // The guitar stem should be heard: false from a miss or a stray strum until the next hit.
    bool Audible() const { return m_audible; }

    // Spawns, moves and recolours what is on the highway at inVisualTimeMs.
    void UpdateVisuals( double inVisualTimeMs, float inUnitsPerSecond, float inDeltaTime );

private:
    struct NoteVisual
    {
        std::array<EntityHandle, GuitarFret::Count> Gems;
        std::array<EntityHandle, GuitarFret::Count> Tails;
        bool Spawned = false;
    };

    struct BeatLine
    {
        double TimeMs = 0.0;
        bool Measure = false;
        EntityHandle Line;
    };

    struct PendingTint
    {
        EntityHandle Target;
        Vector3 Color;
        Vector3 Emissive;
    };

    struct TargetPad
    {
        EntityHandle Pad;
        float Flash = 0.f;
        bool Held = false;
        bool Dirty = true;
    };

    void Tint( const EntityHandle& inTarget, const Vector3& inColor, const Vector3& inEmissive );
    void ApplyPendingTints();
    EntityHandle SpawnBox( const Vector3& inPosition, const Vector3& inScale, const Vector3& inColor, const Vector3& inEmissive, Transform* inParent );
    void BuildBoard( Transform& inMover );
    void SpawnNote( size_t inNote );
    void HideNote( size_t inNote, bool inGems, bool inTails );
    void GreyNote( size_t inNote );
    void HideLive();
    void UpdateWindow( double inTimeMs );
    void UpdateSustain( double inTimeMs );
    static void Remove( EntityHandle& ioEntity );

    World* m_world = nullptr;
    GuitarChart m_chart;
    GuitarJudge m_judge;
    GuitarDifficulty m_difficulty = GuitarDifficulty::Expert;
    float m_centreX = 0.f;
    double m_endMs = 0.0;
    double m_longestSustainMs = 0.0;
    bool m_audible = true;
    uint8_t m_held = 0;

    // Song space: the notes' parent, standing still at the highway's centre.
    EntityHandle m_songRoot;
    // What rides with the camera: board, rails, strike line, pads.
    std::vector<EntityHandle> m_board;
    std::array<TargetPad, GuitarFret::Count> m_pads;
    std::vector<NoteVisual> m_visuals;
    // The notes that have entities: [m_liveBegin, m_liveEnd).
    size_t m_liveBegin = 0;
    size_t m_liveEnd = 0;
    std::vector<BeatLine> m_beats;
    size_t m_beatBegin = 0;
    size_t m_beatEnd = 0;
    std::vector<PendingTint> m_pendingTints;
    std::vector<GuitarJudge::Event> m_events;
    float m_speed = 0.f;
    double m_lastVisualMs = -1e12;
};
