#include "Venue/Crowd.h"
#include "Venue/People.generated.h"
#include "Venue/VenueKit.h"
#include "Venue/VenueDisplay.h"
#include "Venue/VenueTiming.h"
#include "Components/Transform.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    constexpr float kPi = 3.14159265f;

    struct DanceMove
    {
        float BaseLeft, TopLeft, BaseRight, TopRight, Spread, Hop;
    };
    constexpr DanceMove kDanceMoves[] = {
        { 38, 171, 46, 177, 25, 1.00f }, // both hands reaching for the ball
        { 12,  43, 68, 175, 19, 0.90f }, // one fist punching up
        { 28,  81, 17,  68, 73, 0.43f }, // elbows out, dancing low
        { 83, 169, 29,  71, 38, 0.76f }, // leading with the opposite shoulder
    };

    float Pulse( double inBeat, double inPower = 2.0 )
    {
        const double fraction = inBeat - std::floor( inBeat );
        return static_cast<float>( std::pow( 1.0 - fraction, inPower ) );
    }

    // How a back-of-the-house figure's arm hangs, or goes up (a little out to the side).
    glm::quat MobArm( int inSide, bool inUp )
    {
        const float s = inSide == 0 ? -1.f : 1.f;
        const float spread = ( inUp ? 12.f : 8.f ) * s * kPi / 180.f;
        const float raise = ( inUp ? 172.f : 5.f ) * kPi / 180.f;
        return glm::angleAxis( -raise, glm::vec3( 1.f, 0.f, 0.f ) ) * glm::angleAxis( spread, glm::vec3( 0.f, 0.f, 1.f ) );
    }


    // The crowd taken (Crowd::SetTaking). How long someone is dragged at before they let go of the
    // floor, how far they are dragged and lifted by then, and where their middle is (a share of
    // their height): they tumble about that.
    constexpr float kTakenStrain = 0.9f;
    constexpr float kTakenDrag = 0.4f;
    constexpr float kTakenLift = 0.3f;
    constexpr float kTakenHips = 0.95f;
    // How long they are drawn out to along the line by the end, and how far into the flight that
    // starts: until then they tumble.
    constexpr float kTakenStretch = 3.2f;
    constexpr float kTakenAlign = 0.42f;

    // How far down the line to the pull someone is at inU of their flight (slowly, then away),
    // and how much of their bow they have (out as they leave, held as they pass, back by the end).
    float TakenWay( float inU )
    {
        return 0.05f * inU + 0.95f * std::pow( inU, 2.6f );
    }


    float TakenBulge( float inU )
    {
        return VenueTiming::Smooth( inU / 0.22f ) * ( 1.f - VenueTiming::Smooth( ( inU - 0.5f ) / 0.5f ) );
    }


    float SegmentDistance( const glm::vec3& inPoint, const glm::vec3& inFrom, const glm::vec3& inTo )
    {
        const glm::vec3 span = inTo - inFrom;
        const float length2 = glm::dot( span, span );
        const float along = length2 < 1e-9f ? 0.f : std::clamp( glm::dot( inPoint - inFrom, span ) / length2, 0.f, 1.f );
        return glm::length( inPoint - ( inFrom + span * along ) );
    }


    // Which way someone standing at x, z in an area faces (degrees): the area's yaw, turned part
    // of the way toward its focus.
    float FacingIn( const VenuePlan::CrowdArea& inArea, float inX, float inZ )
    {
        float toward = std::atan2( inArea.Focus.x - inX, inArea.Focus.z - inZ ) * 180.f / kPi - inArea.Yaw;
        if( toward > 180.f ) toward -= 360.f;
        else if( toward < -180.f ) toward += 360.f;
        return inArea.Yaw + toward * inArea.Turn;
    }
}


int Crowd::ModelFor( float inNoise ) const
{
    if( m_models.empty() )
    {
        return static_cast<int>( inNoise * People::kCount ) % People::kCount;
    }
    return m_models[static_cast<size_t>( inNoise * static_cast<float>( m_models.size() ) ) % m_models.size()];
}


void Crowd::Clear()
{
    m_people.clear();
    m_waitingRows.clear();
    m_moods.clear();
    m_claps.clear();
    m_bonusFx.clear();
    m_beats.clear();
    m_sections.clear();
    m_energy = 0.5f;
    m_dance = 0.f;
    m_missDip = 0.f;
    m_cheer = 0.f;
    m_surfer = Puppet();
    m_surfRequested = false;
    m_surfProgress = -1.f;
    m_surfCount = 0;
    m_mob.clear();
    m_mobGroup = {};
    m_waiting.clear();
    m_keepClear.clear();
    m_rows.clear();
    m_surfArea = VenuePlan::CrowdArea();
    m_surfFromDepth = 10.f;
    m_surfToDepth = 0.f;
    m_surfAcross = 0.f;
    m_leaving.clear();
    m_takenShare.clear();
    m_takingPlanned = false;
}


