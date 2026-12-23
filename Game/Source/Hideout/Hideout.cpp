#include "Hideout/Hideout.h"
#include "Hideout/BandNames.h"
#include <optick.h>
#include "Mathf.h"
#include "CLog.h"
#include "Dementia.h"
#include "Components/Camera.h"
#include "Components/Lighting/Light.h"
#include "Components/Graphics/Mesh.h"
#include "Components/Graphics/Model.h"
#include "Components/Graphics/PostProcess.h"
#include "Components/Graphics/TextRenderer.h"
#include "Materials/StandardMaterial.h"
#include "Venue/Fursuit.h"
#include "Venue/VenuePlan.h"
#include "Components/DLCMenuController.h"
#include "Components/Hideout/HideoutMarkers.h"
#include "Components/SlotMachineController.h"
#include "Components/Transform.h"
#include "Components/UI/UISurface.h"
#include "Config/PlayerProfile.h"
#include "Core/CommandLine.h"
#include "CoreGame/BandSession.h"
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
#include "UI/TrackRadioUtils.h"
#include "CoreGame/PracticeSession.h"
#include "World/SceneSerializer.h"
#include "World/SceneStreaming.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <functional>

namespace
{
    const char* KindName( int inKind )
    {
        static const char* kNames[] = { "PLAY", "PRACTICE", "RADIO", "DLC", "STATS", "SETTINGS", "GIGS", "EXIT", "WISHLIST", "RECORDS", "DRUM ROLL", "THE BAND", "BAND NAME", "VOCAL TEST" };
        return inKind >= 0 && inKind < static_cast<int>( std::size( kNames ) ) ? kNames[inKind] : "";
    }


