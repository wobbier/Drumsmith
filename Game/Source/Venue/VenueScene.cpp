#include "Venue/VenueScene.h"
#include "CoreGame/BandRoster.h"
#include "CoreGame/Progression.h"
#include "CoreGame/TrackList.h"
#include "Venue/VenueRegistry.h"
#include "Components/Animation/Sequence.h"
#include "Components/Hideout/HideoutMarkers.h"
#include "Components/Effects/ParticleSystem.h"
#include "Components/Graphics/Mesh.h"
#include "Components/Graphics/Model.h"
#include "Components/Graphics/TextRenderer.h"
#include "Components/Lighting/Light.h"
#include "Components/Transform.h"
#include "Engine/World.h"
#include "World/SceneSerializer.h"
#include "World/InstanceBuilder.h"
#include "Jobs/BackgroundLane.h"
#include "World/SceneStreaming.h"
#include "CLog.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <future>
#include <unordered_set>

namespace
{
    constexpr float kPi = 3.14159265f;
    // The member each VenueSpot role stands for (VenueData::Member order, named not cast).
    int MemberOf( VenueSpot::Role inRole )
    {
        switch( inRole )
        {
        case VenueSpot::Role::Drummer: return VenueData::Drums;
        case VenueSpot::Role::Guitar: return VenueData::Guitar;
        case VenueSpot::Role::Bass: return VenueData::Bass;
        case VenueSpot::Role::Vocals: return VenueData::Vocals;
        case VenueSpot::Role::Keys: return VenueData::Keys;
        }
        return -1;
    }


    VenuePlan::CameraSpot::Kind KindOf( VenueCameraSpot::Kind inKind )
    {
        switch( inKind )
        {
        case VenueCameraSpot::Kind::Wide: return VenuePlan::CameraSpot::Kind::Wide;
        case VenueCameraSpot::Kind::Desk: return VenuePlan::CameraSpot::Kind::Desk;
        case VenueCameraSpot::Kind::Crane: return VenuePlan::CameraSpot::Kind::Crane;
        case VenueCameraSpot::Kind::Close: return VenuePlan::CameraSpot::Kind::Close;
        case VenueCameraSpot::Kind::Custom: return VenuePlan::CameraSpot::Kind::Custom;
        }
        return VenuePlan::CameraSpot::Kind::Custom;
    }


    // Degrees about +y that turn +z to point along inDirection's flat part (0 is +z, positive
    // toward +x, as Transform's yaw), rounded to a hundredth so a square-on marker reads exactly.
    float YawOf( const Vector3& inDirection )
    {
        if( std::fabs( inDirection.x ) < 1e-6f && std::fabs( inDirection.z ) < 1e-6f )
        {
            return 0.f;
        }
        float yaw = std::atan2( inDirection.x, inDirection.z ) * 180.f / kPi;
        yaw = std::round( yaw * 100.f ) / 100.f;
        return yaw <= -180.f ? yaw + 360.f : yaw;
    }


    // A marker's point and axis in venue space (relative to the venue root).
    Vector3 PointIn( Transform& inVenueRoot, Transform& inMarker, const Vector3& inLocal )
    {
        return inVenueRoot.InverseTransformPoint( inMarker.TransformPoint( inLocal ) );
    }


    Vector3 AxisIn( Transform& inVenueRoot, Transform& inMarker, const Vector3& inLocal )
    {
        return inVenueRoot.InverseTransformDirection( inMarker.TransformDirection( inLocal ) );
    }


    // Keep the rest poses of the front-end seats, with everyone's attention on the
    // drummer. A VenueFigure can share the saved look without bringing an instrument.
    void SitWithBand( Entity& entity, const HideoutMember& seat, int member, const Vector3& feet )
    {
        entity.GetComponent<Transform>().SetRotation( Vector3( 0.f, seat.Yaw, 0.f ) );
        VenueFigure& figure = entity.AddComponent<VenueFigure>();
        figure.As = static_cast<VenueFigure::Dress>( member + 1 );
        const float turn = std::remainder( YawOf( seat.LookAt - feet ) - seat.Yaw, 360.f );
        figure.HeadTurn = seat.LookAt.IsZero() ? 0.f : std::clamp( turn, -55.f, 55.f );
        VenueBeat& beat = entity.AddComponent<VenueBeat>();
        beat.Offset = Vector3( 0.f );
        beat.Nod = 5.f;
        beat.Phase = 0.03f * member;
        if( seat.How == HideoutMember::Rest::Stand ) return;
        const bool floor = seat.How == HideoutMember::Rest::Floor;
        const bool perch = seat.How == HideoutMember::Rest::Perch;
        figure.Stand = VenueFigure::Stance::Seated;
        figure.SeatHeight = seat.SeatHeight;
        figure.Lean = floor ? -18.f : perch ? 8.f : -12.f;
        figure.Bow = perch ? 16.f : 0.f;
        figure.Nod = perch ? -12.f : floor ? -6.f : 0.f;
        figure.TuckTail = true;
        for( int side = 0; side < 2; ++side )
        {
            const float sign = side ? 1.f : -1.f;
            VenueFigure::Leg& leg = side ? figure.RightLeg : figure.LeftLeg;
            leg.Reach = true;
            leg.Foot = Vector3( sign * 0.17f, 0.f, ( floor ? 0.4f : perch ? 0.32f : 0.58f ) + side * 0.06f );
            leg.Knee = Vector3( sign * 0.25f, 1.f, 1.f );
            VenueFigure::Arm& arm = side ? figure.RightArm : figure.LeftArm;
            arm.Reach = true;
            arm.Hand = floor ? Vector3( sign * 0.26f, 0.03f, -0.22f )
                : perch ? Vector3( sign * 0.07f, seat.SeatHeight - 0.02f, 0.42f )
                        : Vector3( sign * 0.16f, seat.SeatHeight + 0.09f, 0.32f );
            arm.Pole = Vector3( sign, -0.4f, -0.6f );
            arm.Palm = Vector3( 0.f, -1.f, 0.f );
            arm.Fingers = Vector3( 0.f, 0.f, floor ? -1.f : 1.f );
        }
    }


