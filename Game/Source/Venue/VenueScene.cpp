#include "Venue/VenueScene.h"
#include "CoreGame/TrackList.h"
#include "Venue/VenueRegistry.h"
#include "Components/Animation/Sequence.h"
#include "Components/Effects/ParticleSystem.h"
#include "Components/Graphics/Mesh.h"
#include "Components/Graphics/Model.h"
#include "Components/Graphics/TextRenderer.h"
#include "Components/Lighting/Light.h"
#include "Components/Transform.h"
#include "Engine/World.h"
#include "World/SceneSerializer.h"
#include "World/SceneStreaming.h"
#include "CLog.h"
#include <algorithm>
#include <cmath>
#include <functional>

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


VenueScene::Stripped VenueScene::Strip( json& ioScene )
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
            if( type == "UIDocument" ) { ++stripped.Documents; continue; }
            if( type == "AudioListener" ) { ++stripped.Listeners; continue; }
            if( type == "Camera" ) { ++stripped.Cameras; continue; }
            // A camera's grading and its rigs go with it: without the camera they'd do nothing,
            // or move nothing the director owns.
            if( camera && ( type == "PostProcess" || type == "FlyingCamera" || type == "CameraSway" ) ) continue;
            kept.push_back( std::move( component ) );
        }
        components = std::move( kept );
    }
    return stripped;
}


bool VenueScene::Collect( const std::vector<EntityHandle>& inRoots, Transform& inVenueRoot, Markers& outMarkers, std::string& outProblem )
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

    VenueInfo* info = nullptr;
    // Whose spot so far is one with a story flag (VenueSpot::Flag).
    std::array<bool, 5> flaggedSpot{};
    struct Area { VenueCrowdArea* Marker; Transform* Where; };
    std::vector<Area> areas;
    for( Entity* entity : entities )
    {
        Transform* transform = entity->TryGetComponent<Transform>();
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
            const bool counts = !flagged || VenueRegistry::Story().Has( spot->Flag );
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


bool VenueScene::Load( World& inWorld, const std::string& inPath, Transform& inVenueRoot, std::string& outProblem )
{
    Clear();
    json scene = SceneStreaming::ReadScene( inPath );
    if( scene.is_null() || !scene.is_object() )
    {
        outProblem = "can't read " + inPath;
        return false;
    }
    SceneSerializer::RemapAssetReferences( scene, inPath );
    const Stripped stripped = Strip( scene );
    if( stripped.Total() > 0 )
    {
        INFO_FMT( "[Venues]", "%s: took out %d core(s), %d script(s), %d UI document(s), %d camera(s), %d audio listener(s)", inPath.c_str(),
            stripped.Cores, stripped.Scripts, stripped.Documents, stripped.Cameras, stripped.Listeners );
    }
    m_entityCount = scene.contains( "Entities" ) && scene["Entities"].is_array() ? scene["Entities"].size() : 0;
    // As a prefab is instanced at run time (World::CreateFromPrefab): fresh GUIDs, no cores, each
    // entity held as loading until its components are all in and initialised.
    SceneSerializer::LoadOptions options;
    options.RemapGUIDs = true;
    options.LoadCores = false;
    options.Parent = &inVenueRoot;
    m_roots = SceneSerializer::Deserialize( inWorld, scene, options );
    if( m_roots.empty() )
    {
        outProblem = inPath + " has no entities";
        Clear();
        return false;
    }
    if( !Collect( m_roots, inVenueRoot, m_markers, outProblem ) )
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
