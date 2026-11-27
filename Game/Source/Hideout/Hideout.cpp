#include "Hideout/Hideout.h"
#include "CLog.h"
#include "Dementia.h"
#include "Components/Camera.h"
#include "Components/Lighting/Light.h"
#include "Components/Graphics/Mesh.h"
#include "Components/Graphics/Model.h"
#include "Components/Graphics/PostProcess.h"
#include "Components/Graphics/TextRenderer.h"
#include "Materials/StandardMaterial.h"
#include "Venue/People.generated.h"
#include "Venue/VenuePlan.h"
#include "Components/Hideout/HideoutMarkers.h"
#include "Components/Transform.h"
#include "Config/PlayerProfile.h"
#include "Core/CommandLine.h"
#include "CoreGame/GigSession.h"
#include "CoreGame/LessonPatterns.h"
#include "CoreGame/Progression.h"
#include "CoreGame/TrackList.h"
#include "Cores/UI/RmlUiCore.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/Input.h"
#include "Window/IWindow.h"
#include "File.h"
#include "Global/TrackRadio.h"
#include "Events/SceneEvents.h"
#include "UI/UIModelUtils.h"
#include "World/SceneSerializer.h"
#include "World/SceneStreaming.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <functional>

namespace
{
    const char* KindName( int inKind )
    {
        static const char* kNames[] = { "PLAY", "PRACTICE", "RADIO", "DLC", "RECORDS", "SETTINGS", "GIGS", "EXIT", "WISHLIST" };
        return inKind >= 0 && inKind < static_cast<int>( std::size( kNames ) ) ? kNames[inKind] : "";
    }


    // What the label's second line says the station is.
    const char* KindHint( int inKind )
    {
        static const char* kHints[] = { "The kit: play a song", "The practice pad: lessons", "The radio", "The laptop: more songs",
            "The wall: your records", "The mixer: settings", "The board: gigs", "Leave", "The gear still to come" };
        return inKind >= 0 && inKind < static_cast<int>( std::size( kHints ) ) ? kHints[inKind] : "";
    }


    Vector3 Lerp( const Vector3& a, const Vector3& b, float t )
    {
        return Vector3( a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t, a.z + ( b.z - a.z ) * t );
    }


    float Distance( const Vector3& a, const Vector3& b )
    {
        const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return std::sqrt( dx * dx + dy * dy + dz * dz );
    }


    // Euler degrees (pitch, yaw, 0) that point a camera's local +Z from inEye at inTarget (as
    // Tools/Venues/venuegen.py look_rotation; positive pitch looks down).
    Vector3 LookRotation( const Vector3& inEye, const Vector3& inTarget )
    {
        const float dx = inTarget.x - inEye.x, dy = inTarget.y - inEye.y, dz = inTarget.z - inEye.z;
        const float horizontal = std::sqrt( dx * dx + dz * dz );
        constexpr float kDegrees = 57.29578f;
        return Vector3( std::atan2( -dy, horizontal ) * kDegrees, std::atan2( dx, dz ) * kDegrees, 0.f );
    }


    // A vertical field of view framed for 16:9, widened for a narrower window so the room is as
    // wide as it was meant to be (a tall window shows more floor and ceiling instead of less room).
    float FitToWindow( float inVerticalDegrees )
    {
        IWindow* window = GetEngine().GetWindow();
        const Vector2 size = window ? window->GetSize() : Vector2( 16.f, 9.f );
        const float aspect = size.y > 1.f ? size.x / size.y : 16.f / 9.f;
        constexpr float kDesigned = 16.f / 9.f;
        if( aspect >= kDesigned )
        {
            return inVerticalDegrees;
        }
        constexpr float kRadians = 0.01745329f;
        const float halfWide = std::atan( std::tan( inVerticalDegrees * 0.5f * kRadians ) * kDesigned );
        return std::min( 100.f, 2.f * std::atan( std::tan( halfWide ) / aspect ) / kRadians );
    }


    std::string Percent( float inValue )
    {
        char text[24];
        std::snprintf( text, sizeof( text ), "%.2f%%", inValue );
        return text;
    }


    // Seconds since midnight on the player's own clock.
    double LocalSeconds()
    {
        const auto now = std::chrono::system_clock::now();
        const std::time_t seconds = std::chrono::system_clock::to_time_t( now );
        std::tm local{};
#if USING( ME_PLATFORM_WINDOWS )
        localtime_s( &local, &seconds );
#else
        localtime_r( &seconds, &local );
#endif
        const double fraction = std::chrono::duration<double>( now.time_since_epoch() ).count();
        return local.tm_hour * 3600.0 + local.tm_min * 60.0 + local.tm_sec + ( fraction - std::floor( fraction ) );
    }


    // UTF-8 text by letters rather than bytes: how many, and a run of them.
    size_t Letters( const std::string& inText )
    {
        size_t count = 0;
        for( const unsigned char c : inText )
        {
            count += ( c & 0xC0 ) != 0x80 ? 1 : 0;
        }
        return count;
    }


    std::string LetterRun( const std::string& inText, size_t inFirst, size_t inCount )
    {
        size_t letter = 0;
        size_t begin = std::string::npos;
        size_t end = inText.size();
        for( size_t i = 0; i < inText.size(); ++i )
        {
            if( ( static_cast<unsigned char>( inText[i] ) & 0xC0 ) == 0x80 )
            {
                continue;
            }
            if( letter == inFirst )
            {
                begin = i;
            }
            if( letter == inFirst + inCount )
            {
                end = i;
                break;
            }
            ++letter;
        }
        return begin == std::string::npos ? std::string() : inText.substr( begin, end - begin );
    }


    std::string Capitals( std::string inText )
    {
        std::transform( inText.begin(), inText.end(), inText.begin(), []( unsigned char c ) { return static_cast<char>( c < 0x80 ? std::toupper( c ) : c ); } );
        return inText;
    }
}


Hideout::TimeOfDay& Hideout::TimeOverride()
{
    // --hideout-time day|night, until the debug menu changes it.
    static TimeOfDay time = [] {
        const std::string option = CommandLine::GetString( "--hideout-time" );
        return option == "day" ? TimeOfDay::Day : option == "night" ? TimeOfDay::Night : TimeOfDay::Auto;
    }();
    return time;
}


double Hideout::ClockSeconds()
{
    const double real = LocalSeconds();
    // An overridden time of day keeps the real minutes on a mid-afternoon or late-night hour.
    switch( TimeOverride() )
    {
    case TimeOfDay::Day: return 14.0 * 3600.0 + std::fmod( real, 3600.0 );
    case TimeOfDay::Night: return 23.0 * 3600.0 + std::fmod( real, 3600.0 );
    case TimeOfDay::Auto: break;
    }
    return real;
}


bool Hideout::IsDay()
{
    const double hour = ClockSeconds() / 3600.0;
    return hour >= 7.0 && hour < 19.0;
}


bool Hideout::DebugAllowed()
{
#if USING( ME_RETAIL )
    static const bool allowed = CommandLine::Has( "--hideout-debug" );
    return allowed;
#else
    return true;
#endif
}


Hideout::~Hideout()
{
    if( m_ready )
    {
        TrackRadio::GetInstance().SetSpeaker( RoomSpeaker(), 1.f, 0.f, 1.f );
    }
    m_band.Clear();
    m_bandKit.Clear();
    m_kit.Clear();
    m_members.clear();
    m_memberKit.Clear();
}


namespace
{
    StandardMaterial* EmissiveOf( Entity& inEntity )
    {
        Mesh* mesh = inEntity.TryGetComponent<Mesh>();
        return mesh ? dynamic_cast<StandardMaterial*>( mesh->MeshMaterial.get() ) : nullptr;
    }
}


void Hideout::BuildBand( const TrackData* inTrack )
{
    m_band.Clear();
    m_chart = TrackData();
    if( inTrack )
    {
        m_chart = *inTrack;
        m_chart.LoadNoteData();
    }
    VenuePlan plan;
    for( auto& spot : plan.Members )
    {
        spot.Present = false;
    }
    auto& drums = plan.Members[VenueData::Drums];
    drums.Feet = m_drummerFeet;
    drums.Yaw = m_drummerYaw;
    drums.Present = true;
    m_band.CastSeed = m_drummerCast;
    // No song (or one with no chart): the drummer sits at the kit, idle.
    static const std::vector<NoteData> kNoNotes;
    static const std::vector<BeatData> kNoBeats;
    const bool chart = !m_chart.m_noteData.empty();
    Transform* stage = m_stage ? m_stage->TryGetComponent<Transform>() : nullptr;
    if( !stage || !m_world )
    {
        return;
    }
    // The last song's drummer and kit go (Begin clears what the kit made before).
    m_bandKit.Begin( *m_world );
    m_band.Build( m_bandKit, stage, plan, m_chart.m_venue, chart ? m_chart.m_noteData : kNoNotes, chart ? m_chart.m_beats : kNoBeats, static_cast<float>( m_chart.m_bpm ) );
    // This kit's drums need the room's finish once their models have loaded.
    m_finishDone = m_finish.x <= 0.f && m_finish.y <= 0.f && m_finish.z <= 0.f;
    m_finishWait = 0.f;
}


void Hideout::ApplyFinish( float inDeltaTime )
{
    if( m_finishDone || !m_stage )
    {
        return;
    }
    // The drums' lacquer is the one dark red material in the kit's models (Kick, Snare, Tom1,
    // Tom2, FloorTom: Oxblood_lacquer, Kd 0.19 0.008 0.016); everything else keeps its own.
    int painted = 0;
    const auto paintMesh = [&]( Mesh* inMesh ) {
        if( !inMesh || !inMesh->MeshMaterial )
        {
            return;
        }
        Moonlight::Material& material = *inMesh->MeshMaterial;
        const Vector3 colour = material.DiffuseColor;
        const bool lacquer = colour.x > 0.14f && colour.x < 0.24f && colour.y < 0.04f && colour.z < 0.05f;
        const bool already = std::abs( colour.x - m_finish.x ) < 0.001f && std::abs( colour.y - m_finish.y ) < 0.001f && std::abs( colour.z - m_finish.z ) < 0.001f;
        if( lacquer || already )
        {
            material.SetDiffuseColor( m_finish );
            if( StandardMaterial* standard = dynamic_cast<StandardMaterial*>( &material ) )
            {
                standard->SetMetallic( m_finishMetallic );
                standard->SetRoughness( m_finishRoughness );
            }
            ++painted;
        }
    };
    const std::function<void( Transform& )> paint = [&]( Transform& inTransform ) {
        if( Entity* entity = inTransform.Parent.Get() )
        {
            paintMesh( entity->TryGetComponent<Mesh>() );
            // A compact model keeps its meshes in its render parts, not in child entities.
            Model* model = entity->TryGetComponent<Model>();
            if( model && model->IsReady() )
            {
                for( Model::RenderPart& part : model->GetRenderParts() )
                {
                    paintMesh( part.Renderer.get() );
                }
            }
        }
        for( Transform* child : inTransform.GetChildren() )
        {
            if( child ) paint( *child );
        }
    };
    paint( m_stage->GetComponent<Transform>() );
    // Five drums; the models load on their own time, so keep at it for a while.
    m_finishWait += inDeltaTime;
    m_finishDone = painted >= 5 || m_finishWait > 10.f;
    if( m_finishDone )
    {
        INFO_FMT( "[Hideout]", "the kit's finish on %d drums", painted );
    }
}


void Hideout::UpdateDrummer( float inDeltaTime )
{
    if( !m_hasDrummer )
    {
        return;
    }
    TrackRadio& radio = TrackRadio::GetInstance();
    const TrackData* track = radio.GetCurrentTrack();
    if( track != m_bandTrack )
    {
        m_bandTrack = track;
        BuildBand( track );
    }
    if( radio.IsPlaying() )
    {
        m_bandSeconds = radio.GetPositionMS() / 1000.0;
    }
    m_band.Update( m_bandSeconds, inDeltaTime, m_drummerEnergy );
    ApplyFinish( inDeltaTime );
    // Out of sight (under the floor) until the drummer's body has loaded: no T-pose on the way in.
    if( Transform* stage = m_stage ? m_stage->TryGetComponent<Transform>() : nullptr )
    {
        const bool ready = m_band.BodiesReady();
        if( ready != m_bandShown )
        {
            m_bandShown = ready;
            stage->SetPosition( Vector3( 0.f, ready ? 0.f : -50.f, 0.f ) );
        }
    }
}