void Crowd::Build( VenueKit& inKit, Transform* inFloor, const VenuePlan& inPlan, const VenueData& inVenue, const std::vector<BeatData>& inBeats, float inBpm, int inCount, bool inDeferRows )
{
    Clear();
    m_beats = inBeats;
    m_bpm = inBpm;
    m_bonusFx = inVenue.m_bonusFx;
    m_sections = inVenue.m_sections;
    for( const TimedCueData& cue : inVenue.m_crowd )
    {
        if( cue.m_name == "clap" || cue.m_name == "noclap" ) m_claps.push_back( cue );
        else m_moods.push_back( cue );
    }
    if( m_moods.empty() )
    {
        BuildFallbackMoods();
    }

    // The posed figures, shared between the Posed areas by their head counts.
    int heads = 0;
    float danceMinX = std::numeric_limits<float>::max();
    float danceMaxX = std::numeric_limits<float>::lowest();
    std::vector<const VenuePlan::CrowdArea*> posed;
    for( const VenuePlan::CrowdArea& area : inPlan.Crowd )
    {
        if( area.Type != VenuePlan::CrowdArea::Kind::Posed ) continue;
        if( area.DanceFloor )
        {
            danceMinX = std::min( danceMinX, area.MinX );
            danceMaxX = std::max( danceMaxX, area.MaxX );
        }
        posed.push_back( &area );
        heads += std::max( area.Heads, 0 );
    }
    uint32_t seed = 1;
    int given = 0;
    for( size_t i = 0; i < posed.size(); ++i )
    {
        const int count = i + 1 == posed.size() ? inCount - given
            : heads > 0 ? static_cast<int>( std::lround( static_cast<double>( inCount ) * std::max( posed[i]->Heads, 0 ) / heads ) ) : 0;
        given += count;
        // PlanHouse needs the complete footprint before the first puppet is built. Lay
        // out each area once so the shared seed advances independently of the batch size.
        const auto& area = *posed[i];
        const auto spots = area.LayRows( count, seed );
        if( spots.empty() ) continue;
        m_rows.push_back( { area, spots.back().Depth } );
        for( const auto& spot : spots )
        {
            const float lane = area.DanceFloor
                ? std::clamp( ( spot.Feet.x - danceMinX ) / std::max( 0.1f, danceMaxX - danceMinX ), 0.f, 1.f ) : -1.f;
            m_waitingRows.push_back( { spot, FacingIn( area, spot.Feet.x, spot.Feet.z ), lane } );
        }
    }
    if( !m_waitingRows.empty() )
    {
        // The crowd surfer goes up behind the front rows of the first area and is carried to
        // its front: in a room facing the stage (+z), to the barricade.
        const VenuePlan::CrowdArea& first = m_rows.front().Area;
        m_surfArea = first;
        if( first.SurfFrom > 0.f )
        {
            // (Posed rows in front of a mob: from over the mob.)
            m_surfFromDepth = first.SurfFrom;
            m_surfToDepth = first.Front == VenuePlan::CrowdArea::Edge::PlusZ ? first.MaxZ - ( inPlan.Stage.BarricadeZ - 0.6f ) : 0.f;
        }
        else if( first.Front == VenuePlan::CrowdArea::Edge::PlusZ )
        {
            m_surfFromDepth = first.MaxZ - std::min( std::max( -12.f, first.MinZ + 2.f ), first.MaxZ );
            m_surfToDepth = first.MaxZ - ( inPlan.Stage.BarricadeZ - 0.6f );
        }
        else
        {
            m_surfFromDepth = std::clamp( first.Depth() - 2.f, 0.f, 10.f );
            m_surfToDepth = 0.f;
        }
        m_people.reserve( m_waitingRows.size() );
        if( !inDeferRows ) FillRows( inKit, inFloor, m_waitingRows.size() );
    }
}


void Crowd::FillRows( VenueKit& inKit, Transform* inFloor, size_t inBudget )
{
    while( m_people.size() < m_waitingRows.size() && inBudget > 0 )
    {
        --inBudget;
        const auto& waiting = m_waitingRows[m_people.size()];
        const auto& spot = waiting.Spot;
        const uint32_t seed = spot.Seed;
        const float depth = spot.Depth;
        const Vector3& feet = spot.Feet;
        Person person;
        // Facing the stage, the singer's spot for those off to the side.
        const float yaw = waiting.Facing + ( VenueTiming::Noise( seed, 4u ) - 0.5f ) * 16.f;
        Puppet::Look look;
        look.Height = 0.9f + VenueTiming::Noise( seed, 10u ) * 0.2f;
        look.Build = 0.9f + VenueTiming::Noise( seed, 11u ) * 0.25f;
        // Full detail for the front rows only: the rest are small on screen.
        look.Far = depth > 4.5f;
        look.Skin = static_cast<uint32_t>( VenueTiming::Noise( seed, 5u ) * 1000.f );
        look.Model = ModelFor( VenueTiming::Noise( seed, 6u ) );
        person.Body.Build( inKit, inFloor, feet, yaw, look );
        person.Phase = VenueTiming::Noise( seed, 12u );
        // Keener toward the front.
        person.Enthusiasm = std::clamp( 0.25f + 0.75f * VenueTiming::Noise( seed, 13u ) + ( depth < 5.f ? 0.25f : 0.f ) - depth * 0.012f, 0.1f, 1.f );
        person.Kind = static_cast<int>( VenueTiming::Noise( seed, 14u ) * 4.f ) % 4;
        person.Depth = depth;
        person.DanceLane = waiting.DanceLane;
        const float item = VenueTiming::Noise( seed, 15u );
        person.Item = item < 0.07f ? 1 : item < 0.2f ? 2 : 0;
        if( person.Item != 0 )
        {
            const bool lighter = person.Item == 1;
            person.ItemPiece = inKit.Piece( lighter ? Moonlight::MeshType::Sphere : Moonlight::MeshType::Cube, Vector3( 0.f, -10.f, 0.f ), lighter ? Vector3( 0.05f, 0.08f, 0.05f ) : Vector3( 0.08f, 0.15f, 0.015f ),
                Vector3( 0.f, 0.f, 0.f ), person.Body.Root(), lighter ? Vector3( 4.f, 1.6f, 0.3f ) : Vector3( 1.6f, 2.f, 3.f ) );
        }
        m_people.push_back( std::move( person ) );
    }
    if( m_people.size() == m_waitingRows.size() )
    {
        m_waitingRows.clear();
        Puppet::Look look;
        look.Skin = static_cast<uint32_t>( m_people.size() );
        look.Model = ModelFor( 0.5f );
        m_surfer.Build( inKit, inFloor, Vector3( 0.f, -10.f, 0.f ), 0.f, look );
    }
}


void Crowd::BuildFallbackMoods()
{
    // No crowd states in the chart: from its sections (mellow intros, intense choruses and solos),
    // clapping through the verses; or the player's own performance when it has no sections.
    if( m_sections.empty() )
    {
        m_moods.push_back( { 0.f, "realtime" } );
        return;
    }
    m_moods.push_back( { 0.f, "mellow" } );
    for( const TimedCueData& section : m_sections )
    {
        using VenueTiming::Contains;
        const std::string& name = section.m_name;
        std::string mood = "normal";
        if( Contains( name, "chorus" ) || Contains( name, "solo" ) || Contains( name, "big" ) || Contains( name, "loud" ) ) mood = "intense";
        else if( Contains( name, "intro" ) || Contains( name, "quiet" ) || Contains( name, "spacey" ) || Contains( name, "break" ) ) mood = "mellow";
        m_moods.push_back( { section.m_time, mood } );
        m_claps.push_back( { section.m_time, Contains( name, "verse" ) || Contains( name, "pre" ) ? "clap" : "noclap" } );
    }
}


