#pragma once
#include "Venue/Performer.h"
#include <cstdint>

// The standing singer in performer space. Sampled from the song clock so a seek
// can land anywhere in a gesture, even while the stand is tipped or both feet are up.
namespace VocalMotion
{
    constexpr float kStandZ = 0.42f;

    struct Stand
    {
        glm::vec3 Base{ 0.f, 0.f, kStandZ };
        glm::quat Turn{ 1.f, 0.f, 0.f, 0.f };
    };

    struct Cue
    {
        double Beat = 0.0;
        uint32_t Seed = 0;
        float Away = 0.f;      // 0 at the mic, 1 out on the floor
        float Direction = 1.f; // side of the stage for this break, -1 or 1
        bool Returning = false; // face back toward the stand on the way home
        float Voiced = 0.f;    // eased across breaths
        float Power = 0.f;     // how hard they work the crowd on a break
        float JumpTime = 1.f;  // seconds from takeoff, negative during anticipation
        bool HasStand = true;
        bool CanLift = false;  // the whole eight-beat move is clear of breaks and percussion
        bool Percussion = false;
        float Clap = 0.f;      // blend into a charted clap section
        float Contact = 0.f;   // clap stroke, 1 when the palms meet
    };

    // Seconds from the previous hit and until the next one. Either can be distant.
    float ClapContact( float inSince, float inUntil );
    int AccentStart( double inBeat );
    Stand Perform( Performer::Pose& ioPose, const Cue& inCue );
    void Finale( Performer::Pose& ioPose, float inSeconds );
}