void Hideout::BuildMembers( World& inWorld, const std::vector<Entity*>& inEntities )
{
    m_members.clear();
    m_memberKit.Clear();
    m_memberGroup = EntityHandle();
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    // Who sits in each seat: the candidate the player took at that seat's audition.
    const auto candidateFor = [&]( const std::string& inSeat ) -> const ProgressionCandidate* {
        const auto hired = profile.BandMembers.find( inSeat );
        if( hired == profile.BandMembers.end() )
        {
            return nullptr;
        }
        for( const ProgressionAudition& audition : progression.Auditions() )
        {
            if( audition.Seat != inSeat )
            {
                continue;
            }
            for( const ProgressionCandidate& candidate : audition.Candidates )
            {
                if( candidate.Id == hired->second )
                {
                    return &candidate;
                }
            }
        }
        return nullptr;
    };
    struct Spot
    {
        const HideoutMember* Marker;
        const ProgressionCandidate* Candidate;
        Vector3 Feet;
    };
    std::vector<Spot> spots;
    for( Entity* entity : inEntities )
    {
        const HideoutMember* marker = entity->TryGetComponent<HideoutMember>();
        if( !marker )
        {
            continue;
        }
        // One spot a seat: the first in the room.
        const bool taken = std::any_of( spots.begin(), spots.end(), [&]( const Spot& inSpot ) { return inSpot.Marker->Seat == marker->Seat; } );
        const ProgressionCandidate* candidate = taken ? nullptr : candidateFor( marker->Seat );
        if( candidate )
        {
            spots.push_back( { marker, candidate, entity->GetComponent<Transform>().GetWorldPosition() } );
        }
    }
    if( spots.empty() )
    {
        return;
    }
    m_memberKit.Begin( inWorld );
    m_memberGroup = m_memberKit.Group( "Hideout Band", nullptr );
    Transform* group = m_memberGroup ? m_memberGroup->TryGetComponent<Transform>() : nullptr;
    if( !group )
    {
        return;
    }
    // Built in place: a Performer keeps handles to what it made.
    m_members.resize( spots.size() );
    for( size_t i = 0; i < spots.size(); ++i )
    {
        const Spot& spot = spots[i];
        Member& member = m_members[i];
        member.Seat = spot.Marker->Seat;
        member.How = static_cast<int>( spot.Marker->How );
        member.SeatHeight = spot.Marker->SeatHeight;
        member.Phone = spot.Marker->Phone;
        member.LookAt = spot.Marker->LookAt;
        member.HasLook = spot.Marker->LookAt.x != 0.f || spot.Marker->LookAt.y != 0.f || spot.Marker->LookAt.z != 0.f;
        member.Feet = spot.Feet;
        member.Yaw = spot.Marker->Yaw;
        member.Random = 0x9E3779B9u ^ static_cast<uint32_t>( ( i + 1 ) * 2654435761u );
        member.Phase = static_cast<float>( i ) * 0.37f;
        member.GlanceLeft = 2.f + static_cast<float>( i ) * 1.7f;

        Performer::Look look;
        const std::string model = "Assets/Models/People/" + spot.Candidate->Body + ".fbx";
        for( const People::Person& person : People::kPeople )
        {
            if( model == person.Model )
            {
                look.ModelPath = person.Model;
                look.Mouth = Vector3( person.Mouth );
            }
        }
        if( !spot.Candidate->Clothes.empty() )
        {
            look.TexturePath = "Assets/Models/Venue/" + spot.Candidate->Clothes + ".png";
        }
        member.Body.Build( m_memberKit, group, member.Feet, member.Yaw, look );
        member.Body.Show( false );
        if( member.Phone )
        {
            member.PhoneBody = m_memberKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, 0.f ), Vector3( 0.075f, 0.155f, 0.009f ), Vector3( 0.03f, 0.03f, 0.035f ), group,
                Vector3( 0.f, 0.f, 0.f ), false, "Phone" );
            if( m_memberGroup && member.PhoneBody )
            {
                member.PhoneBody->SetActive( false );
            }
        }
        INFO_FMT( "[Hideout]", "%s (%s) hangs out here", spot.Candidate->Name.c_str(), member.Seat.c_str() );
    }
}


void Hideout::UpdateMembers( float inDeltaTime )
{
    if( m_members.empty() )
    {
        return;
    }
    const float kTau = 6.2831853f;
    // The radio's beat, as a head nods to it: down on the beat, back up through it. Not every
    // song moves everyone; how loud it is decides how much.
    const float groove = m_music.HasBeat ? std::clamp( m_music.Level * 1.6f, 0.f, 1.f ) : 0.f;
    const float beatDip = m_music.HasBeat ? std::pow( 1.f - m_music.BeatPhase, 2.f ) : 0.f;
    for( Member& member : m_members )
    {
        if( !member.Body.IsReady() )
        {
            continue;
        }
        if( !member.Shown )
        {
            member.Shown = true;
            member.Body.Show( true );
            if( member.PhoneBody ) member.PhoneBody->SetActive( true );
        }
        // Now and then they look up (at LookAt, or just about), and back.
        member.GlanceLeft -= inDeltaTime;
        if( member.GlanceLeft <= 0.f )
        {
            member.Random = member.Random * 1664525u + 1013904223u;
            const float roll = static_cast<float>( member.Random >> 8 ) / 16777216.f;
            member.GlanceTarget = member.GlanceTarget > 0.5f ? 0.f : ( roll < 0.55f ? 1.f : 0.f );
            member.GlanceLeft = member.GlanceTarget > 0.5f ? 2.5f + roll * 3.f : 5.f + roll * 7.f;
        }
        member.Glance += ( member.GlanceTarget - member.Glance ) * ( 1.f - std::exp( -inDeltaTime * 3.f ) );

        const float t = m_time + member.Phase * 10.f;
        const float breath = std::sin( t * kTau * 0.23f );
        const float shift = std::sin( t * kTau * 0.031f + member.Phase * 4.f );
        const float nod = groove * beatDip * ( member.Phone ? 3.f : 7.f );

        Performer::Pose pose;
        // The glance: the head (and a little of the chest) toward LookAt, in their own frame.
        float lookTurn = 0.f;
        float lookUp = 0.f;
        if( member.HasLook )
        {
            const glm::quat facing = Quaternion::FromEulerDegrees( Vector3( 0.f, member.Yaw, 0.f ) ).InternalQuat;
            const float eyes = member.How == static_cast<int>( HideoutMember::Rest::Stand ) ? 1.6f : member.SeatHeight + 0.6f;
            const glm::vec3 toward = glm::inverse( facing ) * ( member.LookAt.InternalVector - ( member.Feet.InternalVector + glm::vec3( 0.f, eyes, 0.f ) ) );
            lookTurn = std::clamp( glm::degrees( std::atan2( toward.x, toward.z ) ), -70.f, 70.f );
            lookUp = std::clamp( glm::degrees( std::atan2( toward.y, std::sqrt( toward.x * toward.x + toward.z * toward.z ) ) ), -30.f, 25.f );
        }
        else
        {
            lookTurn = 25.f * std::sin( member.Phase * 7.f );
        }
        const float glance = member.Glance;
        pose.HeadTurn = lookTurn * 0.75f * glance + 4.f * shift;
        pose.Turn = lookTurn * 0.2f * glance;
        pose.Nod = -lookUp * glance + nod;
        pose.HeadTilt = 3.f * shift;

        switch( static_cast<HideoutMember::Rest>( member.How ) )
        {
        case HideoutMember::Rest::Lounge:
        {
            // Sunk into the couch: back against it, feet out, hands in the lap.
            pose.Seated = true;
            pose.SeatHeight = member.SeatHeight;
            pose.Lean = -12.f + 0.8f * breath;
            pose.Side = 2.5f * shift;
            for( int side = 0; side < 2; ++side )
            {
                const float s = side == 0 ? -1.f : 1.f;
                Performer::Leg& leg = pose.Legs[side];
                leg.Reach = true;
                leg.Target = glm::vec3( s * ( 0.17f + 0.03f * side ), 0.f, 0.58f + 0.06f * side );
                leg.Pole = glm::vec3( s * 0.3f, 1.f, 1.f );
            }
            if( !member.Phone )
            {
                for( int side = 0; side < 2; ++side )
                {
                    const float s = side == 0 ? -1.f : 1.f;
                    Performer::Arm& arm = pose.Arms[side];
                    arm.Reach = true;
                    arm.Target = glm::vec3( s * 0.16f, member.SeatHeight + 0.09f, 0.3f + 0.04f * side );
                    arm.Pole = glm::vec3( s * 1.f, -0.4f, -0.6f );
                    arm.Palm = glm::vec3( 0.f, -1.f, 0.f );
                    arm.Fingers = glm::vec3( 0.f, 0.f, 1.f );
                    arm.Grip = 0.35f;
                }
            }
            break;
        }
        case HideoutMember::Rest::Perch:
        {
            // Sat forward, forearms on the knees, hands hanging between them.
            pose.Seated = true;
            pose.SeatHeight = member.SeatHeight;
            pose.Bow = 20.f + 1.f * breath;
            pose.Lean = 8.f;
            pose.Nod -= 12.f;   // the head comes up out of the bow
            if( !member.Phone )
            {
                for( int side = 0; side < 2; ++side )
                {
                    const float s = side == 0 ? -1.f : 1.f;
                    Performer::Arm& arm = pose.Arms[side];
                    arm.Reach = true;
                    arm.Target = glm::vec3( s * 0.07f, member.SeatHeight - 0.02f, 0.42f );
                    arm.Pole = glm::vec3( s * 0.5f, -1.f, 0.4f );
                    arm.Fingers = glm::vec3( 0.f, -1.f, 0.3f );
                    arm.Palm = glm::vec3( -s, 0.f, 0.f );
                    arm.Grip = 0.4f;
                }
            }
            break;
        }
        case HideoutMember::Rest::Floor:
        {
            // On the floor, knees up, leaning back on the hands.
            pose.Seated = true;
            pose.SeatHeight = std::min( member.SeatHeight, 0.1f );
            pose.Lean = -18.f + 0.8f * breath;
            for( int side = 0; side < 2; ++side )
            {
                const float s = side == 0 ? -1.f : 1.f;
                Performer::Leg& leg = pose.Legs[side];
                leg.Reach = true;
                leg.Target = glm::vec3( s * 0.17f, 0.f, 0.4f + 0.06f * side );
                leg.Pole = glm::vec3( s * 0.2f, 1.f, 0.6f );
            }
            if( !member.Phone )
            {
                for( int side = 0; side < 2; ++side )
                {
                    const float s = side == 0 ? -1.f : 1.f;
                    Performer::Arm& arm = pose.Arms[side];
                    arm.Reach = true;
                    arm.Target = glm::vec3( s * 0.26f, 0.03f, -0.22f );
                    arm.Pole = glm::vec3( s * 0.6f, 0.f, -1.f );
                    arm.Fingers = glm::vec3( s * 0.3f, 0.f, -1.f );
                    arm.Palm = glm::vec3( 0.f, -1.f, 0.f );
                    arm.Grip = 0.05f;
                }
            }
            break;
        }
        case HideoutMember::Rest::Stand:
        default:
        {
            // Weight on one leg, the hips out over it, shifting now and then.
            const float weight = shift > 0.f ? 1.f : -1.f;
            const float sway = std::clamp( shift * 3.f, -1.f, 1.f );
            pose.Thrown = glm::vec3( 0.05f * sway, 0.f, 0.f );
            pose.Side = -3.f * sway;
            pose.Lean = 0.6f * breath;
            pose.Legs[0].Spread = weight < 0.f ? 3.f : 7.f;
            pose.Legs[1].Spread = weight > 0.f ? 3.f : 7.f;
            if( !member.Phone )
            {
                for( int side = 0; side < 2; ++side )
                {
                    Performer::Arm& arm = pose.Arms[side];
                    arm.Raise = 6.f + 1.5f * breath;
                    arm.Spread = 9.f;
                    arm.Elbow = 18.f;
                    arm.Grip = 0.3f;
                }
            }
            break;
        }
        }

        if( member.Phone )
        {
            // The phone held in front of the chest in both hands, the head down to it unless
            // they're glancing up.
            pose.Nod += 28.f * ( 1.f - glance );
            member.Body.Stand( pose );
            const glm::vec3 chest = member.Body.Chest();
            const glm::vec3 phone = chest + glm::vec3( 0.f, -0.24f, 0.3f );
            for( int side = 0; side < 2; ++side )
            {
                const float s = side == 0 ? -1.f : 1.f;
                Performer::Arm& arm = pose.Arms[side];
                arm.Reach = true;
                arm.ClearTorso = true;
                arm.Target = phone + glm::vec3( s * 0.045f, -0.03f, -0.01f );
                arm.Pole = glm::vec3( s * 0.8f, -1.f, -0.2f );
                arm.Fingers = glm::vec3( -s * 0.3f, 1.f, 0.2f );
                arm.Palm = glm::vec3( -s * 0.6f, 0.3f, 0.6f );
                arm.Grip = 0.55f;
            }
            if( member.PhoneBody )
            {
                // Into room space: the figure's root turns by Yaw about its feet.
                const glm::quat facing = Quaternion::FromEulerDegrees( Vector3( 0.f, member.Yaw, 0.f ) ).InternalQuat;
                Transform& transform = member.PhoneBody->GetComponent<Transform>();
                transform.SetPosition( Vector3( member.Feet.InternalVector + facing * phone ) );
                // Tilted back toward the face.
                transform.SetRotation( Vector3( -35.f, member.Yaw, 0.f ) );
            }
        }
        member.Body.Apply( pose );
    }
}


void Hideout::UpdateFocus( float inDeltaTime )
{
    PostProcess* post = m_camera ? m_camera->TryGetComponent<PostProcess>() : nullptr;
    if( !post || !post->DepthOfField )
    {
        return;
    }
    const float distance = Distance( m_current.Eye, m_current.Target );
    m_focus += ( distance - m_focus ) * ( 1.f - std::exp( -inDeltaTime * 5.f ) );
    post->DoFFocusDistance = m_focus;
}


void Hideout::ApplyBandName()
{
    std::string name = PlayerProfile::GetInstance().BandName;
    std::transform( name.begin(), name.end(), name.begin(), []( unsigned char c ) { return static_cast<char>( std::toupper( c ) ); } );
    const bool named = !name.empty();
    for( BandNamePart& part : m_bandNameParts )
    {
        if( !part.Entity )
        {
            continue;
        }
        const bool shown = part.Named == named;
        part.Entity->GetComponent<Transform>().SetScale( shown ? part.Scale : part.Scale * 0.0001f );
        if( TextRenderer* text = part.Entity->TryGetComponent<TextRenderer>() )
        {
            text->Text = name;
            const size_t letters = std::max<size_t>( 1, name.size() );
            text->Size = part.TextSize * std::min( 1.f, static_cast<float>( part.FitLetters ) / static_cast<float>( letters ) );
        }
    }
}