std::string Crowd::Mood( double inSeconds ) const
{
    const TimedCueData* mood = VenueTiming::CueAt( m_moods, inSeconds );
    return mood ? mood->m_name : std::string( "normal" );
}


bool Crowd::Clapping( double inSeconds ) const
{
    const TimedCueData* clap = VenueTiming::CueAt( m_claps, inSeconds );
    return clap && clap->m_name == "clap";
}


void Crowd::OnMiss()
{
    m_missDip = std::min( 1.f, m_missDip + 0.35f );
}


void Crowd::OnCheer( float inAmount )
{
    m_cheer = std::max( m_cheer, inAmount );
}


void Crowd::Update( double inSeconds, float inDeltaTime, float inPerformance, bool inLift )
{
    // (A scene venue's crowd can be all mob, with no posed figures.)
    if( m_people.empty() && m_mob.empty() )
    {
        return;
    }
    const std::string mood = Mood( inSeconds );
    const bool clapping = Clapping( inSeconds ) && mood != "intense";
    float target = 0.6f;
    if( mood == "intense" ) target = 1.f;
    else if( mood == "mellow" ) target = 0.25f;
    else if( mood == "realtime" ) target = 0.2f + 0.8f * inPerformance;
    // The player's playing sways every mood a little; pyro sends it up.
    target += 0.2f * ( inPerformance - 0.5f );
    float bonus = 0.f;
    for( float time : m_bonusFx )
    {
        if( time > inSeconds ) break;
        bonus = std::max( bonus, std::exp( -static_cast<float>( inSeconds - time ) / 1.5f ) );
    }
    m_cheer *= std::exp( -inDeltaTime * 0.8f );
    m_missDip *= std::exp( -inDeltaTime * 1.2f );
    target = std::clamp( target + 0.6f * std::max( bonus, m_cheer ) - 0.5f * m_missDip, 0.f, 1.2f );
    m_energy += ( target - m_energy ) * ( 1.f - std::exp( -inDeltaTime * 1.5f ) );
    const bool lightersUp = mood == "mellow";
    const float danceTarget = inLift || mood == "intense" || ( mood == "realtime" && inPerformance > 0.8f ) ? 1.f : 0.f;
    m_dance += ( danceTarget - m_dance ) * ( 1.f - std::exp( -std::max( 0.f, inDeltaTime ) * 5.f ) );

    double beat = 0.0;
    int measureBeat = 0;
    VenueTiming::BeatAt( m_beats, m_bpm, inSeconds, beat, measureBeat );
    const float t = static_cast<float>( inSeconds );
    ++m_frame;
    UpdateMob( beat, t, m_energy, lightersUp, clapping );

    // The crowd surfer: up at the back, carried to the barricade over six seconds or so.
    if( m_surfProgress < 0.f && m_surfRequested && m_surfer.Root() )
    {
        m_surfProgress = 0.f;
        // (Along a lane clear of the area's holes, when it has any.)
        m_surfAcross = m_surfArea.SurfLane( m_surfFromDepth, m_surfToDepth, static_cast<uint32_t>( ++m_surfCount ) );
    }
    if( m_surfProgress >= 0.f && m_surfer.Root() )
    {
        m_surfProgress += inDeltaTime / 6.5f;
        Transform& surfer = *m_surfer.Root();
        if( m_surfProgress >= 1.f )
        {
            m_surfProgress = -1.f;
            surfer.SetPosition( Vector3( 0.f, -10.f, 0.f ) );
        }
        else
        {
            const float depth = m_surfFromDepth + ( m_surfToDepth - m_surfFromDepth ) * m_surfProgress;
            const float bob = 0.12f * std::sin( t * 5.f ) + 0.06f * std::sin( t * 8.3f );
            m_surfPosition = m_surfArea.At( depth, m_surfAcross + 0.6f * std::sin( t * 0.9f ) ) + Vector3( 0.f, 2.4f + bob, 0.f );
            // Face down, head toward the front.
            const Vector3 toward = m_surfArea.Toward();
            surfer.SetPosition( m_surfPosition - toward * 0.8f );
            surfer.SetRotation( Vector3( 90.f + 8.f * std::sin( t * 3.f ), std::atan2( toward.x, toward.z ) * 180.f / kPi, 10.f * std::sin( t * 2.f ) ) );
            Puppet::Pose pose;
            pose.Arms[0].Raise = 150.f + 25.f * std::sin( t * 6.f );
            pose.Arms[1].Raise = 150.f + 25.f * std::sin( t * 6.f + 1.5f );
            pose.Arms[0].Spread = pose.Arms[1].Spread = 30.f;
            pose.Nod = -20.f;
            m_surfer.Apply( pose );
        }
    }
    // The rows further back are posed every second or third frame (in turns) when the frame rate
    // is high enough that they still move at 60 a second or better; at 60 fps everyone is posed
    // every frame, or the back of the room visibly steps. Far figures are small, and posing is
    // most of the crowd's cost.
    m_frameTime += ( std::clamp( inDeltaTime, 0.001f, 0.1f ) - m_frameTime ) * 0.05f;
    const uint32_t spare = static_cast<uint32_t>( std::clamp( ( 1.f / 60.f ) / m_frameTime + 0.15f, 1.f, 3.f ) );
    for( size_t index = 0; index < m_people.size(); ++index )
    {
        Person& person = m_people[index];
        const uint32_t stride = person.Depth > 16.f ? spare : person.Depth > 8.f ? std::min( spare, 2u ) : 1u;
        if( ( m_frame + static_cast<uint32_t>( index ) ) % stride != 0 )
        {
            continue;
        }
        // Under the crowd surfer: hands up holding them.
        bool carrying = false;
        if( m_surfProgress >= 0.f && person.Body.Root() )
        {
            const Vector3 feet = person.Body.Root()->GetPosition();
            const float dx = feet.x - m_surfPosition.x;
            const float dz = feet.z - m_surfPosition.z;
            carrying = dx * dx + dz * dz < 1.3f;
        }
        Puppet::Pose& pose = person.Pose;
        pose = Puppet::Pose();
        // Everyone's a little behind the beat, by their own amount.
        const double myBeat = beat - person.Phase * 0.12;
        const float pulse = Pulse( myBeat );
        const float energy = std::clamp( m_energy * ( 0.55f + 0.7f * person.Enthusiasm ), 0.f, 1.3f );
        const float wobble = std::sin( t * ( 0.7f + person.Phase * 0.5f ) + person.Phase * 20.f );
        pose.Nod = -6.f + ( 2.f + 18.f * energy ) * pulse;
        pose.HeadTurn = 8.f * wobble;
        pose.Side = 3.f * wobble;
        auto& left = pose.Arms[0];
        auto& right = pose.Arms[1];
        left.Raise = right.Raise = 6.f;
        left.Spread = right.Spread = 8.f;
        if( carrying )
        {
            left.Raise = right.Raise = 172.f;
            left.Spread = right.Spread = 12.f;
            left.Elbow = right.Elbow = 15.f + 10.f * wobble;
            pose.Nod = -25.f;
        }
        else if( m_missDip > 0.4f && energy < 0.8f )
        {
            // Disappointed: arms down, leaning back.
            pose.Lean = -6.f * m_missDip;
            pose.Nod = 8.f * m_missDip;
        }
        else if( !lightersUp && person.Item == 2 && energy > 0.7f && person.Enthusiasm > 0.5f )
        {
            // Filming it on their phone.
            right.Raise = 125.f;
            right.Spread = 6.f;
            right.Elbow = 35.f;
            pose.Nod = -4.f;
        }
        else if( lightersUp && person.Item != 0 )
        {
            // One arm up with the light, swaying to the half-time.
            right.Raise = 160.f;
            right.Spread = 12.f;
            right.Elbow = 15.f;
            pose.Side = 9.f * std::sin( static_cast<float>( myBeat ) * kPi * 0.5f );
        }
        else if( clapping && person.Kind != 0 )
        {
            // Hands meeting on the beat, over their heads for the keen ones.
            const float clap = Pulse( myBeat, 5.0 );
            const float raise = person.Enthusiasm > 0.6f ? 150.f : 85.f;
            left.Raise = right.Raise = raise;
            left.Spread = right.Spread = -14.f + 30.f * ( 1.f - clap );
            left.Elbow = right.Elbow = 30.f;
            pose.Crouch = 0.03f * pulse;
        }
        else if( energy > 0.75f )
        {
            // Jumping, hands up.
            if( person.Kind == 0 || person.Kind == 3 || energy > 1.f )
            {
                const double hop = myBeat - std::floor( myBeat );
                pose.Offset.y = 0.32f * person.Enthusiasm * std::max( 0.f, static_cast<float>( std::sin( hop * kPi ) ) );
            }
            else
            {
                pose.Crouch = 0.07f * pulse;
            }
            left.Raise = 150.f + 20.f * pulse;
            right.Raise = 155.f + 20.f * pulse;
            left.Spread = right.Spread = 18.f;
            left.Elbow = right.Elbow = 25.f * ( 1.f - pulse );
            if( person.Kind == 2 )
            {
                // Horns up, one arm.
                left.Raise = 20.f;
                left.Elbow = 60.f;
            }
        }
        else if( energy > 0.4f )
        {
            // Bobbing; the pumpers punch the air on the beat.
            pose.Crouch = 0.05f * pulse * energy;
            if( person.Kind == 1 || ( person.Kind == 0 && person.Enthusiasm > 0.7f ) )
            {
                right.Raise = 120.f + 45.f * pulse;
                right.Spread = 10.f;
                right.Elbow = 70.f * ( 1.f - pulse );
            }
            else if( person.Kind == 2 )
            {
                pose.Side = 7.f * std::sin( static_cast<float>( myBeat ) * kPi * 0.5f );
                left.Raise = right.Raise = 10.f;
            }
        }
        else
        {
            // Standing about.
            left.Elbow = right.Elbow = person.Kind == 3 ? 100.f : 15.f;
            left.Raise = right.Raise = person.Kind == 3 ? 25.f : 4.f;
            pose.Side = 4.f * wobble;
        }
        if( person.DanceLane >= 0.f && m_dance > 0.01f && !carrying )
        {
            // One side answers the other on alternate beats; every fourth bar both jump together.
            const DanceMove& move = kDanceMoves[person.Kind];
            const float lane = person.DanceLane;
            const bool together = ( static_cast<int>( std::floor( std::max( 0., beat ) / 4. ) ) % 4 ) == 3;
            const double count = ( myBeat - ( together ? 0. : ( lane < 0.5f ? 0. : 1. ) + 0.30 * lane ) ) / ( together ? 1. : 2. );
            const float p = static_cast<float>( count - std::floor( count ) );
            const float air = std::clamp( p / ( together ? 0.72f : 0.39f ), 0.f, 1.f );
            const float jump = 4.f * air * ( 1.f - air );
            const float wind = std::max( 0.f, 1.f - std::abs( p - 0.86f ) / 0.14f );
            const float lean = lane < 0.5f ? 1.f : -1.f;
            const auto mix = [this]( float base, float hot ) { return base + m_dance * ( hot - base ); };
            pose.Offset.y = mix( pose.Offset.y, jump * ( 0.28f + 0.28f * person.Enthusiasm ) * ( together ? 1.f : move.Hop ) );
            pose.Crouch = mix( pose.Crouch, 0.17f * wind );
            pose.Side = mix( pose.Side, lean * ( 5.f + 12.f * jump ) );
            pose.Offset.x += m_dance * lean * jump * 0.11f;
            pose.Lean = mix( pose.Lean, 18.f * wind - 9.f * jump );
            pose.Turn = mix( pose.Turn, lean * ( 6.f + move.Spread * 0.35f * jump ) );
            const float thrust = jump * ( 0.86f + 0.14f * person.Enthusiasm );
            left.Raise = mix( left.Raise, move.BaseLeft + ( move.TopLeft - move.BaseLeft ) * thrust - 10.f * wind );
            right.Raise = mix( right.Raise, move.BaseRight + ( move.TopRight - move.BaseRight ) * thrust - 10.f * wind );
            left.Spread = mix( left.Spread, move.Spread * ( 1.f - 0.35f * jump ) );
            right.Spread = mix( right.Spread, move.Spread * ( 0.8f - 0.3f * jump ) );
        }
        person.Body.Apply( pose );
        if( person.ItemPiece )
        {
            Transform& item = person.ItemPiece->GetComponent<Transform>();
            const bool filming = !lightersUp && person.Item == 2 && energy > 0.7f && person.Enthusiasm > 0.5f && !carrying;
            if( ( lightersUp && energy <= 1.f ) || filming )
            {
                // At the raised hand (root space; the root carries the figure's scale).
                const glm::vec3 hand = person.Body.Hand( 1 ) / person.Body.Scale();
                item.SetPosition( Vector3( hand + glm::vec3( 0.f, 0.08f, 0.f ) ) );
                const float flicker = person.Item == 1 ? 0.8f + 0.2f * std::sin( t * 23.f + person.Phase * 50.f ) : 1.f;
                // Now and then a photo: a flash for a frame or two.
                const bool flash = filming && VenueTiming::Noise( static_cast<uint32_t>( t * 8.f ), static_cast<uint32_t>( index ) ) < 0.012f;
                const Vector3 glow = person.Item == 1 ? Vector3( 4.f, 1.6f, 0.3f ) * flicker : flash ? Vector3( 40.f, 40.f, 40.f ) : Vector3( 1.6f, 2.f, 3.f );
                VenueKit::SetColor( person.ItemPiece, Vector3( 0.f, 0.f, 0.f ), glow );
            }
            else
            {
                item.SetPosition( Vector3( 0.f, -10.f, 0.f ) );
            }
        }
    }
}