    // Work only on the transient instance. These are settled evening visits, with
    // the player's earned decorations. No Hideout::Load, progression or save writes.
    void DressHideout( const std::vector<Entity*>& entities, Transform& root, const Progression& rules, const PlayerProfile& profile,
        bool startingOut )
    {
        std::set<std::string> seated;
        for( Entity* entity : entities )
        {
            Transform* transform = entity->TryGetComponent<Transform>();
            if( !transform ) continue;
            if( const auto* slot = entity->TryGetComponent<HideoutItemSlot>() )
            {
                bool named = false, unlocked = false;
                for( const auto& item : rules.Items() )
                {
                    if( item.Slot != slot->Slot ) continue;
                    named = true;
                    unlocked = unlocked || rules.UnlockAll || profile.UnlockedItems.count( "item:" + item.Id );
                }
                if( named ? slot->WhenLocked == ( unlocked && !startingOut ) : slot->RequireDefinition ) entity->SetActive( false );
            }
            if( const auto* when = entity->TryGetComponent<HideoutWhen>() )
            {
                using When = HideoutWhen::When;
                const auto show = when->Show;
                const bool earned = show == When::Member || show == When::Gig || show == When::Story;
                if( show == When::Day || show == When::MovingIn || ( earned && ( startingOut || !when->MatchesProgress( rules, profile ) ) ) )
                    entity->SetActive( false );
            }
            if( const auto* view = entity->TryGetComponent<HideoutView>() )
            {
                auto& info = entity->AddComponent<VenueInfo>();
                info.Name = "Hideout";
                info.Exposure = 0.25f;
                info.AmbientColor = Vector3( 0.015f, 0.012f, 0.01f );
                info.FogColor = Vector3( 0.1f, 0.105f, 0.125f );
                auto& camera = entity->AddComponent<VenueCameraSpot>();
                camera.Tag = "hideout/overview";
                camera.FieldOfView = view->FieldOfView;
            }
            if( const auto* zone = entity->TryGetComponent<HideoutZone>() )
            {
                auto& camera = entity->AddComponent<VenueCameraSpot>();
                camera.Tag = "hideout/" + zone->Zone;
                camera.Shot = VenueCameraSpot::Kind::Custom;
                camera.FieldOfView = zone->FieldOfView;
            }
            if( const auto* drums = entity->TryGetComponent<HideoutDrummer>() )
            {
                transform->SetRotation( Vector3( 0.f, drums->Yaw - 180.f, 0.f ) );
                entity->AddComponent<VenueSpot>().Member = VenueSpot::Role::Drummer;
            }
            if( const auto* seat = entity->TryGetComponent<HideoutMember>(); seat && !startingOut )
            {
                BandRoster::Member look;
                const int member = BandRoster::StageMember( seat->Seat );
                if( member >= 0 && member != VenueData::Drums && seated.insert( seat->Seat ).second &&
                    BandRoster::Find( seat->Seat, rules, profile, look ) )
                    SitWithBand( *entity, *seat, member, PointIn( root, *transform, Vector3( 0.f ) ) );
            }
        }
    }


    // A marker's unit square (local x and z, -0.5 .. 0.5, scaled, turned and carried by its
    // parents) as seen from above in venue space (DRU-71).
    VenuePlan::Footprint FootprintOf( Transform& inVenueRoot, Transform& inMarker, VenuePlan::Footprint::Shape inForm )
    {
        VenuePlan::Footprint shape;
        shape.Form = inForm;
        shape.Centre = PointIn( inVenueRoot, inMarker, Vector3( 0.f, 0.f, 0.f ) );
        const Vector3 u = PointIn( inVenueRoot, inMarker, Vector3( 0.5f, 0.f, 0.f ) ) - shape.Centre;
        const Vector3 v = PointIn( inVenueRoot, inMarker, Vector3( 0.f, 0.f, 0.5f ) ) - shape.Centre;
        shape.HalfU = Vector3( u.x, 0.f, u.z );
        shape.HalfV = Vector3( v.x, 0.f, v.z );
        return shape;
    }


    const char* RoleName( VenueShowLight::Role inRole )
    {
        switch( inRole )
        {
        case VenueShowLight::Role::Wash: return "wash";
        case VenueShowLight::Role::Beam: return "beam";
        case VenueShowLight::Role::Spot: return "spot";
        case VenueShowLight::Role::Blinder: return "blinder";
        case VenueShowLight::Role::Strobe: return "strobe";
        case VenueShowLight::Role::Static: return "static";
        }
        return "?";
    }
}


VenueScene::Stripped VenueScene::Strip( json& ioScene, bool inHideout )
{
    Stripped stripped;
    if( !ioScene.is_object() )
    {
        return stripped;
    }
    if( ioScene.contains( "Cores" ) )
    {
        stripped.Cores = ioScene["Cores"].is_array() ? static_cast<int>( ioScene["Cores"].size() ) : 1;
        ioScene.erase( "Cores" );
    }
    if( !ioScene.contains( "Entities" ) || !ioScene["Entities"].is_array() )
    {
        return stripped;
    }
    for( json& entity : ioScene["Entities"] )
    {
        if( !entity.is_object() || !entity.contains( "Components" ) || !entity["Components"].is_array() )
        {
            continue;
        }
        json& components = entity["Components"];
        bool camera = false;
        for( const json& component : components )
        {
            camera = camera || ( component.is_object() && component.value( "Type", std::string() ) == "Camera" );
        }
        json kept = json::array();
        for( json& component : components )
        {
            const std::string type = component.is_object() ? component.value( "Type", std::string() ) : std::string();
            if( type == "ScriptComponent" ) { ++stripped.Scripts; continue; }
            if( type == "UIDocument" || type == "BasicUIView" ) { ++stripped.Documents; continue; }
            if( type == "AudioListener" ) { ++stripped.Listeners; continue; }
            if( type == "Camera" ) { ++stripped.Cameras; continue; }
            // The laptop and slot cabinet are scenery here. Never boot their menu
            // controllers, bind interactive surfaces or start the room audio.
            if( inHideout && ( type == "DLCMenuController" || type == "SlotMachineController" ||
                              type == "UISurface" || type == "AudioSource" ) ) continue;
            // A camera's grading and its rigs go with it: without the camera they'd do nothing,
            // or move nothing the director owns.
            if( camera && ( type == "PostProcess" || type == "FlyingCamera" || type == "CameraSway" ) ) continue;
            kept.push_back( std::move( component ) );
        }
        components = std::move( kept );
    }
    return stripped;
}


