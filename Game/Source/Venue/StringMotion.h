#pragma once
#include "CoreGame/TrackList.h"
#include "Venue/Performer.h"

// The string players move first. Band hangs the instrument on the resulting
// torso, then solves both arms against the moving strings.
namespace StringMotion
{
    // Combine adjacent sections of the same move. Fill in guitar solos from
    // note 103 when the part has no play_solo cues.
    void PrepareStates( std::vector<TimedCueData>& ioStates, const std::vector<VenueData::SpanData>* inSolos );

    struct Chart
    {
        const std::vector<TimedCueData>& States;
        const std::vector<float>& Drums;
        const std::vector<float>& Strums;
        const std::vector<BeatData>& Beats;
        const std::vector<VenueData::SpanData>& Singalong;
        float Bpm;
        float EndTime;
        bool Bass;
        bool GeneratedStrums;
    };

    enum class Move { Bend, Whip, Split, Rock };

    struct Cue
    {
        bool Bass = false;
        bool Idle = false;
        float Power = 0.f;
        float Attack = 0.f;      // the player's own latest stroke
        float Solo = 0.f;        // upper body, including short solos played in place
        float Walk = 0.f;        // progress along the path around the backing mic
        float AtMic = 0.f;
        double Beat = 0.;
        Move Gesture = Move::Bend;
        float Phase = 0.f;       // beats within this eight-beat move
        float Stride = 0.f;      // chosen once for the whole move, so planted boots stay put
        float JumpTime = 1.f;    // seconds from takeoff
        bool Planted = false;
        bool PowerStance = false;
    };

    Cue Sample( const Chart& inChart, float inSeconds, double inBeat, float inCrowd );
    // Returns the extra neck elevation in degrees, above the usual strap angle.
    float Perform( Performer::Pose& ioPose, const Cue& inCue );
}