    // What the label's second line says the station is.
    const char* KindHint( int inKind )
    {
        static const char* kHints[] = { "The kit: play a song", "The practice pad: lessons", "The radio", "The laptop: more songs",
            "Totals, best songs, milestones", "The mixer: settings", "The board: gigs", "Leave", "The gear still to come",
            "Tapes and vinyl you've earned", "The slot machine: stake the band fund", "The band: looks and names",
            "The band's name: on the kick and the wall", "The mic: sing into it (experiment)" };
        return inKind >= 0 && inKind < static_cast<int>( std::size( kHints ) ) ? kHints[inKind] : "";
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


// The window's width over its height (16:9 with no window).
float Hideout::WindowAspect()
{
    IWindow* window = GetEngine().GetWindow();
    const Vector2 size = window ? window->GetSize() : Vector2( 16.f, 9.f );
    return size.y > 1.f ? size.x / size.y : 16.f / 9.f;
}


// A vertical field of view framed for 16:9, widened for a narrower window so the room is as
// wide as it was meant to be (a tall window shows more floor and ceiling instead of less room).
float Hideout::FitToWindow( float inVerticalDegrees )
{
    const float aspect = WindowAspect();
    constexpr float kDesigned = 16.f / 9.f;
    if( aspect >= kDesigned )
    {
        return inVerticalDegrees;
    }
    constexpr float kRadians = 0.01745329f;
    const float halfWide = std::atan( std::tan( inVerticalDegrees * 0.5f * kRadians ) * kDesigned );
    return std::min( 100.f, 2.f * std::atan( std::tan( halfWide ) / aspect ) / kRadians );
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
    ClearShelf();
    ClearRecords();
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
    OPTICK_EVENT( "Hideout::BuildBand" );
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
    // The drummer is the player, as they've made themselves (or as the band panel is trying them).
    const BandRoster::Member player = m_rosterOpen && m_rosterSeat == BandRoster::kPlayerSeat ? m_rosterDraft : BandRoster::Player( PlayerProfile::GetInstance() );
    m_band.Picks = {};
    m_band.Picks[VenueData::Drums] = { player.Body, player.Skin, player.Colors, player.Attachments };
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
    // Candy ruby on the four lacquered shells and the throne piping. The snare is chrome.
    int painted = 0;
    const auto paintMesh = [&]( Mesh* inMesh ) {
        if( !inMesh || !inMesh->MeshMaterial )
        {
            return;
        }
        Moonlight::Material& material = *inMesh->MeshMaterial;
        const Vector3 colour = material.DiffuseColor;
        const bool lacquer = std::abs( colour.x - 0.39f ) < 0.001f && colour.y < 0.04f && colour.z < 0.05f;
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
    // Five finishes; the models load on their own time, so keep at it for a while.
    m_finishWait += inDeltaTime;
    m_finishDone = painted >= 5 || m_finishWait > 10.f;
    if( m_finishDone )
    {
        INFO_FMT( "[Hideout]", "the kit's finish on %d parts", painted );
    }
}


void Hideout::UpdateDrummer( float inDeltaTime )
{
    OPTICK_EVENT( "Hideout::UpdateDrummer" );
    if( !m_hasDrummer )
    {
        return;
    }
    TrackRadio& radio = TrackRadio::GetInstance();
    // Behind the library the radio is the hovered song's preview: the drummer sits it out, as it
    // was, rather than build a band for every song pointed at. A room loaded there gets one with
    // no song.
    const bool unbuilt = m_bandTrack == reinterpret_cast<const void*>( 1 );
    const TrackData* track = m_library ? nullptr : radio.GetCurrentTrack();
    if( m_library ? unbuilt : track != m_bandTrack )
    {
        m_bandTrack = track;
        BuildBand( track );
    }
    if( radio.IsPlaying() && track )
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
    // The room owns the logo and band name even when a track change replaces the kit.
    // Keep the whole prefab just ahead of the raised lettering inside the maple hoop.
    if( Transform* kick = m_band.KickTransform(); kick && m_kickLogo )
    {
        Transform& face = m_kickLogo->GetComponent<Transform>();
        face.SetWorldPosition( kick->TransformPoint( Vector3( 0.f, 0.f, 0.231f ) ) );
        face.SetWorldRotation( kick->GetWorldRotation() * Quaternion::FromEulerDegrees( Vector3( 0.f, 180.f, 0.f ) ) );
        face.SetScale( kick->GetScale() );
    }
}


void Hideout::BuildMembers( World& inWorld, const std::vector<Entity*>& inEntities )
{
    m_members.clear();
    m_memberKit.Clear();
    m_memberGroup = EntityHandle();
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    // An audition can fill a seat without leaving the room. Keep both versions
    // of its props around and change them at the same time as the people.
    for( const EntityHandle& prop : m_memberProps )
    {
        if( prop ) prop->SetActive( prop->GetComponent<HideoutWhen>().MatchesProgress( progression, profile ) );
    }
    struct Spot
    {
        const HideoutMember* Marker;
        BandRoster::Member Look;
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
        // One spot a seat: the first in the room. Who sits there is the candidate the player took
        // at that seat's audition, as the player has made them over.
        const bool taken = std::any_of( spots.begin(), spots.end(), [&]( const Spot& inSpot ) { return inSpot.Marker->Seat == marker->Seat; } );
        BandRoster::Member look;
        if( !taken && BandRoster::Find( marker->Seat, progression, profile, look ) )
        {
            spots.push_back( { marker, std::move( look ), entity->GetComponent<Transform>().GetWorldPosition() } );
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
        if( member.Phone )
        {
            member.PhoneBody = m_memberKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, 0.f ), Vector3( 0.075f, 0.155f, 0.009f ), Vector3( 0.03f, 0.03f, 0.035f ), group,
                Vector3( 0.f, 0.f, 0.f ), false, "Phone" );
        }
        DressMember( member, spot.Look );
        INFO_FMT( "[Hideout]", "%s (%s) hangs out here, as %s in %s", member.Look.Name.c_str(), member.Seat.c_str(), BandRoster::BodyName( member.Look.Body ).c_str(),
            BandRoster::SkinName( member.Look.Skin ).c_str() );
    }
}


void Hideout::DressMember( Member& ioMember, const BandRoster::Member& inLook )
{
    Transform* group = m_memberGroup ? m_memberGroup->TryGetComponent<Transform>() : nullptr;
    if( !group )
    {
        return;
    }
    // The figure they had goes, and everything under it (World destroys a hierarchy).
    if( Transform* root = ioMember.Body.Root() )
    {
        if( root->Parent ) root->Parent->MarkForDelete();
    }
    ioMember.Body = Performer();
    ioMember.Look = inLook;
    Performer::Look look;
    look.ModelPath = BandRoster::BodyModel( inLook.Body );
    look.TexturePath = BandRoster::SkinTexture( inLook.Skin );
    look.Colors = inLook.Colors;
    look.Attachments = inLook.Attachments;
    ioMember.Body.Build( m_memberKit, group, ioMember.Feet, ioMember.Yaw, look );
    // Hidden until the model has loaded (UpdateMembers), so nobody shows in a T-pose.
    ioMember.Body.Show( false );
    ioMember.Shown = false;
    if( ioMember.PhoneBody )
    {
        ioMember.PhoneBody->SetActive( false );
    }
}


void Hideout::RebuildMembers()
{
    if( !m_world )
    {
        return;
    }
    std::vector<Entity*> hangouts;
    for( const EntityHandle& handle : m_hangouts )
    {
        if( handle ) hangouts.push_back( handle.Get() );
    }
    BuildMembers( *m_world, hangouts );
}


void Hideout::UpdateMembers( float inDeltaTime )
{
    OPTICK_EVENT( "Hideout::UpdateMembers" );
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
        member.Body.UpdateFur( inDeltaTime );
    }
}


void Hideout::UpdateFocus( float inDeltaTime )
{
    OPTICK_EVENT( "Hideout::UpdateFocus" );
    PostProcess* post = m_camera ? m_camera->TryGetComponent<PostProcess>() : nullptr;
    if( !post || !post->DepthOfField )
    {
        return;
    }
    const float distance = m_library && m_shelfFocus > 0.f ? m_shelfFocus : Vector3::Distance( m_current.Eye, m_current.Target );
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
        if( part.Entity->IsActiveSelf() != shown ) part.Entity->SetActive( shown );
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
    OPTICK_EVENT( "Hideout::UpdateMusic" );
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
        // Otherwise from the chart beside it, read below.
        m_beatReadWanted = track && track->m_beats.empty() && !track->GetDirectory().empty();
    }
    // A read that has finished is this song's grid, unless the radio has moved on since.
    if( m_beatRead.valid() && m_beatRead.wait_for( std::chrono::seconds( 0 ) ) == std::future_status::ready )
    {
        BeatGrid grid = m_beatRead.get();
        if( m_beatReadTrack == m_music.Track && !m_beatReadWanted )
        {
            m_music.Beats = std::move( grid.Beats );
            m_music.Measures = std::move( grid.Measures );
        }
        m_beatReadTrack = nullptr;
    }
    if( m_beatReadWanted && !m_beatRead.valid() && track )
    {
        m_beatReadWanted = false;
        m_beatReadTrack = track;
        m_beatRead = std::async( std::launch::async, [directory = track->GetDirectory()]() {
            BeatGrid grid;
            const Path file( directory + "/NoteData.txt" );
            if( file.Exists )
            {
                const json root = json::parse( File( file ).Read(), nullptr, false );
                if( root.is_object() && root.contains( "Beats" ) && root["Beats"].is_array() )
                {
                    for( const json& beat : root["Beats"] )
                    {
                        if( beat.is_array() && beat.size() >= 2 && beat[0].is_number() )
                        {
                            grid.Beats.push_back( beat[0].get<float>() );
                            grid.Measures.push_back( beat[1].is_number() && beat[1].get<int>() != 0 );
                        }
                    }
                }
            }
            return grid;
        } );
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
    OPTICK_EVENT( "Hideout::UpdateMotions" );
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
            if( !shine( on ? 1.f : 0.f ) && motion.Entity->IsActiveSelf() != on )
            {
                motion.Entity->SetActive( on );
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
    OPTICK_EVENT( "Hideout::ApplyRadio" );
    const auto radio = std::find_if( m_stations.begin(), m_stations.end(), []( const Station& inStation ) { return inStation.Kind == static_cast<int>( HideoutStation::Kind::Radio ); } );
    if( radio == m_stations.end() )
    {
        return;
    }
    const bool atRadio = m_chosen == static_cast<int>( radio - m_stations.begin() );
    // From across the room a small speaker, a little more of the song the nearer the camera is;
    // at the radio, all the room's speaker can play (m_speaker: a boombox in the basement, a
    // hi-fi in the studio).
    const float distance = Vector3::Distance( m_current.Eye, radio->Position );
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
    static const std::vector<const char*> kEvents = { "station", "station_hover", "hideout_back", "dismiss_notice", "gig_play", "gig_pick", "gig_practise", "gig_song", "audition_pick", "audition_skip", "debug_story", "debug_gig_complete", "band_name_edit",
        "band_name_save", "band_name_cancel", "band_name_roll", "debug_toggle", "debug_room", "debug_move_in", "debug_item", "debug_items", "debug_gig", "debug_step",
        "debug_time", "debug_evaluate", "debug_intro", "debug_tour", "debug_overlay", "debug_name", "debug_restore", "debug_reset", "debug_reload",
        "debug_freelook", "debug_hire", "debug_funds", "debug_cset", "debug_csong", "debug_cpick", "debug_radio_pick", "debug_plays", "debug_best", "debug_format", "debug_fill", "wish_show", "gig_open", "gig_song_pick", "gig_line_pick", "roster_open", "roster_close", "roster_edit", "roster_hover", "roster_body", "roster_skin", "roster_default", "roster_save",
        "roster_cancel", "roster_hair", "roster_eyes", "roster_glasses", "roster_scarf", "roster_neck", "roster_cuffs",
        "guitar_seat", "guitar_seat_difficulty", "coll_pick", "coll_open", "coll_radio", "coll_play", "coll_practise" };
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
    // The menu's labels over the props (UpdateLabels), and without a room its plain list
    // (UI/FrontEndMenu.h; MainMenuController fills that one).
    inUi.ModelSetListCount( inModel, "menu_tags", 0 );
    inUi.ModelSetListCount( inModel, "menu_entries", 0 );
    inUi.ModelSetNumber( inModel, "menu_shown", 0 );
    inUi.ModelSetNumber( inModel, "menu_kit", 0 );
    inUi.ModelSetString( inModel, "menu_hint", "" );
    inUi.ModelSetNumber( inModel, "band_naming", 0 );
    inUi.ModelSetString( inModel, "band_label", "" );
    inUi.ModelSetString( inModel, "hideout_funds", "" );
    inUi.ModelSetString( inModel, "band_name_input", "" );
    // The band panel (FillRoster).
    inUi.ModelSetNumber( inModel, "roster_count", 0 );
    inUi.ModelSetNumber( inModel, "roster_open", 0 );
    inUi.ModelSetNumber( inModel, "roster_editing", 0 );
    inUi.ModelSetNumber( inModel, "roster_changed", 0 );
    inUi.ModelSetNumber( inModel, "roster_here", 0 );
    inUi.ModelSetNumber( inModel, "roster_player", 0 );
    inUi.ModelSetNumber( inModel, "roster_fox", 0 );
    inUi.ModelSetNumber( inModel, "roster_has_scarf", 0 );
    inUi.ModelSetString( inModel, "roster_glasses", "" );
    inUi.ModelSetString( inModel, "roster_neck", "" );
    inUi.ModelSetString( inModel, "roster_cuffs", "" );
    for( const char* key : { "roster_hair", "roster_eyes", "roster_scarf" } )
    {
        inUi.ModelSetString( inModel, key, "" );
        inUi.ModelSetString( inModel, std::string( key ) + "_color", "#ffffff" );
    }
    // The list lands on this member (the player, or the one last opened).
    inUi.ModelSetNumber( inModel, "roster_at", 0 );
    inUi.ModelSetNumber( inModel, "roster_reset", 0 );
    for( const char* key : { "roster_label", "roster_status", "roster_seat", "roster_came", "roster_body", "roster_skin", "roster_name_input" } )
    {
        inUi.ModelSetString( inModel, key, "" );
    }
    inUi.ModelSetListCount( inModel, "roster_members", 0 );
    inUi.ModelSetListCount( inModel, "records", 0 );
    inUi.ModelSetListCount( inModel, "gigs", 0 );
    inUi.ModelSetListCount( inModel, "wishes", 0 );
    // The panels' lists for four pads (Docs/Hideout-and-Progression.md → The panels from the
    // kit): the gig board's level (0 the rows, 1 a set's songs, 2 a song's PLAY / PRACTISE), the
    // open set and song, where each list lands, the open set's songs; the wishlist's row.
    for( const char* key : { "gig_level", "gig_at", "gig_song_at", "wish_at" } )
    {
        inUi.ModelSetNumber( inModel, key, 0 );
    }
    inUi.ModelSetNumber( inModel, "gig_open", -1 );
    inUi.ModelSetNumber( inModel, "gig_song", -1 );
    // The records station's panel (FillCollection, HideoutRecords.cpp).
    RegisterCollection( inUi, inModel );
    // The guitarist's seat, on the gig board (CoreGame/BandSession.h).
    inUi.ModelSetNumber( inModel, "guitar_seat", 0 );
    inUi.ModelSetNumber( inModel, "guitar_seat_state", 0 );
    inUi.ModelSetString( inModel, "guitar_seat_label", "" );
    inUi.ModelSetString( inModel, "guitar_seat_difficulty", "" );
    // The debug menu (HideoutDebug.cpp).
    inUi.ModelSetNumber( inModel, "debug_allowed", DebugAllowed() ? 1 : 0 );
    inUi.ModelSetNumber( inModel, "debug_open", 0 );
    inUi.ModelSetNumber( inModel, "debug_overlay_hidden", 0 );
    inUi.ModelSetNumber( inModel, "debug_freelook", 0 );
    inUi.ModelSetNumber( inModel, "debug_time", 0 );
    inUi.ModelSetNumber( inModel, "debug_backup", 0 );
    inUi.ModelSetString( inModel, "debug_status", "" );
    inUi.ModelSetString( inModel, "debug_clock", "" );
    inUi.ModelSetString( inModel, "debug_cset_name", "" );
    inUi.ModelSetString( inModel, "debug_song", "" );
    inUi.ModelSetString( inModel, "debug_owned", "" );
    for( const char* list : { "debug_rooms", "debug_items", "debug_gigs", "debug_story", "debug_steps", "debug_csongs" } )
    {
        inUi.ModelSetListCount( inModel, list, 0 );
    }
}


bool Hideout::Start( World& inWorld, const EntityHandle& inCamera, bool inLibrary )
{
    Clear();
    m_library = inLibrary;
    m_arrived = false;
    m_world = &inWorld;
    m_camera = inCamera;
    if( inLibrary )
    {
        // Not home yet: a gig, the progression rules and the hideout's news are left as they are.
        return Load( false );
    }
    // Home: a gig left some other way than its own buttons is over.
    GigSession::GetInstance().End();
    // The library's patterns (which songs play which lesson), read in the background.
    LessonPatternIndex::GetInstance().Request();
    return Load( true );
}


void Hideout::SetLibraryMode( bool inOn )
{
    OPTICK_EVENT( "Hideout::SetLibraryMode" );
    if( m_library == inOn )
    {
        return;
    }
    m_library = inOn;
    if( !m_ready )
    {
        return;
    }
    // A room without a shelf keeps its camera where it is.
    const bool fly = m_hasCurrent && m_shelf.Has;
    m_hover = -1;
    m_highlightLevel = 0.f;
    if( m_highlight )
    {
        m_highlight->GetComponent<Light>().Intensity = 0.f;
    }
    m_intro = -1.f;
    if( inOn )
    {
        Choose( -1 );
        SetFreeLook( false );
        m_debugOpen = false;
        // A tour under way is over; one not started yet still waits.
        if( m_reveal >= 0 )
        {
            m_reveal = static_cast<int>( m_reveals.size() );
        }
        // The preview plays clean; back in the room the speaker closes in from there.
        m_radioOpen = 1.f;
        TrackRadio::GetInstance().SetSpeaker( RoomSpeaker(), 1.f, 0.f, 1.f );
    }
    if( fly )
    {
        m_flight = 0.f;
        m_flightFrom = m_current;
    }
    if( inOn || m_arrived )
    {
        return;
    }
    // The first time home since the scene came up at the library.
    GigSession::GetInstance().End();
    LessonPatternIndex::GetInstance().Request();
    PlayerProfile& profile = PlayerProfile::GetInstance();
    if( !Progression::GetInstance().Evaluate( profile ).empty() )
    {
        // Something opened that the room wasn't built with: build it again (which arrives).
        profile.Save();
        Reload( false );
        return;
    }
    Arrive( false );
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
            remove = named ? ( slot->WhenLocked ? in : !in ) : slot->RequireDefinition;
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
            case HideoutWhen::When::Story:
            case HideoutWhen::When::Gig: remove = remove || !when->MatchesProgress( progression, profile ); break;
            case HideoutWhen::When::Member: break; // BuildMembers also handles changes while here.
            // The stand-in sleeves: the library's shelf takes their place, below.
            case HideoutWhen::When::Menu: break;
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

    // The room's own record displays (HideoutRecords without Library): which records each shows,
    // from the collection as it is now. A display whose storage unit isn't in the room yet goes,
    // and what stands under it (its crate, its shoebox) with it.
    std::vector<Entity*> displays;
    std::vector<RecordDisplayPlan> displayPlans;
    {
        std::vector<RecordDisplaySpec> specs;
        for( Entity* entity : entities )
        {
            const HideoutRecords* records = entity->TryGetComponent<HideoutRecords>();
            Transform* transform = entity->TryGetComponent<Transform>();
            if( !records || records->Library || !transform || gone( transform ) )
            {
                continue;
            }
            RecordDisplaySpec spec;
            spec.Shows = records->Mode == HideoutRecords::Kind::Wall ? RecordDisplaySpec::Kind::Wall
                : records->Mode == HideoutRecords::Kind::Turntable ? RecordDisplaySpec::Kind::Turntable : RecordDisplaySpec::Kind::Run;
            spec.Unit = records->Unit;
            spec.Capacity = records->Capacity;
            spec.Rank = records->Rank;
            spec.GoldFirst = records->GoldFirst;
            specs.push_back( spec );
            displays.push_back( entity );
        }
        if( !specs.empty() )
        {
            const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
            const std::vector<RecordEntry> collection = progression.Collection( profile, tracks );
            const RecordCounts counts = RecordCollection::Count( collection );
            const RecordStorage storage = RecordCollection::Store( progression.CollectionRules(), counts, profile.HideoutTier );
            const std::vector<RecordEntry> mostPlayed = RecordDisplayPlanner::HasWall( specs ) ? progression.MostPlayed( profile, tracks, 1 << 20 ) : std::vector<RecordEntry>();
            displayPlans = RecordDisplayPlanner::Plan( progression.CollectionRules(), collection, storage, mostPlayed, specs );
            INFO_FMT( "[Hideout]", "the collection: %d tapes, %d vinyl, %d gold (%d owned), %d record displays", counts.Tapes, counts.Vinyls, counts.Golds, counts.Owned(),
                static_cast<int>( specs.size() ) );
        }
        for( size_t i = 0; i < displays.size(); ++i )
        {
            if( !displayPlans[i].Shown )
            {
                displays[i]->MarkForDelete();
                removed.push_back( displays[i] );
            }
        }
        // A display under one that just went goes with it (its records aren't its children).
        for( size_t i = 0; i < displays.size(); ++i )
        {
            if( displayPlans[i].Shown && gone( &displays[i]->GetComponent<Transform>() ) )
            {
                displayPlans[i].Shown = false;
            }
        }
    }

    // The room's records: the player's own on the library's shelf, in the hideout too. A room
    // without such a shelf keeps its stand-in sleeves.
    std::vector<Entity*> shelves;
    for( Entity* entity : entities )
    {
        const HideoutRecords* records = entity->TryGetComponent<HideoutRecords>();
        Transform* transform = entity->TryGetComponent<Transform>();
        if( records && records->Library && transform && !gone( transform ) )
        {
            shelves.push_back( entity );
        }
    }
    if( !shelves.empty() )
    {
        for( Entity* entity : entities )
        {
            const HideoutWhen* when = entity->TryGetComponent<HideoutWhen>();
            if( when && when->Show == HideoutWhen::When::Menu )
            {
                entity->MarkForDelete();
                removed.push_back( entity );
            }
        }
    }

    bool hasView = false;
    m_hasIntro = false;
    m_zones.clear();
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
        }
        if( HideoutZone* zone = entity->TryGetComponent<HideoutZone>() )
        {
            // As the overview's: the eye, looking along local +Z.
            Pose pose;
            pose.Eye = transform->GetWorldPosition();
            const Vector3 euler = transform->GetRotationEuler();
            constexpr float kRadians = 0.01745329f;
            const float pitch = euler.x * kRadians, yaw = euler.y * kRadians;
            pose.Target = pose.Eye + Vector3( std::sin( yaw ) * std::cos( pitch ), -std::sin( pitch ), std::cos( yaw ) * std::cos( pitch ) ) * 10.f;
            pose.FieldOfView = zone->FieldOfView;
            m_zones[zone->Zone] = pose;
        }
        if( HideoutStation* marker = entity->TryGetComponent<HideoutStation>() )
        {
            Station station;
            station.Kind = static_cast<int>( marker->Station );
            station.Label = marker->Label.empty() ? KindName( station.Kind ) : marker->Label;
            station.Position = transform->GetWorldPosition();
            station.LabelAt = station.Position + marker->LabelOffset;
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
                size = std::max( size, Vector3::Distance( child->GetWorldPosition(), centre ) + half );
                reach( *child );
            }
        };
        reach( transform );
        m_slots.push_back( { slot->Slot, centre, size, slot->ViewOffset } );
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
        // A blinking prop can switch itself back on. Leave authored inactive props alone.
        if( marker->Motion == HideoutMotion::Kind::Blink && ( !entity->IsActiveSelf() || !marker->IsEnabled() ) ) continue;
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
        if( entity->GetName() == "Kick Head Logo" )
        {
            m_kickLogo = transform->Parent;
        }
        if( HideoutBandName* marker = entity->TryGetComponent<HideoutBandName>(); marker && marker->IsEnabled() && entity->IsActiveSelf() )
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
    m_hangouts.clear();
    m_memberProps.clear();
    for( Entity* entity : entities )
    {
        const HideoutWhen* when = entity->TryGetComponent<HideoutWhen>();
        if( when && when->Show == HideoutWhen::When::Member && !gone( &entity->GetComponent<Transform>() ) )
        {
            m_memberProps.push_back( entity->GetComponent<Transform>().Parent );
        }
        if( entity->TryGetComponent<HideoutMember>() && !gone( &entity->GetComponent<Transform>() ) )
        {
            hangouts.push_back( entity );
            m_hangouts.push_back( entity->GetComponent<Transform>().Parent );
        }
    }
    LoadShelf( inWorld, shelves );
    BuildRecords( inWorld, displays, displayPlans );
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
    // A laptop station's screen, and a slot machine's: the nearest surface within reach of it
    // showing its kind of page (the store's, the machine's).
    for( Station& station : m_stations )
    {
        const bool laptop = station.Kind == static_cast<int>( HideoutStation::Kind::Laptop );
        const bool slots = station.Kind == static_cast<int>( HideoutStation::Kind::Slots );
        if( !laptop && !slots )
        {
            continue;
        }
        float nearest = 1.5f;
        for( Entity* entity : entities )
        {
            Transform* transform = entity->TryGetComponent<Transform>();
            if( transform && entity->HasComponent<UISurface>() && ( laptop ? entity->HasComponent<DLCMenuController>() : entity->HasComponent<SlotMachineController>() ) )
            {
                const float distance = Vector3::Distance( transform->GetWorldPosition(), station.Position );
                if( distance < nearest )
                {
                    nearest = distance;
                    station.Screen = EntityHandle( entity->GetId(), m_world );
                }
            }
        }
    }
    m_ready = true;
    const double loadMs = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - started ).count();
    INFO_FMT( "[Hideout]", "%s: %d stations, %d locked items hidden, %s%s, %s, %d entities, loaded in %.0f ms", scenePath.c_str(),
        static_cast<int>( m_stations.size() ), hidden, day ? "day" : "night", m_movingIn ? ", moving in" : "",
        m_shelf.Has ? "a shelf" : "no shelf", static_cast<int>( entities.size() ), loadMs );
    if( !m_library )
    {
        Arrive( true );
    }
    return true;
}