bool Crowd::Occupied( float inX, float inZ ) const
{
    // The posed crowd's rows, widening toward the back as Build lays them out (but not over the
    // holes in them, or past the outline of a shaped area: a mob may fill what they leave).
    for( const Rows& rows : m_rows )
    {
        const VenuePlan::CrowdArea& area = rows.Area;
        const float depth = area.DepthOf( inX, inZ );
        if( depth < rows.BackDepth + 0.4f && depth > -0.4f && area.Holds( inX, inZ ) )
        {
            if( std::fabs( area.AcrossOf( inX, inZ ) ) < std::min( area.HalfAcross(), area.FrontHalfWidth + depth * area.Widen ) + 0.4f )
            {
                return true;
            }
        }
    }
    for( const std::array<float, 4>& area : m_keepClear )
    {
        if( inX > area[0] && inX < area[1] && inZ > area[2] && inZ < area[3] )
        {
            return true;
        }
    }
    return false;
}


void Crowd::PlanHouse( const VenuePlan& inPlan, float inScale )
{
    for( const auto& area : inPlan.Crowd )
    {
        if( area.Type == VenuePlan::CrowdArea::Kind::Clear ) m_keepClear.push_back( { area.MinX, area.MaxX, area.MinZ, area.MaxZ } );
    }
    for( auto area : inPlan.Crowd )
    {
        if( area.Type != VenuePlan::CrowdArea::Kind::Mob ) continue;
        if( inScale > 1.f ) area.Spacing = std::max( area.Spacing / std::sqrt( inScale ), 0.3f );
        // Thin evenly so a cap leaves the whole house occupied. Base the next seed on the
        // accepted count, independent of how many have already been instanced.
        const int cap = static_cast<int>( area.Heads * inScale );
        if( cap <= 0 ) continue;
        const uint32_t firstSeed = static_cast<uint32_t>( m_waiting.size() ) * 7919u + static_cast<uint32_t>( std::fabs( area.MaxZ * 31.f + area.FloorY * 7.f ) ) + 17u;
        const auto spots = area.MobSpots( firstSeed, [this]( float x, float z ) { return Occupied( x, z ); } );
        if( spots.empty() ) continue;
        const float keep = std::min( 1.f, static_cast<float>( cap ) / static_cast<float>( spots.size() ) );
        int added = 0;
        for( const auto& [spot, seed] : spots )
        {
            if( VenueTiming::Noise( seed, 20u ) >= keep ) continue;
            m_waiting.push_back( { Vector3( spot.x, area.FloorY, spot.z ), FacingIn( area, spot.x, spot.z ), seed } );
            if( ++added >= cap ) break;
        }
    }
    m_mob.reserve( m_waiting.size() );
}


