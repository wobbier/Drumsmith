#pragma once
#include "Components/Venue/VenueMarkers.h"
#include "CoreGame/TrackList.h"
#include "ECS/EntityHandle.h"
#include "Math/Vector3.h"
#include <vector>

class Transform;
class VenueKit;
struct VenuePlan;

// The show's special effects (Docs/Venue-and-Band.md): flame pots, spark fountains, CO2 jets,
// confetti cannons, dry ice rolling over the deck, dust drifting through the beams and, out of
// doors, fireworks. All of it is the engine's particle systems (Engine/Docs/Rendering-Pipeline.md),
// plus a point light per flame pot. The chart's bonus effects fire the flames on the song clock;
// everything else is fired by VenueShow's big moments (Fire).
//
// Build puts up the stock set at the stock places (a plan's BuildFx); Add puts one effect where a
// scene's VenueFx marker says (Docs/Venue-Authoring.md), cued as the marker asks. Both kinds are
// fired by the same moments.
class StageFx
{
public:
    // The show's moments that set effects off: a lift (a chorus starting, a streak), a peak (the
    // finale, the top multiplier) and the chart's pyro ([bonusfx]).
    enum class Moment : int { Lift = 0, Peak, Pyro };

    // How much of an effect a moment sets off at an emitter with this cue: 0 nothing. Flame: 1, a
    // burst. CO2 and sparks: seconds of running. Confetti: the salvo (1 a full one). Fireworks:
    // the share of the launcher's shells (1 a peak's). A cue that asks for a moment its kind sits
    // out in the stock show (sparks on a lift, CO2 on the chart's pyro) gets a smaller amount
    // (flames a full burst).
    static float Response( VenueFx::Effect inKind, VenueFx::When inCue, Moment inMoment );
    // The shells a launcher of inPool sends up for a Response share: a peak two thirds of them.
    static int Shells( float inShare, int inPool );

    // inPlan: the stage the effects stand on and hang over, and its Style (VenueShow::Style as an
    // int: fireworks only out of doors, less confetti in a club).
    void Build( VenueKit& inKit, Transform& inRoot, const VenuePlan& inPlan, const VenueData& inVenue );
    // One authored effect under inMarker (a VenueFx's entity), at its origin along its +Y. Call
    // after Build (which starts over), or alone for a venue without the stock set; inVenue is the
    // chart's (its pyro), as Build's.
    void Add( VenueKit& inKit, Transform& inMarker, const VenueFx& inFx, const VenueData& inVenue );
    // Forgets the emitters (the kit deletes them).
    void Clear();
    // inGentle: Stage Lights set to no flashes (flames soften). inLowFog: 0 .. 1 of dry ice.
    void Update( double inSeconds, float inDeltaTime, bool inGentle, float inLowFog );

    // A moment: each emitter takes its Response to it (on the next Update's song time).
    void Fire( Moment inMoment );

    // How hard the flames are burning now, 0 .. 1 (the rig and the camera react).
    float Burn() const { return m_burn; }
    // True on the frame a flame burst starts.
    bool Ignited() const { return m_ignited; }
    // Emitters of a kind, stock and authored (tests, logs).
    int Count( VenueFx::Effect inKind ) const;

private:
    struct Pot
    {
        EntityHandle Flame;     // the hot core: a thin bright column
        EntityHandle Fire;      // flame particles
        EntityHandle Embers;
        EntityHandle Light;
        Vector3 Base;           // in its parent's space; the flame rises along the parent's +y
        float Size = 1.f;
        VenueFx::When Cue = VenueFx::When::Show;
        // Bursts fired by moments, on the song clock (the chart's pyro is m_bonusFx).
        std::vector<float> Fired;
        float LastBurn = 0.f;
    };

    // A CO2 jet or spark fountain: runs for Left seconds once fired.
    struct Runner
    {
        EntityHandle Emitter;
        VenueFx::Effect Kind = VenueFx::Effect::CO2;
        VenueFx::When Cue = VenueFx::When::Show;
        float Left = 0.f;
    };

    struct Cannon
    {
        EntityHandle Emitter;
        VenueFx::When Cue = VenueFx::When::Show;
        float Load = 1.f;       // a share of the salvo (a club's low ceiling gets half)
    };

    struct Shell
    {
        EntityHandle Burst;
        float At = -1.f;        // seconds until it bursts (< 0: idle)
    };

    // A set of shells that burst somewhere within Spread of Centre (its parent's space).
    struct Launcher
    {
        std::vector<Shell> Shells;
        VenueFx::When Cue = VenueFx::When::Show;
        Vector3 Centre;
        Vector3 Spread;
        uint32_t Volley = 0;
    };

    EntityHandle Emitter( VenueKit& inKit, Transform& inRoot, const char* inName, const Vector3& inPosition, const Vector3& inDirection );
    Pot MakePot( VenueKit& inKit, Transform& inParent, const Vector3& inBase, float inSize, bool inHousing, bool inGlow, const Vector3& inLightOffset );
    EntityHandle MakeJet( VenueKit& inKit, Transform& inParent, const Vector3& inBase, const Vector3& inDirection, float inSize, bool inHousing );
    EntityHandle MakeFountain( VenueKit& inKit, Transform& inParent, const Vector3& inBase, float inSize, bool inHousing );
    EntityHandle MakeCannon( VenueKit& inKit, Transform& inParent, const Vector3& inPosition, const Vector3& inAim, const Vector3& inColorA, const Vector3& inColorB, float inSize );
    Launcher MakeLauncher( VenueKit& inKit, Transform& inParent, int inShells, size_t inFirstColor, const Vector3* inColors, const Vector3& inCentre, const Vector3& inSpread, float inSize );
    void Launch( Launcher& ioLauncher, int inShells );

    std::vector<Pot> m_pots;
    std::vector<Runner> m_runners;
    std::vector<Cannon> m_cannons;
    std::vector<Launcher> m_launchers;
    EntityHandle m_lowFog;
    EntityHandle m_dust;
    std::vector<float> m_bonusFx;
    // Moments fired since the last Update.
    std::vector<Moment> m_pending;
    double m_lastSeconds = -1000.0;
    float m_burn = 0.f;
    float m_lastBurn = 0.f;
    bool m_ignited = false;
    int m_style = 0;
    // Authored effects so far (picks each one's stock colours in turn).
    uint32_t m_authored = 0;
};