void Hideout::Arrive( bool inIntro )
{
    m_arrived = true;
    PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    if( m_movingIn )
    {
        profile.SeenTier = profile.HideoutTier;
        profile.Save();
    }
    // The way in: once a session and on moving in, not when a capture asks for a station. Coming
    // over from the library the camera is already in the room, so only a move in replays it.
    static bool introPlayed = false;
    const bool capture = CommandLine::Has( "--hideout-look" ) || CommandLine::Has( "--hideout-station" ) || CommandLine::Has( "--hideout-roster" ) || CommandLine::Has( "--gig" )
        || CommandLine::Has( "--hideout-eye" );
    if( m_hasIntro && ( ( inIntro && !introPlayed ) || m_movingIn ) && !capture && !CommandLine::Has( "--no-hideout-intro" ) )
    {
        introPlayed = true;
        ReplayIntro();
    }
    // The items just unlocked (PlayerProfile::NewItems), each where its slot's pieces are.
    if( !profile.NewItems.empty() )
    {
        Tour( profile.NewItems );
        profile.NewItems.clear();
        profile.Save();
    }
    m_notices = profile.Notices;
    m_noticeShown = !m_notices.empty();
    INFO_FMT( "[Hideout]", "home: %d notices", static_cast<int>( m_notices.size() ) );
    if( !profile.Notices.empty() )
    {
        profile.Notices.clear();
        profile.Save();
    }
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
    // --gig <id> [--gig-songs N] plays a gig straight away, once (for headless checks).
    static bool gigStarted = false;
    static const std::string kGig = CommandLine::GetString( "--gig" );
    if( !kGig.empty() && !gigStarted )
    {
        gigStarted = true;
        if( const ProgressionStorySet* set = progression.FindStorySet( kGig ) )
        {
            // A story set resumes where the profile left it (--story-song N plays song N instead,
            // whatever is locked); --gig-songs doesn't apply.
            GigSession& session = GigSession::GetInstance();
            const int song = CommandLine::GetInt( "--story-song", 0 );
            if( session.BeginStory( *set, progression.StorySetlist( *set, TrackDatabase::GetInstance().m_trackList.m_tracks ), PlayerProfile::GetInstance(), progression.UnlockAll )
                && ( song <= 0 || session.JumpTo( song - 1, true ) ) && session.LaunchCurrent() )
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
}


void Hideout::ReplayIntro()
{
    if( !m_hasIntro )
    {
        return;
    }
    m_intro = 0.f;
    m_flight = -1.f;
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
            m_reveals.push_back( { "NEW: " + item->Name, std::string(), slot->Centre, slot->Size, slot->View, 2.6f, slot->Slot } );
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
        slot->View, 4.f, slot->Slot } };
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
    m_kickLogo = EntityHandle();
    m_members.clear();
    m_memberKit.Clear();
    m_memberGroup = EntityHandle();
    m_hangouts.clear();
    m_memberProps.clear();
    ClearShelf();
    ClearRecords();
    m_rosterOpen = false;
    m_rosterSeat.clear();
    m_rosterHover.clear();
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
    m_wishReturn = false;
    m_wishKeep = false;
    m_panel.clear();
    m_hasCurrent = false;
    m_hover = -1;
    m_zones.clear();
    m_tags.clear();
    m_menuLit = false;
    m_highlightLevel = 0.f;
    m_freeLook = false;
    m_flight = -1.f;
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
    if( PoseOfScreen( station, pose ) )
    {
        return pose;
    }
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


bool Hideout::PoseOfScreen( const Station& inStation, Pose& outPose ) const
{
    Entity* entity = inStation.Screen.Get();
    UISurface* surface = entity ? entity->TryGetComponent<UISurface>() : nullptr;
    UISurface::WorldRect rect;
    if( !surface || !surface->GetWorldRect( rect ) || rect.HalfHeight <= 0.f )
    {
        return false;
    }
    // Straight on, so the page reads, at the distance where it fills 90% of the picture's
    // height or width, whichever runs out first.
    constexpr float kFill = 0.9f;
    const float fov = inStation.FieldOfView;
    const float tanHalf = std::tan( fov * 0.5f * 0.01745329f );
    const float aspect = std::max( WindowAspect(), 0.1f );
    const float distance = std::max( rect.HalfHeight / ( tanHalf * kFill ), rect.HalfWidth / ( tanHalf * aspect * kFill ) );
    outPose.Target = rect.Center;
    outPose.Eye = rect.Center + rect.Normal * distance;
    outPose.FieldOfView = fov;
    return true;
}


bool Hideout::ChooseKind( int inKind )
{
    for( int i = 0; i < static_cast<int>( m_stations.size() ); ++i )
    {
        if( m_stations[i].Kind == inKind )
        {
            Choose( i );
            return true;
        }
    }
    return false;
}


bool Hideout::HasStation( int inKind ) const
{
    return m_ready && std::any_of( m_stations.begin(), m_stations.end(), [inKind]( const Station& inStation ) { return inStation.Kind == inKind; } );
}


bool Hideout::AtOverview() const
{
    const bool touring = m_reveal >= 0 && m_reveal < static_cast<int>( m_reveals.size() );
    return m_ready && m_chosen < 0 && !m_noticeShown && m_intro < 0.f && !touring && !m_rosterOpen && !m_naming && !m_overlayHidden && !m_library && !m_freeLook;
}


bool Hideout::HasLaptopScreen() const
{
    return std::any_of( m_stations.begin(), m_stations.end(), []( const Station& inStation ) {
        return inStation.Kind == static_cast<int>( HideoutStation::Kind::Laptop ) && inStation.Screen.Get() != nullptr;
    } );
}


bool Hideout::HasSlotsScreen() const
{
    return std::any_of( m_stations.begin(), m_stations.end(), []( const Station& inStation ) {
        return inStation.Kind == static_cast<int>( HideoutStation::Kind::Slots ) && inStation.Screen.Get() != nullptr;
    } );
}


Vector3 Hideout::RevealView( const std::string& inSlot, const Vector3& inCentre, float inSize, const Vector3& inView ) const
{
    if( inView.x != 0.f || inView.y != 0.f || inView.z != 0.f )
    {
        return inView;
    }
    // From the doorway's side of it (most things are on a wall, and the way to it is clear from
    // there), far enough back for the whole thing, never below head height.
    const glm::vec3 centre = inCentre.InternalVector;
    glm::vec3 away = m_overview.Eye.InternalVector - centre;
    away.y = 0.f;
    away = glm::length( away ) > 0.01f ? glm::normalize( away ) : glm::vec3( 0.f, 0.f, -1.f );
    const float distance = std::clamp( 0.6f + inSize * 1.6f, 0.9f, 4.2f );
    const float rise = 0.3f + inSize * 0.25f;
    const auto eyeAt = [&]( float inTurn, float inDistance, float inRise ) {
        const glm::vec3 way = glm::angleAxis( glm::radians( inTurn ), glm::vec3( 0.f, 1.f, 0.f ) ) * away;
        glm::vec3 eye = centre + way * inDistance + glm::vec3( 0.f, inRise, 0.f );
        eye.y = std::max( eye.y, 1.15f );
        return eye;
    };
    // Whether the line from the eye to the item crosses a box, not counting the item's own
    // pieces, a box the item sits in or on (the bench under the pad, the wall behind the
    // flyer), or its last few centimetres.
    const auto blocked = [&]( const glm::vec3& inEye, float inClearance ) {
        for( const Obstacle& obstacle : m_obstacles )
        {
            if( !inSlot.empty() && obstacle.Slot == inSlot )
            {
                continue;
            }
            const glm::quat inverse = glm::conjugate( obstacle.Rotation );
            const glm::vec3 to = ( inverse * ( centre - obstacle.Centre ) ) / obstacle.Half;
            if( glm::all( glm::lessThanEqual( glm::abs( to ), glm::vec3( 1.02f ) ) ) )
            {
                continue;
            }
            // Not right up against anything either: a shop light filling half the picture.
            const glm::vec3 outside = glm::max( glm::abs( inverse * ( inEye - obstacle.Centre ) ) - obstacle.Half, glm::vec3( 0.f ) );
            if( glm::length( outside ) < inClearance )
            {
                return true;
            }
            if( obstacle.Small )
            {
                continue;
            }
            const glm::vec3 from = ( inverse * ( inEye - obstacle.Centre ) ) / obstacle.Half;
            // The segment against the box [-1, 1] on each axis (slabs), up to just short of the item.
            const float reach = std::max( 0.f, 1.f - 0.08f / std::max( glm::length( centre - inEye ), 0.01f ) );
            float enter = 0.f;
            float leave = reach;
            const glm::vec3 delta = to - from;
            bool apart = false;
            for( int axis = 0; axis < 3 && !apart; ++axis )
            {
                if( std::abs( delta[axis] ) < 1e-6f )
                {
                    apart = std::abs( from[axis] ) > 1.f;
                    continue;
                }
                float t0 = ( -1.f - from[axis] ) / delta[axis];
                float t1 = ( 1.f - from[axis] ) / delta[axis];
                if( t0 > t1 ) std::swap( t0, t1 );
                enter = std::max( enter, t0 );
                leave = std::min( leave, t1 );
                apart = enter > leave;
            }
            if( !apart )
            {
                return true;
            }
        }
        return false;
    };
    // Swing round it, a little at a time either way, then come closer, then try level with it
    // (a sign up by the ceiling), higher, and lower. Kept 40 cm clear of everything
    // first; where that can't be done, only out of it.
    for( const float clearance : { 0.4f, 0.f } )
    {
        for( const float lift : { rise, 0.f, rise + 0.55f, -0.35f } )
        {
            for( const float scale : { 1.f, 0.75f, 0.55f } )
            {
                const float closer = std::max( distance * scale, 0.6f + inSize );
                for( const float turn : { 0.f, 20.f, -20.f, 40.f, -40.f, 60.f, -60.f, 80.f, -80.f } )
                {
                    const glm::vec3 eye = eyeAt( turn, closer, lift );
                    if( !blocked( eye, clearance ) )
                    {
                        return Vector3( eye - centre );
                    }
                }
            }
        }
    }
    return Vector3( eyeAt( 0.f, distance, rise ) - centre );
}


Hideout::Pose Hideout::PoseOfReveal( const Reveal& inReveal ) const
{
    Pose pose;
    pose.Target = inReveal.Centre;
    const bool viewed = inReveal.Placed || inReveal.View.x != 0.f || inReveal.View.y != 0.f || inReveal.View.z != 0.f;
    pose.Eye = inReveal.Centre + ( viewed ? inReveal.View : RevealView( std::string(), inReveal.Centre, inReveal.Size, inReveal.View ) );
    pose.FieldOfView = 44.f;
    return pose;
}


void Hideout::GatherObstacles()
{
    // What could stand between the tour's camera and an item: everything drawn in the room
    // that's big enough to matter (the walls, the furniture, the couch), as boxes. A primitive is
    // its own box, turned as it is; a model's piece is the box round it, square to the room.
    // Sticks and pins never hide anything.
    m_obstacles.clear();
    const std::function<void( Transform& )> walk = [&]( Transform& inTransform ) {
        Entity* entity = inTransform.Parent.Get();
        const Mesh* mesh = entity ? entity->TryGetComponent<Mesh>() : nullptr;
        if( mesh )
        {
            Obstacle obstacle;
            if( mesh->GetType() == Moonlight::MeshType::Model )
            {
                const AABB bounds = mesh->GetWorldBounds( inTransform.GetLocalToWorldMatrix() );
                if( bounds.IsValid() )
                {
                    obstacle.Centre = ( bounds.Min.InternalVector + bounds.Max.InternalVector ) * 0.5f;
                    obstacle.Half = ( bounds.Max.InternalVector - bounds.Min.InternalVector ) * 0.5f;
                }
            }
            else
            {
                obstacle.Centre = inTransform.GetWorldPosition().InternalVector;
                obstacle.Rotation = inTransform.GetWorldRotation().InternalQuat;
                obstacle.Half = glm::abs( inTransform.GetWorldScale().InternalVector );
            }
            const float reach = std::max( { obstacle.Half.x, obstacle.Half.y, obstacle.Half.z } );
            // A stick or a pin can't hide anything, but a bulb that small still fills the picture
            // right in front of the lens: those only keep the camera away.
            obstacle.Small = reach < 0.06f;
            if( reach >= 0.01f )
            {
                obstacle.Half = glm::max( obstacle.Half, glm::vec3( 0.005f ) );
                for( Transform* up = &inTransform; up; up = up->GetParentTransform() )
                {
                    Entity* owner = up->Parent.Get();
                    if( const HideoutItemSlot* slot = owner ? owner->TryGetComponent<HideoutItemSlot>() : nullptr )
                    {
                        obstacle.Slot = slot->Slot;
                        break;
                    }
                }
                m_obstacles.push_back( obstacle );
            }
        }
        for( Transform* child : inTransform.GetChildren() )
        {
            if( child ) walk( *child );
        }
    };
    for( const EntityHandle& root : m_roots )
    {
        if( root && root->TryGetComponent<Transform>() ) walk( root->GetComponent<Transform>() );
    }
}


Hideout::Pose Hideout::PoseOfMember( int inMember ) const
{
    const Member& member = m_members[inMember];
    const glm::quat facing = Quaternion::FromEulerDegrees( Vector3( 0.f, member.Yaw, 0.f ) ).InternalQuat;
    const bool standing = member.How == static_cast<int>( HideoutMember::Rest::Stand );
    const glm::vec3 feet = member.Feet.InternalVector;
    glm::vec3 head = feet + glm::vec3( 0.f, standing ? 1.6f : member.SeatHeight + 0.6f, 0.f );
    if( member.Shown )
    {
        head = feet + facing * member.Body.HeadCentre();
    }
    return PoseOfFigure( feet, member.Yaw, head, standing, member.SeatHeight, inMember, false );
}


Hideout::Pose Hideout::PoseOfFigure( const glm::vec3& inFeet, float inYaw, const glm::vec3& inHead, bool inStanding, float inSeatHeight, int inSkipMember, bool inSkipDrummer ) const
{
    // From in front of them (they face into the room) and a little above, looking down over
    // anyone sat on the floor before them: the top of the head down to the seat (or the feet,
    // standing), with room to spare.
    const glm::quat facing = Quaternion::FromEulerDegrees( Vector3( 0.f, inYaw, 0.f ) ).InternalQuat;
    const bool standing = inStanding;
    const glm::vec3 feet = inFeet;
    const glm::vec3 head = inHead;
    const float top = head.y + ( m_rosterDraft.Body == Fursuit::kBody ? 0.48f : 0.3f );
    const float bottom = feet.y + ( standing ? 0.f : inSeatHeight * 0.55f );
    const glm::vec3 middle( head.x, ( top + bottom ) * 0.5f, head.z );
    glm::vec3 ahead = facing * glm::vec3( 0.f, 0.f, 1.f );
    ahead.y = 0.f;
    ahead = glm::length( ahead ) > 0.01f ? glm::normalize( ahead ) : glm::vec3( 0.f, 0.f, 1.f );
    // A little toward the room's overview too, which is clear of the walls.
    glm::vec3 toOverview = m_overview.Eye.InternalVector - middle;
    toOverview.y = 0.f;
    if( glm::length( toOverview ) > 0.01f )
    {
        ahead = glm::normalize( ahead * 0.75f + glm::normalize( toOverview ) * 0.25f );
    }
    Pose pose;
    pose.FieldOfView = FitToWindow( 38.f );
    constexpr float kRadians = 0.01745329f;
    const float distance = std::clamp( ( top - bottom ) * 0.5f / std::tan( pose.FieldOfView * 0.5f * kRadians ) * 1.12f, 1.6f, 3.6f );
    // Who could stand in the way: the drummer and their kit, and the other members, each an
    // upright cylinder. The camera swings round the member, a little at a time either way, until
    // the line to their head and chest is clear of all of them.
    struct Blocker
    {
        glm::vec3 Base;
        float Height = 0.f;
        float Radius = 0.f;
    };
    std::vector<Blocker> blockers;
    if( m_hasDrummer && !inSkipDrummer )
    {
        blockers.push_back( { m_drummerFeet.InternalVector, 1.9f, 1.35f } );
    }
    for( int i = 0; i < static_cast<int>( m_members.size() ); ++i )
    {
        if( i != inSkipMember )
        {
            const bool up = m_members[i].How == static_cast<int>( HideoutMember::Rest::Stand );
            blockers.push_back( { m_members[i].Feet.InternalVector, up ? 1.8f : m_members[i].SeatHeight + 0.75f, 0.38f } );
        }
    }
    const auto blocked = [&blockers]( const glm::vec3& inEye, const glm::vec3& inAt ) {
        for( int step = 1; step < 16; ++step )
        {
            const glm::vec3 point = inEye + ( inAt - inEye ) * ( static_cast<float>( step ) / 16.f );
            for( const Blocker& blocker : blockers )
            {
                const glm::vec2 flat( point.x - blocker.Base.x, point.z - blocker.Base.z );
                if( point.y > blocker.Base.y && point.y < blocker.Base.y + blocker.Height && glm::length( flat ) < blocker.Radius )
                {
                    return true;
                }
            }
        }
        return false;
    };
    const glm::vec3 lift( 0.f, 0.45f, 0.f );
    const glm::vec3 chest( head.x, head.y - 0.45f, head.z );
    glm::vec3 eye = middle + ahead * distance + lift;
    for( const float turn : { 0.f, 25.f, -25.f, 50.f, -50.f, 75.f, -75.f } )
    {
        const glm::vec3 way = glm::angleAxis( turn * kRadians, glm::vec3( 0.f, 1.f, 0.f ) ) * ahead;
        const glm::vec3 candidate = middle + way * distance + lift;
        if( !blocked( candidate, head ) && !blocked( candidate, chest ) )
        {
            eye = candidate;
            ahead = way;
            break;
        }
    }
    pose.Target = Vector3( middle );
    pose.Eye = Vector3( eye );
    // The panel covers the left of the screen: aim left of them, as PoseOf does for a station.
    const glm::vec3 right( ahead.z, 0.f, -ahead.x );
    const float shift = distance * std::tan( pose.FieldOfView * 0.5f * kRadians ) * 0.55f;
    pose.Target = pose.Target + Vector3( right * shift );
    return pose;
}


int Hideout::RosterFigure() const
{
    if( !m_rosterOpen || m_rosterSeat.empty() )
    {
        return -1;
    }
    for( int i = 0; i < static_cast<int>( m_members.size() ); ++i )
    {
        if( m_members[i].Seat == m_rosterSeat ) return i;
    }
    return -1;
}


bool Hideout::RosterPose( Pose& outPose ) const
{
    if( !m_rosterOpen || m_rosterSeat.empty() )
    {
        return false;
    }
    if( m_rosterSeat == BandRoster::kPlayerSeat )
    {
        if( !m_hasDrummer )
        {
            return false;
        }
        // On the throne behind the kit: their head as posed once the body is in, else about where it'll be.
        const glm::vec3 feet = m_drummerFeet.InternalVector;
        glm::vec3 head = feet + glm::vec3( 0.f, 1.2f, 0.f );
        if( m_bandShown && m_band.HasMember( VenueData::Drums ) )
        {
            head = m_band.HeadOf( VenueData::Drums ).InternalVector;
        }
        outPose = PoseOfFigure( feet, m_drummerYaw, head, false, 0.6f, -1, true );
        return true;
    }
    const int figure = RosterFigure();
    if( figure < 0 )
    {
        return false;
    }
    outPose = PoseOfMember( figure );
    return true;
}


void Hideout::UpdateRosterHover()
{
    // The band panel's gold (#ffd166): the orange hover colour sinks into the rooms' warm light.
    const Vector3 kColor( 1.f, 0.82f, 0.4f );
    const float kWidth = 0.025f;
    const std::string& hover = m_rosterOpen ? m_rosterHover : std::string();
    for( Member& member : m_members )
    {
        member.Body.SetOutline( !hover.empty() && member.Seat == hover, kColor, kWidth );
    }
    // The drummer is rebuilt with each song, so it's set every frame rather than on the change.
    if( m_bandShown )
    {
        m_band.SetOutline( VenueData::Drums, hover == BandRoster::kPlayerSeat, kColor, kWidth );
    }
}


void Hideout::OpenRoster( const std::string& inSeat, RmlUiCore& inUi, const char* inModel )
{
    // Whoever was being made over goes back as saved first.
    LeaveRoster( false );
    m_rosterOpen = true;
    m_rosterOtherSkin = -1;
    m_rosterStatus.clear();
    if( inSeat.empty() || !BandRoster::Find( inSeat, Progression::GetInstance(), PlayerProfile::GetInstance(), m_rosterDraft ) )
    {
        return;
    }
    Choose( -1 );
    m_rosterSeat = inSeat;
    inUi.ModelSetString( inModel, "roster_name_input", m_rosterDraft.Name );
}


void Hideout::LeaveRoster( bool inClose )
{
    if( m_rosterSeat == BandRoster::kPlayerSeat )
    {
        // The drummer as saved again: built afresh on the next update.
        m_bandTrack = reinterpret_cast<const void*>( 1 );
    }
    const int figure = RosterFigure();
    if( figure >= 0 )
    {
        BandRoster::Member saved;
        Member& member = m_members[figure];
        if( BandRoster::Find( member.Seat, Progression::GetInstance(), PlayerProfile::GetInstance(), saved )
            && ( saved.Body != member.Look.Body || saved.Skin != member.Look.Skin || saved.Colors != member.Look.Colors || saved.Attachments != member.Look.Attachments ) )
        {
            DressMember( member, saved );
        }
        else
        {
            member.Look = saved;
        }
    }
    m_rosterSeat.clear();
    if( inClose )
    {
        m_rosterOpen = false;
        m_rosterStatus.clear();
        m_rosterHover.clear();
    }
}


void Hideout::FillRoster( RmlUiCore& inUi, const char* inModel )
{
    const std::vector<BandRoster::Member> members = BandRoster::Members( Progression::GetInstance(), PlayerProfile::GetInstance() );
    inUi.ModelSetNumber( inModel, "roster_count", static_cast<double>( members.size() ) );
    // The player is always first; the rest are hired.
    const size_t hired = members.empty() ? 0 : members.size() - 1;
    inUi.ModelSetString( inModel, "roster_label", hired == 0 ? std::string( "You: your look and name" )
        : "You and the band: " + std::to_string( hired ) + ( hired == 1 ? " member" : " members" ) + " (looks and names)" );
    inUi.ModelSetNumber( inModel, "roster_open", m_rosterOpen ? 1 : 0 );
    inUi.ModelSetNumber( inModel, "roster_editing", m_rosterOpen && !m_rosterSeat.empty() ? 1 : 0 );
    inUi.ModelSetNumber( inModel, "roster_fox", !m_rosterSeat.empty() && m_rosterDraft.Body == Fursuit::kBody ? 1 : 0 );
    inUi.ModelSetString( inModel, "roster_status", m_rosterStatus );
    if( !m_rosterOpen )
    {
        return;
    }
    inUi.ModelSetListCount( inModel, "roster_members", static_cast<int>( members.size() ) );
    inUi.ModelSetNumber( inModel, "roster_at", m_rosterAt < static_cast<int>( members.size() ) ? m_rosterAt : 0 );
    inUi.ModelSetNumber( inModel, "roster_reset", m_rosterReset ? 1 : 0 );
    for( int i = 0; i < static_cast<int>( members.size() ); ++i )
    {
        const BandRoster::Member& member = members[i];
        std::string seat = member.Seat == BandRoster::kPlayerSeat ? std::string( "you, drums" ) : BandRoster::SeatPlayer( member.Seat );
        if( !seat.empty() ) seat[0] = static_cast<char>( std::toupper( static_cast<unsigned char>( seat[0] ) ) );
        inUi.ModelSetItemString( inModel, "roster_members", i, "name", member.Name );
        inUi.ModelSetItemString( inModel, "roster_members", i, "seat", seat );
        inUi.ModelSetItemNumber( inModel, "roster_members", i, "index", i );
        inUi.ModelSetItemNumber( inModel, "roster_members", i, "on", member.Seat == m_rosterSeat ? 1 : 0 );
        inUi.ModelSetItemNumber( inModel, "roster_members", i, "changed", BandRoster::Changed( member ) ? 1 : 0 );
    }
    if( m_rosterSeat.empty() )
    {
        return;
    }
    const BandRoster::Member& draft = m_rosterDraft;
    std::string seat = BandRoster::SeatPlayer( draft.Seat );
    inUi.ModelSetString( inModel, "roster_seat", seat );
    inUi.ModelSetString( inModel, "roster_came", draft.Candidate ? draft.Candidate->Name : std::string() );
    inUi.ModelSetNumber( inModel, "roster_player", draft.Seat == BandRoster::kPlayerSeat ? 1 : 0 );
    inUi.ModelSetString( inModel, "roster_body", std::to_string( draft.Body + 1 ) + " of " + std::to_string( BandRoster::BodyCount() ) );
    const BandRoster::SkinRange skins = BandRoster::SkinsFor( draft.Body );
    const int index = draft.Skin - skins.First;
    if( draft.Body == Fursuit::kBody )
    {
        const auto& skin = Fursuit::kSkins[index];
        inUi.ModelSetString( inModel, "roster_skin", std::string( skin.Name ) + "  " + std::to_string( index + 1 ) + "/" + std::to_string( skins.Count ) );
        const int neck = Fursuit::Selected( Fursuit::kNeckwear, draft.Attachments );
        const int cuffs = Fursuit::Selected( Fursuit::kCuffs, draft.Attachments );
        const int glasses = Fursuit::Selected( Fursuit::kGlasses, draft.Attachments );
        inUi.ModelSetString( inModel, "roster_glasses", Fursuit::kGlasses[glasses].Name );
        inUi.ModelSetNumber( inModel, "roster_has_scarf", Fursuit::kNeckwear[neck].Visible ? 1 : 0 );
        inUi.ModelSetString( inModel, "roster_neck", Fursuit::kNeckwear[neck].Name );
        inUi.ModelSetString( inModel, "roster_cuffs", Fursuit::kCuffs[cuffs].Name );
        const auto colors = Fursuit::Customize( skin, draft.Colors, draft.Attachments );
        const auto swatch = [&]( const char* key, const std::string& name, uint32_t rgb ) {
            char hex[8];
            std::snprintf( hex, sizeof( hex ), "#%06x", static_cast<unsigned>( rgb ) );
            inUi.ModelSetString( inModel, key, name.empty() ? "Match skin" : name );
            inUi.ModelSetString( inModel, std::string( key ) + "_color", hex );
        };
        swatch( "roster_hair", draft.Colors.Hair, colors[Fursuit::kHair] );
        swatch( "roster_eyes", draft.Colors.Eyes, colors[Fursuit::kIris] );
        swatch( "roster_scarf", draft.Colors.Scarf, colors[Fursuit::kScarf] );
    }
    else
    {
        inUi.ModelSetString( inModel, "roster_skin", std::to_string( index + 1 ) + " of " + std::to_string( skins.Count ) );
    }
    BandRoster::Member named = draft;
    named.Name = inUi.ModelGetString( inModel, "roster_name_input" );
    inUi.ModelSetNumber( inModel, "roster_changed", BandRoster::Changed( named ) ? 1 : 0 );
    inUi.ModelSetNumber( inModel, "roster_here", RosterFigure() >= 0 || ( draft.Seat == BandRoster::kPlayerSeat && m_hasDrummer ) ? 1 : 0 );
}


void Hideout::Choose( int inStation )
{
    if( inStation >= 0 )
    {
        m_flight = -1.f;
    }
    m_chosen = inStation;
    m_chosenAge = 0.f;
    m_actionDone = inStation < 0;
    m_panel.clear();
    // A wishlist reopened after SHOW ME sets this again once it is chosen (ChooseKind).
    m_wishKeep = false;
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
    if( m_rosterOpen )
    {
        // Out of a member's make-over to the list, then out of the panel.
        LeaveRoster( m_rosterSeat.empty() );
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
        // Inside a panel, one list up first: the gig board's song choice or open set, the
        // records' actions.
        if( m_panel == "gigs" && m_gigNav.Back() )
        {
            m_status.clear();
            return true;
        }
        if( m_panel == "collection" && m_collectionActions )
        {
            m_collectionActions = false;
            return true;
        }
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
        const Vector3 look = Mathf::LookEulerDegrees( m_current.Target - m_current.Eye );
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
    OPTICK_EVENT( "Hideout::ApplyCamera" );
    if( !m_camera )
    {
        return;
    }
    if( m_freeLook )
    {
        UpdateFreeLook( inDeltaTime );
        return;
    }
    Pose rosterPose;
    const bool rosterView = m_chosen < 0 && RosterPose( rosterPose );
    const Pose goal = m_library && m_shelf.Has ? PoseOfShelf()
        : rosterView ? rosterPose
        : m_reveal >= 0 && m_reveal < static_cast<int>( m_reveals.size() ) && m_chosen < 0 ? PoseOfReveal( m_reveals[m_reveal] )
        : m_chosen >= 0 ? PoseOf( m_chosen ) : MenuPose();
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
        m_current.Eye = Mathf::Lerp( m_introFrom.Eye, goal.Eye, e );
        m_current.Target = Mathf::Lerp( m_introFrom.Target, goal.Target, e );
        m_current.FieldOfView = m_introFrom.FieldOfView + ( goal.FieldOfView - m_introFrom.FieldOfView ) * e;
        if( u >= 1.f )
        {
            m_intro = -1.f;
        }
    }
    else if( m_flight >= 0.f )
    {
        // To the library's shelf or back: up over the furniture and down onto the shelf (the
        // same arc in reverse on the way out).
        m_flight += inDeltaTime;
        const float u = std::clamp( m_flight / kFlightSeconds, 0.f, 1.f );
        const float e = u * u * u * ( u * ( u * 6.f - 15.f ) + 10.f );
        const Vector3& shelfEnd = m_library ? goal.Eye : m_flightFrom.Eye;
        const Vector3 over( shelfEnd.x, std::max( m_flightFrom.Eye.y, goal.Eye.y ) + kFlightRise, shelfEnd.z );
        m_current.Eye = Mathf::Lerp( Mathf::Lerp( m_flightFrom.Eye, over, e ), Mathf::Lerp( over, goal.Eye, e ), e );
        m_current.Target = Mathf::Lerp( m_flightFrom.Target, goal.Target, e );
        m_current.FieldOfView = m_flightFrom.FieldOfView + ( goal.FieldOfView - m_flightFrom.FieldOfView ) * e;
        if( u >= 1.f )
        {
            m_flight = -1.f;
        }
    }
    else
    {
        // Eased: most of the way in about half a second.
        m_intro = -1.f;
        const float t = 1.f - std::exp( -inDeltaTime * 6.f );
        m_current.Eye = Mathf::Lerp( m_current.Eye, goal.Eye, t );
        m_current.Target = Mathf::Lerp( m_current.Target, goal.Target, t );
        m_current.FieldOfView += ( goal.FieldOfView - m_current.FieldOfView ) * t;
    }
    // A slow sway in the overview, so the room doesn't look like a still.
    static float sway = 0.f;
    sway += inDeltaTime;
    Vector3 eye = m_current.Eye;
    if( m_library )
    {
        // Behind the library the pointer is on the list, not looking around: a breath of sway.
        eye = eye + Vector3( std::sin( sway * 0.21f ) * 0.012f, std::sin( sway * 0.33f ) * 0.006f, 0.f );
    }
    else if( m_chosen < 0 && !rosterView )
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
        m_parallax = Mathf::Lerp( m_parallax, lean, 1.f - std::exp( -inDeltaTime * 2.5f ) );
        eye = eye + m_parallax;
    }
    Transform& transform = m_camera->GetComponent<Transform>();
    transform.SetPosition( eye );
    transform.SetRotation( Mathf::LookEulerDegrees( m_current.Target - eye ) );
    if( Camera* camera = m_camera->TryGetComponent<Camera>() )
    {
        camera->SetFOV( m_current.FieldOfView );
    }
}