bool Crowd::FillHouse( VenueKit& inKit, Transform& inFloor, size_t inBudget )
{
    if( !m_waitingRows.empty() )
    {
        // Each puppet needs several independently posed parts. Keep their last batch
        // and the first large batch of background figures on separate frames.
        if( !inBudget ) return false;
        const bool all = inBudget == SIZE_MAX;
        // A 48-person slice has room for eight fully posed puppets. Scale
        // those rows with the same bounded catch-up budget as the stands.
        FillRows( inKit, &inFloor, all ? inBudget : std::max<size_t>( 1, inBudget / 6 ) );
        if( !all ) return m_waitingRows.empty() && m_waiting.empty();
    }
    while( m_mob.size() < m_waiting.size() && inBudget > 0 )
    {
        --inBudget;
        const auto& spot = m_waiting[m_mob.size()];
        const uint32_t seed = spot.Seed;
        MobFigure figure;
        figure.Base = spot.Feet;
        figure.Phase = VenueTiming::Noise( seed, 24u );
        figure.Enthusiasm = 0.2f + 0.7f * VenueTiming::Noise( seed, 25u );
        figure.Jumper = VenueTiming::Noise( seed, 26u ) < 0.45f;
        // Removing a child preserves sibling order. A flat floor with 5,000 people would
        // repeatedly scan and compact that entire list at teardown. Keep the groups small
        // and at identity so Take and UpdateMob continue to work in the floor's coordinates.
        constexpr size_t kGroupSize = 64;
        if( m_mob.size() % kGroupSize == 0 )
        {
            m_mobGroup = inKit.Group( "Crowd section", &inFloor );
        }
        if( m_mobGroup ) figure.Root = inKit.Group( "Mob", &m_mobGroup->GetComponent<Transform>(), figure.Base );
        if( !figure.Root )
        {
            m_waiting.clear();
            return true;
        }
        Transform* root = &figure.Root->GetComponent<Transform>();
        root->SetRotation( Vector3( 0.f, spot.Facing + ( VenueTiming::Noise( seed, 27u ) - 0.5f ) * 20.f, 0.f ) );
        const float height = 0.9f + VenueTiming::Noise( seed, 28u ) * 0.2f;
        const float build = 0.9f + VenueTiming::Noise( seed, 29u ) * 0.25f;
        root->SetScale( Vector3( height * build, height, height * build ) );
        // The body in one piece; the arms hang, and go up as the mood has them (UpdateMob).
        const std::string& skin = VenueKit::Skin( static_cast<uint32_t>( VenueTiming::Noise( seed, 30u ) * 1000.f ) );
        figure.Model = ModelFor( VenueTiming::Noise( seed, 31u ) );
        const People::Person& person = People::kPeople[figure.Model];
        inKit.Part( person.Body, root, "Body", skin );
        for( int side = 0; side < 2; ++side )
        {
            figure.Arms[side] = inKit.Part( person.Arms[side][1], root, "Arm", skin );
            if( figure.Arms[side] )
            {
                Transform& arm = figure.Arms[side]->GetComponent<Transform>();
                arm.SetPosition( Vector3( person.Shoulders[side] ) );
                arm.SetRotation( Quaternion( MobArm( side, false ) ) );
            }
        }
        const float item = VenueTiming::Noise( seed, 33u );
        if( !figure.Jumper && item < 0.35f )
        {
            const bool lighter = item < 0.12f;
            figure.Light = inKit.Box( Vector3( 0.f, -10.f, 0.f ), lighter ? Vector3( 0.05f, 0.08f, 0.05f ) : Vector3( 0.08f, 0.14f, 0.02f ), Vector3( 0.f, 0.f, 0.f ), root,
                lighter ? Vector3( 4.f, 1.6f, 0.3f ) : Vector3( 1.6f, 2.f, 3.f ) );
        }
        m_mob.push_back( figure );
    }
    if( m_mob.size() < m_waiting.size() ) return false;
    m_waiting.clear();
    return true;
}