bool VenueScene::Collect( const std::vector<EntityHandle>& inRoots, Transform& inVenueRoot, Markers& outMarkers, std::string& outProblem,
    const VenueRegistry::StoryStage* inStage, bool inHideout )
{
    outMarkers = Markers();
    VenuePlan& plan = outMarkers.Plan;
    plan = VenuePlan::Empty();

    // Every entity under the roots, parents first.
    std::vector<Entity*> entities;
    const std::function<void( Transform& )> walk = [&]( Transform& inTransform ) {
        if( Entity* entity = inTransform.Parent.Get() ) entities.push_back( entity );
        for( Transform* child : inTransform.GetChildren() )
        {
            if( child ) walk( *child );
        }
    };
    for( const EntityHandle& root : inRoots )
    {
        if( !root ) continue;
        if( Transform* transform = root->TryGetComponent<Transform>() ) walk( *transform );
        else entities.push_back( root.Get() );
    }

    // The first home predates the band. Only the player brings their current look to that memory.
    const bool startingOut = inHideout && inStage && inStage->Set == "Hideout/basement";
    if( inHideout ) DressHideout( entities, inVenueRoot, Progression::GetInstance(), PlayerProfile::GetInstance(), startingOut );

    VenueInfo* info = nullptr;
    // Whose spot so far is one with a story flag (VenueSpot::Flag).
    std::array<bool, 5> flaggedSpot{};
    struct Area { VenueCrowdArea* Marker; Transform* Where; };
    std::vector<Area> areas;
    for( Entity* entity : entities )
    {
        Transform* transform = entity->TryGetComponent<Transform>();
        // The same sign follows the band from the hideout to the arena. Only
        // the first basement visit predates the name on the player's save.
        if( const auto* sign = entity->TryGetComponent<HideoutBandName>() )
        {
            const auto& name = PlayerProfile::GetInstance().BandName;
            const bool named = !startingOut && !name.empty();
            if( ( sign->Show == HideoutBandName::When::Named ) != named ) entity->SetActive( false );
            if( auto* text = entity->TryGetComponent<TextRenderer>(); text && named )
            {
                text->Text = name;
                const int fit = std::max( 1, sign->FitLetters );
                if( inHideout ) text->Size *= std::min( 1.f, static_cast<float>( fit ) / name.size() );
                else
                {
                    // Fit to the actual glyph widths on the cloth and scoreboard.
                    const float width = text->Measure().x;
                    const float available = text->Size * 0.6f * fit;
                    if( width > available ) text->Size *= available / width;
                }
            }
        }
        if( VenueInfo* found = entity->TryGetComponent<VenueInfo>() )
        {
            if( !info ) info = found;
            else YIKES_FMT( "[Venues] A second VenueInfo (%s) is ignored", entity->GetName().c_str() );
        }
        if( Light* light = entity->TryGetComponent<Light>() )
        {
            outMarkers.HasDirectional = outMarkers.HasDirectional || light->LightType == Moonlight::LightType::Directional;
            if( VenueShowLight* show = entity->TryGetComponent<VenueShowLight>() )
            {
                if( show->Kind == VenueShowLight::Role::Static )
                {
                    ++outMarkers.StaticLights;
                }
                else if( transform )
                {
                    ShowLight cued;
                    cued.Light = transform->Parent;
                    cued.Role = show->Kind;
                    cued.Group = show->Group;
                    outMarkers.Lights.push_back( cued );
                }
            }
        }
        else if( entity->TryGetComponent<VenueShowLight>() )
        {
            YIKES_FMT( "[Venues] %s is a VenueShowLight without a Light: ignored", entity->GetName().c_str() );
        }
        if( !transform )
        {
            continue;
        }
        if( VenueSpot* spot = entity->TryGetComponent<VenueSpot>() )
        {
            const int member = MemberOf( spot->Member );
            // A spot with a story flag is the member's only in a song that has the flag, and
            // there it takes the place of their plain one, whichever the scene lists first.
            const bool flagged = !spot->Flag.empty();
            const bool taken = member >= 0 && plan.Members[member].Present;
            const bool counts = !flagged || ( inStage ? *inStage : VenueRegistry::Story() ).Has( spot->Flag );
            if( counts && member >= 0 && ( !taken || ( flagged && !flaggedSpot[member] ) ) )
            {
                flaggedSpot[member] = flagged;
                // The performer faces the marker's -Z; the plan's yaw turns their own +z.
                VenuePlan::Spot& place = plan.Members[member];
                place.Feet = PointIn( inVenueRoot, *transform, Vector3( 0.f, 0.f, 0.f ) );
                place.Yaw = YawOf( AxisIn( inVenueRoot, *transform, Vector3( 0.f, 0.f, -1.f ) ) );
                if( place.Yaw < 0.f ) place.Yaw += 360.f;
                place.Present = true;
                place.SeatHeight = spot->SeatHeight;
                place.WindExposure = std::isfinite( spot->WindExposure ) ? std::clamp( spot->WindExposure, 0.f, 1.f ) : 1.f;
                place.PowerStance = spot->PowerStance;
                place.Gear = spot->Gear;
                place.Wheel = spot->Wheel;
                place.WheelAxis = spot->WheelAxis;
                place.WheelRadius = spot->WheelRadius;
                place.Station = spot->Station;
                outMarkers.SpotMarkers[member] = transform->Parent;
                outMarkers.SpotRest[member] = Quaternion( glm::inverse( inVenueRoot.GetWorldRotation().InternalQuat ) * transform->GetWorldRotation().InternalQuat );
                if( !taken )
                {
                    ++outMarkers.Spots;
                }
            }
            else if( counts && member >= 0 && flagged == flaggedSpot[member] )
            {
                YIKES_FMT( "[Venues] A second spot for the same member (%s) is ignored", entity->GetName().c_str() );
            }
        }
        if( entity->HasComponent<VenueAccent>() ) outMarkers.Accents.push_back( transform->Parent );
        if( entity->HasComponent<VenueStory>() ) outMarkers.Story.push_back( transform->Parent );
        if( entity->HasComponent<VenueBeat>() ) outMarkers.Beats.push_back( transform->Parent );
        if( entity->HasComponent<VenueMood>() ) outMarkers.Moods.push_back( transform->Parent );
        if( entity->HasComponent<VenueAim>() ) outMarkers.Aims.push_back( transform->Parent );
        if( entity->HasComponent<VenueLens>() ) outMarkers.Lenses.push_back( transform->Parent );
        if( entity->HasComponent<VenueSound>() ) outMarkers.Sounds.push_back( transform->Parent );
        if( entity->HasComponent<VenueFigure>() ) outMarkers.Figures.push_back( transform->Parent );
        if( entity->HasComponent<VenueHold>() ) outMarkers.Holds.push_back( transform->Parent );
        if( entity->HasComponent<VenueFx>() ) outMarkers.Fx.push_back( transform->Parent );
        if( VenueCrowdArea* area = entity->TryGetComponent<VenueCrowdArea>() )
        {
            areas.push_back( { area, transform } );
        }
        if( VenueCrowdKeepOut* keep = entity->TryGetComponent<VenueCrowdKeepOut>() )
        {
            // The shape seen from above, grown by its margin; the floors it cuts from a quarter
            // metre under its lowest corner to its highest.
            VenuePlan::Footprint shape = FootprintOf( inVenueRoot, *transform, keep->Form == VenueCrowdKeepOut::Shape::Round ? VenuePlan::Footprint::Shape::Round : VenuePlan::Footprint::Shape::Box );
            float bottom = 1e9f;
            float top = -1e9f;
            for( float x : { -0.5f, 0.5f } )
            {
                for( float y : { -0.5f, 0.5f } )
                {
                    for( float z : { -0.5f, 0.5f } )
                    {
                        const float height = PointIn( inVenueRoot, *transform, Vector3( x, y, z ) ).y;
                        bottom = std::min( bottom, height );
                        top = std::max( top, height );
                    }
                }
            }
            shape = shape.Grown( std::isfinite( keep->Margin ) ? std::clamp( keep->Margin, 0.f, 5.f ) : 0.f );
            shape.Bottom = bottom - 0.25f;
            shape.Top = top;
            plan.KeepOuts.push_back( shape );
        }
        if( VenueCameraSpot* camera = entity->TryGetComponent<VenueCameraSpot>() )
        {
            VenuePlan::CameraSpot shot;
            shot.Eye = PointIn( inVenueRoot, *transform, Vector3( 0.f, 0.f, 0.f ) );
            shot.Forward = AxisIn( inVenueRoot, *transform, Vector3( 0.f, 0.f, 1.f ) ).Normalized();
            shot.FieldOfView = std::clamp( camera->FieldOfView, 5.f, 140.f );
            shot.Shot = KindOf( camera->Shot );
            shot.Tag = camera->Tag.empty() ? entity->GetName() : camera->Tag;
            shot.Roll = std::isfinite( camera->Roll ) ? std::clamp( camera->Roll, -180.f, 180.f ) : 0.f;
            // Whatever carries it can scale it away later (a story group hidden): the director
            // asks the marker (VenuePlan::CameraSpot::Shown).
            shot.Marker = transform->Parent;
            shot.RestScale = VenuePlan::CameraSpot::ScaleOf( *transform );
            plan.Cameras.push_back( shot );
            ++outMarkers.Cameras;
        }
        if( VenueScreen* screen = entity->TryGetComponent<VenueScreen>() )
        {
            // The quad's size is the marker's scale; the picture faces its -Z, as the plan's
            // screens face -z turned by their yaw.
            const Vector3 centre = PointIn( inVenueRoot, *transform, Vector3( 0.f, 0.f, 0.f ) );
            const Vector3 scale = transform->GetWorldScale();
            if( screen->Source == VenueScreen::Feed::Lyrics )
            {
                if( plan.Lyrics.Present )
                {
                    YIKES_FMT( "[Venues] A second Lyrics screen (%s) is ignored", entity->GetName().c_str() );
                }
                else
                {
                    plan.Lyrics.Present = true;
                    plan.Lyrics.Centre = centre;
                    plan.Lyrics.Width = std::max( std::fabs( scale.x ), 0.5f );
                    plan.Lyrics.Yaw = YawOf( AxisIn( inVenueRoot, *transform, Vector3( 0.f, 0.f, 1.f ) ) );
                }
            }
            else
            {
                VenuePlan::Screen feed;
                feed.Centre = centre;
                feed.Width = std::max( std::fabs( scale.x ), 0.1f );
                feed.Height = std::max( std::fabs( scale.y ), 0.1f );
                feed.Yaw = YawOf( AxisIn( inVenueRoot, *transform, Vector3( 0.f, 0.f, 1.f ) ) );
                feed.Source = screen->Source == VenueScreen::Feed::Program ? VenuePlan::Screen::Feed::Program : VenuePlan::Screen::Feed::Stage;
                feed.Emissive = std::max( screen->Emissive, 0.f );
                plan.Screens.push_back( feed );
            }
            ++outMarkers.Screens;
        }
    }

    if( !info )
    {
        outProblem = "no VenueInfo marker";
        return false;
    }
    if( !plan.HasMember( VenueData::Drums ) )
    {
        outProblem = "no Drummer VenueSpot";
        return false;
    }

    // The room and the built-in pieces asked for. The procedural room never goes up round a scene.
    plan.Name = info->Name;
    plan.Bounds.Back = info->RoomBack;
    plan.Bounds.Ceiling = info->RoomCeiling;
    plan.Bounds.HalfWidth = std::max( info->RoomHalfWidth, 2.f );
    plan.Bounds.DeskZ = info->DeskZ;
    plan.Bounds.Outdoor = info->Outdoor;
    plan.BuildStage = info->BuildStage;
    plan.BuildSet = info->BuildSet;
    plan.BuildRig = info->BuildRig;
    plan.BuildFx = info->BuildFx;
    plan.BuildRoom = false;
    // Whatever's keyed by the room (the dressing's extras, the effects) dresses as the festival
    // out of doors and the club indoors.
    plan.Style = info->Outdoor ? 2 : 1;
    plan.HazeScale = std::max( info->Haze, 0.f ) * ( info->Outdoor ? 0.45f : 1.f );
    plan.Background = info->AmbientColor;
    plan.FogColor = info->FogColor;
    if( std::isfinite( info->FogStartDistance ) && info->FogStartDistance >= 0.f )
    {
        plan.FogStartDistance = std::min( info->FogStartDistance, VenueInfo::kMaxFogStartDistance );
    }
    if( std::isfinite( info->FogMaxOpacity ) && info->FogMaxOpacity >= 0.f )
    {
        plan.FogMaxOpacity = std::min( info->FogMaxOpacity, 1.f );
    }
    plan.Exposure = std::isfinite( info->Exposure ) ? std::clamp( info->Exposure, -4.f, 4.f ) : 0.f;
    plan.SkyTime = std::clamp( info->SkyTime, 0.f, 24.f );
    plan.MoonBrightness = std::max( info->MoonBrightness, 0.f );
    plan.CloudCoverage = std::clamp( info->CloudCoverage, 0.f, 1.f );
    plan.HazeFroxels = info->HazeFroxels;
    plan.Footage = static_cast<int>( info->Footage );
    plan.Picture = static_cast<int>( info->Picture );
    plan.Ride = std::max( info->Ride, 0.f );
    plan.RideUntil = info->RideUntil;
    const float directionLength = info->WindDirection.Length();
    if( std::isfinite( directionLength ) && directionLength > 0.f && std::isfinite( info->WindSpeed ) )
    {
        plan.Wind.Velocity = info->WindDirection / directionLength * std::clamp( info->WindSpeed, 0.f, VenueInfo::kMaxWindSpeed );
    }
    plan.Wind.Gust = std::isfinite( info->WindGust ) ? std::clamp( info->WindGust, 0.f, 1.f ) : 0.f;
    plan.Wind.From = info->WindFrom;
    plan.Wind.Until = info->WindUntil;
    plan.ColorKeep = Vector3( std::clamp( info->KeepRed, 0.f, 1.f ), std::clamp( info->KeepBlue, 0.f, 1.f ), std::clamp( info->KeepWarmth, 0.f, 1.f ) );
    plan.LightsFrom = info->LightsFrom;
    plan.LightsUntil = info->LightsUntil;
    plan.QuietLook = info->QuietLook;

    // The stage as the band stands on it: its deck the lowest non-drummer's feet, the riser the
    // drummer's, the back wall behind the furthest back, wide enough for the widest.
    const VenuePlan::Spot& drums = plan.Members[VenueData::Drums];
    float deck = 1e9f;
    float front = 1e9f;
    float back = -1e9f;
    float wide = 0.f;
    for( int member = 0; member < static_cast<int>( plan.Members.size() ); ++member )
    {
        const VenuePlan::Spot& spot = plan.Members[member];
        if( !spot.Present ) continue;
        if( member != VenueData::Drums ) deck = std::min( deck, spot.Feet.y );
        front = std::min( front, spot.Feet.z );
        back = std::max( back, spot.Feet.z );
        wide = std::max( wide, std::fabs( spot.Feet.x ) );
    }
    if( deck > 1e8f ) deck = drums.Feet.y;
    plan.Stage.Height = deck;
    plan.Stage.RiserHeight = std::max( drums.Feet.y - deck, 0.f );
    plan.Stage.RiserZ = drums.Feet.z - 0.6f;
    plan.Stage.BackWallZ = back + 3.4f;
    plan.Stage.Depth = plan.Stage.BackWallZ - 0.6f;
    plan.Stage.HalfWidth = std::max( wide + 2.2f, 4.f );
    plan.Stage.TrussHeight = info->RoomCeiling < 900.f ? std::max( std::min( deck + 8.3f, info->RoomCeiling - 0.6f ), deck + 2.5f ) : deck + 8.3f;

    // The crowd: each area's figures, posed or a Mob of cheap ones on a grid spaced to hold its
    // head count.
    float crowdFront = -1e9f;
    const Vector3 focus = plan.HasMember( VenueData::Vocals ) ? plan.Members[VenueData::Vocals].Feet : drums.Feet;
    for( const Area& area : areas )
    {
        ++outMarkers.CrowdAreas;
        if( area.Marker->HeadCount <= 0 )
        {
            continue;
        }
        float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
        for( float x : { -0.5f, 0.5f } )
        {
            for( float z : { -0.5f, 0.5f } )
            {
                const Vector3 corner = PointIn( inVenueRoot, *area.Where, Vector3( x, 0.f, z ) );
                minX = std::min( minX, corner.x );
                maxX = std::max( maxX, corner.x );
                minZ = std::min( minZ, corner.z );
                maxZ = std::max( maxZ, corner.z );
            }
        }
        VenuePlan::CrowdArea crowd;
        crowd.DanceFloor = area.Marker->DanceFloor;
        crowd.Type = area.Marker->Figures == VenueCrowdArea::Kind::Posed ? VenuePlan::CrowdArea::Kind::Posed : VenuePlan::CrowdArea::Kind::Mob;
        crowd.MinX = minX;
        crowd.MaxX = std::max( maxX, minX + 0.5f );
        crowd.MinZ = minZ;
        crowd.MaxZ = std::max( maxZ, minZ + 0.5f );
        crowd.FloorY = PointIn( inVenueRoot, *area.Where, Vector3( 0.f, 0.f, 0.f ) ).y;
        crowd.Heads = area.Marker->HeadCount;
        crowd.Density = 0.85f;
        // Jitter 0.5 is the usual stray (Scatter 1).
        crowd.Scatter = std::clamp( area.Marker->Jitter, 0.f, 1.f ) * 2.f;
        crowd.Yaw = YawOf( AxisIn( inVenueRoot, *area.Where, Vector3( 0.f, 0.f, 1.f ) ) );
        crowd.Turn = 0.85f;
        crowd.Focus = focus;
        // The edge posed rows fill from: +z, or the one the area faces.
        crowd.Front = area.Marker->RowsFrom == VenueCrowdArea::Edge::Facing ? VenuePlan::CrowdArea::EdgeFacing( crowd.Yaw ) : VenuePlan::CrowdArea::Edge::PlusZ;
        // Its own outline when it isn't the bounds, and a hole for each keep-out over its floor
        // (DRU-71).
        if( area.Marker->Outline != VenueCrowdArea::Shape::Bounds )
        {
            crowd.Shaped = true;
            crowd.Outline = FootprintOf( inVenueRoot, *area.Where, area.Marker->Outline == VenueCrowdArea::Shape::Oval ? VenuePlan::Footprint::Shape::Round : VenuePlan::Footprint::Shape::Box );
        }
        for( const VenuePlan::Footprint& keep : plan.KeepOuts )
        {
            float keepMinX = 0.f, keepMaxX = 0.f, keepMinZ = 0.f, keepMaxZ = 0.f;
            keep.Bounds( keepMinX, keepMaxX, keepMinZ, keepMaxZ );
            if( keep.CutsFloor( crowd.FloorY ) && keepMaxX > crowd.MinX && keepMinX < crowd.MaxX && keepMaxZ > crowd.MinZ && keepMinZ < crowd.MaxZ )
            {
                crowd.Holes.push_back( keep );
            }
        }
        const bool plain = crowd.Plain();
        // A mob's posed front rows (PosedRows) become a posed area of their own in front of it.
        for( VenuePlan::CrowdArea& part : VenuePlan::CrowdArea::SplitFrontRows( crowd, std::clamp( area.Marker->PosedRows, 0, 200 ) ) )
        {
            if( part.Type == VenuePlan::CrowdArea::Kind::Posed )
            {
                // Posed rows fill the whole rectangle, front to back (Crowd::BuildRows), rather
                // than the built-in rooms' wedge that widens away from the stage.
                part.FrontHalfWidth = part.HalfAcross();
                part.Widen = 0.f;
                // With holes or an outline: no more heads than its rows hold.
                if( !plain ) part.Heads = std::min( part.Heads, part.RowCapacity( 1 << 16 ) );
            }
            else
            {
                // A grid with a quarter more spots taken than heads, so thinning to the count
                // leaves it even rather than short at the back. (Over the floor it holds.)
                const float size = ( part.MaxX - part.MinX ) * ( part.MaxZ - part.MinZ ) * ( plain ? 1.f : part.OpenShare() );
                if( size <= 0.f ) part.Heads = 0;
                part.Spacing = std::clamp( std::sqrt( size * part.Density / ( 1.1f * 1.25f * static_cast<float>( std::max( part.Heads, 1 ) ) ) ), 0.4f, 3.f );
            }
            if( !plain && part.Heads <= 0 )
            {
                // Covered by its keep-outs: nobody stands there.
                continue;
            }
            // (A crowd beside or behind the stage, filled from the edge it faces, isn't the
            // front the barricade runs along.)
            if( part.Front == VenuePlan::CrowdArea::Edge::PlusZ ) crowdFront = std::max( crowdFront, part.MaxZ );
            plan.Crowd.push_back( part );
        }
    }
    plan.BuildCrowd = !plan.Crowd.empty();
    plan.Stage.BarricadeZ = crowdFront > -1e8f ? std::min( crowdFront + 0.8f, front - 0.4f ) : front - 1.6f;

    // The director's framings were placed for the procedural rooms' stage: they move by how far
    // this band's middle sits from that band's (the same members).
    VenuePlan rooms = VenuePlan::ForStyle( 0 );
    for( size_t i = 0; i < plan.Members.size(); ++i )
    {
        rooms.Members[i].Present = plan.Members[i].Present;
    }
    plan.ShotOffset = plan.MemberCentre() - rooms.MemberCentre();
    return true;
}