void Hideout::UpdateLabels( RmlUiCore& inUi, const char* inModel )
{
    OPTICK_EVENT( "Hideout::UpdateLabels" );
    // The labels: one per entry of the menu, in its order, over the entry's prop (KindName stays
    // the stations' own name, for a label the menu gives none). An entry with no prop in this
    // room is a corner label.
    m_tags.clear();
    if( m_menuView.Shown )
    {
        for( const MenuView::Tag& tag : m_menuView.Tags )
        {
            TagSpot spot;
            spot.Corner = tag.Kind < 0 || !PropPoint( tag.Kind, spot.At, spot.Station, nullptr );
            spot.Label = tag.Label.empty() ? KindName( tag.Kind ) : tag.Label;
            spot.Entry = tag.Entry;
            m_tags.push_back( spot );
        }
    }
    // The log says where the labels are whenever that changes (captures, the room tickets).
    static std::string lastTags;
    std::string tags;
    for( const TagSpot& tag : m_tags )
    {
        char at[128];
        if( tag.Corner )
        {
            std::snprintf( at, sizeof( at ), " %s (corner)", tag.Label.c_str() );
        }
        else
        {
            std::snprintf( at, sizeof( at ), " %s (%.2f, %.2f, %.2f)", tag.Label.c_str(), tag.At.x, tag.At.y, tag.At.z );
        }
        tags += at;
    }
    if( tags != lastTags )
    {
        lastTags = tags;
        INFO_FMT( "[Hideout]", "labels:%s", tags.c_str() );
    }
    Camera* camera = m_camera ? m_camera->TryGetComponent<Camera>() : nullptr;
    inUi.ModelSetListCount( inModel, "menu_tags", static_cast<int>( m_tags.size() ) );
    if( !camera )
    {
        return;
    }
    const glm::mat4 viewProjection = camera->GetProjectionMatrix().GetInternalMatrix() * camera->WorldToCamera.GetInternalMatrix();
    // Where each label goes (percent of the screen), pushed apart where two would overlap: the
    // lower of the two moves down until they clear (a label is about 14% wide and 6% tall).
    struct Spot
    {
        float X = 0.f;
        float Y = 0.f;
        bool Shown = false;
    };
    std::vector<Spot> spots( m_tags.size() );
    const bool touring = m_reveal >= 0 && m_reveal < static_cast<int>( m_reveals.size() );
    // Not during the intro: the labels come up once the camera is in the room.
    const bool up = m_chosen < 0 && !m_noticeShown && m_intro < 0.f && !touring;
    for( int i = 0; i < static_cast<int>( m_tags.size() ); ++i )
    {
        Spot& spot = spots[i];
        if( m_tags[i].Corner )
        {
            spot.Shown = up;
            continue;
        }
        const glm::vec4 clip = viewProjection * glm::vec4( m_tags[i].At.x, m_tags[i].At.y, m_tags[i].At.z, 1.f );
        spot.Shown = up;
        if( spot.Shown )
        {
            // A prop off the picture (the camera turned to another, or behind it) keeps its
            // label, held at the screen's edge on its side: every label stays in the kit's walk.
            const float w = std::max( std::abs( clip.w ), 0.05f );
            const float x = clip.w > 0.05f ? clip.x / w : ( clip.x < 0.f ? 1.f : -1.f ) * 2.f;
            const float y = clip.w > 0.05f ? clip.y / w : 0.f;
            spot.X = std::clamp( ( x + 1.f ) * 50.f, 11.f, 89.f );
            spot.Y = std::clamp( ( 1.f - y ) * 50.f, 14.f, 88.f );
        }
    }
    // Clear of the header in the top left (MainMenu.rcss: 3vw in, 4vh down, 560dp across with its
    // padding and about 300dp tall; a label is 204dp by 50dp around its point): a label that
    // would sit on it goes just under it.
    {
        float width = 1600.f, height = 900.f;
        if( IWindow* window = GetEngine().GetWindow() )
        {
            const Vector2 size = window->GetSize();
            if( size.x > 1.f && size.y > 1.f )
            {
                width = size.x;
                height = size.y;
            }
        }
        // The overview switches to viewport units below 1536dp (MainMenu.rcss).
        // Scale its exclusion area with it, so the tags still sit by their props.
        const float dp = std::min( inUi.GetTextScale(), width / 1536.f );
        const float headerRight = ( 0.03f * width + ( 560.f + 102.f ) * dp ) / width * 100.f;
        const float headerBottom = ( 0.04f * height + ( 300.f + 70.f ) * dp ) / height * 100.f;
        for( int i = 0; i < static_cast<int>( spots.size() ); ++i )
        {
            if( spots[i].Shown && !m_tags[i].Corner && spots[i].X < headerRight && spots[i].Y < headerBottom )
            {
                spots[i].Y = headerBottom;
            }
        }
    }
    std::vector<int> order;
    for( int i = 0; i < static_cast<int>( spots.size() ); ++i )
    {
        if( spots[i].Shown && !m_tags[i].Corner ) order.push_back( i );
    }
    std::sort( order.begin(), order.end(), [&spots]( int a, int b ) { return spots[a].Y < spots[b].Y; } );
    const float aspect = std::max( WindowAspect(), 0.1f );
    const float labelWidth = 14.5f * ( 16.f / 9.f ) / aspect;
    constexpr float kLabelHeight = 6.6f;
    for( size_t a = 0; a < order.size(); ++a )
    {
        for( size_t b = 0; b < a; ++b )
        {
            Spot& lower = spots[order[a]];
            const Spot& upper = spots[order[b]];
            if( std::abs( lower.X - upper.X ) < labelWidth && lower.Y - upper.Y < kLabelHeight )
            {
                lower.Y = upper.Y + kLabelHeight;
            }
        }
    }
    for( int i = 0; i < static_cast<int>( m_tags.size() ); ++i )
    {
        const TagSpot& tag = m_tags[i];
        inUi.ModelSetItemNumber( inModel, "menu_tags", i, "index", i );
        inUi.ModelSetItemString( inModel, "menu_tags", i, "id", tag.Entry );
        inUi.ModelSetItemNumber( inModel, "menu_tags", i, "station", tag.Station );
        inUi.ModelSetItemNumber( inModel, "menu_tags", i, "corner", tag.Corner ? 1 : 0 );
        inUi.ModelSetItemNumber( inModel, "menu_tags", i, "shown", spots[i].Shown ? 1 : 0 );
        inUi.ModelSetItemString( inModel, "menu_tags", i, "label", tag.Label );
        // The entry the focus is on: where the kit lands, and lit.
        const bool on = tag.Entry == m_menuView.Focus;
        inUi.ModelSetItemNumber( inModel, "menu_tags", i, "on", on ? 1 : 0 );
        inUi.ModelSetItemNumber( inModel, "menu_tags", i, "lit", on && m_menuLit ? 1 : 0 );
        // Each label a little crooked, its own way (the basement's are strips of tape).
        char tilt[32];
        std::snprintf( tilt, sizeof( tilt ), "rotate(%ddeg)", tag.Corner ? 0 : ( ( tag.Station >= 0 ? tag.Station : i + 3 ) * 5 ) % 7 - 3 );
        inUi.ModelSetItemString( inModel, "menu_tags", i, "tilt", tilt );
        inUi.ModelSetItemString( inModel, "menu_tags", i, "left", Percent( spots[i].X ) );
        inUi.ModelSetItemString( inModel, "menu_tags", i, "top", Percent( std::min( spots[i].Y, 92.f ) ) );
    }
}