void Hideout::UpdateMusic( float inDeltaTime )
{
    TrackRadio& radio = TrackRadio::GetInstance();
    const TrackData* track = radio.GetCurrentTrack();
    if( track != m_music.Track )
    {
        // A new song: its beat grid, read from the chart beside it (the database's TrackData
        // doesn't load notes until the song is played).
        m_music.Track = track;
        m_music.Beats.clear();
        m_music.Measures.clear();
        if( track && !track->m_beats.empty() )
        {
            for( const BeatData& beat : track->m_beats )
            {
                m_music.Beats.push_back( beat.m_time );
                m_music.Measures.push_back( beat.m_measure );
            }
        }
        else if( track && !track->GetDirectory().empty() )
        {
            const Path file( track->GetDirectory() + "/NoteData.txt" );
            if( file.Exists )
            {
                const json root = json::parse( File( file ).Read(), nullptr, false );
                if( root.is_object() && root.contains( "Beats" ) && root["Beats"].is_array() )
                {
                    for( const json& beat : root["Beats"] )
                    {
                        if( beat.is_array() && beat.size() >= 2 && beat[0].is_number() )
                        {
                            m_music.Beats.push_back( beat[0].get<float>() );
                            m_music.Measures.push_back( beat[1].is_number() && beat[1].get<int>() != 0 );
                        }
                    }
                }
            }
        }
    }
    const float level = radio.IsPlaying() ? radio.GetLevel() : 0.f;
    m_music.Level += ( level - m_music.Level ) * ( 1.f - std::exp( -inDeltaTime * 10.f ) );
    m_music.HasBeat = false;
    if( radio.IsPlaying() && m_music.Beats.size() >= 2 )
    {
        const float now = radio.GetPositionMS() / 1000.f;
        const auto next = std::upper_bound( m_music.Beats.begin(), m_music.Beats.end(), now );
        if( next != m_music.Beats.begin() && next != m_music.Beats.end() )
        {
            const int beat = static_cast<int>( next - m_music.Beats.begin() ) - 1;
            const float start = m_music.Beats[beat];
            const float length = std::max( 0.05f, *next - start );
            m_music.HasBeat = true;
            m_music.Beat = beat;
            m_music.BeatPhase = std::clamp( ( now - start ) / length, 0.f, 1.f );
            m_music.SinceBeat = now - start;
            m_music.Downbeat = m_music.Measures[beat];
        }
    }
    // The hit: sharp on the beat and gone by the next, harder on a bar's first beat and in a loud
    // passage. Without a beat grid, the loudness alone.
    const float loud = std::clamp( m_music.Level * 3.f, 0.25f, 1.f );
    m_music.Envelope = m_music.HasBeat ? std::exp( -m_music.SinceBeat * 7.f ) * loud * ( m_music.Downbeat ? 1.f : 0.75f ) : std::clamp( m_music.Level * 2.5f, 0.f, 1.f );
}


void Hideout::UpdateMotions( float inDeltaTime )
{
    m_time += inDeltaTime;
    constexpr float kTau = 6.2831853f;
    for( Motion& motion : m_motions )
    {
        if( !motion.Entity )
        {
            continue;
        }
        Transform* transform = motion.Entity->TryGetComponent<Transform>();
        Light* light = motion.HasLight ? motion.Entity->TryGetComponent<Light>() : nullptr;
        if( !transform )
        {
            continue;
        }
        const bool music = motion.Music && m_music.HasBeat;
        StandardMaterial* glow = motion.HasEmissive ? EmissiveOf( *motion.Entity.Get() ) : nullptr;
        // A share of how the scene left it, for the Light and the glow alike. False: neither is here.
        const auto shine = [&]( float inFactor ) {
            if( light )
            {
                light->Intensity = motion.BaseIntensity * inFactor;
            }
            if( glow )
            {
                glow->SetEmissiveIntensity( motion.BaseEmissive * inFactor );
            }
            return light || glow;
        };
        const float cycle = kTau * ( motion.Speed * m_time + motion.Phase );
        switch( static_cast<HideoutMotion::Kind>( motion.Kind ) )
        {
        case HideoutMotion::Kind::Sway:
        {
            // On the music: one way on a beat, back the other on the next.
            const float swing = music ? std::sin( 3.1415927f * ( static_cast<float>( m_music.Beat % 2 ) + m_music.BeatPhase ) ) : std::sin( cycle );
            transform->SetRotation( motion.BaseEuler + motion.Axis * ( motion.Amount * swing ) );
            break;
        }
        case HideoutMotion::Kind::Flicker:
        {
            // Restless hum, and now and then a dip (a dying tube drops right out).
            motion.DipLeft -= inDeltaTime;
            if( motion.DipLeft <= 0.f )
            {
                motion.Random = motion.Random * 1664525u + 1013904223u;
                const float roll = static_cast<float>( motion.Random >> 8 ) / 16777216.f;
                const bool dip = roll < 0.08f * motion.Speed;
                motion.Dip = dip ? motion.Amount * ( 0.5f + 0.5f * static_cast<float>( ( motion.Random >> 4 ) & 255u ) / 255.f ) : 0.f;
                motion.DipLeft = dip ? 0.04f + 0.12f * roll : 0.05f + 0.25f * roll;
            }
            const float hum = 1.f - 0.06f * motion.Amount * ( 0.5f + 0.5f * std::sin( m_time * 37.f + motion.Phase * 11.f ) );
            shine( std::max( 0.f, hum - motion.Dip ) );
            break;
        }
        case HideoutMotion::Kind::Pulse:
        {
            float pulse = 0.5f + 0.5f * std::sin( cycle );
            if( motion.Music && ( m_music.HasBeat || m_music.Level > 0.01f ) )
            {
                // Phase > 0 picks one beat of four to fire on (a chase along a string of lights).
                const int step = static_cast<int>( motion.Phase * 4.f ) % 4;
                const bool mine = motion.Phase <= 0.f || !m_music.HasBeat || m_music.Beat % 4 == step;
                pulse = mine ? m_music.Envelope : m_music.Envelope * 0.15f;
            }
            if( !shine( 1.f - motion.Amount + motion.Amount * pulse ) )
            {
                transform->SetScale( motion.BaseScale * ( 1.f + motion.Amount * pulse ) );
            }
            break;
        }
        case HideoutMotion::Kind::Spin:
            transform->SetRotation( motion.BaseEuler + motion.Axis * ( motion.Speed * m_time + motion.Phase * 360.f ) );
            break;
        case HideoutMotion::Kind::Breathe:
        {
            const float breath = 0.5f + 0.5f * std::sin( cycle );
            const Vector3 grow = motion.Axis * ( motion.Amount * breath );
            transform->SetScale( Vector3( motion.BaseScale.x * ( 1.f + grow.x ), motion.BaseScale.y * ( 1.f + grow.y ), motion.BaseScale.z * ( 1.f + grow.z ) ) );
            break;
        }
        case HideoutMotion::Kind::Blink:
        {
            const float position = motion.Speed * m_time + motion.Phase;
            const bool on = position - std::floor( position ) < motion.Amount;
            if( !shine( on ? 1.f : 0.f ) )
            {
                transform->SetScale( on ? motion.BaseScale : motion.BaseScale * 0.001f );
            }
            break;
        }
        case HideoutMotion::Kind::Pass:
        {
            // Every 1 / Speed seconds a pass of 2.5 s: across and back to dark.
            const float period = 1.f / std::max( 0.001f, motion.Speed );
            const float into = std::fmod( m_time + motion.Phase * period, period );
            const float u = std::clamp( into / 2.5f, 0.f, 1.f );
            const bool passing = into < 2.5f;
            transform->SetPosition( motion.BasePosition + motion.Axis * ( motion.Amount * ( 2.f * u - 1.f ) ) );
            shine( passing ? std::sin( 3.1415927f * u ) : 0.f );
            break;
        }
        case HideoutMotion::Kind::Bob:
        {
            const float bob = music ? m_music.Envelope : 0.5f + 0.5f * std::sin( cycle );
            transform->SetPosition( motion.BasePosition + motion.Axis * ( motion.Amount * bob ) );
            break;
        }
        case HideoutMotion::Kind::Hour:
        case HideoutMotion::Kind::Minute:
        case HideoutMotion::Kind::Second:
        {
            // A full turn: twelve hours, an hour, a minute. The second hand ticks.
            const double clock = ClockSeconds();
            const auto kind = static_cast<HideoutMotion::Kind>( motion.Kind );
            const double turn = kind == HideoutMotion::Kind::Hour ? std::fmod( clock, 43200.0 ) / 43200.0
                : kind == HideoutMotion::Kind::Minute ? std::fmod( clock, 3600.0 ) / 3600.0
                : std::floor( std::fmod( clock, 60.0 ) ) / 60.0;
            transform->SetRotation( motion.BaseEuler + motion.Axis * static_cast<float>( turn * 360.0 ) );
            break;
        }
        }
    }
}


void Hideout::ApplyRadio( float inDeltaTime )
{
    const auto radio = std::find_if( m_stations.begin(), m_stations.end(), []( const Station& inStation ) { return inStation.Kind == static_cast<int>( HideoutStation::Kind::Radio ); } );
    if( radio == m_stations.end() )
    {
        return;
    }
    const bool atRadio = m_chosen == static_cast<int>( radio - m_stations.begin() );
    // From across the room a small speaker, a little more of the song the nearer the camera is;
    // at the radio, all the room's speaker can play (m_speaker: a boombox in the basement, a
    // hi-fi in the studio).
    const float distance = Distance( m_current.Eye, radio->Position );
    const float goal = atRadio ? 1.f : 0.35f * std::clamp( 1.f - ( distance - 1.5f ) / 4.f, 0.f, 1.f );
    m_radioOpen += ( goal - m_radioOpen ) * ( 1.f - std::exp( -inDeltaTime * 3.f ) );
    // Panned to where it is: right of the camera is +1.
    const Vector3 forward = m_current.Target - m_current.Eye;
    const Vector3 toRadio = radio->Position - m_current.Eye;
    const float flat = std::sqrt( forward.x * forward.x + forward.z * forward.z );
    const float toLength = std::sqrt( toRadio.x * toRadio.x + toRadio.z * toRadio.z );
    float pan = 0.f;
    if( flat > 0.01f && toLength > 0.01f )
    {
        const float rightX = forward.z / flat, rightZ = -forward.x / flat;
        pan = ( toRadio.x * rightX + toRadio.z * rightZ ) / toLength * 0.7f * ( 1.f - m_radioOpen );
    }
    TrackRadio::GetInstance().SetSpeaker( m_speaker, m_radioOpen, pan, 0.7f + 0.3f * m_radioOpen );
}


const std::vector<const char*>& Hideout::Events()
{
    static const std::vector<const char*> kEvents = { "station", "station_hover", "hideout_back", "dismiss_notice", "gig_play", "gig_song", "audition_pick", "audition_skip", "debug_story", "band_name_edit",
        "band_name_save", "band_name_cancel", "debug_toggle", "debug_room", "debug_move_in", "debug_item", "debug_items", "debug_gig", "debug_step",
        "debug_time", "debug_evaluate", "debug_intro", "debug_tour", "debug_overlay", "debug_name", "debug_restore", "debug_reset", "debug_reload",
        "debug_freelook", "wish_show" };
    return kEvents;
}


void Hideout::RegisterModel( RmlUiCore& inUi, const char* inModel )
{
    inUi.ModelSetNumber( inModel, "hideout", 0 );
    inUi.ModelSetNumber( inModel, "hideout_tier", 0 );
    inUi.ModelSetNumber( inModel, "hideout_focus", -1 );
    for( const char* key : { "hideout_room", "hideout_room_text", "hideout_goal", "hideout_panel", "hideout_notice", "hideout_notice_title", "hideout_title", "hideout_hint", "hideout_status", "hideout_reveal", "hideout_reveal_how" } )
    {
        inUi.ModelSetString( inModel, key, "" );
    }
    inUi.ModelSetListCount( inModel, "stations", 0 );
    inUi.ModelSetNumber( inModel, "band_naming", 0 );
    inUi.ModelSetString( inModel, "band_label", "" );
    inUi.ModelSetString( inModel, "band_name_input", "" );
    inUi.ModelSetListCount( inModel, "records", 0 );
    inUi.ModelSetListCount( inModel, "gigs", 0 );
    inUi.ModelSetListCount( inModel, "wishes", 0 );
    // The debug menu (HideoutDebug.cpp).
    inUi.ModelSetNumber( inModel, "debug_allowed", DebugAllowed() ? 1 : 0 );
    inUi.ModelSetNumber( inModel, "debug_open", 0 );
    inUi.ModelSetNumber( inModel, "debug_overlay_hidden", 0 );
    inUi.ModelSetNumber( inModel, "debug_freelook", 0 );
    inUi.ModelSetNumber( inModel, "debug_time", 0 );
    inUi.ModelSetNumber( inModel, "debug_backup", 0 );
    inUi.ModelSetString( inModel, "debug_status", "" );
    inUi.ModelSetString( inModel, "debug_clock", "" );
    for( const char* list : { "debug_rooms", "debug_items", "debug_gigs", "debug_story", "debug_steps" } )
    {
        inUi.ModelSetListCount( inModel, list, 0 );
    }
}