void Crowd::UpdateMob( double inBeat, float inSeconds, float inEnergy, bool inLightsUp, bool inClapping )
{
    for( MobFigure& figure : m_mob )
    {
        const double myBeat = inBeat - figure.Phase * 0.15;
        const float pulse = Pulse( myBeat );
        const float energy = std::clamp( inEnergy * ( 0.5f + 0.7f * figure.Enthusiasm ), 0.f, 1.3f );
        Vector3 offset( 0.f, 0.f, 0.f );
        bool armsUp = false;
        bool lightUp = false;
        if( inLightsUp )
        {
            // Swaying to the half-time, the lights up.
            offset.x = 0.07f * std::sin( static_cast<float>( myBeat ) * kPi * 0.5f + figure.Phase * 3.f );
            lightUp = static_cast<bool>( figure.Light );
            armsUp = lightUp;
        }
        else if( inClapping && figure.Enthusiasm > 0.5f )
        {
            armsUp = true;
            offset.y = -0.03f * pulse;
        }
        else if( energy > 0.75f )
        {
            if( figure.Jumper )
            {
                const double hop = myBeat - std::floor( myBeat );
                offset.y = 0.26f * figure.Enthusiasm * std::max( 0.f, static_cast<float>( std::sin( hop * kPi ) ) );
            }
            else
            {
                offset.y = -0.06f * pulse;
            }
            armsUp = true;
        }
        else if( energy > 0.4f )
        {
            offset.y = -0.05f * pulse * energy;
            armsUp = !figure.Jumper && figure.Enthusiasm > 0.6f && pulse > 0.45f;
        }
        else
        {
            offset.x = 0.03f * std::sin( inSeconds * ( 0.6f + figure.Phase * 0.5f ) + figure.Phase * 20.f );
        }
        figure.Root->GetComponent<Transform>().SetPosition( figure.Base + offset );
        if( armsUp != figure.ArmsUp )
        {
            // Both arms for the jumpers, the right for the rest.
            figure.ArmsUp = armsUp;
            for( int side = figure.Jumper ? 0 : 1; side < 2; ++side )
            {
                if( figure.Arms[side] ) figure.Arms[side]->GetComponent<Transform>().SetRotation( Quaternion( MobArm( side, armsUp ) ) );
            }
        }
        if( lightUp != figure.LightUp && figure.Light )
        {
            // In the raised right hand (the root's space, which carries the figure's scale).
            figure.LightUp = lightUp;
            const People::Person& person = People::kPeople[figure.Model];
            const glm::vec3 hand = person.Shoulders[1] + MobArm( 1, true ) * glm::vec3( 0.f, -person.ArmLength - 0.08f, 0.f );
            figure.Light->GetComponent<Transform>().SetPosition( lightUp ? Vector3( hand ) : Vector3( 0.f, -10.f, 0.f ) );
        }
    }
}


void Crowd::SetTaking( const std::vector<std::pair<double, float>>& inShare )
{
    m_takenShare = inShare;
    m_takingPlanned = false;
    m_leaving.clear();
}


Transform* Crowd::LeavingRoot( size_t inIndex )
{
    if( inIndex < m_people.size() )
    {
        return m_people[inIndex].Body.Root();
    }
    MobFigure& figure = m_mob[inIndex - m_people.size()];
    return figure.Root ? &figure.Root->GetComponent<Transform>() : nullptr;
}


bool Crowd::NeedsTakingPlan( double inSeconds ) const
{
    if( m_takenShare.empty() || ( m_people.empty() && m_mob.empty() ) )
    {
        return false;
    }
    // (Planned with the song already past the first of them: the cameras it went round may not
    // have been the ones that were there. Again, once the song is back before that.)
    const double first = m_takenShare.front().first;
    return !m_takingPlanned || ( m_takingPlannedAt > first && inSeconds < first - 1.0 );
}