bool Hideout::PropPoint( int inKind, Vector3& outTag, int& outStation, std::vector<Vector3>* outPoints ) const
{
    outStation = -1;
    for( int i = 0; i < static_cast<int>( m_stations.size() ); ++i )
    {
        if( m_stations[i].Kind == inKind )
        {
            outStation = i;
            outTag = m_stations[i].LabelAt;
            if( outPoints ) outPoints->push_back( outTag );
            return true;
        }
    }
    // Until a room has the band's stations: the members' spots (at head height) for the band,
    // the band's name where it is biggest (the wall, not the kick) for its name.
    if( inKind == static_cast<int>( HideoutStation::Kind::Band ) )
    {
        Vector3 sum;
        int count = 0;
        for( const EntityHandle& spot : m_hangouts )
        {
            if( Entity* entity = spot.Get() )
            {
                const Vector3 head = entity->GetComponent<Transform>().GetWorldPosition() + Vector3( 0.f, 1.2f, 0.f );
                sum = sum + head;
                ++count;
                if( outPoints ) outPoints->push_back( head );
            }
        }
        if( count == 0 )
        {
            return false;
        }
        outTag = sum * ( 1.f / static_cast<float>( count ) );
        return true;
    }
    if( inKind == static_cast<int>( HideoutStation::Kind::BandName ) )
    {
        // The biggest of them (the banner on the wall, not the kick or a shirt's print).
        bool found = false;
        float biggest = 0.f;
        for( const BandNamePart& part : m_bandNameParts )
        {
            Entity* entity = part.Entity.Get();
            if( !entity )
            {
                continue;
            }
            const float size = std::abs( part.Scale.x * part.Scale.y ) + std::abs( part.TextSize );
            if( !found || size > biggest )
            {
                outTag = entity->GetComponent<Transform>().GetWorldPosition();
                biggest = size;
                found = true;
            }
        }
        if( found && outPoints ) outPoints->push_back( outTag );
        return found;
    }
    return false;
}