bool Hideout::Start( World& inWorld, const EntityHandle& inCamera )
{
    Clear();
    // Home: a gig left some other way than its own buttons is over.
    GigSession::GetInstance().End();
    m_world = &inWorld;
    m_camera = inCamera;
    // The library's patterns (which songs play which lesson), read in the background.
    LessonPatternIndex::GetInstance().Request();
    return Load( true );
}


bool Hideout::Reload( bool inEvaluate )
{
    if( !m_world || !m_camera )
    {
        return false;
    }
    // The camera stays where it is and eases to the new room's overview.
    const Pose current = m_current;
    const bool hadCurrent = m_hasCurrent;
    Clear();
    const bool loaded = Load( inEvaluate );
    if( hadCurrent && m_intro < 0.f && m_chosen < 0 )
    {
        m_current = current;
        m_hasCurrent = true;
    }
    return loaded;
}


bool Hideout::Load( bool inEvaluate )
{
    const auto started = std::chrono::steady_clock::now();
    World& inWorld = *m_world;
    PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    // A first visit gets the first room's things; anything a rules change opened shows too.
    if( inEvaluate && !progression.Evaluate( profile ).empty() )
    {
        profile.Save();
    }
    const ProgressionTier* tier = progression.TierAt( profile.HideoutTier );
    std::string scenePath = tier ? tier->Scene : std::string();
    static const std::string kCommandRoom = CommandLine::GetString( "--hideout-room" );
    if( !kCommandRoom.empty() )
    {
        scenePath = kCommandRoom;
    }
    if( scenePath.empty() )
    {
        return false;
    }
    json scene = SceneStreaming::ReadScene( scenePath );
    if( scene.is_null() || !scene.is_object() )
    {
        YIKES( "Hideout: can't read " + scenePath + "; the menu stays flat" );
        return false;
    }
    SceneSerializer::RemapAssetReferences( scene, scenePath );
    SceneSerializer::LoadOptions options;
    options.RemapGUIDs = true;
    options.LoadCores = false;
    m_roots = SceneSerializer::Deserialize( inWorld, scene, options );
    if( m_roots.empty() )
    {
        YIKES( "Hideout: " + scenePath + " has no entities" );
        return false;
    }
    // Moving in: the first visit to a room above the last one shown (PlayerProfile::SeenTier).
    m_movingIn = profile.HideoutTier > profile.SeenTier;
    if( m_movingIn )
    {
        profile.SeenTier = profile.HideoutTier;
        profile.Save();
    }

    // Every entity under the roots, parents first.
    std::vector<Entity*> entities;
    const std::function<void( Transform& )> walk = [&]( Transform& inTransform ) {
        if( Entity* entity = inTransform.Parent.Get() ) entities.push_back( entity );
        for( Transform* child : inTransform.GetChildren() )
        {
            if( child ) walk( *child );
        }
    };
    for( const EntityHandle& root : m_roots )
    {
        if( root && root->TryGetComponent<Transform>() ) walk( root->GetComponent<Transform>() );
    }

    // What isn't in the room this visit: items not unlocked yet (or the stand-ins of those that
    // are), the other time of day's things, the boxes once they're unpacked.
    const auto unlocked = [&]( const std::string& inSlot, bool& outNamed ) {
        outNamed = false;
        for( const ProgressionItem& item : progression.Items() )
        {
            if( item.Slot == inSlot )
            {
                outNamed = true;
                if( profile.UnlockedItems.count( "item:" + item.Id ) > 0 || progression.UnlockAll )
                {
                    return true;
                }
            }
        }
        return false;
    };
    const bool day = IsDay();
    std::vector<Entity*> removed;
    int hidden = 0;
    for( Entity* entity : entities )
    {
        bool remove = false;
        if( HideoutItemSlot* slot = entity->TryGetComponent<HideoutItemSlot>() )
        {
            bool named = false;
            const bool in = unlocked( slot->Slot, named );
            remove = named && ( slot->WhenLocked ? in : !in );
            hidden += remove && !slot->WhenLocked ? 1 : 0;
        }
        if( HideoutWhen* when = entity->TryGetComponent<HideoutWhen>() )
        {
            switch( when->Show )
            {
            case HideoutWhen::When::Day: remove = remove || !day; break;
            case HideoutWhen::When::Night: remove = remove || day; break;
            case HideoutWhen::When::MovingIn: remove = remove || !m_movingIn; break;
            case HideoutWhen::When::Settled: remove = remove || m_movingIn; break;
            }
        }
        if( remove )
        {
            entity->MarkForDelete();
            removed.push_back( entity );
        }
    }
    // Under something taken out (its children go with it).
    const auto gone = [&removed]( Transform* inTransform ) {
        for( Transform* up = inTransform; up; up = up->GetParentTransform() )
        {
            if( std::find( removed.begin(), removed.end(), up->Parent.Get() ) != removed.end() )
            {
                return true;
            }
        }
        return false;
    };

    bool hasView = false;
    m_hasIntro = false;
    m_speaker = RoomSpeaker();
    for( Entity* entity : entities )
    {
        Transform* transform = entity->TryGetComponent<Transform>();
        if( !transform || gone( transform ) )
        {
            continue;
        }
        if( HideoutView* view = entity->TryGetComponent<HideoutView>() )
        {
            m_overview.Eye = transform->GetWorldPosition();
            // Local +Z, ten metres out, is what the overview looks at.
            const Vector3 euler = transform->GetRotationEuler();
            constexpr float kRadians = 0.01745329f;
            const float pitch = euler.x * kRadians, yaw = euler.y * kRadians;
            m_overview.Target = m_overview.Eye + Vector3( std::sin( yaw ) * std::cos( pitch ), -std::sin( pitch ), std::cos( yaw ) * std::cos( pitch ) ) * 10.f;
            m_overview.FieldOfView = view->FieldOfView;
            hasView = true;
            m_hasIntro = view->IntroEye.x != 0.f || view->IntroEye.y != 0.f || view->IntroEye.z != 0.f;
            m_introFrom.Eye = view->IntroEye;
            m_introFrom.Target = view->IntroTarget;
            m_introFrom.FieldOfView = view->FieldOfView + 8.f;
            // Once a session (and on moving in), not when a capture asks for a station.
            static bool introPlayed = false;
            const bool capture = CommandLine::Has( "--hideout-look" ) || CommandLine::Has( "--hideout-station" ) || CommandLine::Has( "--gig" );
            if( m_hasIntro && ( !introPlayed || m_movingIn ) && !capture && !CommandLine::Has( "--no-hideout-intro" ) )
            {
                introPlayed = true;
                ReplayIntro();
            }
        }
        if( HideoutStation* marker = entity->TryGetComponent<HideoutStation>() )
        {
            Station station;
            station.Kind = static_cast<int>( marker->Station );
            station.Label = marker->Label.empty() ? KindName( station.Kind ) : marker->Label;
            station.Position = transform->GetWorldPosition();
            station.ViewOffset = marker->ViewOffset;
            station.FieldOfView = marker->FieldOfView;
            m_stations.push_back( station );
        }
        if( HideoutSpeaker* speaker = entity->TryGetComponent<HideoutSpeaker>() )
        {
            m_speaker.LowCut = speaker->LowCut;
            m_speaker.HighCut = speaker->HighCut;
            m_speaker.Honk = speaker->Honk;
            m_speaker.HonkAt = speaker->HonkAt;
            m_speaker.Width = speaker->Width;
            m_speaker.Drive = speaker->Drive;
        }
    }
    // Every slot, the locked ones' too (their entities go at the end of the frame, so they're
    // still here to measure): the middle of the pieces, how far they reach, the view.
    for( Entity* entity : entities )
    {
        HideoutItemSlot* slot = entity->TryGetComponent<HideoutItemSlot>();
        if( !slot || slot->WhenLocked )
        {
            continue;
        }
        Transform& transform = entity->GetComponent<Transform>();
        Vector3 sum;
        int count = 0;
        const std::function<void( Transform& )> gather = [&]( Transform& inTransform ) {
            for( Transform* child : inTransform.GetChildren() )
            {
                if( !child ) continue;
                sum = sum + child->GetWorldPosition();
                ++count;
                gather( *child );
            }
        };
        gather( transform );
        const Vector3 centre = count > 0 ? sum * ( 1.f / static_cast<float>( count ) ) : transform.GetWorldPosition();
        // The farthest reach of a piece from the middle, its own half-size included (a rug, a
        // wall of foam, a console; a primitive's scale is its half-size).
        float size = 0.f;
        const std::function<void( Transform& )> reach = [&]( Transform& inTransform ) {
            for( Transform* child : inTransform.GetChildren() )
            {
                if( !child ) continue;
                float half = 0.f;
                if( child->Parent && child->Parent->TryGetComponent<Mesh>() )
                {
                    const Vector3 scale = child->GetScale();
                    half = std::max( { std::abs( scale.x ), std::abs( scale.y ), std::abs( scale.z ) } );
                }
                size = std::max( size, Distance( child->GetWorldPosition(), centre ) + half );
                reach( *child );
            }
        };
        reach( transform );
        m_slots.push_back( { slot->Slot, centre, size, slot->ViewOffset } );
    }
    // The items just unlocked (PlayerProfile::NewItems), each where its slot's pieces are.
    Tour( profile.NewItems );
    if( m_reveals.empty() )
    {
        m_reveal = -1;
    }
    m_motions.clear();
    for( Entity* entity : entities )
    {
        HideoutMotion* marker = entity->TryGetComponent<HideoutMotion>();
        Transform* transform = entity->TryGetComponent<Transform>();
        if( !marker || !transform || gone( transform ) )
        {
            continue;
        }
        Motion motion;
        motion.Entity = transform->Parent;
        motion.Kind = static_cast<int>( marker->Motion );
        motion.Amount = marker->Amount;
        motion.Speed = marker->Speed;
        motion.Axis = marker->Axis;
        motion.Phase = marker->Phase;
        motion.Music = marker->Music;
        motion.BaseEuler = transform->GetRotationEuler();
        motion.BasePosition = transform->GetPosition();
        motion.BaseScale = transform->GetScale();
        if( Light* light = entity->TryGetComponent<Light>() )
        {
            motion.HasLight = true;
            motion.BaseIntensity = light->Intensity;
        }
        if( StandardMaterial* material = EmissiveOf( *entity ) )
        {
            if( material->EmissiveIntensity > 0.f )
            {
                motion.HasEmissive = true;
                motion.BaseEmissive = material->EmissiveIntensity;
            }
        }
        motion.Random = 0x9E3779B9u ^ static_cast<uint32_t>( m_motions.size() * 2654435761u );
        m_motions.push_back( motion );
    }
    // The band's name, wherever the room shows it, and the other words that come from the player.
    m_bandNameParts.clear();
    m_readouts.clear();
    for( Entity* entity : entities )
    {
        Transform* transform = entity->TryGetComponent<Transform>();
        if( !transform || gone( transform ) )
        {
            continue;
        }
        if( HideoutBandName* marker = entity->TryGetComponent<HideoutBandName>() )
        {
            BandNamePart part;
            part.Entity = transform->Parent;
            part.Named = marker->Show == HideoutBandName::When::Named;
            part.FitLetters = std::max( 1, marker->FitLetters );
            part.Scale = transform->GetScale();
            if( TextRenderer* text = entity->TryGetComponent<TextRenderer>() )
            {
                part.TextSize = text->Size;
            }
            m_bandNameParts.push_back( part );
        }
        if( HideoutReadout* marker = entity->TryGetComponent<HideoutReadout>() )
        {
            if( entity->TryGetComponent<TextRenderer>() )
            {
                Readout readout;
                readout.Entity = transform->Parent;
                readout.Source = static_cast<int>( marker->Show );
                readout.Line = marker->Line;
                readout.Item = marker->Item;
                readout.Prefix = marker->Prefix;
                readout.MaxLetters = marker->MaxLetters;
                readout.Upper = marker->Upper;
                readout.Scroll = marker->Scroll;
                m_readouts.push_back( readout );
            }
        }
    }
    ApplyBandName();
    UpdateReadouts( 0.f );
    // The hover light: off until a label is pointed at.
    m_highlight = inWorld.CreateEntity( "Hideout Hover Light" );
    if( m_highlight )
    {
        m_highlight->AddComponent<Transform>( "Hideout Hover Light" );
        Light& glow = m_highlight->AddComponent<Light>();
        glow.Color = Vector3( 1.f, 0.88f, 0.7f );
        glow.Intensity = 0.f;
        glow.Range = 2.2f;
    }
    // The drummer, at the first HideoutDrummer (built on the first update, once the radio is known).
    for( Entity* entity : entities )
    {
        HideoutDrummer* drummer = entity->TryGetComponent<HideoutDrummer>();
        if( drummer && !gone( &entity->GetComponent<Transform>() ) )
        {
            Transform& transform = entity->GetComponent<Transform>();
            m_hasDrummer = true;
            m_drummerFeet = transform.GetWorldPosition();
            m_drummerYaw = drummer->Yaw;
            m_drummerCast = drummer->Cast;
            m_drummerEnergy = drummer->Energy;
            m_finish = drummer->Finish;
            m_finishMetallic = drummer->FinishMetallic;
            m_finishRoughness = drummer->FinishRoughness;
            m_kit.Begin( inWorld );
            m_stage = m_kit.Group( "Hideout Stage", nullptr );
            break;
        }
    }
    // The band members the player has hired, each at their seat's HideoutMember.
    std::vector<Entity*> hangouts;
    for( Entity* entity : entities )
    {
        if( entity->TryGetComponent<HideoutMember>() && !gone( &entity->GetComponent<Transform>() ) )
        {
            hangouts.push_back( entity );
        }
    }
    BuildMembers( inWorld, hangouts );
    if( !hasView )
    {
        m_overview.Eye = Vector3( 0.f, 1.7f, -3.f );
        m_overview.Target = Vector3( 0.f, 1.f, 2.f );
    }
    // --hideout-eye x,y,z --hideout-target x,y,z [--hideout-fov deg]: the overview from anywhere
    // (captures of something that isn't a station).
    const auto point = []( const char* inOption, Vector3& outPoint ) {
        float x = 0.f, y = 0.f, z = 0.f;
        const std::string text = CommandLine::GetString( inOption );
        if( !text.empty() && std::sscanf( text.c_str(), "%f,%f,%f", &x, &y, &z ) == 3 )
        {
            outPoint = Vector3( x, y, z );
            return true;
        }
        return false;
    };
    if( point( "--hideout-eye", m_overview.Eye ) && point( "--hideout-target", m_overview.Target ) )
    {
        m_overview.FieldOfView = static_cast<float>( CommandLine::GetInt( "--hideout-fov", static_cast<int>( m_overview.FieldOfView ) ) );
        m_intro = -1.f;
    }
    // --hideout-clean: the menu hidden, for a clean look at the room (captures).
    if( CommandLine::Has( "--hideout-clean" ) )
    {
        m_overlayHidden = true;
    }
    if( !profile.NewItems.empty() )
    {
        profile.NewItems.clear();
        profile.Save();
    }
    m_notices = profile.Notices;
    m_noticeShown = !m_notices.empty();
    if( !profile.Notices.empty() )
    {
        profile.Notices.clear();
        profile.Save();
    }
    m_ready = true;
    // --hideout-show <item id>: the wishlist's SHOW ME for that item, once (captures).
    static bool shown = false;
    static const std::string kShow = CommandLine::GetString( "--hideout-show" );
    if( !shown && !kShow.empty() )
    {
        shown = true;
        const auto& all = progression.Items();
        const auto item = std::find_if( all.begin(), all.end(), []( const ProgressionItem& inItem ) { return inItem.Id == kShow; } );
        if( item != all.end() )
        {
            ShowItem( static_cast<int>( item - all.begin() ) );
        }
    }
    // --hideout-debug-open: the debug menu open from the start (captures of it).
    static bool debugOpened = false;
    if( !debugOpened && DebugAllowed() && CommandLine::Has( "--hideout-debug-open" ) )
    {
        debugOpened = true;
        m_debugOpen = true;
    }
    const double loadMs = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - started ).count();
    INFO_FMT( "[Hideout]", "%s: %d stations, %d locked items hidden, %d notices, %s%s, %d entities, loaded in %.0f ms", scenePath.c_str(),
        static_cast<int>( m_stations.size() ), hidden, static_cast<int>( m_notices.size() ), day ? "day" : "night", m_movingIn ? ", moving in" : "",
        static_cast<int>( entities.size() ), loadMs );
    // --gig <id> [--gig-songs N] plays a gig straight away, once (for headless checks).
    static bool gigStarted = false;
    static const std::string kGig = CommandLine::GetString( "--gig" );
    if( !kGig.empty() && !gigStarted )
    {
        gigStarted = true;
        if( const ProgressionStorySet* set = progression.FindStorySet( kGig ) )
        {
            // A story set resumes where the profile left it (--story-song N plays song N instead);
            // --gig-songs doesn't apply.
            GigSession& session = GigSession::GetInstance();
            const int song = CommandLine::GetInt( "--story-song", 0 );
            if( session.BeginStory( *set, progression.StorySetlist( *set, TrackDatabase::GetInstance().m_trackList.m_tracks ), PlayerProfile::GetInstance() )
                && ( song <= 0 || session.JumpTo( song - 1 ) ) && session.LaunchCurrent() )
            {
                INFO_FMT( "[Hideout]", "--gig %s: story set, song %d", kGig.c_str(), session.SongIndex() + 1 );
            }
            else
            {
                YIKES( "Hideout: --gig " + kGig + ": the library is missing some of its songs" );
            }
        }
        else if( const ProgressionGig* gig = progression.FindGig( kGig ) )
        {
            std::vector<int> setlist = progression.Setlist( *gig, TrackDatabase::GetInstance().m_trackList.m_tracks );
            const int songs = CommandLine::GetInt( "--gig-songs", 0 );
            if( songs > 0 && songs < static_cast<int>( setlist.size() ) )
            {
                setlist.resize( static_cast<size_t>( songs ) );
            }
            GigSession& session = GigSession::GetInstance();
            if( session.Begin( *gig, setlist ) && session.LaunchCurrent() )
            {
                INFO_FMT( "[Hideout]", "--gig %s: %d songs", kGig.c_str(), static_cast<int>( setlist.size() ) );
            }
        }
        else
        {
            YIKES( "Hideout: --gig " + kGig + " is no gig" );
        }
    }
    // --hideout-station N starts at a station (for headless captures).
    // --hideout-look N only frames it (no action), for close-up captures.
    static const int kStartStation = CommandLine::GetInt( "--hideout-station", -1 );
    static const int kLookStation = CommandLine::GetInt( "--hideout-look", -1 );
    const int start = kLookStation >= 0 ? kLookStation : kStartStation;
    if( start >= 0 && start < static_cast<int>( m_stations.size() ) )
    {
        m_chosen = start;
        m_chosenAge = 10.f;
        m_actionDone = kLookStation >= 0;
        m_current = PoseOf( start );
        m_hasCurrent = true;
    }
    for( int i = 0; i < static_cast<int>( m_stations.size() ); ++i )
    {
        INFO_FMT( "[Hideout]", "station %d: %s", i, m_stations[i].Label.c_str() );
    }
    return true;
}