void Crowd::PlanTaking( const Vector3& inToward, const std::vector<Avoid>& inAvoid, double inSeconds )
{
    m_takingPlanned = true;
    m_takingPlannedAt = inSeconds;
    const size_t count = m_people.size() + m_mob.size();
    // (Whoever was off their spot under the last plan is put back on it first: Take has their place.)
    for( size_t i = 0; i < m_leaving.size() && i < count; ++i )
    {
        m_leaving[i].At = 1e9f;
    }
    if( m_leaving.size() == count )
    {
        Take( inToward, -1e6 );
    }
    m_leaving.assign( count, Leaving() );
    if( count == 0 )
    {
        return;
    }
    const glm::vec3 pull = inToward.InternalVector;
    glm::vec3 middle( 0.f );
    for( size_t i = 0; i < count; ++i )
    {
        Leaving& leaving = m_leaving[i];
        if( i < m_people.size() )
        {
            Transform* root = m_people[i].Body.Root();
            if( root )
            {
                leaving.Feet = root->GetPosition().InternalVector;
                leaving.Facing = root->GetRotation().InternalQuat;
                leaving.Size = root->GetScale().InternalVector;
            }
        }
        else
        {
            const MobFigure& figure = m_mob[i - m_people.size()];
            leaving.Feet = figure.Base.InternalVector;
            if( figure.Root )
            {
                const Transform& root = figure.Root->GetComponent<Transform>();
                leaving.Facing = root.GetRotation().InternalQuat;
                leaving.Size = root.GetScale().InternalVector;
            }
        }
        leaving.Seed = VenueTiming::Noise( static_cast<uint32_t>( i ), 40u );
        leaving.Flight = 2.6f + 1.4f * VenueTiming::Noise( static_cast<uint32_t>( i ), 43u );
        middle += leaving.Feet;
    }
    middle /= static_cast<float>( count );
    // The order: whoever is nearest what pulls goes first, give or take a few metres.
    const glm::vec3 facing = glm::normalize( pull - middle );
    std::vector<std::pair<float, size_t>> order;
    order.reserve( count );
    for( size_t i = 0; i < count; ++i )
    {
        const float exposure = glm::dot( m_leaving[i].Feet - middle, facing ) + ( VenueTiming::Noise( static_cast<uint32_t>( i ), 41u ) - 0.5f ) * 12.f;
        order.push_back( { -exposure, i } );
    }
    std::sort( order.begin(), order.end() );
    // When the share of the house that has gone passes someone's place in that order: their moment.
    const auto momentOf = [this]( float inShare ) {
        for( size_t k = 1; k < m_takenShare.size(); ++k )
        {
            const auto& [t0, v0] = m_takenShare[k - 1];
            const auto& [t1, v1] = m_takenShare[k];
            if( inShare >= v0 && inShare < v1 )
            {
                return static_cast<float>( t0 + ( t1 - t0 ) * static_cast<double>( ( inShare - v0 ) / std::max( v1 - v0, 1e-6f ) ) );
            }
        }
        return 1e9f;
    };
    // How far someone going this way comes inside what they must not fly through, summed along
    // it (0: clear). Their first moments don't count: who starts inside one can only leave.
    const auto shortOf = [&]( const Leaving& inLeaving, const glm::vec3& inBow ) {
        const glm::vec3 from = inLeaving.Feet + glm::vec3( 0.f, kTakenHips * inLeaving.Size.y + kTakenLift, 0.f );
        glm::vec3 to = pull - from;
        const float distance = glm::length( to );
        to /= std::max( distance, 1e-3f );
        const float reach = 0.97f * distance;
        float total = 0.f;
        glm::vec3 last = from;
        for( int step = 6; step <= 120; ++step )
        {
            const float u = static_cast<float>( step ) / 160.f;
            const glm::vec3 centre = from + to * ( reach * TakenWay( u ) ) + inBow * TakenBulge( u );
            if( glm::distance( centre, last ) < 1.1f )
            {
                continue;
            }
            last = centre;
            const float weigh = std::clamp( ( u - 0.05f ) / 0.12f, 0.f, 1.f );
            for( const Avoid& avoid : inAvoid )
            {
                const float d = SegmentDistance( centre, avoid.From.InternalVector, avoid.To.InternalVector );
                const float need = avoid.Radius + 0.9f;
                if( d < need )
                {
                    total += ( need - d ) * weigh;
                }
            }
        }
        return total;
    };
    for( size_t rank = 0; rank < count; ++rank )
    {
        const size_t i = order[rank].second;
        Leaving& leaving = m_leaving[i];
        leaving.At = momentOf( ( static_cast<float>( rank ) + 0.15f + 0.7f * VenueTiming::Noise( static_cast<uint32_t>( i ), 42u ) ) / static_cast<float>( count ) );
        if( leaving.At > 1e8f || inAvoid.empty() || shortOf( leaving, glm::vec3( 0.f ) ) <= 0.f )
        {
            continue;
        }
        // The way round: the smallest bow, up or to a side (never down: there is a floor), that
        // clears everything, or the best there is.
        const glm::vec3 to = glm::normalize( pull - leaving.Feet );
        glm::vec3 side = glm::cross( to, glm::vec3( 0.f, 1.f, 0.f ) );
        side = glm::length( side ) < 1e-3f ? glm::vec3( 1.f, 0.f, 0.f ) : glm::normalize( side );
        const glm::vec3 up = glm::cross( side, to );
        float cost = 1e18f;
        for( float wide : { 2.5f, 4.f, 6.f, 8.5f, 11.f, 14.f, 18.f, 23.f } )
        {
            for( int k = 0; k < 6; ++k )
            {
                const float turn = ( 15.f + 30.f * static_cast<float>( k ) ) * kPi / 180.f;
                const glm::vec3 bow = ( side * std::cos( turn ) + up * std::sin( turn ) ) * wide;
                const float c = shortOf( leaving, bow ) * 200.f + wide;
                if( c < cost )
                {
                    cost = c;
                    leaving.Bow = bow;
                }
            }
            if( cost < wide + 1.f )
            {
                break;
            }
        }
    }
}


int Crowd::TakenCount( double inSeconds ) const
{
    int taken = 0;
    for( const Leaving& leaving : m_leaving )
    {
        if( static_cast<double>( leaving.At ) <= inSeconds ) ++taken;
    }
    return taken;
}


