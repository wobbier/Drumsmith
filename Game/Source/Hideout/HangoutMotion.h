#pragma once
#include "Components/Hideout/HideoutMarkers.h"
#include "Venue/Performer.h"
#include <string_view>

// Hideout poses in performer space, relative to each member's spot in the room.
namespace HangoutMotion
{
    struct Music
    {
        float Beat = 0.f;       // includes the fraction through this beat
        float Level = 0.f;
        float Drums = 0.f;      // chart activity around the drummer's current stroke
        float Strike = 0.f;     // live kit velocity this frame
    };

    struct State
    {
        float Attention = 0.f;
        float Hit = 0.f;
        float Dip = 0.f;
        float Swing = 0.f;
        float Energy = 0.f;
        float Film = 0.f;
        float PlayingFor = 0.f;
        float JamLeft = 0.f;
        float Rise = 0.f;
    };

    struct Phone
    {
        glm::vec3 Centre{ 0.f };    // relative to the shoulders until HoldPhone
        glm::quat Rotation{ 1.f, 0.f, 0.f, 0.f };
    };

    struct Frame
    {
        Performer::Pose Pose;
        Phone Device;
    };

    Frame Animate( State& ioState, const Music& inMusic, float inTime, float inDeltaTime,
        std::string_view inSeat, HideoutMember::Rest inHow, float inHeight, bool inPhone,
        const glm::vec3& inLookAt, bool inPreview );

    // The case and the two hands share this frame, including while lifting
    // the phone to shoot the drummer. +z points out of the rear camera.
    constexpr float kPhoneWidth = 0.096f;
    constexpr float kPhoneHeight = 0.184f;
    void HoldPhone( Frame& ioFrame, const glm::vec3& inShoulderCentre, bool inPaws );
}