Hideout::Pose Hideout::MenuPose() const
{
    const Pose overview = PoseOf( -1 );
    if( !m_menuView.Shown || !m_menuView.Lean )
    {
        return overview;
    }
    // The focused label's prop: the eye stays where the overview's is and the view turns part of
    // the way to it, a touch closer, so walking the labels reads as looking round the room and
    // the other labels stay in the picture.
    for( const MenuView::Tag& tag : m_menuView.Tags )
    {
        if( tag.Entry != m_menuView.Focus || tag.Kind < 0 )
        {
            continue;
        }
        Vector3 at;
        int station = -1;
        if( !PropPoint( tag.Kind, at, station, nullptr ) )
        {
            break;
        }
        const glm::vec3 eye( overview.Eye.x, overview.Eye.y, overview.Eye.z );
        const glm::vec3 ahead = glm::vec3( overview.Target.x, overview.Target.y, overview.Target.z ) - eye;
        const glm::vec3 toProp = glm::vec3( at.x, at.y, at.z ) - eye;
        const float reach = glm::length( ahead );
        if( reach < 0.01f || glm::length( toProp ) < 0.01f )
        {
            break;
        }
        constexpr float kTurn = 0.3f;
        const glm::vec3 blended = glm::mix( ahead / reach, glm::normalize( toProp ), kTurn );
        if( glm::length( blended ) < 0.01f )
        {
            break;
        }
        const glm::vec3 target = eye + glm::normalize( blended ) * reach;
        Pose pose = overview;
        pose.Target = Vector3( target.x, target.y, target.z );
        pose.FieldOfView = overview.FieldOfView * 0.94f;
        return pose;
    }
    return overview;
}


void Hideout::UpdateReadouts( float inDeltaTime )
{
    OPTICK_EVENT( "Hideout::UpdateReadouts" );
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
        inUi.ModelSetItemNumber( inModel, "wishes", i, "index", i );
    }
}


void Hideout::FillRecords( RmlUiCore& inUi, const char* inModel ) const
{
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    // A row with no value is a section's heading: the kit's stops (STATS scrolls a section a press).
    std::vector<std::pair<std::string, std::string>> rows;
    rows.emplace_back( "Totals", "" );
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
    if( !progression.Milestones().empty() )
    {
        rows.emplace_back( "Milestones", "" );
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
        inUi.ModelSetItemNumber( inModel, "records", i, "index", i );
        inUi.ModelSetItemNumber( inModel, "records", i, "head", rows[i].second.empty() ? 1 : 0 );
        // The last row is a stop too, so the last section scrolls fully into view.
        inUi.ModelSetItemNumber( inModel, "records", i, "last", i + 1 == static_cast<int>( rows.size() ) ? 1 : 0 );
    }
}