void Hideout::ReplayIntro()
{
    if( !m_hasIntro )
    {
        return;
    }
    m_intro = 0.f;
    m_chosen = -1;
    m_introFrom.FieldOfView = FitToWindow( m_overview.FieldOfView + 8.f );
    m_current = m_introFrom;
    m_hasCurrent = true;
}


void Hideout::Tour( const std::vector<std::string>& inItems )
{
    const Progression& progression = Progression::GetInstance();
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    std::vector<std::string> ids = inItems;
    if( ids.empty() && !m_slots.empty() && m_ready )
    {
        // Everything that's in the room, in the order the journey gives it.
        for( const ProgressionItem& item : progression.Items() )
        {
            if( profile.UnlockedItems.count( "item:" + item.Id ) > 0 || progression.UnlockAll )
            {
                ids.push_back( item.Id );
            }
        }
    }
    m_reveals.clear();
    for( const std::string& id : ids )
    {
        const ProgressionItem* item = progression.FindItem( id );
        if( !item )
        {
            continue;
        }
        const auto slot = std::find_if( m_slots.begin(), m_slots.end(), [item]( const SlotView& inSlot ) { return inSlot.Slot == item->Slot; } );
        if( slot != m_slots.end() )
        {
            m_reveals.push_back( { "NEW: " + item->Name, std::string(), slot->Centre, slot->Size, slot->View, 2.6f } );
        }
    }
    m_reveal = -1;
    m_revealAge = 0.f;
}


void Hideout::ShowItem( int inItem )
{
    const Progression& progression = Progression::GetInstance();
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    if( inItem < 0 || inItem >= static_cast<int>( progression.Items().size() ) )
    {
        return;
    }
    const ProgressionItem& item = progression.Items()[inItem];
    const auto slot = std::find_if( m_slots.begin(), m_slots.end(), [&item]( const SlotView& inSlot ) { return inSlot.Slot == item.Slot; } );
    if( slot == m_slots.end() )
    {
        m_status = item.Name + " has no place in this room.";
        return;
    }
    const bool in = profile.UnlockedItems.count( "item:" + item.Id ) > 0 || progression.UnlockAll;
    Choose( -1 );
    m_noticeShown = false;
    m_reveals = { { ( in ? "" : "SOON: " ) + item.Name, in ? item.Description : progression.HowToUnlock( item.Id, profile ), slot->Centre, slot->Size,
        slot->View, 4.f } };
    m_reveal = -1;
    m_revealAge = 0.f;
}


void Hideout::Clear()
{
    for( EntityHandle& root : m_roots )
    {
        if( root ) root->MarkForDelete();
    }
    m_roots.clear();
    if( m_highlight )
    {
        m_highlight->MarkForDelete();
    }
    m_highlight = EntityHandle();
    m_band.Clear();
    m_bandKit.Clear();
    m_kit.Clear();
    m_stage = EntityHandle();
    m_members.clear();
    m_memberKit.Clear();
    m_memberGroup = EntityHandle();
    m_hasDrummer = false;
    m_bandTrack = reinterpret_cast<const void*>( 1 );
    m_bandShown = true;
    m_stations.clear();
    m_slots.clear();
    m_motions.clear();
    m_readouts.clear();
    m_bandNameParts.clear();
    m_reveals.clear();
    m_reveal = -1;
    m_intro = -1.f;
    m_hasIntro = false;
    m_ready = false;
    m_chosen = -1;
    m_panel.clear();
    m_hasCurrent = false;
    m_hover = -1;
    m_highlightLevel = 0.f;
    m_freeLook = false;
}


Hideout::Pose Hideout::PoseOf( int inStation ) const
{
    if( inStation < 0 || inStation >= static_cast<int>( m_stations.size() ) )
    {
        Pose overview = m_overview;
        overview.FieldOfView = FitToWindow( m_overview.FieldOfView );
        return overview;
    }
    const Station& station = m_stations[inStation];
    Pose pose;
    pose.Target = station.Position;
    pose.Eye = station.Position + station.ViewOffset;
    pose.FieldOfView = station.FieldOfView;
    // The station's panel covers the left of the screen, so aim left of the station: it sits
    // right of centre, in the part of the picture left open.
    Vector3 forward = pose.Target - pose.Eye;
    const float distance = std::sqrt( forward.x * forward.x + forward.y * forward.y + forward.z * forward.z );
    const float flat = std::sqrt( forward.x * forward.x + forward.z * forward.z );
    if( distance > 0.01f && flat > 0.01f )
    {
        // Right of a camera looking along forward, with y up: cross( up, forward ), flattened.
        const Vector3 right( forward.z / flat, 0.f, -forward.x / flat );
        const float shift = distance * std::tan( pose.FieldOfView * 0.5f * 0.01745329f ) * 0.5f;
        pose.Target = pose.Target - right * shift;
    }
    return pose;
}


Hideout::Pose Hideout::PoseOfReveal( const Reveal& inReveal ) const
{
    // From the doorway's side of it (most things are on a wall, and the way to it is clear from
    // there), far enough back for the whole thing, never below head height.
    Pose pose;
    pose.Target = inReveal.Centre;
    Vector3 away = m_overview.Eye - inReveal.Centre;
    away.y = 0.f;
    const float length = std::sqrt( away.x * away.x + away.z * away.z );
    away = length > 0.01f ? away * ( 1.f / length ) : Vector3( 0.f, 0.f, -1.f );
    const float distance = std::clamp( 0.9f + inReveal.Size * 1.4f, 1.4f, 4.2f );
    pose.Eye = inReveal.Centre + away * distance + Vector3( 0.f, 0.3f + inReveal.Size * 0.25f, 0.f );
    pose.Eye.y = std::max( pose.Eye.y, 1.15f );
    if( inReveal.View.x != 0.f || inReveal.View.y != 0.f || inReveal.View.z != 0.f )
    {
        pose.Eye = inReveal.Centre + inReveal.View;
    }
    pose.FieldOfView = 44.f;
    return pose;
}


void Hideout::Choose( int inStation )
{
    m_chosen = inStation;
    m_chosenAge = 0.f;
    m_actionDone = inStation < 0;
    m_panel.clear();
    m_status.clear();
}


bool Hideout::Back()
{
    if( !m_ready )
    {
        return false;
    }
    if( m_freeLook )
    {
        SetFreeLook( false );
        return true;
    }
    if( m_debugOpen )
    {
        m_debugOpen = false;
        return true;
    }
    if( m_noticeShown )
    {
        m_noticeShown = false;
        return true;
    }
    if( m_naming )
    {
        m_naming = false;
        return true;
    }
    // Only while the tour is playing: once it ends m_reveal stays at m_reveals.size(), not -1.
    if( m_reveal >= 0 && m_reveal < static_cast<int>( m_reveals.size() ) )
    {
        m_reveal = static_cast<int>( m_reveals.size() );
        return true;
    }
    if( m_chosen >= 0 )
    {
        Choose( -1 );
        return true;
    }
    return false;
}


void Hideout::SetFreeLook( bool inOn )
{
    if( inOn == m_freeLook )
    {
        return;
    }
    m_freeLook = inOn;
    m_overlayHidden = inOn;
    m_freeDragging = false;
    if( inOn )
    {
        // From wherever the camera is now.
        Choose( -1 );
        m_intro = -1.f;
        m_reveal = static_cast<int>( m_reveals.size() );
        m_freeEye = m_current.Eye;
        const Vector3 look = LookRotation( m_current.Eye, m_current.Target );
        m_freePitch = look.x;
        m_freeYaw = look.y;
        m_freeFov = m_current.FieldOfView;
    }
    else
    {
        // Ease back to the overview from where free look left the camera.
        constexpr float kRadians = 0.01745329f;
        const float pitch = m_freePitch * kRadians, yaw = m_freeYaw * kRadians;
        m_current.Eye = m_freeEye;
        m_current.Target = m_freeEye + Vector3( std::sin( yaw ) * std::cos( pitch ), -std::sin( pitch ), std::cos( yaw ) * std::cos( pitch ) ) * 3.f;
        m_current.FieldOfView = m_freeFov;
    }
}


