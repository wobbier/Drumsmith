#pragma once
#include "Math/Vector3.h"
#include "CoreGame/TrackList.h"

// One operator and one bit of business per take. Hold the original spot in the edit as
// cover if the saved band can't play it. The yard uses venue marks, the other takes use
// performer space (+Z forward, +X their right). Camera and actors share the cut clock.
namespace FinaleTape
{
    enum class Action { KneeDrums, PileIn, PoolDare, LastCup, CrashIn, Soundcheck, StickCheck, HoodSelfie, Doorway };

    struct Cue
    {
        Action Bit;
        const char* Name;
        const char* Room; // hideout or booking
        const char* Fallback;
        VenueData::Member Lead;
    };

    inline constexpr Cue Takes[] = {
        { Action::KneeDrums, "knee-drums", "Hideout/garage", "hideout/overview", VenueData::Bass },
        { Action::PileIn, "pile-in", "Hideout/rehearsal", "hideout/band", VenueData::Vocals },
        { Action::PoolDare, "pool-dare", "Gig/backyard-party", "pool-lip", VenueData::Vocals },
        { Action::LastCup, "last-cup", "Gig/backyard-party", "tournament", VenueData::Bass },
        { Action::CrashIn, "crash-in", "Gig/backyard-party", "drum-stool", VenueData::Drums },
        { Action::Soundcheck, "soundcheck", "s08-food-court", "over-the-kit", VenueData::Guitar },
        { Action::Doorway, "doorway", "s08b-savior", "finale/streetcar", VenueData::Bass },
        { Action::StickCheck, "stick-check", "s09-drive-in", "kit-and-pads", VenueData::Drums },
        { Action::HoodSelfie, "hood-selfie", "highway-afterlife", "story/hood_surf", VenueData::Vocals }
    };

    struct View
    {
        const Cue* Recording = nullptr;
        Vector3 Eye;
        Vector3 Target;
        float Fov = 0.f;
        float Roll = 0.f;
        float Lead = 0.f; // share of the usual turn to clear the highway
        float Exposure = 0.f; // compensation for stage lights in stops
        float Glance = 0.f; // how much the player looks away from their instrument
    };
}