struct VenueSceneStream::Slot
{
    struct Read
    {
        json Scene;
        VenueScene::Stripped Stripped;
    };

    std::string Path;
    bool Hideout = false;
    std::shared_ptr<std::atomic<bool>> Cancelled = std::make_shared<std::atomic<bool>>( false );
    std::future<Read> Pending;
    Read Data;
    World* Owner = nullptr;
    std::unique_ptr<SceneSerializer::InstanceBuilder> Builder;
    std::string Problem;
    bool Ready = false;


    ~Slot()
    {
        // Pending jobs capture the path and cancellation token only. Abandoning a packaged_task
        // future never joins the worker. Keep large JSON tree destruction off the song clock too.
        Cancelled->store( true );
        Builder.reset();
        if( !Data.Scene.is_null() || Pending.valid() )
        {
            Jobs::BackgroundLane::Get().Post( "Venue stream discard", [data = std::move( Data ), pending = std::move( Pending )]() {} );
        }
    }
};


VenueSceneStream::VenueSceneStream() = default;


VenueSceneStream::~VenueSceneStream() = default;


VenueSceneStream::VenueSceneStream( VenueSceneStream&& ) noexcept = default;


VenueSceneStream& VenueSceneStream::operator=( VenueSceneStream&& ) noexcept = default;