void Hideout::UpdateFreeLook( float inDeltaTime )
{
    Input& input = GetEngine().GetInput();
    const Vector2 mouse = input.GetMousePosition();
    if( input.IsMouseButtonDown( MouseButton::Right ) )
    {
        if( m_freeDragging )
        {
            const Vector2 delta = mouse - m_freeMouse;
            m_freeYaw += delta.x * 0.15f;
            m_freePitch = std::clamp( m_freePitch + delta.y * 0.15f, -85.f, 85.f );
        }
        m_freeDragging = true;
    }
    else
    {
        m_freeDragging = false;
    }
    m_freeMouse = mouse;
    m_freeFov = std::clamp( m_freeFov - input.GetMouseScrollDelta().y * 3.f, 15.f, 100.f );
    constexpr float kRadians = 0.01745329f;
    const float pitch = m_freePitch * kRadians, yaw = m_freeYaw * kRadians;
    const Vector3 forward( std::sin( yaw ) * std::cos( pitch ), -std::sin( pitch ), std::cos( yaw ) * std::cos( pitch ) );
    const Vector3 right( std::cos( yaw ), 0.f, -std::sin( yaw ) );
    Vector3 move;
    if( input.IsKeyDown( KeyCode::W ) ) move = move + forward;
    if( input.IsKeyDown( KeyCode::S ) ) move = move - forward;
    if( input.IsKeyDown( KeyCode::D ) ) move = move + right;
    if( input.IsKeyDown( KeyCode::A ) ) move = move - right;
    if( input.IsKeyDown( KeyCode::E ) ) move = move + Vector3( 0.f, 1.f, 0.f );
    if( input.IsKeyDown( KeyCode::Q ) ) move = move - Vector3( 0.f, 1.f, 0.f );
    const float speed = input.IsKeyDown( KeyCode::LeftShift ) ? 4.5f : 1.5f;
    m_freeEye = m_freeEye + move * ( speed * inDeltaTime );
    m_current.Eye = m_freeEye;
    m_current.Target = m_freeEye + forward;
    m_current.FieldOfView = m_freeFov;
    Transform& transform = m_camera->GetComponent<Transform>();
    transform.SetPosition( m_freeEye );
    transform.SetRotation( Vector3( m_freePitch, m_freeYaw, 0.f ) );
    if( Camera* camera = m_camera->TryGetComponent<Camera>() )
    {
        camera->SetFOV( m_freeFov );
    }
}


void Hideout::ApplyCamera( float inDeltaTime )
{
    if( !m_camera )
    {
        return;
    }
    if( m_freeLook )
    {
        UpdateFreeLook( inDeltaTime );
        return;
    }
    const Pose goal = m_reveal >= 0 && m_reveal < static_cast<int>( m_reveals.size() ) && m_chosen < 0 ? PoseOfReveal( m_reveals[m_reveal] ) : PoseOf( m_chosen );
    if( !m_hasCurrent )
    {
        m_current = goal;
        m_hasCurrent = true;
    }
    if( m_intro >= 0.f && m_chosen < 0 )
    {
        // The intro: down the stairs and into the room, eased in and out over kIntroSeconds.
        m_intro += inDeltaTime;
        const float u = std::clamp( m_intro / kIntroSeconds, 0.f, 1.f );
        const float e = u * u * u * ( u * ( u * 6.f - 15.f ) + 10.f );
        m_current.Eye = Lerp( m_introFrom.Eye, goal.Eye, e );
        m_current.Target = Lerp( m_introFrom.Target, goal.Target, e );
        m_current.FieldOfView = m_introFrom.FieldOfView + ( goal.FieldOfView - m_introFrom.FieldOfView ) * e;
        if( u >= 1.f )
        {
            m_intro = -1.f;
        }
    }
    else
    {
        // Eased: most of the way in about half a second.
        m_intro = -1.f;
        const float t = 1.f - std::exp( -inDeltaTime * 6.f );
        m_current.Eye = Lerp( m_current.Eye, goal.Eye, t );
        m_current.Target = Lerp( m_current.Target, goal.Target, t );
        m_current.FieldOfView += ( goal.FieldOfView - m_current.FieldOfView ) * t;
    }
    // A slow sway in the overview, so the room doesn't look like a still.
    static float sway = 0.f;
    sway += inDeltaTime;
    Vector3 eye = m_current.Eye;
    if( m_chosen < 0 )
    {
        eye = eye + Vector3( std::sin( sway * 0.21f ) * 0.08f, std::sin( sway * 0.33f ) * 0.03f, 0.f );
        // The camera leans a little toward the pointer, as a head turns to look.
        Vector3 lean;
        if( IWindow* window = GetEngine().GetWindow() )
        {
            const Vector2 size = window->GetSize();
            Input& input = GetEngine().GetInput();
            const Vector2 mouse = input.GetMousePosition() - input.GetMouseOffset();
            if( size.x > 1.f && size.y > 1.f && mouse.x >= 0.f && mouse.y >= 0.f && mouse.x <= size.x && mouse.y <= size.y )
            {
                lean = Vector3( ( mouse.x / size.x - 0.5f ) * 0.3f, -( mouse.y / size.y - 0.5f ) * 0.12f, 0.f );
            }
        }
        m_parallax = Lerp( m_parallax, lean, 1.f - std::exp( -inDeltaTime * 2.5f ) );
        eye = eye + m_parallax;
    }
    Transform& transform = m_camera->GetComponent<Transform>();
    transform.SetPosition( eye );
    transform.SetRotation( LookRotation( eye, m_current.Target ) );
    if( Camera* camera = m_camera->TryGetComponent<Camera>() )
    {
        camera->SetFOV( m_current.FieldOfView );
    }
}


void Hideout::UpdateLabels( RmlUiCore& inUi, const char* inModel )
{
    Camera* camera = m_camera ? m_camera->TryGetComponent<Camera>() : nullptr;
    inUi.ModelSetListCount( inModel, "stations", static_cast<int>( m_stations.size() ) );
    if( !camera )
    {
        return;
    }
    const glm::mat4 viewProjection = camera->GetProjectionMatrix().GetInternalMatrix() * camera->WorldToCamera.GetInternalMatrix();
    // Where each label goes (percent of the screen), pushed apart where two would overlap: the
    // lower of the two moves down until they clear (a label is about 19% wide and 7% tall).
    struct Spot
    {
        float X = 0.f;
        float Y = 0.f;
        bool Shown = false;
    };
    std::vector<Spot> spots( m_stations.size() );
    for( int i = 0; i < static_cast<int>( m_stations.size() ); ++i )
    {
        const Station& station = m_stations[i];
        const glm::vec4 clip = viewProjection * glm::vec4( station.Position.x, station.Position.y, station.Position.z, 1.f );
        Spot& spot = spots[i];
        // Not during the intro: the labels come up once the camera is in the room.
        const bool touring = m_reveal >= 0 && m_reveal < static_cast<int>( m_reveals.size() );
        spot.Shown = clip.w > 0.05f && m_chosen < 0 && !m_noticeShown && m_intro < 0.f && !touring;
        if( spot.Shown )
        {
            const float x = clip.x / clip.w;
            const float y = clip.y / clip.w;
            spot.Shown = std::abs( x ) < 1.05f && std::abs( y ) < 1.f;
            spot.X = std::clamp( ( x + 1.f ) * 50.f, 11.f, 89.f );
            spot.Y = std::clamp( ( 1.f - y ) * 50.f, 12.f, 90.f );
        }
    }
    std::vector<int> order;
    for( int i = 0; i < static_cast<int>( spots.size() ); ++i )
    {
        if( spots[i].Shown ) order.push_back( i );
    }
    std::sort( order.begin(), order.end(), [&spots]( int a, int b ) { return spots[a].Y < spots[b].Y; } );
    constexpr float kLabelWidth = 19.f;
    constexpr float kLabelHeight = 8.5f;
    for( size_t a = 0; a < order.size(); ++a )
    {
        for( size_t b = 0; b < a; ++b )
        {
            Spot& lower = spots[order[a]];
            const Spot& upper = spots[order[b]];
            if( std::abs( lower.X - upper.X ) < kLabelWidth && lower.Y - upper.Y < kLabelHeight )
            {
                lower.Y = upper.Y + kLabelHeight;
            }
        }
    }
    for( int i = 0; i < static_cast<int>( m_stations.size() ); ++i )
    {
        const Station& station = m_stations[i];
        inUi.ModelSetItemNumber( inModel, "stations", i, "index", i );
        inUi.ModelSetItemNumber( inModel, "stations", i, "shown", spots[i].Shown ? 1 : 0 );
        inUi.ModelSetItemString( inModel, "stations", i, "label", station.Label );
        inUi.ModelSetItemString( inModel, "stations", i, "hint", KindHint( station.Kind ) );
        // Each label a little crooked, its own way (the basement's labels are strips of tape).
        char tilt[32];
        std::snprintf( tilt, sizeof( tilt ), "rotate(%ddeg)", ( i * 5 ) % 7 - 3 );
        inUi.ModelSetItemString( inModel, "stations", i, "tilt", tilt );
        // Kept clear of the screen's edges (above), so a label at the side of the room isn't cut off.
        inUi.ModelSetItemString( inModel, "stations", i, "left", Percent( spots[i].X ) );
        inUi.ModelSetItemString( inModel, "stations", i, "top", Percent( std::min( spots[i].Y, 92.f ) ) );
    }
}


void Hideout::UpdateReadouts( float inDeltaTime )
{
    m_readoutTime += inDeltaTime;
    if( m_readouts.empty() )
    {
        return;
    }
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    if( profile.RecentSongs != m_recentKeys )
    {
        m_recentKeys = profile.RecentSongs;
        m_recentNames.clear();
        const std::vector<TrackData>& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
        for( const std::string& key : m_recentKeys )
        {
            const auto track = std::find_if( tracks.begin(), tracks.end(), [&key]( const TrackData& inTrack ) { return TrackDatabase::FavoriteKey( inTrack ) == key; } );
            m_recentNames.push_back( track != tracks.end() && !track->m_trackName.empty() ? track->m_trackName : key );
        }
    }
    const TrackData* playing = TrackRadio::GetInstance().GetCurrentTrack();
    // The wishlist: what the journey gives, leaving out what the first room comes with.
    std::vector<const ProgressionItem*> wishes;
    const ProgressionTier* first = progression.TierAt( 0 );
    for( const ProgressionItem& item : progression.Items() )
    {
        if( !first || std::find( first->Rewards.begin(), first->Rewards.end(), item.Id ) == first->Rewards.end() )
        {
            wishes.push_back( &item );
        }
    }
    for( Readout& readout : m_readouts )
    {
        std::string text;
        switch( static_cast<HideoutReadout::Source>( readout.Source ) )
        {
        case HideoutReadout::Source::NowPlaying:
            if( playing )
            {
                text = playing->m_trackName + ( playing->m_artistName.empty() ? std::string() : " - " + playing->m_artistName );
            }
            break;
        case HideoutReadout::Source::RecentSong:
            if( readout.Line >= 0 && readout.Line < static_cast<int>( m_recentNames.size() ) )
            {
                text = m_recentNames[readout.Line];
            }
            else if( readout.Line == static_cast<int>( m_recentNames.size() ) && playing )
            {
                // Nothing played yet: the setlist starts with whatever's on the radio.
                text = playing->m_trackName;
            }
            break;
        case HideoutReadout::Source::SongsPlayed: text = std::to_string( profile.SongsPlayed() ); break;
        case HideoutReadout::Source::FullCombos: text = std::to_string( profile.FullCombos() ); break;
        case HideoutReadout::Source::GigsPlayed: text = std::to_string( profile.CompletedGigs.size() ); break;
        case HideoutReadout::Source::LessonsPassed: text = std::to_string( profile.LessonsPassed() ); break;
        case HideoutReadout::Source::Wishlist:
        {
            const ProgressionItem* item = !readout.Item.empty() ? progression.FindItem( readout.Item )
                : readout.Line >= 0 && readout.Line < static_cast<int>( wishes.size() ) ? wishes[readout.Line] : nullptr;
            if( item )
            {
                const bool in = profile.UnlockedItems.count( "item:" + item->Id ) > 0 || progression.UnlockAll;
                text = std::string( in ? "[x] " : "[  ] " ) + item->Name;
            }
            break;
        }
        case HideoutReadout::Source::NextGoal: text = NextGoal(); break;
        case HideoutReadout::Source::BandName: text = profile.BandName.empty() ? std::string( "BAND NAME TBD" ) : profile.BandName; break;
        case HideoutReadout::Source::Clock:
        {
            const int minutes = static_cast<int>( ClockSeconds() / 60.0 ) % ( 24 * 60 );
            char clock[8];
            std::snprintf( clock, sizeof( clock ), "%02d:%02d", minutes / 60, minutes % 60 );
            text = clock;
            break;
        }
        }
        if( readout.Upper )
        {
            text = Capitals( text );
        }
        const size_t letters = Letters( text );
        const size_t room = readout.MaxLetters > 0 ? static_cast<size_t>( readout.MaxLetters ) : 0;
        if( room > 0 && letters > room )
        {
            if( readout.Scroll > 0.f )
            {
                // Round and round: the title, a gap, the title again.
                const std::string loop = text + "     ";
                const size_t length = Letters( loop );
                const size_t first = static_cast<size_t>( m_readoutTime / readout.Scroll ) % length;
                text = LetterRun( loop + loop, first, room );
            }
            else
            {
                text = LetterRun( text, 0, room > 3 ? room - 3 : room ) + "...";
            }
        }
        if( !text.empty() )
        {
            text = readout.Prefix + text;
        }
        if( text != readout.Shown && readout.Entity )
        {
            readout.Shown = text;
            if( TextRenderer* renderer = readout.Entity->TryGetComponent<TextRenderer>() )
            {
                renderer->Text = text;
            }
        }
    }
}


