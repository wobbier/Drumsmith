#pragma once
#include "CoreGame/TrackList.h"
#include "Venue/Puppet.h"
#include "Venue/VenuePlan.h"
#include "ECS/EntityHandle.h"
#include <array>
#include <string>
#include <vector>

class Transform;
class VenueKit;

// The audience (Docs/Venue-and-Band.md): a few hundred five-piece figures on the floor in front
// of the stage. They follow the chart's crowd states ("[crowd_intense]", "[crowd_normal]",
// "[crowd_mellow]", "[crowd_realtime]") and claps ("[crowd_clap]" / "[crowd_noclap]") on the
// song's beat: idle swaying, bobbing and fist pumps, jumping with their hands up, lighters and
// phones in the air for the slow parts. "realtime" follows the player instead: a long streak
// gets them jumping, misses take the wind out of them. Pyro sets everyone off.
class Crowd
{
public:
    // The posed crowd: inCount figures over the plan's Posed areas (shared by their Heads), and the
    // crowd surfer. The plan's Mob and Clear areas are the caller's, through AddMob and KeepClear.
    void Build( VenueKit& inKit, Transform* inFloor, const VenuePlan& inPlan, const VenueData& inVenue, const std::vector<BeatData>& inBeats, float inBpm, int inCount );
    void Clear();
    // The characters the crowd is made of (People::kPeople indices): the ones the band isn't
    // using. Set before Build; empty means all of them.
    void SetModels( const std::vector<int>& inModels ) { m_models = inModels; }
    // inPerformance: 0 (the player's struggling) .. 1 (on a long streak).
    void Update( double inSeconds, float inDeltaTime, float inPerformance, bool inLift = false );

    void OnMiss();
    void OnCheer( float inAmount );
    // A crowd surfer passes overhead toward the stage while this is on (the chart's crowd-surf and
    // stage-dive shots, or now and then when it's intense); the people under them hold them up.
    void SetSurfing( bool inSurfing ) { m_surfRequested = inSurfing; }
    // Whether a crowd surfer is up, and where (venue space; the director follows them).
    bool SurferUp( Vector3& outPosition ) const
    {
        outPosition = m_surfPosition;
        return m_surfProgress >= 0.f && m_surfer.Root();
    }

    // 0 .. 1: how hyped the crowd is now (the lights and band use it).
    float Energy() const { return m_energy; }
    std::string Mood( double inSeconds ) const;
    bool Clapping( double inSeconds ) const;
    size_t Size() const { return m_people.size(); }

    // The back of the house: cheap figures (a body, a head, sometimes arms and a light, all boxes
    // that move together) filling a floor area or a tier wherever the posed crowd doesn't stand.
    // They bob, jump and put their hands or lights up with the crowd's mood. inArea: a plan's Mob
    // area (its floor height, spacing, density and facing); inMax: at most this many.
    void AddMob( VenueKit& inKit, Transform* inFloor, const VenuePlan::CrowdArea& inArea, int inMax );
    // Floor the mob leaves empty (a mixing desk, an aisle).
    void KeepClear( float inX0, float inX1, float inZ0, float inZ1 ) { m_keepClear.push_back( { inX0, inX1, inZ0, inZ1 } ); }
    size_t MobSize() const { return m_mob.size(); }

    // The house taken, one at a time, by something that pulls at it (a story's taken_<percent>
    // flags: a black hole outside the window). inShare is how much of the house has gone by
    // each moment of the song (seconds and 0 to 1, in order, straight from one to the next):
    // everyone, posed or mob, is given a moment of their own from it, the nearest the pull first
    // and a little out of order. At theirs they are dragged off their feet, arms up, let go of
    // the floor and go down the line to the pull, tumbling, then drawn out along it and thin,
    // to nothing. Empty: nobody is taken. A seek puts everyone where they should be.
    void SetTaking( const std::vector<std::pair<double, float>>& inShare );
    bool Taking() const { return !m_takenShare.empty(); }
    // Somewhere nobody flies through: within Radius of the line From..To (the floor's space).
    struct Avoid
    {
        Vector3 From;
        Vector3 To;
        float Radius = 2.5f;
    };
    // Everyone's moment and their way to inToward (the floor's space), bowed up and round
    // inAvoid (the band, the cameras). Take asks for it through NeedsTakingPlan: once, and again
    // if the song is taken back to before the first of them goes after a plan made later.
    bool NeedsTakingPlan( double inSeconds ) const;
    void PlanTaking( const Vector3& inToward, const std::vector<Avoid>& inAvoid, double inSeconds );
    // Each frame, after Update: puts whoever is going, or gone, where they are.
    void Take( const Vector3& inToward, double inSeconds );
    // How many have let go of the floor by now.
    int TakenCount( double inSeconds ) const;

private:
    struct Person
    {
        Puppet Body;
        Puppet::Pose Pose;
        float Phase = 0.f;         // seconds of lag behind the beat, and idle offsets
        float Enthusiasm = 0.5f;
        int Kind = 0;              // 0 jumper, 1 pumper, 2 swayer, 3 clapper
        int Item = 0;              // 0 nothing, 1 lighter, 2 phone
        EntityHandle ItemPiece;
        float Depth = 0.f;         // metres back from the barricade
        float DanceLane = -1.f;
    };

