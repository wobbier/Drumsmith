#pragma once
#include "Venue/VenueRegistry.h"
#include <string>
#include <vector>

class PlayerProfile;
class Progression;
namespace FinaleTape { struct Cue; }

// The edit references the bookings, never copies their sets. Times below are in the playing
// recording's seconds. Scene readiness lives in VenueShow, separate from the transport, so a
// missed cut or a seek can never advance the song, its flags or the judgement window.
class CampaignFinale
{
public:
    struct Shot
    {
        double At = 0.0;
        double Delay = 0.0;
        float Focus = 0.f; // metres down a spot's optical axis, zero for the usual focus
        std::string Tag;
        const FinaleTape::Cue* Tape = nullptr;
        std::string Credit;
        std::string Label;
        std::string Role;
        std::string Name;
        std::string Also;
        int Member = -1;
        bool Right = false;
        bool Wide = false;
        bool End = false;
        bool Independent = false;
    };

    struct Stop
    {
        std::string Booking; // story set id, empty for hideout and side gig memories
        std::string Venue;
        // Only a front-end memory uses a tier's scene directly, outside the venue registry.
        std::string HideoutScene;
        VenueRegistry::StoryStage Stage; // Set identifies the take's room, including Hideout/ and Gig/ ids
        std::vector<Shot> Shots;
        double At() const { return Shots.front().At; }
    };

    struct Frame
    {
        const Shot* Picture = nullptr;
        float Progress = 0.f;
        float Opacity = 0.f;
    };

    static constexpr const char* kPath = "Assets/Progression/StoryFinale.json";
    bool Load( double inDuration );
    bool Parse( const json& inEdit, double inDuration, const Progression& inCampaign, const PlayerProfile& inProfile, std::string& outProblem );
    int StopAt( double inSeconds ) const;
    Frame At( double inSeconds ) const;
    double LeadInSeconds() const { return m_leadIn; }
    const std::vector<Stop>& Stops() const { return m_stops; }
    const std::string& Text() const { return m_text; }

private:
    std::vector<Stop> m_stops;
    double m_duration = 0.0;
    double m_leadIn = 0.0;
    std::string m_text;
};