void Hideout::FillWishlist( RmlUiCore& inUi, const char* inModel ) const
{
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    // What's still to come first, the nearest first (what can be worked on now, then what needs
    // something else first, then a later room's), then what's already in.
    const auto gives = []( const std::vector<std::string>& inRewards, const std::string& inId ) { return std::find( inRewards.begin(), inRewards.end(), inId ) != inRewards.end(); };
    const auto rank = [&]( const ProgressionItem& inItem ) {
        if( profile.UnlockedItems.count( "item:" + inItem.Id ) > 0 || progression.UnlockAll )
        {
            return 3;
        }
        for( const ProgressionTier& tier : progression.Tiers() )
        {
            if( gives( tier.Rewards, inItem.Id ) ) return 2;
        }
        for( const ProgressionGig& gig : progression.Gigs() )
        {
            if( gives( gig.Rewards, inItem.Id ) ) return progression.GigOpen( gig, profile ) ? 0 : 1;
        }
        for( const ProgressionLessonStep& step : progression.LessonSteps() )
        {
            if( gives( step.Rewards, inItem.Id ) ) return progression.StepOpen( step, profile ) ? 0 : 1;
        }
        return 0;
    };
    std::vector<const ProgressionItem*> items;
    for( const ProgressionItem& item : progression.Items() )
    {
        items.push_back( &item );
    }
    std::stable_sort( items.begin(), items.end(), [&rank]( const ProgressionItem* a, const ProgressionItem* b ) { return rank( *a ) < rank( *b ); } );
    inUi.ModelSetListCount( inModel, "wishes", static_cast<int>( items.size() ) );
    for( int i = 0; i < static_cast<int>( items.size() ); ++i )
    {
        const ProgressionItem& item = *items[i];
        const bool in = profile.UnlockedItems.count( "item:" + item.Id ) > 0 || progression.UnlockAll;
        inUi.ModelSetItemString( inModel, "wishes", i, "name", item.Name );
        inUi.ModelSetItemString( inModel, "wishes", i, "description", item.Description );
        inUi.ModelSetItemString( inModel, "wishes", i, "how", in ? std::string() : progression.HowToUnlock( item.Id, profile ) );
        inUi.ModelSetItemNumber( inModel, "wishes", i, "got", in ? 1 : 0 );
        inUi.ModelSetItemNumber( inModel, "wishes", i, "item", static_cast<int>( items[i] - progression.Items().data() ) );
    }
}


void Hideout::FillRecords( RmlUiCore& inUi, const char* inModel ) const
{
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    std::vector<std::pair<std::string, std::string>> rows;
    rows.emplace_back( "Songs played", std::to_string( profile.SongsPlayed() ) );
    rows.emplace_back( "Full combos", std::to_string( profile.FullCombos() ) );
    rows.emplace_back( "Songs at 90% or better", std::to_string( profile.SongsAtAccuracy( 90.0 ) ) );
    int lessons = 0;
    for( const ProgressionLessonStep& step : progression.LessonSteps() )
    {
        lessons += static_cast<int>( step.Lessons.size() );
    }
    rows.emplace_back( "Lessons passed", std::to_string( profile.LessonsPassed() ) + " / " + std::to_string( lessons ) );
    rows.emplace_back( "Gigs played", std::to_string( profile.CompletedGigs.size() ) + " / " + std::to_string( progression.Gigs().size() ) );
    int items = 0;
    for( const ProgressionItem& item : progression.Items() )
    {
        items += profile.UnlockedItems.count( "item:" + item.Id ) > 0 ? 1 : 0;
    }
    rows.emplace_back( "Things in the hideout", std::to_string( items ) + " / " + std::to_string( progression.Items().size() ) );
    // The player's best songs, by best accuracy (a full combo marked).
    std::vector<std::pair<std::string, const PlayerProfile::SongRecord*>> best;
    for( const auto& [key, record] : profile.Songs() )
    {
        best.emplace_back( key, &record );
    }
    std::sort( best.begin(), best.end(), []( const auto& a, const auto& b ) { return a.second->BestAccuracy > b.second->BestAccuracy; } );
    if( !best.empty() )
    {
        rows.emplace_back( "Your best", "" );
        const std::vector<TrackData>& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
        for( size_t i = 0; i < best.size() && i < 5; ++i )
        {
            const std::string& key = best[i].first;
            const auto track = std::find_if( tracks.begin(), tracks.end(), [&key]( const TrackData& inTrack ) { return TrackDatabase::FavoriteKey( inTrack ) == key; } );
            const std::string name = track != tracks.end() && !track->m_trackName.empty() ? track->m_trackName : key;
            char value[48];
            std::snprintf( value, sizeof( value ), "%.1f%%%s", best[i].second->BestAccuracy, best[i].second->FullCombo ? "  FC" : "" );
            rows.emplace_back( name, value );
        }
    }
    for( const ProgressionMilestone& milestone : progression.Milestones() )
    {
        rows.emplace_back( milestone.Name, profile.UnlockedItems.count( "milestone:" + milestone.Id ) > 0 ? "Done" : "-" );
    }
    inUi.ModelSetListCount( inModel, "records", static_cast<int>( rows.size() ) );
    for( int i = 0; i < static_cast<int>( rows.size() ); ++i )
    {
        inUi.ModelSetItemString( inModel, "records", i, "name", rows[i].first );
        inUi.ModelSetItemString( inModel, "records", i, "value", rows[i].second );
    }
}


void Hideout::FillGigs( RmlUiCore& inUi, const char* inModel )
{
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    const std::vector<TrackData>& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    m_board.clear();
    if( const ProgressionAudition* audition = progression.PendingAudition( profile ) )
    {
        m_board.push_back( { audition, nullptr, nullptr, {} } );
    }
    // The story's bookings; the bonus after the credits shows once they've rolled.
    const bool finished = progression.StoryFinished( profile );
    for( const ProgressionStorySet& set : progression.StorySets() )
    {
        if( !set.PostCredits || finished )
        {
            m_board.push_back( { nullptr, &set, nullptr, progression.StorySetlist( set, tracks ) } );
        }
    }
    // Sets not placed in the campaign yet (Progression::ProposedStorySets), to play them through
    // while they're built: debug builds only, always booked.
    if( DebugAllowed() )
    {
        for( const ProgressionStorySet& set : progression.ProposedStorySets() )
        {
            m_board.push_back( { nullptr, &set, nullptr, progression.StorySetlist( set, tracks ) } );
        }
    }
    for( const ProgressionGig& gig : progression.Gigs() )
    {
        m_board.push_back( { nullptr, nullptr, &gig, progression.GigOpen( gig, profile ) ? progression.Setlist( gig, tracks ) : std::vector<int>() } );
    }
    inUi.ModelSetListCount( inModel, "gigs", static_cast<int>( m_board.size() ) );
    for( int i = 0; i < static_cast<int>( m_board.size() ); ++i )
    {
        const BoardRow& row = m_board[i];
        std::string name;
        std::string description;
        std::string detail;
        std::string songs;
        std::string state;
        std::string play = "PLAY THE GIG";
        bool open = false;
        std::vector<std::string> candidates;
        char text[200];
        if( row.Audition )
        {
            // The candidates each get a button; their pitch is the songs line.
            const ProgressionAudition& audition = *row.Audition;
            name = "Auditions for " + audition.Seat;
            description = audition.Description;
            detail = audition.Optional ? "Pick one to join the band, or keep the seat empty." : "Pick one to join the band.";
            for( const ProgressionCandidate& candidate : audition.Candidates )
            {
                songs += ( songs.empty() ? "" : "\n" ) + candidate.Name + " (" + candidate.Leans + "): " + candidate.Description + " \"" + candidate.Pitch + "\"";
                candidates.push_back( "TAKE " + candidate.Name );
            }
            state = "NOW";
        }
        else if( row.Story )
        {
            const ProgressionStorySet& set = *row.Story;
            const bool passed = progression.StoryPassed( set, profile );
            const bool booked = progression.StoryOpen( set, profile );
            const int missing = static_cast<int>( std::count( row.Setlist.begin(), row.Setlist.end(), -1 ) );
            const bool proposed = std::any_of( progression.ProposedStorySets().begin(), progression.ProposedStorySets().end(), [&set]( const ProgressionStorySet& inSet ) { return &inSet == &set; } );
            name = proposed ? "PROPOSED: " + set.Name : set.Name;
            description = set.Description;
            if( set.Continuous )
            {
                std::snprintf( text, sizeof( text ), "%d songs as one continuous show. Pass with an average of %.0f%%.", static_cast<int>( set.Songs.size() ), set.PassAccuracy );
            }
            else if( set.OneSitting )
            {
                std::snprintf( text, sizeof( text ), "%s%d songs in one sitting. Pass with an average of %.0f%%.", set.PostCredits ? "After the credits. " : "", static_cast<int>( set.Songs.size() ), set.PassAccuracy );
            }
            else
            {
                std::snprintf( text, sizeof( text ), "Act %d. %d songs, played in order. Pass with an average of %.0f%%.", set.Act, static_cast<int>( set.Songs.size() ), set.PassAccuracy );
            }
            detail = text;
            if( booked )
            {
                // Each song, marked banked or still needing a chart.
                const int next = progression.StoryNextSong( set, profile );
                const auto record = profile.Story.find( set.Id );
                for( int s = 0; s < static_cast<int>( set.Songs.size() ); ++s )
                {
                    const ProgressionStorySong& song = set.Songs[s];
                    std::string line = std::to_string( s + 1 ) + ". " + song.Artist + " - " + song.Title;
                    const bool banked = record != profile.Story.end() && s < static_cast<int>( record->second.Banked.size() ) && record->second.Banked[s] >= 0.0;
                    if( row.Setlist[s] < 0 )
                    {
                        line += " (no chart yet)";
                    }
                    else if( banked && !set.OneSitting )
                    {
                        std::snprintf( text, sizeof( text ), " (%.0f%%)", record->second.Banked[s] );
                        line += text;
                    }
                    songs += ( songs.empty() ? "" : "\n" ) + line;
                }
                if( !set.OneSitting && next > 0 )
                {
                    std::snprintf( text, sizeof( text ), " Average so far: %.0f%%.", progression.StoryAverage( set, profile ) );
                    detail += text;
                    play = "PLAY SONG " + std::to_string( next + 1 );
                }
            }
            open = booked && missing == 0;
            state = passed ? "PASSED" : !booked ? "LOCKED" : missing > 0 ? "NEEDS " + std::to_string( missing ) + ( missing == 1 ? " CHART" : " CHARTS" ) : "";
        }
        else
        {
            const ProgressionGig& gig = *row.Gig;
            const bool gigOpen = progression.GigOpen( gig, profile );
            for( int track : row.Setlist )
            {
                songs += ( songs.empty() ? "" : ", " ) + tracks[track].m_trackName;
            }
            if( gigOpen && songs.empty() )
            {
                songs = "No songs in your library yet.";
            }
            std::snprintf( text, sizeof( text ), "Side gig. %d songs at %s. Pass with an average of %.0f%%.", gig.Songs, gig.Venue.c_str(), gig.PassAccuracy );
            name = gig.Name;
            description = gig.Description;
            detail = text;
            open = gigOpen && !row.Setlist.empty();
            state = profile.CompletedGigs.count( gig.Id ) > 0 ? "PLAYED" : gigOpen ? "" : "LOCKED";
        }
        inUi.ModelSetItemNumber( inModel, "gigs", i, "index", i );
        inUi.ModelSetItemNumber( inModel, "gigs", i, "open", open ? 1 : 0 );
        inUi.ModelSetItemString( inModel, "gigs", i, "name", name );
        inUi.ModelSetItemString( inModel, "gigs", i, "description", description );
        inUi.ModelSetItemString( inModel, "gigs", i, "detail", detail );
        inUi.ModelSetItemString( inModel, "gigs", i, "songs", songs );
        inUi.ModelSetItemString( inModel, "gigs", i, "state", state );
        inUi.ModelSetItemString( inModel, "gigs", i, "play", play );
        // An audition's buttons: up to three candidates, and a pass for an optional seat.
        inUi.ModelSetItemNumber( inModel, "gigs", i, "candidates", static_cast<double>( candidates.size() ) );
        for( int c = 0; c < 3; ++c )
        {
            inUi.ModelSetItemString( inModel, "gigs", i, "candidate" + std::to_string( c ), c < static_cast<int>( candidates.size() ) ? candidates[c] : std::string() );
        }
        inUi.ModelSetItemNumber( inModel, "gigs", i, "can_skip", row.Audition && row.Audition->Optional ? 1 : 0 );
        // The debug menu's song buttons: any song of a story set whose songs are all there, locked or not.
        const bool debugSongs = row.Story && !row.Story->Songs.empty() && DebugAllowed()
            && std::find( row.Setlist.begin(), row.Setlist.end(), -1 ) == row.Setlist.end() && row.Setlist.size() == row.Story->Songs.size();
        inUi.ModelSetItemNumber( inModel, "gigs", i, "story_songs", debugSongs ? static_cast<double>( row.Story->Songs.size() ) : 0.0 );
    }
}