    struct MobFigure
    {
        EntityHandle Root;
        std::array<EntityHandle, 2> Arms;   // hanging, or up over the head
        EntityHandle Light;        // a lighter or phone: in the raised hand, hidden under the floor else
        int Model = 0;
        Vector3 Base;
        float Phase = 0.f;
        float Enthusiasm = 0.5f;
        bool Jumper = false;
        bool ArmsUp = false;
        bool LightUp = false;
    };

    // The rows of one Posed area, inCount figures at most (ioSeed runs on across areas).
    void BuildRows( VenueKit& inKit, Transform* inFloor, const VenuePlan::CrowdArea& inArea, int inCount, uint32_t& ioSeed );
    void BuildFallbackMoods();
    bool Occupied( float inX, float inZ ) const;
    void UpdateMob( double inBeat, float inSeconds, float inEnergy, bool inLightsUp, bool inClapping );

    int ModelFor( float inNoise ) const;

    // Someone's going (SetTaking), by their place in m_people and then m_mob.
    struct Leaving
    {
        float At = 1e9f;           // the song's seconds they let go of the floor at
        float Flight = 3.f;        // seconds from there to the pull
        float Seed = 0.f;
        glm::vec3 Bow{ 0.f };      // how far off the straight line they go at the widest
        glm::vec3 Feet{ 0.f };     // as they stood: the root's place, turn and size
        glm::quat Facing{ 1.f, 0.f, 0.f, 0.f };
        glm::vec3 Size{ 1.f };
        bool Moved = false;        // off their spot: to be put back if the song is
    };
    std::vector<Leaving> m_leaving;
    std::vector<std::pair<double, float>> m_takenShare;
    bool m_takingPlanned = false;
    double m_takingPlannedAt = 0.0;
    Transform* LeavingRoot( size_t inIndex );

    std::vector<int> m_models;
    std::vector<MobFigure> m_mob;
    std::vector<std::array<float, 4>> m_keepClear;
    // Where the posed crowd stands: each Posed area's rows, from its Front edge back to
    // BackDepth (the last row built), widening from its front.
    struct Rows
    {
        VenuePlan::CrowdArea Area;
        float BackDepth = 0.f;
    };
    std::vector<Rows> m_rows;

    std::vector<Person> m_people;
    std::vector<TimedCueData> m_moods;
    std::vector<TimedCueData> m_claps;
    std::vector<float> m_bonusFx;
    std::vector<BeatData> m_beats;
    std::vector<TimedCueData> m_sections;
    float m_bpm = 120.f;
    float m_energy = 0.5f;
    float m_dance = 0.f;
    float m_missDip = 0.f;
    float m_cheer = 0.f;
    uint32_t m_frame = 0;
    float m_frameTime = 1.f / 60.f;   // smoothed, for how often the back rows are posed

    // The crowd surfer: a figure carried over the heads of the first posed area, from the back
    // of its rows toward its front (the barricade, in a room). Depths from its Front edge.
    Puppet m_surfer;
    bool m_surfRequested = false;
    float m_surfProgress = -1.f;   // < 0: nobody up
    VenuePlan::CrowdArea m_surfArea;
    float m_surfAcross = 0.f;
    float m_surfFromDepth = 10.f;  // carried from here (the back of the front rows) ..
    float m_surfToDepth = 0.f;     // .. to here (just short of the barricade)
    Vector3 m_surfPosition;
    int m_surfCount = 0;
};