void VenueSceneStream::Clear()
{
    m_slot.reset();
}


bool VenueSceneStream::Requested( const std::string& inPath ) const
{
    return m_slot && m_slot->Path == inPath;
}


bool VenueSceneStream::Ready() const
{
    return m_slot && m_slot->Ready;
}


namespace
{
    // During a short visit we know the scheduled flags. Skip whole Cull groups
    // that can never wake (e.g. the nine circles during the encore on the lake).
    // Keep a group if either its flag or its Unless can change its visibility.
    void OmitSleepingGroups( json& scene, const VenueRegistry::StoryStage& visit )
    {
        if( !visit.Active() || !scene.contains( "Entities" ) || !scene["Entities"].is_array() ) return;
        auto& entities = scene["Entities"];
        std::unordered_set<std::string> hidden;
        for( const auto& entity : entities )
        {
            if( !entity.contains( "Components" ) || !entity.contains( "GUID" ) ) continue;
            for( const auto& part : entity["Components"] )
            {
                if( part.value( "Type", "" ) != "VenueStory" || !part.value( "Cull", false )
                    || part.value( "Mode", "Show" ) != "Show" ) continue;
                const auto flag = part.value( "Flag", "" );
                const auto unless = part.value( "Unless", "" );
                if( flag.empty() ) continue;
                // The director switches these groups with the camera, including
                // when Reduce Motion substitutes a different shot at runtime.
                if( flag.starts_with( "finale/tape/" ) || unless.starts_with( "finale/tape/" ) ) continue;
                const bool always = visit.Flags.count( flag ) && !visit.Has( unless );
                const bool never = !visit.Has( flag ) || visit.Flags.count( unless );
                if( part.value( "WhenSet", true ) ? never : always )
                    hidden.insert( entity["GUID"].get<std::string>() );
            }
        }
        if( hidden.empty() ) return;
        // Parent references can point forward in the file.
        size_t before;
        do
        {
            before = hidden.size();
            for( const auto& entity : entities )
                if( hidden.count( entity.value( "Parent", "" ) ) ) hidden.insert( entity.at( "GUID" ).get<std::string>() );
        }
        while( hidden.size() != before );
        entities.erase( std::remove_if( entities.begin(), entities.end(), [&]( const json& e ) {
            return hidden.count( e.value( "GUID", "" ) ) != 0;
        } ), entities.end() );
    }
}