std::string Hideout::NextGoal() const
{
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    // The story comes first: an audition to hold, then the next booking the library can play.
    if( const ProgressionAudition* audition = progression.PendingAudition( profile ) )
    {
        return "Next: auditions for " + audition->Seat + " (the gig board).";
    }
    const std::vector<TrackData>& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    for( const ProgressionStorySet& set : progression.StorySets() )
    {
        if( !progression.StoryPassed( set, profile ) && progression.StoryOpen( set, profile ) && ( !set.PostCredits || progression.StoryFinished( profile ) ) )
        {
            const std::vector<int> setlist = progression.StorySetlist( set, tracks );
            if( std::find( setlist.begin(), setlist.end(), -1 ) == setlist.end() )
            {
                return "Next: " + set.Name + ", song " + std::to_string( progression.StoryNextSong( set, profile ) + 1 ) + " of " + std::to_string( set.Songs.size() ) + " (the gig board).";
            }
            break;
        }
    }
    // The first open gig not yet played, else the next locked one and what it needs.
    for( const ProgressionGig& gig : progression.Gigs() )
    {
        if( profile.CompletedGigs.count( gig.Id ) == 0 && progression.GigOpen( gig, profile ) )
        {
            return "Next: play " + gig.Name + " (the gig board).";
        }
    }
    for( const ProgressionGig& gig : progression.Gigs() )
    {
        if( profile.CompletedGigs.count( gig.Id ) > 0 )
        {
            continue;
        }
        std::string need;
        for( const std::string& stepId : gig.Requires.LessonSteps )
        {
            for( const ProgressionLessonStep& step : progression.LessonSteps() )
            {
                if( step.Id == stepId && !progression.StepDone( step, profile ) )
                {
                    need += ( need.empty() ? "" : " and " ) + step.Name;
                }
            }
        }
        return need.empty() ? "Next: " + gig.Name + "." : "Next: pass " + need + " (the practice pad) to get booked for " + gig.Name + ".";
    }
    return "You've played every gig. Go for full combos.";
}


Hideout::Action Hideout::Update( float inDeltaTime, RmlUiCore& inUi, const char* inModel )
{
    if( !m_ready )
    {
        inUi.ModelSetNumber( inModel, "hideout", 0 );
        return Action::None;
    }
    // The library's patterns arrive: a groove the player has played in a song opens its lesson.
    if( LessonPatternIndex::GetInstance().Poll() )
    {
        PlayerProfile& profile = PlayerProfile::GetInstance();
        if( !Progression::GetInstance().Evaluate( profile ).empty() )
        {
            m_notices = profile.Notices;
            m_noticeShown = !m_notices.empty();
            profile.Notices.clear();
            profile.Save();
        }
    }
    ApplyCamera( inDeltaTime );
    ApplyRadio( inDeltaTime );
    UpdateMusic( inDeltaTime );
    UpdateMotions( inDeltaTime );
    UpdateDrummer( inDeltaTime );
    UpdateMembers( inDeltaTime );
    UpdateFocus( inDeltaTime );
    UpdateReadouts( inDeltaTime );
    if( DebugAllowed() && GetEngine().GetInput().WasKeyPressed( KeyCode::F2 ) )
    {
        m_debugOpen = !m_debugOpen;
    }
    DebugUpdate( inUi, inModel );
    // The new items' tour: once the notice is read and the camera is in, each new thing in turn.
    if( m_reveal < 0 && !m_reveals.empty() && !m_noticeShown && m_intro < 0.f && m_chosen < 0 )
    {
        m_reveal = 0;
        m_revealAge = 0.f;
    }
    const bool touring = m_reveal >= 0 && m_reveal < static_cast<int>( m_reveals.size() );
    if( touring )
    {
        m_revealAge += inDeltaTime;
        if( m_revealAge > m_reveals[m_reveal].Seconds )
        {
            ++m_reveal;
            m_revealAge = 0.f;
        }
    }
    const bool showing = m_reveal >= 0 && m_reveal < static_cast<int>( m_reveals.size() );
    inUi.ModelSetString( inModel, "hideout_reveal", showing ? m_reveals[m_reveal].Label : std::string() );
    inUi.ModelSetString( inModel, "hideout_reveal_how", showing ? m_reveals[m_reveal].How : std::string() );
    // The hover light eases up over the pointed-at station (a little above it, toward the camera),
    // or over the new item being shown.
    if( m_highlight )
    {
        const bool hovering = m_hover >= 0 && m_hover < static_cast<int>( m_stations.size() ) && m_chosen < 0 && !m_noticeShown;
        const bool lit = hovering || showing;
        m_highlightLevel += ( ( lit ? 1.f : 0.f ) - m_highlightLevel ) * ( 1.f - std::exp( -inDeltaTime * 8.f ) );
        if( lit )
        {
            const Vector3 at = showing ? m_reveals[m_reveal].Centre : m_stations[m_hover].Position;
            const Vector3 toward = m_current.Eye - at;
            const float length = std::max( 0.01f, Distance( m_current.Eye, at ) );
            m_highlight->GetComponent<Transform>().SetPosition( at + toward * ( 0.7f / length ) + Vector3( 0.f, 0.35f, 0.f ) );
        }
        m_highlight->GetComponent<Light>().Intensity = 3.5f * m_highlightLevel;
    }
    UpdateLabels( inUi, inModel );
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const ProgressionTier* tier = Progression::GetInstance().TierAt( profile.HideoutTier );
    inUi.ModelSetNumber( inModel, "hideout", 1 );
    inUi.ModelSetNumber( inModel, "debug_overlay_hidden", m_overlayHidden ? 1 : 0 );
    inUi.ModelSetNumber( inModel, "hideout_tier", profile.HideoutTier );
    inUi.ModelSetNumber( inModel, "hideout_focus", m_chosen );
    inUi.ModelSetString( inModel, "hideout_room", tier ? tier->Name : std::string() );
    inUi.ModelSetString( inModel, "hideout_room_text", tier ? tier->Description : std::string() );
    inUi.ModelSetString( inModel, "hideout_goal", NextGoal() );
    inUi.ModelSetString( inModel, "hideout_panel", m_panel );
    inUi.ModelSetString( inModel, "hideout_status", m_status );
    inUi.ModelSetNumber( inModel, "band_naming", m_naming ? 1 : 0 );
    inUi.ModelSetString( inModel, "band_label", profile.BandName.empty() ? "Name the band" : "The band: " + profile.BandName + " (rename)" );
    std::string notice;
    if( m_noticeShown )
    {
        for( const std::string& line : m_notices )
        {
            notice += ( notice.empty() ? "" : "\n" ) + line;
        }
    }
    inUi.ModelSetString( inModel, "hideout_notice", notice );
    inUi.ModelSetString( inModel, "hideout_notice_title", m_movingIn && tier ? "Welcome to " + tier->Name : std::string( "While you were out" ) );
    const bool chosen = m_chosen >= 0 && m_chosen < static_cast<int>( m_stations.size() );
    inUi.ModelSetString( inModel, "hideout_title", chosen ? m_stations[m_chosen].Label : std::string() );
    inUi.ModelSetString( inModel, "hideout_hint", chosen ? KindHint( m_stations[m_chosen].Kind ) : std::string() );

    // The station's action, once the camera has nearly arrived.
    if( !chosen || m_actionDone )
    {
        return Action::None;
    }
    m_chosenAge += inDeltaTime;
    const Pose goal = PoseOf( m_chosen );
    if( m_chosenAge < 0.35f || ( Distance( m_current.Eye, goal.Eye ) > 0.15f && m_chosenAge < 1.2f ) )
    {
        return Action::None;
    }
    m_actionDone = true;
    const auto load = []( const char* inLevel ) {
        LoadSceneEvent event;
        event.Level = inLevel;
        event.Queue();
    };
    switch( static_cast<HideoutStation::Kind>( m_stations[m_chosen].Kind ) )
    {
    case HideoutStation::Kind::Kit:
        load( "Assets/TrackList.lvl" );
        return Action::None;
    case HideoutStation::Kind::PracticePad:
        load( "Assets/Practice.lvl" );
        return Action::None;
    case HideoutStation::Kind::Laptop:
        load( "Assets/DLC.lvl" );
        return Action::None;
    case HideoutStation::Kind::Mixer:
        return Action::OpenSettings;
    case HideoutStation::Kind::Radio:
        m_panel = "radio";
        return Action::ShowRadio;
    case HideoutStation::Kind::TrophyWall:
        FillRecords( inUi, inModel );
        m_panel = "records";
        return Action::None;
    case HideoutStation::Kind::GigBoard:
        FillGigs( inUi, inModel );
        m_panel = "gigs";
        return Action::None;
    case HideoutStation::Kind::Wishlist:
        FillWishlist( inUi, inModel );
        m_panel = "wishlist";
        return Action::None;
    case HideoutStation::Kind::Door:
        return Action::Quit;
    }
    return Action::None;
}


bool Hideout::HandleEvent( const std::string& inEvent, const json& inArgs, RmlUiCore& inUi, const char* inModel )
{
    if( inEvent.rfind( "debug_", 0 ) == 0 )
    {
        return DebugEvent( inEvent, inArgs, inUi, inModel );
    }
    if( inEvent == "station" )
    {
        const int station = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        if( station >= 0 && station < static_cast<int>( m_stations.size() ) )
        {
            Choose( station );
        }
        return true;
    }
    if( inEvent == "band_name_edit" )
    {
        m_naming = true;
        inUi.ModelSetString( inModel, "band_name_input", PlayerProfile::GetInstance().BandName );
        return true;
    }
    if( inEvent == "band_name_save" || inEvent == "band_name_cancel" )
    {
        if( inEvent == "band_name_save" )
        {
            // Trimmed, and short enough for a bedsheet.
            std::string name = inUi.ModelGetString( inModel, "band_name_input" );
            const size_t first = name.find_first_not_of( " \t" );
            name = first == std::string::npos ? std::string() : name.substr( first, name.find_last_not_of( " \t" ) - first + 1 );
            if( name.size() > 28 )
            {
                name.resize( 28 );
            }
            PlayerProfile& profile = PlayerProfile::GetInstance();
            profile.BandName = name;
            profile.Save();
            ApplyBandName();
        }
        m_naming = false;
        return true;
    }
    if( inEvent == "wish_show" )
    {
        ShowItem( static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) ) );
        return true;
    }
    if( inEvent == "station_hover" )
    {
        m_hover = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        return true;
    }
    if( inEvent == "hideout_back" )
    {
        Back();
        return true;
    }
    if( inEvent == "dismiss_notice" )
    {
        m_noticeShown = false;
        return true;
    }
    if( inEvent == "gig_play" )
    {
        const int index = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        const BoardRow* row = index >= 0 && index < static_cast<int>( m_board.size() ) ? &m_board[index] : nullptr;
        if( !row || row->Audition || row->Setlist.empty() || std::find( row->Setlist.begin(), row->Setlist.end(), -1 ) != row->Setlist.end() )
        {
            m_status = "That gig isn't open yet.";
            return true;
        }
        GigSession& session = GigSession::GetInstance();
        const bool begun = row->Story ? session.BeginStory( *row->Story, row->Setlist, PlayerProfile::GetInstance() ) : session.Begin( *row->Gig, row->Setlist );
        if( !begun || !session.LaunchCurrent() )
        {
            session.End();
            m_status = "Couldn't start the gig.";
        }
        return true;
    }
    if( inEvent == "gig_song" && DebugAllowed() )
    {
        // Debug: a story set from any song, whatever's locked or banked.
        const int index = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        const int song = static_cast<int>( UIModel::ArgNumber( inArgs, 1, 0.0 ) );
        const BoardRow* row = index >= 0 && index < static_cast<int>( m_board.size() ) ? &m_board[index] : nullptr;
        GigSession& session = GigSession::GetInstance();
        if( !row || !row->Story || !session.BeginStory( *row->Story, row->Setlist, PlayerProfile::GetInstance() ) || !session.JumpTo( song ) || !session.LaunchCurrent() )
        {
            session.End();
            m_status = "Couldn't start that song.";
        }
        return true;
    }
    if( inEvent == "audition_pick" || inEvent == "audition_skip" )
    {
        // Someone joins the band (or the optional seat stays empty), and the board moves on.
        const int index = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        const int pick = static_cast<int>( UIModel::ArgNumber( inArgs, 1, -1.0 ) );
        const BoardRow* row = index >= 0 && index < static_cast<int>( m_board.size() ) ? &m_board[index] : nullptr;
        if( !row || !row->Audition )
        {
            return true;
        }
        const Progression& progression = Progression::GetInstance();
        PlayerProfile& profile = PlayerProfile::GetInstance();
        const ProgressionAudition& audition = *row->Audition;
        const bool done = inEvent == "audition_skip" ? progression.DeclineAudition( audition.Id, profile )
            : pick >= 0 && pick < static_cast<int>( audition.Candidates.size() ) && progression.ChooseMember( audition.Id, audition.Candidates[pick].Id, profile );
        if( done )
        {
            m_status = inEvent == "audition_skip" ? "The " + audition.Seat + " seat stays empty." : audition.Candidates[pick].Name + " is in the band.";
            progression.Evaluate( profile );
            profile.Save();
            FillGigs( inUi, inModel );
        }
        return true;
    }
    (void)inUi;
    (void)inModel;
    return false;
}