void Crowd::Take( const Vector3& inToward, double inSeconds )
{
    if( m_leaving.size() != m_people.size() + m_mob.size() )
    {
        return;
    }
    const float now = static_cast<float>( inSeconds );
    const glm::vec3 pull = inToward.InternalVector;
    const glm::vec3 kUp( 0.f, 1.f, 0.f );
    for( size_t i = 0; i < m_leaving.size(); ++i )
    {
        Leaving& leaving = m_leaving[i];
        const float since = now - leaving.At;
        if( since < -kTakenStrain && !leaving.Moved )
        {
            continue;
        }
        Transform* root = LeavingRoot( i );
        if( !root )
        {
            continue;
        }
        // Returning to any earlier point in the flight must bring this figure back.
        VenueDisplay::SetShown( root->Parent, since < leaving.Flight );
        if( since >= leaving.Flight )
        {
            leaving.Moved = true;
            continue;
        }
        const bool posed = i < m_people.size();
        MobFigure* figure = posed ? nullptr : &m_mob[i - m_people.size()];
        if( since < -kTakenStrain )
        {
            // Back on their spot (the song was taken back): as they stood.
            leaving.Moved = false;
            root->SetPosition( Vector3( leaving.Feet ) );
            root->SetRotation( Quaternion( leaving.Facing ) );
            root->SetScale( Vector3( leaving.Size ) );
            if( figure )
            {
                figure->ArmsUp = false;
                for( int side = 0; side < 2; ++side )
                {
                    if( figure->Arms[side] ) figure->Arms[side]->GetComponent<Transform>().SetRotation( Quaternion( MobArm( side, false ) ) );
                }
            }
            continue;
        }
        leaving.Moved = true;
        const float hips = kTakenHips * leaving.Size.y;
        const glm::vec3 stood = leaving.Feet + glm::vec3( 0.f, hips, 0.f );
        glm::vec3 to = pull - stood;
        const float distance = glm::length( to );
        to /= std::max( distance, 1e-3f );
        glm::vec3 flat( to.x, 0.f, to.z );
        flat = glm::length( flat ) < 1e-3f ? glm::vec3( 0.f, 0.f, 1.f ) : glm::normalize( flat );
        // Dragged at: leaning into it, heels sliding, shaking harder until the floor lets go.
        const float strain = std::clamp( 1.f + since / kTakenStrain, 0.f, 1.f );
        const float drag = strain * strain;
        const glm::vec3 give = flat * ( kTakenDrag * drag ) + kUp * ( kTakenLift * drag );
        const glm::quat lean = glm::angleAxis( 0.5f * drag, glm::normalize( glm::cross( kUp, flat ) ) );
        glm::vec3 middle = stood + give;
        glm::quat turned = lean * leaving.Facing;
        glm::vec3 size = leaving.Size;
        if( since < 0.f )
        {
            const float t = now * 43.f + leaving.Seed * 60.f;
            middle += glm::vec3( std::sin( t ), std::sin( t * 1.13f + 2.f ), std::sin( t * 0.91f + 4.f ) ) * ( 0.035f * drag );
        }
        else
        {
            // Gone: down the line to what pulls, bowing round what is in the way, tumbling; then
            // turned along the line and drawn out long and thin, to nothing as they get there.
            const float u = std::min( since / leaving.Flight, 1.f );
            middle += to * ( 0.97f * distance * TakenWay( u ) ) + leaving.Bow * TakenBulge( u );
            const glm::vec3 axis = glm::normalize( glm::vec3( std::sin( leaving.Seed * 37.f ), 0.35f * std::cos( leaving.Seed * 53.f ), std::cos( leaving.Seed * 37.f ) ) );
            const float spin = ( 2.2f + 2.6f * leaving.Seed ) * since * std::min( 1.f, 0.35f + since / 0.8f );
            turned = glm::angleAxis( spin, axis ) * turned;
            const float align = VenueTiming::Smooth( ( u - kTakenAlign ) / 0.3f );
            if( align > 0.f )
            {
                // Head first or feet first, as the tumble has them.
                const glm::vec3 spine = turned * kUp;
                const glm::quat along = Puppet::FromTo( spine, glm::dot( spine, to ) >= 0.f ? to : -to ) * turned;
                turned = glm::slerp( turned, along, align );
            }
            const float end = std::max( 0.f, ( u - 0.85f ) / 0.15f );
            const float across = std::max( ( 1.f - 0.9f * std::pow( u, 1.5f ) ) * ( 1.f - 0.97f * end ), 0.002f );
            const float length = std::max( ( 1.f + ( kTakenStretch - 1.f ) * u * u * align ) * ( 1.f - 0.95f * end ), 0.02f );
            size = leaving.Size * glm::vec3( across, length, across );
        }
        // (The root is at the feet: they turn about their middle.)
        root->SetRotation( Quaternion( turned ) );
        root->SetScale( Vector3( size ) );
        root->SetPosition( Vector3( middle - turned * glm::vec3( 0.f, hips * size.y / std::max( leaving.Size.y, 1e-3f ), 0.f ) ) );
        // Arms up, clutching at the air.
        const float t = now + leaving.Seed * 20.f;
        if( posed )
        {
            Puppet::Pose pose;
            pose.Lean = -14.f;
            pose.Nod = -22.f;
            pose.Arms[0].Raise = 150.f + 28.f * std::sin( t * 9.1f );
            pose.Arms[1].Raise = 142.f + 34.f * std::sin( t * 7.7f + 1.9f );
            pose.Arms[0].Spread = 30.f + 22.f * std::sin( t * 6.3f + 0.7f );
            pose.Arms[1].Spread = 34.f + 20.f * std::sin( t * 5.9f + 2.6f );
            pose.Arms[0].Elbow = 28.f + 22.f * std::sin( t * 8.2f + 3.1f );
            pose.Arms[1].Elbow = 30.f + 24.f * std::sin( t * 7.1f + 0.4f );
            m_people[i].Body.Apply( pose );
        }
        else
        {
            figure->ArmsUp = true;
            for( int side = 0; side < 2; ++side )
            {
                if( figure->Arms[side] )
                {
                    const glm::quat wave = glm::angleAxis( 0.35f * std::sin( t * ( 7.f + 1.7f * static_cast<float>( side ) ) + static_cast<float>( side ) * 2.f ), glm::vec3( 0.f, 0.f, 1.f ) );
                    figure->Arms[side]->GetComponent<Transform>().SetRotation( Quaternion( wave * MobArm( side, true ) ) );
                }
            }
        }
    }
}