void VenueSceneStream::Request( const std::string& inPath, const VenueRegistry::StoryStage& inVisit, bool inHideout )
{
    if( Requested( inPath ) && m_slot->Hideout == inHideout ) return;
    Clear();
    if( inPath.empty() ) return;

    m_slot = std::make_unique<Slot>();
    m_slot->Path = inPath;
    m_slot->Hideout = inHideout;
    m_slot->Pending = Jobs::BackgroundLane::Get().Submit( "Venue stream read", [inPath, inVisit, inHideout, cancelled = m_slot->Cancelled] {
        Slot::Read read;
        // Scrubbing across several stops can supersede reads still sitting in the queue.
        if( cancelled->load() ) return read;
        read.Scene = SceneStreaming::ReadScene( inPath );
        if( !cancelled->load() ) OmitSleepingGroups( read.Scene, inVisit );
        if( !cancelled->load() ) read.Stripped = VenueScene::Strip( read.Scene, inHideout );
        return read;
    } );
}


void VenueSceneStream::Update( World& inWorld )
{
    if( !m_slot || m_slot->Ready ) return;
    Slot& slot = *m_slot;
    try
    {
        if( slot.Pending.valid() )
        {
            if( slot.Pending.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready ) return;
            slot.Data = slot.Pending.get();
            if( !slot.Data.Scene.contains( "Entities" ) || !slot.Data.Scene["Entities"].is_array() )
            {
                slot.Problem = "can't read " + slot.Path;
                slot.Ready = true;
                return;
            }
            // The asset database and all entity work live on the main thread. Init starts
            // ordinary resource streaming while the current venue is still on camera.
            SceneSerializer::RemapAssetReferences( slot.Data.Scene, slot.Path );
            slot.Owner = &inWorld;
            slot.Builder = std::make_unique<SceneSerializer::InstanceBuilder>( inWorld, slot.Data.Scene );
        }
        if( slot.Owner != &inWorld )
        {
            Clear();
            return;
        }
        // A soft budget, checked between small batches. No worker waits, full-scene loops or
        // global World::IsLoading during play. A single expensive component can still overrun.
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::microseconds( 1500 );
        do
        {
            slot.Ready = slot.Builder->Step( 8 );
        }
        while( !slot.Ready && std::chrono::steady_clock::now() < deadline );
    }
    catch( const std::exception& e )
    {
        slot.Builder.reset();
        slot.Problem = slot.Path + ": " + e.what();
        slot.Ready = true;
    }
}