void Hideout::FillGigs( RmlUiCore& inUi, const char* inModel )
{
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    const std::vector<TrackData>& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    const size_t boardSize = m_board.size();
    m_board.clear();
    if( const ProgressionAudition* audition = progression.PendingAudition( profile ) )
    {
        m_board.push_back( { audition, nullptr, nullptr, {} } );
    }
    // Story mode is the campaign mod (Mods/Campaign). Without it the board says where to get it.
    if( !progression.HasStory() )
    {
        m_board.push_back( { nullptr, nullptr, nullptr, {}, true } );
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
    // The board as the page lists it: a card for each row of m_board, and under a booked story
    // set's card a line per song (m_gigSongs). For the kit the cards are the list (about twenty
    // rows); a set opened makes its songs the list, a song chosen its PLAY / PRACTISE.
    struct Card
    {
        std::string Kind = "gig";
        std::string Name;
        std::string Description;
        std::string Detail;
        std::string Songs;
        std::string State;
        std::string Play = "PLAY THE GIG";
        bool Open = false;
        bool Booked = false;
        bool Head = false;      // the card's heading is its row (a story set, a side gig not open)
        std::vector<std::string> Candidates;
    };
    std::vector<Card> cards;
    std::vector<GigBoardNav::Row> navRows;
    m_gigSongs.assign( m_board.size(), {} );
    m_gigNextSong.assign( m_board.size(), 0 );
    for( int i = 0; i < static_cast<int>( m_board.size() ); ++i )
    {
        const BoardRow& row = m_board[i];
        Card card;
        GigBoardNav::Row navRow;
        char text[256];
        if( row.Audition )
        {
            // The candidates each get a row; their pitch is the songs line.
            const ProgressionAudition& audition = *row.Audition;
            card.Kind = "audition";
            card.Name = "Auditions for " + audition.Seat;
            card.Description = audition.Description;
            card.Detail = audition.Optional ? "Pick one to join the band, or keep the seat empty." : "Pick one to join the band.";
            for( const ProgressionCandidate& candidate : audition.Candidates )
            {
                card.Songs += ( card.Songs.empty() ? "" : "\n" ) + candidate.Name + " (" + candidate.Leans + "): " + candidate.Description + " \"" + candidate.Pitch + "\"";
                card.Candidates.push_back( "TAKE " + candidate.Name );
            }
            card.State = "NOW";
            navRow.Kind = GigBoardNav::RowKind::Audition;
        }
        else if( row.GetCampaign )
        {
            // The board doesn't land on it (NextUp passes a done side gig by); its button is the row.
            card.Kind = "campaign";
            card.Name = "Story mode";
            card.Description = "The band's story: thirteen sets from a basement to the end of everything, with auditions for the band between them.";
            card.Detail = "Story mode is the campaign, a separate download. Get it from the store on the laptop.";
            card.Play = "GET THE CAMPAIGN";
            card.Open = true;
            card.Booked = true;
            card.State = "NOT INSTALLED";
            navRow.Kind = GigBoardNav::RowKind::SideGig;
            navRow.Done = true;
        }
        else if( row.Story )
        {
            const ProgressionStorySet& set = *row.Story;
            const int count = static_cast<int>( set.Songs.size() );
            const bool passed = progression.StoryPassed( set, profile );
            const bool booked = progression.StoryOpen( set, profile );
            const int missing = static_cast<int>( std::count( row.Setlist.begin(), row.Setlist.end(), -1 ) );
            const bool proposed = std::any_of( progression.ProposedStorySets().begin(), progression.ProposedStorySets().end(), [&set]( const ProgressionStorySet& inSet ) { return &inSet == &set; } );
            card.Kind = "set";
            card.Head = true;
            card.Booked = booked;
            card.Name = proposed ? "PROPOSED: " + set.Name : set.Name;
            card.Description = set.Description;
            // The pass mark is each song's: what a run needs to beat it.
            if( set.OneSitting )
            {
                std::snprintf( text, sizeof( text ), "%s%d songs %s. Play every one at %.0f%% or better: a song under that ends the run, and nothing is kept.",
                    set.PostCredits ? "After the credits. " : "", count, set.Continuous ? "as one continuous show" : "in one sitting", set.PassAccuracy );
            }
            else if( set.Continuous )
            {
                std::snprintf( text, sizeof( text ), "%d songs as one continuous show. %.0f%% or better beats a song; a song under that stops the show.", count, set.PassAccuracy );
            }
            else
            {
                std::snprintf( text, sizeof( text ), "Act %d. %d songs, one at a time. Play a song at %.0f%% or better to beat it and open the next.", set.Act, count, set.PassAccuracy );
            }
            card.Detail = text;
            if( booked )
            {
                // A line for each song: beaten (with its best, and playable again), open to
                // play, or locked behind the one before it. The set can't start while the
                // library lacks any of its songs, so nothing is playable then, and each missing
                // song says so.
                int beatenCount = 0;
                for( int s = 0; s < count; ++s )
                {
                    const ProgressionStorySong& song = set.Songs[s];
                    const bool beaten = progression.StorySongBeaten( set, s, profile );
                    const bool open = progression.StorySongOpen( set, s, profile );
                    const double best = progression.StorySongBest( set, s, profile );
                    beatenCount += beaten ? 1 : 0;
                    GigSong line;
                    line.Name = std::to_string( s + 1 ) + ". " + song.Artist + " - " + song.Title;
                    line.Beaten = beaten;
                    if( beaten )
                    {
                        line.State = "BEATEN";
                        if( best >= 0.0 )
                        {
                            // One decimal, as the results screen prints it: 59.6 must not read as the mark.
                            std::snprintf( text, sizeof( text ), "BEATEN  %.1f%%", best );
                            line.State = text;
                        }
                    }
                    if( row.Setlist[s] < 0 )
                    {
                        line.State = "NO CHART";
                        line.Detail = "Not in your library yet. The set can't start without it.";
                        line.Locked = true;
                    }
                    else if( set.OneSitting )
                    {
                        // Played from the top, every time: only its first song starts it.
                        line.Open = s == 0 && missing == 0;
                    }
                    else if( open )
                    {
                        line.Open = missing == 0;
                        if( !beaten && best >= 0.0 )
                        {
                            std::snprintf( text, sizeof( text ), "Best so far %.1f%%. It takes %.0f%%.", best, set.PassAccuracy );
                            line.Detail = text;
                        }
                    }
                    else
                    {
                        line.State = "LOCKED";
                        line.Detail = "Beat " + set.Songs[s - 1].Title + " first.";
                        line.Locked = true;
                    }
                    if( line.Open )
                    {
                        line.Play = !set.OneSitting ? ( beaten ? "PLAY AGAIN" : "PLAY" ) : set.Continuous ? "START THE SHOW" : "START THE RUN";
                    }
                    line.Practise = row.Setlist[s] >= 0 && TrackRadioUtils::CanPractise( row.Setlist[s] );
                    m_gigSongs[i].push_back( std::move( line ) );
                }
                if( !passed && !set.OneSitting && beatenCount > 0 )
                {
                    card.Detail += " " + std::to_string( beatenCount ) + " of " + std::to_string( count ) + " beaten.";
                }
                m_gigNextSong[i] = std::clamp( progression.StoryNextSong( set, profile ), 0, std::max( 0, count - 1 ) );
            }
            card.State = passed ? "PASSED" : !booked ? "LOCKED" : missing > 0 ? "NEEDS " + std::to_string( missing ) + ( missing == 1 ? " CHART" : " CHARTS" ) : "";
            navRow.Kind = GigBoardNav::RowKind::StorySet;
            navRow.Booked = booked;
            navRow.Done = passed;
            navRow.Complete = missing == 0;
        }
        else
        {
            const ProgressionGig& gig = *row.Gig;
            const bool gigOpen = progression.GigOpen( gig, profile );
            for( int track : row.Setlist )
            {
                card.Songs += ( card.Songs.empty() ? "" : ", " ) + tracks[track].m_trackName;
            }
            if( gigOpen && card.Songs.empty() )
            {
                card.Songs = "No songs in your library yet.";
            }
            std::snprintf( text, sizeof( text ), "Side gig. %d songs at %s. Pass with an average of %.0f%%.", gig.Songs, gig.Venue.c_str(), gig.PassAccuracy );
            card.Name = gig.Name;
            card.Description = gig.Description;
            card.Detail = text;
            card.Open = gigOpen && !row.Setlist.empty();
            card.Booked = gigOpen;
            // An open gig's row is its PLAY THE GIG; one that can't be played is its heading.
            card.Head = !card.Open;
            card.State = profile.CompletedGigs.count( gig.Id ) > 0 ? "PLAYED" : gigOpen ? "" : "LOCKED";
            navRow.Kind = GigBoardNav::RowKind::SideGig;
            navRow.Booked = card.Open;
            navRow.Done = profile.CompletedGigs.count( gig.Id ) > 0;
        }
        cards.push_back( std::move( card ) );
        navRows.push_back( navRow );
    }
    // The list is the board's lines: each card, then under a story set's card a line per song
    // ("song" >= 0; "index" is the card's board row on both kinds), so every set shows its songs.
    int lines = static_cast<int>( cards.size() );
    for( const std::vector<GigSong>& songs : m_gigSongs )
    {
        lines += static_cast<int>( songs.size() );
    }
    inUi.ModelSetListCount( inModel, "gigs", lines );
    int at = 0;
    for( int i = 0; i < static_cast<int>( cards.size() ); ++i )
    {
        const Card& card = cards[i];
        const BoardRow& row = m_board[i];
        const int songCount = static_cast<int>( m_gigSongs[i].size() );
        for( int song = -1; song < songCount; ++song, ++at )
        {
            const bool head = song < 0;
            const GigSong* line = head ? nullptr : &m_gigSongs[i][song];
            inUi.ModelSetItemNumber( inModel, "gigs", at, "index", i );
            inUi.ModelSetItemNumber( inModel, "gigs", at, "song", song );
            inUi.ModelSetItemString( inModel, "gigs", at, "kind", card.Kind );
            inUi.ModelSetItemString( inModel, "gigs", at, "set_id", row.Story ? row.Story->Id : "" );
            inUi.ModelSetItemNumber( inModel, "gigs", at, "open", ( head ? card.Open : line->Open ) ? 1 : 0 );
            inUi.ModelSetItemNumber( inModel, "gigs", at, "booked", card.Booked ? 1 : 0 );
            inUi.ModelSetItemNumber( inModel, "gigs", at, "head", head && card.Head ? 1 : 0 );
            inUi.ModelSetItemNumber( inModel, "gigs", at, "locked", ( head ? card.State == "LOCKED" : line->Locked ) ? 1 : 0 );
            inUi.ModelSetItemNumber( inModel, "gigs", at, "beaten", !head && line->Beaten ? 1 : 0 );
            inUi.ModelSetItemNumber( inModel, "gigs", at, "practise", !head && line->Practise ? 1 : 0 );
            inUi.ModelSetItemString( inModel, "gigs", at, "name", head ? card.Name : line->Name );
            inUi.ModelSetItemString( inModel, "gigs", at, "description", head ? card.Description : std::string() );
            inUi.ModelSetItemString( inModel, "gigs", at, "detail", head ? card.Detail : line->Detail );
            // A story set's songs are its lines below; a side gig's are named on its card.
            inUi.ModelSetItemString( inModel, "gigs", at, "songs", head && songCount == 0 ? card.Songs : std::string() );
            inUi.ModelSetItemString( inModel, "gigs", at, "state", head ? card.State : line->State );
            inUi.ModelSetItemString( inModel, "gigs", at, "play", head ? card.Play : line->Play );
            // An audition's rows: up to three candidates, and a pass for an optional seat.
            inUi.ModelSetItemNumber( inModel, "gigs", at, "candidates", head ? static_cast<double>( card.Candidates.size() ) : 0.0 );
            for( int c = 0; c < 3; ++c )
            {
                inUi.ModelSetItemString( inModel, "gigs", at, "candidate" + std::to_string( c ), head && c < static_cast<int>( card.Candidates.size() ) ? card.Candidates[c] : std::string() );
            }
            inUi.ModelSetItemNumber( inModel, "gigs", at, "can_skip", head && row.Audition && row.Audition->Optional ? 1 : 0 );
            // The debug menu's song buttons: any song of a story set whose songs are all there, locked or not.
            const bool debugSongs = head && row.Story && !row.Story->Songs.empty() && DebugAllowed()
                && std::find( row.Setlist.begin(), row.Setlist.end(), -1 ) == row.Setlist.end() && row.Setlist.size() == row.Story->Songs.size();
            inUi.ModelSetItemNumber( inModel, "gigs", at, "story_songs", debugSongs ? static_cast<double>( row.Story->Songs.size() ) : 0.0 );
        }
    }
    // The board opens on its rows, on what's next. Filled again while it is up with the same rows
    // (the debug menu marked a song), the open set and song stay.
    const bool refill = m_panel == "gigs" && boardSize == m_board.size() && m_gigNav.OpenSet() < static_cast<int>( m_board.size() );
    if( !refill )
    {
        m_gigNav.Reset( GigBoardNav::NextUp( navRows ) );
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


void Hideout::UpdateRoom( float inDeltaTime, bool inRadio )
{
    OPTICK_EVENT( "Hideout::UpdateRoom" );
    ApplyCamera( inDeltaTime );
    if( inRadio )
    {
        ApplyRadio( inDeltaTime );
    }
    UpdateMusic( inDeltaTime );
    UpdateMotions( inDeltaTime );
    UpdateDrummer( inDeltaTime );
    UpdateMembers( inDeltaTime );
    UpdateRosterHover();
    UpdateRecords( inDeltaTime );
    UpdateFocus( inDeltaTime );
    UpdateReadouts( inDeltaTime );
}


Hideout::Action Hideout::Update( float inDeltaTime, RmlUiCore& inUi, const char* inModel )
{
    OPTICK_EVENT( "Hideout::Update" );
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
    // --hideout-roster <seat>[,<body>,<skin>]: the band panel open on that member, once, in that
    // body and skin (cast indices, not saved) when given (captures). hover:<seat> opens the list
    // with that seat's name pointed at instead.
    static bool rosterAsked = false;
    static const std::string kRoster = CommandLine::GetString( "--hideout-roster" );
    if( !rosterAsked && kRoster.rfind( "hover:", 0 ) == 0 )
    {
        rosterAsked = true;
        OpenRoster( std::string(), inUi, inModel );
        m_rosterHover = kRoster.substr( 6 );
        INFO_FMT( "[Hideout]", "roster: the list, %s pointed at", m_rosterHover.c_str() );
    }
    if( !rosterAsked && !kRoster.empty() )
    {
        rosterAsked = true;
        const size_t comma = kRoster.find( ',' );
        OpenRoster( kRoster.substr( 0, comma ), inUi, inModel );
        int body = -1;
        int skin = -1;
        if( comma != std::string::npos && std::sscanf( kRoster.c_str() + comma + 1, "%d,%d", &body, &skin ) == 2 && BandRoster::BodyWears( body, skin ) && !m_rosterSeat.empty() )
        {
            m_rosterDraft.Body = body;
            m_rosterDraft.Skin = skin;
            const int figure = RosterFigure();
            if( figure >= 0 ) DressMember( m_members[figure], m_rosterDraft );
            if( m_rosterSeat == BandRoster::kPlayerSeat ) m_bandTrack = reinterpret_cast<const void*>( 1 );
        }
        Pose start;
        const bool framed = RosterPose( start );
        if( framed )
        {
            m_current = start;
            m_hasCurrent = true;
        }
        INFO_FMT( "[Hideout]", "roster: %s%s", kRoster.c_str(), m_rosterSeat.empty() ? " (no such member)" : !framed ? " (not in this room)" : "" );
    }
    UpdateRoom( inDeltaTime, true );
    // The records on their shelf, none of them out.
    UpdateShelf( inDeltaTime );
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
    // The wishlist's SHOW ME has shown its item (or Back cut it short): back to the wishlist, on
    // the row it was pressed on.
    if( m_wishReturn && m_reveal >= static_cast<int>( m_reveals.size() ) )
    {
        m_wishReturn = false;
        m_wishKeep = ChooseKind( static_cast<int>( HideoutStation::Kind::Wishlist ) );
    }
    if( showing && !m_reveals[m_reveal].Placed )
    {
        // Where to see it from, worked out as it comes up: by then the room's models have loaded.
        Reveal& reveal = m_reveals[m_reveal];
        GatherObstacles();
        reveal.View = RevealView( reveal.Slot, reveal.Centre, reveal.Size, reveal.View );
        reveal.Placed = true;
    }
    inUi.ModelSetString( inModel, "hideout_reveal", showing ? m_reveals[m_reveal].Label : std::string() );
    inUi.ModelSetString( inModel, "hideout_reveal_how", showing ? m_reveals[m_reveal].How : std::string() );
    // The hover light eases up over the pointed-at station (a little above it, toward the camera),
    // or over the new item being shown.
    if( m_highlight )
    {
        const bool hovering = m_hover >= 0 && m_hover < static_cast<int>( m_stations.size() ) && m_chosen < 0 && !m_noticeShown;
        // The menu's focused entry lights its prop the same way (a pointed-at label wins).
        m_menuLit = false;
        if( m_menuView.Shown && !m_menuView.Focus.empty() && m_chosen < 0 )
        {
            for( const MenuView::Tag& tag : m_menuView.Tags )
            {
                int station = -1;
                if( tag.Entry == m_menuView.Focus && tag.Kind >= 0 )
                {
                    m_menuLit = PropPoint( tag.Kind, m_menuLitAt, station, nullptr );
                }
            }
        }
        const bool lit = hovering || showing || m_menuLit;
        m_highlightLevel += ( ( lit ? 1.f : 0.f ) - m_highlightLevel ) * ( 1.f - std::exp( -inDeltaTime * 8.f ) );
        if( lit )
        {
            const Vector3 at = showing ? m_reveals[m_reveal].Centre : hovering ? m_stations[m_hover].LabelAt : m_menuLitAt;
            const Vector3 toward = m_current.Eye - at;
            const float length = std::max( 0.01f, Vector3::Distance( m_current.Eye, at ) );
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
    inUi.ModelSetString( inModel, "hideout_funds", "Band fund: " + BandFunds::Format( profile.Funds ) );
    inUi.ModelSetString( inModel, "hideout_panel", m_panel );
    inUi.ModelSetString( inModel, "hideout_status", m_status );
    inUi.ModelSetNumber( inModel, "band_naming", m_naming ? 1 : 0 );
    inUi.ModelSetString( inModel, "band_label", profile.BandName.empty() ? "Name the band" : "The band: " + profile.BandName + " (rename)" );
    FillRoster( inUi, inModel );
    // The guitarist's seat: offered on the gig board while a guitar controller is plugged in.
    // The wait for its Start lasts only while the board is up.
    {
        BandSession& band = BandSession::GetInstance();
        if( band.IsListening() && m_panel == "gigs" )
        {
            band.KeepListening();
        }
        inUi.ModelSetNumber( inModel, "guitar_seat", band.GuitarConnected() || band.HasGuitarist() ? 1 : 0 );
        inUi.ModelSetNumber( inModel, "guitar_seat_state", band.SeatState() );
        inUi.ModelSetString( inModel, "guitar_seat_label", band.SeatLabel() );
        inUi.ModelSetString( inModel, "guitar_seat_difficulty", GuitarCharts::DifficultyName( band.Difficulty() ) );
    }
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
    // Titled as the menu calls the station (STATS, RECORDS), else as the room or KindName does.
    const auto label = chosen ? m_panelLabels.find( m_stations[m_chosen].Kind ) : m_panelLabels.end();
    const bool labelled = label != m_panelLabels.end() && !label->second.first.empty();
    inUi.ModelSetString( inModel, "hideout_title", !chosen ? std::string() : labelled ? label->second.first : m_stations[m_chosen].Label );
    inUi.ModelSetString( inModel, "hideout_hint", !chosen ? std::string() : labelled && !label->second.second.empty() ? label->second.second : std::string( KindHint( m_stations[m_chosen].Kind ) ) );
    // The panels' lists for four pads: the gig board's level and where each list lands, the
    // records' actions, the wishlist's row.
    inUi.ModelSetNumber( inModel, "gig_level", m_gigNav.Level() );
    inUi.ModelSetNumber( inModel, "gig_open", m_gigNav.OpenSet() );
    inUi.ModelSetNumber( inModel, "gig_song", m_gigNav.OpenSong() );
    inUi.ModelSetNumber( inModel, "gig_at", m_gigNav.RowAt() );
    inUi.ModelSetNumber( inModel, "gig_song_at", m_gigNav.SongAt() );
    inUi.ModelSetNumber( inModel, "coll_actions", m_collectionActions ? 1 : 0 );
    inUi.ModelSetNumber( inModel, "coll_at", m_collectionAt );
    inUi.ModelSetNumber( inModel, "wish_at", m_wishAt );

    // A record just put on the radio from the records panel: the radio widget slides in to say so.
    if( m_collectionRadioShown )
    {
        m_collectionRadioShown = false;
        return Action::ShowRadio;
    }
    // The station's action, once the camera has nearly arrived.
    if( !chosen || m_actionDone )
    {
        return Action::None;
    }
    // The kit opens the library over this room: no stop at the kit, straight on to the shelf.
    const HideoutStation::Kind chosenKind = static_cast<HideoutStation::Kind>( m_stations[m_chosen].Kind );
    if( chosenKind == HideoutStation::Kind::Kit )
    {
        Choose( -1 );
        return Action::OpenLibrary;
    }
    // The band and its name open their panels over the room the same way: no stop at the prop.
    if( chosenKind == HideoutStation::Kind::Band )
    {
        Choose( -1 );
        m_naming = false;
        OpenRoster( std::string(), inUi, inModel );
        return Action::None;
    }
    if( chosenKind == HideoutStation::Kind::BandName )
    {
        Choose( -1 );
        m_naming = true;
        inUi.ModelSetString( inModel, "band_name_input", PlayerProfile::GetInstance().BandName );
        return Action::None;
    }
    m_chosenAge += inDeltaTime;
    const Pose goal = PoseOf( m_chosen );
    if( m_chosenAge < 0.35f || ( Vector3::Distance( m_current.Eye, goal.Eye ) > 0.15f && m_chosenAge < 1.2f ) )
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
    case HideoutStation::Kind::PracticePad:
        load( "Assets/Practice.lvl" );
        return Action::None;
    case HideoutStation::Kind::Laptop:
        // The store opens on the laptop's own screen; a room without one still has its scene.
        if( m_stations[m_chosen].Screen.Get() != nullptr )
        {
            return Action::OpenDLC;
        }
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
        // Fresh from the menu it lands on its first row; back from SHOW ME, on the row it left.
        if( !m_wishKeep )
        {
            m_wishAt = 0;
        }
        m_wishKeep = false;
        FillWishlist( inUi, inModel );
        m_panel = "wishlist";
        return Action::None;
    case HideoutStation::Kind::Records:
        m_collectionPick = -1;
        m_collectionActions = false;
        FillCollection( inUi, inModel );
        m_panel = "collection";
        return Action::None;
    case HideoutStation::Kind::Slots:
        // The machine plays on its own screen; one without a screen has nothing to open.
        if( m_stations[m_chosen].Screen.Get() != nullptr )
        {
            return Action::OpenSlots;
        }
        m_status = "The machine is out of order.";
        return Action::None;
    case HideoutStation::Kind::Door:
        return Action::Quit;
    case HideoutStation::Kind::VocalTest:
        load( "Assets/Vocals.lvl" );
        return Action::None;
    case HideoutStation::Kind::Kit:
    case HideoutStation::Kind::Band:
    case HideoutStation::Kind::BandName:
        break; // Handled above.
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
    if( inEvent.rfind( "roster_", 0 ) == 0 )
    {
        if( inEvent == "roster_hover" )
        {
            // Only the room's outline follows the pointer; the panel's status stays.
            const std::vector<BandRoster::Member> members = BandRoster::Members( Progression::GetInstance(), PlayerProfile::GetInstance() );
            const int index = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
            m_rosterHover = index >= 0 && index < static_cast<int>( members.size() ) ? members[index].Seat : std::string();
            if( !m_rosterHover.empty() )
            {
                INFO_FMT( "[Hideout]", "roster: %s pointed at or focused", m_rosterHover.c_str() );
            }
            return true;
        }
        const auto step = [&inArgs]( int inValue, int inCount ) {
            const int by = UIModel::ArgNumber( inArgs, 0, 1.0 ) < 0.0 ? -1 : 1;
            return inCount > 0 ? ( ( inValue + by ) % inCount + inCount ) % inCount : 0;
        };
        // The figure in the room wears the draft as it changes.
        const auto preview = [this]() {
            if( m_rosterSeat == BandRoster::kPlayerSeat )
            {
                // The drummer is the band's: built afresh, in the draft, on the next update.
                m_bandTrack = reinterpret_cast<const void*>( 1 );
                return;
            }
            const int figure = RosterFigure();
            if( figure >= 0 ) DressMember( m_members[figure], m_rosterDraft );
        };
        m_rosterStatus.clear();
        // Only AS THEY CAME lands the rows on KEEP IT; anything else lands as usual.
        m_rosterReset = inEvent == "roster_default";
        if( inEvent == "roster_open" )
        {
            m_naming = false;
            OpenRoster( std::string(), inUi, inModel );
        }
        else if( inEvent == "roster_close" )
        {
            LeaveRoster( true );
        }
        else if( inEvent == "roster_edit" )
        {
            const std::vector<BandRoster::Member> members = BandRoster::Members( Progression::GetInstance(), PlayerProfile::GetInstance() );
            const int index = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
            if( index >= 0 && index < static_cast<int>( members.size() ) )
            {
                m_rosterAt = index;
                OpenRoster( members[index].Seat, inUi, inModel );
            }
        }
        else if( m_rosterSeat.empty() )
        {
            return true;
        }
        else if( inEvent == "roster_body" )
        {
            m_rosterDraft.Body = step( m_rosterDraft.Body, BandRoster::BodyCount() );
            // Stepping through the fox and back preserves the Town skin, and vice versa.
            if( !BandRoster::BodyWears( m_rosterDraft.Body, m_rosterDraft.Skin ) )
            {
                std::swap( m_rosterDraft.Skin, m_rosterOtherSkin );
                if( !BandRoster::BodyWears( m_rosterDraft.Body, m_rosterDraft.Skin ) )
                {
                    m_rosterDraft.Skin = BandRoster::SkinsFor( m_rosterDraft.Body ).First;
                }
            }
            preview();
        }
        else if( inEvent == "roster_skin" )
        {
            const BandRoster::SkinRange skins = BandRoster::SkinsFor( m_rosterDraft.Body );
            m_rosterDraft.Skin = skins.First + step( m_rosterDraft.Skin - skins.First, skins.Count );
            preview();
        }
        else if( m_rosterDraft.Body == Fursuit::kBody && ( inEvent == "roster_hair" || inEvent == "roster_eyes" || inEvent == "roster_scarf" ) )
        {
            SkinColors& colors = m_rosterDraft.Colors;
            std::string& selected = inEvent == "roster_hair" ? colors.Hair : inEvent == "roster_eyes" ? colors.Eyes : colors.Scarf;
            selected = Fursuit::kSwatches[step( Fursuit::SwatchIndex( selected ), static_cast<int>( std::size( Fursuit::kSwatches ) ) )].Name;
            preview();
        }
        else if( m_rosterDraft.Body == Fursuit::kBody && ( inEvent == "roster_neck" || inEvent == "roster_cuffs" || inEvent == "roster_glasses" ) )
        {
            const auto choose = [&]( const auto& options ) {
                auto& ids = m_rosterDraft.Attachments;
                Fursuit::Select( options, step( Fursuit::Selected( options, ids ), static_cast<int>( std::size( options ) ) ), ids );
            };
            if( inEvent == "roster_neck" ) choose( Fursuit::kNeckwear );
            else if( inEvent == "roster_cuffs" ) choose( Fursuit::kCuffs );
            else choose( Fursuit::kGlasses );
            preview();
        }
        else if( inEvent == "roster_default" )
        {
            // Reset the suit along with the body, keeping unrelated accessories.
            BandRoster::Member came = BandRoster::Default( m_rosterDraft );
            came.Attachments = m_rosterDraft.Attachments;
            std::erase_if( came.Attachments, Fursuit::IsAccessory );
            m_rosterDraft = came;
            m_rosterOtherSkin = -1;
            inUi.ModelSetString( inModel, "roster_name_input", m_rosterDraft.Name );
            preview();
        }
        else if( inEvent == "roster_save" )
        {
            PlayerProfile& profile = PlayerProfile::GetInstance();
            m_rosterDraft.Name = inUi.ModelGetString( inModel, "roster_name_input" );
            BandRoster::Keep( m_rosterDraft, profile );
            profile.Save();
            BandRoster::Member saved;
            BandRoster::Find( m_rosterDraft.Seat, Progression::GetInstance(), profile, saved );
            const int figure = RosterFigure();
            if( figure >= 0 ) m_members[figure].Look = saved;
            m_rosterSeat.clear();
            m_rosterStatus = saved.Name + " looks like that now.";
            INFO_FMT( "[Hideout]", "%s (%s) is now %s in %s", saved.Name.c_str(), saved.Seat.c_str(), BandRoster::BodyName( saved.Body ).c_str(), BandRoster::SkinName( saved.Skin ).c_str() );
        }
        else if( inEvent == "roster_cancel" )
        {
            LeaveRoster( false );
        }
        return true;
    }
    if( inEvent == "band_name_edit" )
    {
        m_naming = true;
        inUi.ModelSetString( inModel, "band_name_input", PlayerProfile::GetInstance().BandName );
        return true;
    }
    if( inEvent == "band_name_roll" )
    {
        // ROLL A NAME: the next suggestion after what the field says (Assets/Progression/BandNames.json).
        inUi.ModelSetString( inModel, "band_name_input", BandNames::Next( BandNames::All(), inUi.ModelGetString( inModel, "band_name_input" ) ) );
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
    if( inEvent.rfind( "coll_", 0 ) == 0 )
    {
        return CollectionEvent( inEvent, inArgs, inUi, inModel );
    }
    if( inEvent == "wish_show" )
    {
        // A row of the wishlist (item, row): the camera shows the item, then comes back to the row.
        const int row = static_cast<int>( UIModel::ArgNumber( inArgs, 1, -1.0 ) );
        ShowItem( static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) ) );
        // ShowItem leaves the station for the item, or stays and says the room has no place for it.
        if( m_chosen < 0 && row >= 0 )
        {
            m_wishAt = row;
            m_wishReturn = true;
        }
        return true;
    }
    if( inEvent == "station_hover" )
    {
        m_hover = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        return true;
    }
    if( inEvent == "hideout_back" )
    {
        // The panel's < Back is the mouse's: it leaves the station at once, whatever list is open
        // inside the panel (the kit's Back steps out one list at a time: Back()).
        if( m_chosen >= 0 )
        {
            Choose( -1 );
        }
        else
        {
            Back();
        }
        return true;
    }
    if( inEvent == "dismiss_notice" )
    {
        m_noticeShown = false;
        return true;
    }
    if( inEvent == "guitar_seat" )
    {
        BandSession::GetInstance().ClickSeat();
        return true;
    }
    if( inEvent == "guitar_seat_difficulty" )
    {
        BandSession::GetInstance().CycleDifficulty();
        return true;
    }
    if( inEvent == "gig_open" )
    {
        // A story set's heading (Accept, or a click): it opens to its songs, its next one to land
        // on; again, it closes. A side gig's heading (one that can't be played) says why.
        const int index = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        const BoardRow* row = index >= 0 && index < static_cast<int>( m_board.size() ) ? &m_board[index] : nullptr;
        if( !row )
        {
            return true;
        }
        m_status.clear();
        if( row->Gig && row->Setlist.empty() )
        {
            m_status = Progression::GetInstance().GigOpen( *row->Gig, PlayerProfile::GetInstance() ) ? "That gig needs songs you don't have yet." : "That gig isn't open yet.";
        }
        else if( row->Story && m_gigSongs[index].empty() )
        {
            m_status = "That set isn't booked yet.";
        }
        else if( row->Story )
        {
            m_gigNav.OpenSetAt( index, m_gigNextSong[index] );
        }
        return true;
    }
    if( inEvent == "gig_line_pick" )
    {
        // A song's line picked (Accept on it in the open set, or a click on any set's): its set
        // opens when it isn't the open one, then as gig_song_pick.
        const int set = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        const int song = static_cast<int>( UIModel::ArgNumber( inArgs, 1, -1.0 ) );
        if( set < 0 || set >= static_cast<int>( m_gigSongs.size() ) || song < 0 || song >= static_cast<int>( m_gigSongs[set].size() ) )
        {
            return true;
        }
        if( m_gigNav.OpenSet() != set )
        {
            m_gigNav.Reset( set );
            m_gigNav.OpenSetAt( set, song );
        }
        return HandleEvent( "gig_song_pick", json::array( { song } ), inUi, inModel );
    }
    if( inEvent == "gig_song_pick" )
    {
        // A song of the open set: a song that can only be played starts; one that can be
        // practised gives PLAY / PRACTISE as rows; a locked one says why.
        const int set = m_gigNav.OpenSet();
        const int song = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        if( set < 0 || set >= static_cast<int>( m_gigSongs.size() ) || song < 0 || song >= static_cast<int>( m_gigSongs[set].size() ) )
        {
            return true;
        }
        const GigSong& line = m_gigSongs[set][song];
        m_status.clear();
        switch( GigBoardNav::OnSong( line.Open, line.Practise ) )
        {
        case GigBoardNav::SongAction::Play:
            return HandleEvent( "gig_pick", json::array( { set, song } ), inUi, inModel );
        case GigBoardNav::SongAction::Choose:
            m_gigNav.ChooseSong( song );
            break;
        case GigBoardNav::SongAction::None:
            m_status = line.Detail.empty() ? "That song isn't open yet." : line.Detail;
            break;
        }
        return true;
    }
    if( inEvent == "gig_play" )
    {
        const int index = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        const BoardRow* row = index >= 0 && index < static_cast<int>( m_board.size() ) ? &m_board[index] : nullptr;
        if( row && row->GetCampaign )
        {
            // To the store: the laptop's screen where the room has one, else the store's scene.
            m_panel.clear();
            if( !ChooseKind( static_cast<int>( HideoutStation::Kind::Laptop ) ) )
            {
                LoadSceneEvent event;
                event.Level = "Assets/DLC.lvl";
                event.Queue();
            }
            return true;
        }
        if( !row || row->Audition || row->Setlist.empty() || std::find( row->Setlist.begin(), row->Setlist.end(), -1 ) != row->Setlist.end() )
        {
            m_status = "That gig isn't open yet.";
            return true;
        }
        GigSession& session = GigSession::GetInstance();
        const bool begun = row->Story ? session.BeginStory( *row->Story, row->Setlist, PlayerProfile::GetInstance(), Progression::GetInstance().UnlockAll ) : session.Begin( *row->Gig, row->Setlist );
        if( !begun || !session.LaunchCurrent() )
        {
            session.End();
            m_status = "Couldn't start the gig.";
        }
        return true;
    }
    if( inEvent == "gig_practise" )
    {
        // A story song's line, beaten or next up: song practice of it, opening on the practice
        // panel, and back to the hideout after (TrackRadioUtils::LaunchPractice).
        const int index = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        const int song = static_cast<int>( UIModel::ArgNumber( inArgs, 1, -1.0 ) );
        const BoardRow* row = index >= 0 && index < static_cast<int>( m_board.size() ) ? &m_board[index] : nullptr;
        const int track = row && row->Story && song >= 0 && song < static_cast<int>( row->Setlist.size() ) ? row->Setlist[song] : -1;
        PracticeRequest request;
        request.TrackIndex = track;
        request.ReturnToHideout = true;
        INFO_FMT( "[Hideout]", "Gig board: practise track %d", track );
        if( track < 0 || !TrackRadioUtils::LaunchPractice( request ) )
        {
            m_status = "That song can't be practised yet.";
        }
        return true;
    }
    if( inEvent == "gig_pick" )
    {
        // A song of a story set, from its line on the board: any open one, beaten or not.
        const int index = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        const int song = static_cast<int>( UIModel::ArgNumber( inArgs, 1, -1.0 ) );
        const BoardRow* row = index >= 0 && index < static_cast<int>( m_board.size() ) ? &m_board[index] : nullptr;
        const Progression& progression = Progression::GetInstance();
        const PlayerProfile& profile = PlayerProfile::GetInstance();
        if( !row || !row->Story || !progression.StorySongOpen( *row->Story, song, profile ) )
        {
            m_status = "That song isn't open yet.";
            return true;
        }
        GigSession& session = GigSession::GetInstance();
        if( !session.BeginStory( *row->Story, row->Setlist, profile, progression.UnlockAll ) || !session.JumpTo( song ) || !session.LaunchCurrent() )
        {
            session.End();
            m_status = "Couldn't start that song.";
        }
        return true;
    }
    if( inEvent == "gig_song" && DebugAllowed() )
    {
        // Debug: a story set from any song, whatever's locked or beaten.
        const int index = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        const int song = static_cast<int>( UIModel::ArgNumber( inArgs, 1, 0.0 ) );
        const BoardRow* row = index >= 0 && index < static_cast<int>( m_board.size() ) ? &m_board[index] : nullptr;
        GigSession& session = GigSession::GetInstance();
        if( !row || !row->Story || !session.BeginStory( *row->Story, row->Setlist, PlayerProfile::GetInstance() ) || !session.JumpTo( song, true ) || !session.LaunchCurrent() )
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
            BandRoster::Member joined;
            const bool named = inEvent != "audition_skip" && BandRoster::Find( audition.Seat, progression, profile, joined );
            m_status = inEvent == "audition_skip" ? "The " + audition.Seat + " seat stays empty."
                : ( named ? joined.Name : audition.Candidates[pick].Name ) + " is in the band. Change their look from THE BAND, under the goal.";
            progression.Evaluate( profile );
            profile.Save();
            FillGigs( inUi, inModel );
            // They come and hang out at once.
            RebuildMembers();
        }
        return true;
    }
    (void)inUi;
    (void)inModel;
    return false;
}