bool VenueScene::Load( World& inWorld, const std::string& inPath, Transform& inVenueRoot, std::string& outProblem,
    VenueSceneStream* inStream, const VenueRegistry::StoryStage* inStage, bool inHideout )
{
    Clear();
    Stripped stripped;
    if( inStream && inStream->Requested( inPath ) && inStream->Ready() && inStream->m_slot->Hideout == inHideout )
    {
        auto slot = std::move( inStream->m_slot );
        if( !slot->Problem.empty() || slot->Owner != &inWorld )
        {
            outProblem = slot->Problem.empty() ? "venue was staged in another world" : slot->Problem;
            return false;
        }
        stripped = slot->Data.Stripped;
        m_entityCount = slot->Data.Scene["Entities"].size();
        m_roots = slot->Builder->Release( &inVenueRoot );
    }
    else
    {
        // The ordinary single-room show and direct starts still load synchronously.
        if( inStream && inStream->Requested( inPath ) ) inStream->Clear();
        json scene = SceneStreaming::ReadScene( inPath );
        if( !scene.is_object() )
        {
            outProblem = "can't read " + inPath;
            return false;
        }
        SceneSerializer::RemapAssetReferences( scene, inPath );
        stripped = Strip( scene, inHideout );
        m_entityCount = scene.contains( "Entities" ) && scene["Entities"].is_array() ? scene["Entities"].size() : 0;
        SceneSerializer::LoadOptions options;
        options.RemapGUIDs = true;
        options.LoadCores = false;
        options.Parent = &inVenueRoot;
        m_roots = SceneSerializer::Deserialize( inWorld, scene, options );
    }
    if( stripped.Total() > 0 )
    {
        INFO_FMT( "[Venues]", "%s: took out %d core(s), %d script(s), %d UI document(s), %d camera(s), %d audio listener(s)", inPath.c_str(),
            stripped.Cores, stripped.Scripts, stripped.Documents, stripped.Cameras, stripped.Listeners );
    }
    if( m_roots.empty() )
    {
        outProblem = inPath + " has no entities";
        Clear();
        return false;
    }
    if( !Collect( m_roots, inVenueRoot, m_markers, outProblem, inStage, inHideout ) )
    {
        Clear();
        return false;
    }
    BindVisuals();
    const VenuePlan& plan = m_markers.Plan;
    int cued[6] = {};
    for( const ShowLight& light : m_markers.Lights )
    {
        ++cued[std::clamp( static_cast<int>( light.Role ), 0, 5 )];
    }
    INFO_FMT( "[Venues]", "%s (\"%s\"): %d entities, %d spots, %d crowd areas, %d keep-outs, %d camera spots, %d screens; lights cued: %d %s, %d %s, %d %s, %d %s, %d %s; %d static%s",
        inPath.c_str(), plan.Name.c_str(), static_cast<int>( m_entityCount ), m_markers.Spots, m_markers.CrowdAreas, static_cast<int>( plan.KeepOuts.size() ), m_markers.Cameras, m_markers.Screens,
        cued[0], RoleName( VenueShowLight::Role::Wash ), cued[1], RoleName( VenueShowLight::Role::Beam ), cued[2], RoleName( VenueShowLight::Role::Spot ),
        cued[3], RoleName( VenueShowLight::Role::Blinder ), cued[4], RoleName( VenueShowLight::Role::Strobe ), m_markers.StaticLights,
        m_markers.HasDirectional ? ", its own directional" : ", no directional" );
    return true;
}


bool VenueScene::Adopt( const std::vector<EntityHandle>& inRoots, Transform& inVenueRoot, std::string& outProblem )
{
    Clear();
    if( !Collect( inRoots, inVenueRoot, m_markers, outProblem ) )
    {
        m_markers = Markers();
        return false;
    }
    m_roots = inRoots;
    m_adopted = true;
    BindVisuals();
    m_entityCount = inRoots.size();
    INFO_FMT( "[Venues]", "The open scene (\"%s\"): %d spots, %d crowd areas, %d camera spots, %d screens, %d cued lights, %d static%s",
        m_markers.Plan.Name.c_str(), m_markers.Spots, m_markers.CrowdAreas, m_markers.Cameras, m_markers.Screens, static_cast<int>( m_markers.Lights.size() ),
        m_markers.StaticLights, m_markers.HasDirectional ? ", its own directional" : ", no directional" );
    return true;
}


void VenueVisibility::OnPropertyChanged( const std::string& )
{
    // Apply the switch on the same frame the sequence samples the key, including on a seek.
    if( auto group = Visuals.lock() ) group->SetShown( !IsEnabled() || Shown > 0.f );
}


void VenueVisualGroup::SetShown( bool inShown )
{
    if( m_shown == inShown ) return;
    m_shown = inShown;
    Apply();
}


void VenueVisualGroup::Apply()
{
    const bool visible = m_parentShown && m_shown;
    if( m_visible == visible ) return;
    m_visible = visible;
    for( Target& target : m_targets )
    {
        if( !target.Owner || ( visible && !target.Disabled ) ) continue;
        if( target.Component )
        {
            BaseComponent* component = target.Component( target.Owner );
            target.Disabled = !visible && component && component->IsEnabled();
            if( component && component->IsEnabled() != visible ) component->SetEnabled( visible );
        }
        else
        {
            target.Disabled = !visible && target.Owner->IsActiveSelf();
            if( target.Owner->IsActiveSelf() != visible ) target.Owner->SetActive( visible );
        }
    }
    for( const auto& child : m_children )
    {
        child->m_parentShown = visible;
        child->Apply();
    }
}


void VenueVisualGroup::Restore()
{
    SetShown( true );
    for( const auto& child : m_children ) child->Restore();
}


void VenueScene::BindVisuals()
{
    // Split the hierarchy at each independent condition. A child can finish a fade while
    // hidden, but only the last condition to clear can bring its renderers back.
    using Group = std::shared_ptr<VenueVisualGroup>;
    const auto walk = [&]( auto&& visit, Transform& at, Group group ) -> void {
        const EntityHandle& owner = at.Parent;
        if( !owner ) return;
        const auto bind = [&]( std::weak_ptr<VenueVisualGroup>& outGroup ) {
            auto next = std::make_shared<VenueVisualGroup>();
            ( group ? group->m_children : m_visuals ).push_back( next );
            outGroup = group = next;
        };
        auto* story = owner->TryGetComponent<VenueStory>();
        if( story && story->Mode == VenueStory::Motion::Show && !story->Flag.empty() )
        {
            bind( story->Visuals );
        }
        if( auto* mood = owner->TryGetComponent<VenueMood>(); mood && mood->Show != VenueMood::Shown::Always )
        {
            bind( mood->Visuals );
        }
        auto* animation = owner->TryGetComponent<VenueVisibility>();
        if( animation ) bind( animation->Visuals );

        if( group )
        {
            const auto add = [&]<class T>( T* component ) {
                if( component ) group->m_targets.push_back( { owner, []( const EntityHandle& e ) -> BaseComponent* {
                    return e->TryGetComponent<T>();
                } } );
            };
            // Legacy models create Mesh children asynchronously. Switching their entity off
            // covers later arrivals too. Compact models draw directly from their component.
            auto* model = owner->TryGetComponent<Model>();
            if( model && !model->IsCompact() && !animation && !owner->HasComponent<Sequence>() )
            {
                group->m_targets.push_back( { owner, nullptr } );
            }
            else
            {
                add( model );
                add( owner->TryGetComponent<Mesh>() );
            }
            add( owner->TryGetComponent<TextRenderer>() );
            add( owner->TryGetComponent<VenueFigure>() );
            add( owner->TryGetComponent<VenueSpot>() );
            add( owner->TryGetComponent<VenueHold>() );
            add( owner->TryGetComponent<VenueCameraSpot>() );
            // Leave the sun registered at zero intensity or the renderer supplies a fallback.
            auto* light = owner->TryGetComponent<Light>();
            if( light && light->LightType != Moonlight::LightType::Directional ) add( light );
            // Story particles have their own emission and world-space tail logic.
            if( owner->HasComponent<VenueAccent>() || animation ) add( owner->TryGetComponent<ParticleSystem>() );
        }
        for( Transform* child : at.GetChildren() ) if( child ) visit( visit, *child, group );
        if( animation ) animation->OnPropertyChanged( "Shown" );
    };
    for( const auto& root : m_roots )
    {
        if( root ) if( auto* transform = root->TryGetComponent<Transform>() ) walk( walk, *transform, {} );
    }
}


void VenueScene::Clear()
{
    if( m_adopted ) for( const auto& group : m_visuals ) group->Restore();
    m_visuals.clear();
    for( EntityHandle& root : m_roots )
    {
        if( root && !m_adopted ) root->MarkForDelete();
    }
    m_adopted = false;
    m_roots.clear();
    m_markers = Markers();
    m_entityCount = 0;
}
