#include <doctest/doctest.h>
#include <cmath>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>
#include <limits>
#include "Components/Camera.h"
#include "Components/Animation/Sequence.h"
#include "Components/Graphics/Model.h"
#include "Components/Graphics/Mesh.h"
#include "Components/Graphics/PostProcess.h"
#include "Components/Graphics/TextRenderer.h"
#include "Components/Hideout/HideoutMarkers.h"
#include "Components/Lighting/Light.h"
#include "Components/Transform.h"
#include "Components/Venue/VenueMarkers.h"
#include "Config/PlayerProfile.h"
#include "CoreGame/StageLights.h"
#include "CoreGame/TrackList.h"
#include "Venue/VenueScene.h"
#include "Venue/VenueRegistry.h"
#include "Venue/Band.h"
#include "Venue/Director.h"
#include "Venue/FinaleCamera.h"
#include "Venue/VenueLayout.h"
#include "ECS/ComponentDetail.h"
#include "Engine/World.h"
#include "World/SceneSerializer.h"

namespace
{
    std::shared_ptr<World> MakeVenueWorld()
    {
        auto world = std::make_shared<World>();
        world->IsLoading = false;
        return world;
    }
}


TEST_CASE( "Venue markers: every component is in the registry under its name" )
{
    for( const char* name : { "VenueInfo", "VenueVisibility", "VenueSpot", "VenueFigure", "VenueCrowdArea", "VenueCameraSpot", "VenueScreen", "VenueShowLight", "VenueHold" } )
    {
        auto it = FindComponentInfo( name );
        REQUIRE( it != GetComponentRegistry().end() );
        CHECK( it->second.CreateFunc != nullptr );
#if USING( ME_EDITOR )
        CHECK( it->second.Folder == "Venue" );
#endif
    }
}


TEST_CASE( "Venue markers: defaults match the room the director assumes" )
{
    VenueInfo info;
    CHECK( info.RoomBack == doctest::Approx( -1000.f ) );
    CHECK( info.RoomCeiling == doctest::Approx( 1000.f ) );
    CHECK( info.RoomHalfWidth == doctest::Approx( 30.f ) );
    CHECK( info.DeskZ == doctest::Approx( -22.f ) );
    CHECK_FALSE( info.BuildStage );
    CHECK_FALSE( info.BuildSet );
    CHECK_FALSE( info.BuildRig );
    CHECK_FALSE( info.BuildFx );
    // The look defaults to the procedural rooms' (VenuePlan's).
    const VenuePlan rooms;
    CHECK( info.WindSpeed == 0.f );
    CHECK( VenueSpot().WindExposure == 1.f );
    CHECK_FALSE( VenueFigure().TuckTail );
    CHECK( rooms.Wind.Sample( 10.0 ).IsZero() );
    CHECK( info.FogColor.z == doctest::Approx( rooms.FogColor.z ) );
    CHECK( info.FogStartDistance == rooms.FogStartDistance );
    CHECK( info.FogMaxOpacity == rooms.FogMaxOpacity );
    CHECK( info.SkyTime == doctest::Approx( rooms.SkyTime ) );
    CHECK( info.MoonBrightness == doctest::Approx( rooms.MoonBrightness ) );
    CHECK( info.CloudCoverage == doctest::Approx( rooms.CloudCoverage ) );
    CHECK( info.HazeFroxels == rooms.HazeFroxels );
    CHECK( info.Haze == doctest::Approx( 1.f ) );
    // DRU-70: no exposure change and a level camera, as before.
    CHECK( info.Exposure == 0.f );
    CHECK( rooms.Exposure == 0.f );
    CHECK( VenueCameraSpot().Roll == 0.f );
    CHECK( VenuePlan::CameraSpot().Roll == 0.f );
    CHECK( VenuePlan().Lyrics.Yaw == 0.f );
    CHECK( VenueCrowdArea().HeadCount == 60 );
    CHECK( VenueCrowdArea().Figures == VenueCrowdArea::Kind::Mob );
    CHECK( VenueCameraSpot().FieldOfView == doctest::Approx( 55.f ) );
    CHECK( VenueShowLight().Group == 0 );
}


TEST_CASE( "Venue markers: fields survive a scene round trip" )
{
    auto source = MakeVenueWorld();
    EntityHandle root = source->CreateEntity( "Venue" );
    root->AddComponent<Transform>();
    VenueInfo& info = root->AddComponent<VenueInfo>();
    info.Name = "Warehouse";
    info.Author = "Mitch";
    info.Outdoor = true;
    info.RoomBack = -40.f;
    info.RoomCeiling = 12.5f;
    info.RoomHalfWidth = 18.f;
    info.DeskZ = -15.f;
    info.BuildStage = true;
    info.BuildSet = true;
    info.BuildRig = true;
    info.BuildFx = true;
    info.AmbientColor = Vector3( 0.1f, 0.05f, 0.2f );
    info.FogColor = Vector3( 0.3f, 0.2f, 0.1f );
    info.FogStartDistance = 48.f;
    info.FogMaxOpacity = 0.98f;
    info.WindDirection = Vector3( 0.f, 2.f, -1.f );
    info.WindSpeed = 48.f;
    info.WindGust = 0.12f;
    info.WindFrom = "moving";
    info.WindUntil = "wreck";
    info.Haze = 0.5f;
    info.SkyTime = 20.25f;
    info.MoonBrightness = 3.f;
    info.CloudCoverage = 0.f;
    info.HazeFroxels = true;
    info.Exposure = -0.75f;

    EntityHandle spot = source->CreateEntity( "Guitarist" );
    Transform& spotTransform = spot->AddComponent<Transform>();
    spotTransform.SetParent( root->GetComponent<Transform>() );
    spot->AddComponent<VenueSpot>().Member = VenueSpot::Role::Bass;

    EntityHandle patient = source->CreateEntity( "Patient" );
    patient->AddComponent<Transform>().SetParent( root->GetComponent<Transform>() );
    VenueFigure& figure = patient->AddComponent<VenueFigure>();
    figure.As = VenueFigure::Dress::Bass;
    figure.TuckTail = true;

    EntityHandle crowd = source->CreateEntity( "Crowd" );
    Transform& crowdTransform = crowd->AddComponent<Transform>();
    crowdTransform.SetParent( root->GetComponent<Transform>() );
    VenueCrowdArea& area = crowd->AddComponent<VenueCrowdArea>();
    area.Figures = VenueCrowdArea::Kind::Posed;
    area.HeadCount = 123;
    area.Jitter = 0.25f;

    EntityHandle camera = source->CreateEntity( "Crane" );
    Transform& cameraTransform = camera->AddComponent<Transform>();
    cameraTransform.SetParent( root->GetComponent<Transform>() );
    VenueCameraSpot& shot = camera->AddComponent<VenueCameraSpot>();
    shot.Shot = VenueCameraSpot::Kind::Crane;
    shot.FieldOfView = 72.f;
    shot.Tag = "balcony";
    shot.Roll = 12.5f;

    EntityHandle screen = source->CreateEntity( "Screen" );
    Transform& screenTransform = screen->AddComponent<Transform>();
    screenTransform.SetParent( root->GetComponent<Transform>() );
    VenueScreen& feed = screen->AddComponent<VenueScreen>();
    feed.Source = VenueScreen::Feed::Lyrics;
    feed.Emissive = 4.5f;

    EntityHandle light = source->CreateEntity( "Strobe" );
    Transform& lightTransform = light->AddComponent<Transform>();
    lightTransform.SetParent( root->GetComponent<Transform>() );
    VenueShowLight& show = light->AddComponent<VenueShowLight>();
    show.Kind = VenueShowLight::Role::Strobe;
    show.Group = 3;

    const json saved = SceneSerializer::SerializeEntities( *source, { root.Get() } );
    REQUIRE( saved["Entities"].size() == 7 );

    auto loaded = MakeVenueWorld();
    SceneSerializer::LoadOptions options;
    std::vector<EntityHandle> roots = SceneSerializer::Deserialize( *loaded, saved, options );
    REQUIRE( roots.size() == 1 );

    VenueInfo& loadedInfo = roots[0]->GetComponent<VenueInfo>();
    CHECK( loadedInfo.Name == "Warehouse" );
    CHECK( loadedInfo.Author == "Mitch" );
    CHECK( loadedInfo.Outdoor );
    CHECK( loadedInfo.RoomBack == doctest::Approx( -40.f ) );
    CHECK( loadedInfo.RoomCeiling == doctest::Approx( 12.5f ) );
    CHECK( loadedInfo.RoomHalfWidth == doctest::Approx( 18.f ) );
    CHECK( loadedInfo.DeskZ == doctest::Approx( -15.f ) );
    CHECK( loadedInfo.BuildStage );
    CHECK( loadedInfo.BuildSet );
    CHECK( loadedInfo.BuildRig );
    CHECK( loadedInfo.BuildFx );
    CHECK( loadedInfo.AmbientColor.y == doctest::Approx( 0.05f ) );
    CHECK( loadedInfo.AmbientColor.z == doctest::Approx( 0.2f ) );
    CHECK( loadedInfo.FogColor.x == doctest::Approx( 0.3f ) );
    CHECK( loadedInfo.FogStartDistance == doctest::Approx( 48.f ) );
    CHECK( loadedInfo.FogMaxOpacity == doctest::Approx( 0.98f ) );
    CHECK( ( loadedInfo.WindDirection - info.WindDirection ).IsZero() );
    CHECK( loadedInfo.WindSpeed == 48.f );
    CHECK( loadedInfo.WindGust == doctest::Approx( 0.12f ) );
    CHECK( loadedInfo.WindFrom == "moving" );
    CHECK( loadedInfo.WindUntil == "wreck" );
    CHECK( loadedInfo.Haze == doctest::Approx( 0.5f ) );
    CHECK( loadedInfo.SkyTime == doctest::Approx( 20.25f ) );
    CHECK( loadedInfo.MoonBrightness == doctest::Approx( 3.f ) );
    CHECK( loadedInfo.CloudCoverage == doctest::Approx( 0.f ) );
    CHECK( loadedInfo.HazeFroxels );
    CHECK( loadedInfo.Exposure == doctest::Approx( -0.75f ) );

    const auto& children = roots[0]->GetComponent<Transform>().GetChildren();
    REQUIRE( children.size() == 6 );
    int found = 0;
    for( Transform* child : children )
    {
        Entity* entity = child->Parent.Get();
        if( VenueSpot* s = entity->HasComponent<VenueSpot>() ? &entity->GetComponent<VenueSpot>() : nullptr )
        {
            CHECK( s->Member == VenueSpot::Role::Bass );
            ++found;
        }
        if( entity->HasComponent<VenueFigure>() )
        {
            const auto& c = entity->GetComponent<VenueFigure>();
            CHECK( c.As == VenueFigure::Dress::Bass );
            CHECK( c.TuckTail );
            ++found;
        }
        if( entity->HasComponent<VenueCrowdArea>() )
        {
            VenueCrowdArea& c = entity->GetComponent<VenueCrowdArea>();
            CHECK( c.Figures == VenueCrowdArea::Kind::Posed );
            CHECK( c.HeadCount == 123 );
            CHECK( c.Jitter == doctest::Approx( 0.25f ) );
            ++found;
        }
        if( entity->HasComponent<VenueCameraSpot>() )
        {
            VenueCameraSpot& c = entity->GetComponent<VenueCameraSpot>();
            CHECK( c.Shot == VenueCameraSpot::Kind::Crane );
            CHECK( c.FieldOfView == doctest::Approx( 72.f ) );
            CHECK( c.Tag == "balcony" );
            CHECK( c.Roll == doctest::Approx( 12.5f ) );
            ++found;
        }
        if( entity->HasComponent<VenueScreen>() )
        {
            VenueScreen& c = entity->GetComponent<VenueScreen>();
            CHECK( c.Source == VenueScreen::Feed::Lyrics );
            CHECK( c.Emissive == doctest::Approx( 4.5f ) );
            ++found;
        }
        if( entity->HasComponent<VenueShowLight>() )
        {
            VenueShowLight& c = entity->GetComponent<VenueShowLight>();
            CHECK( c.Kind == VenueShowLight::Role::Strobe );
            CHECK( c.Group == 3 );
            ++found;
        }
    }
    CHECK( found == 6 );
}


namespace
{
    // A venue root out where the show puts it, so venue space and world space differ.
    EntityHandle MakeVenueRoot( World& inWorld )
    {
        EntityHandle root = inWorld.CreateEntity( "Venue" );
        root->AddComponent<Transform>().SetPosition( Vector3( -500.f, 0.f, 0.f ) );
        return root;
    }


    EntityHandle AddMarker( World& inWorld, Transform& inParent, const char* inName, const Vector3& inPosition, const Vector3& inEuler = Vector3( 0.f, 0.f, 0.f ), const Vector3& inScale = Vector3( 1.f, 1.f, 1.f ) )
    {
        EntityHandle entity = inWorld.CreateEntity( inName );
        Transform& transform = entity->AddComponent<Transform>();
        transform.SetParent( inParent );
        transform.SetPosition( inPosition );
        transform.SetRotation( inEuler );
        transform.SetScale( inScale );
        return entity;
    }
}


TEST_CASE( "Venue scene: markers become a plan in venue space" )
{
    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    Transform& venueRoot = venue->GetComponent<Transform>();
    // The scene's own root, moved a little: everything under it moves with it.
    EntityHandle scene = AddMarker( *world, venueRoot, "Scene", Vector3( 0.f, 0.f, 1.f ) );
    Transform& sceneRoot = scene->GetComponent<Transform>();

    VenueInfo& info = AddMarker( *world, sceneRoot, "Info", Vector3( 0.f, 0.f, 0.f ) )->AddComponent<VenueInfo>();
    info.Name = "Garage";
    info.Outdoor = true;
    info.RoomBack = -20.f;
    info.RoomHalfWidth = 9.f;
    info.BuildRig = true;
    info.SkyTime = 20.5f;
    info.CloudCoverage = 0.6f;
    info.HazeFroxels = true;
    AddMarker( *world, sceneRoot, "Drummer", Vector3( 0.f, 0.8f, 5.2f ) )->AddComponent<VenueSpot>().Member = VenueSpot::Role::Drummer;
    // Turned 30 degrees: the performer's own front swings toward +x with it.
    AddMarker( *world, sceneRoot, "Guitar", Vector3( -3.f, 0.5f, 2.f ), Vector3( 0.f, 30.f, 0.f ) )->AddComponent<VenueSpot>().Member = VenueSpot::Role::Guitar;
    // Turned a quarter: 10 m wide by 4 deep becomes 4 wide by 10 deep, facing +x.
    VenueCrowdArea& area = AddMarker( *world, sceneRoot, "Crowd", Vector3( 0.f, 0.3f, -9.f ), Vector3( 0.f, 90.f, 0.f ), Vector3( 10.f, 1.f, 4.f ) )->AddComponent<VenueCrowdArea>();
    area.HeadCount = 80;
    area.Jitter = 0.25f;
    // A posed knot behind it, on a 1 m rise.
    VenueCrowdArea& posedArea = AddMarker( *world, sceneRoot, "Front rows", Vector3( 1.f, 1.f, -16.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 6.f, 1.f, 2.f ) )->AddComponent<VenueCrowdArea>();
    posedArea.Figures = VenueCrowdArea::Kind::Posed;
    posedArea.HeadCount = 20;
    VenueScreen& tv = AddMarker( *world, sceneRoot, "TV", Vector3( 4.f, 2.f, 8.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 3.f, 1.5f, 1.f ) )->AddComponent<VenueScreen>();
    tv.Source = VenueScreen::Feed::Program;
    tv.Emissive = 3.f;
    AddMarker( *world, sceneRoot, "Karaoke", Vector3( 0.f, 4.f, 9.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 6.f, 1.f, 1.f ) )->AddComponent<VenueScreen>().Source = VenueScreen::Feed::Lyrics;
    VenueCameraSpot& camera = AddMarker( *world, sceneRoot, "Wide", Vector3( 0.f, 3.f, -15.f ) )->AddComponent<VenueCameraSpot>();
    camera.Shot = VenueCameraSpot::Kind::Desk;
    camera.FieldOfView = 30.f;
    EntityHandle wash = AddMarker( *world, sceneRoot, "Wash", Vector3( 2.f, 4.f, 3.f ) );
    wash->AddComponent<Light>();
    wash->AddComponent<VenueShowLight>().Group = 2;
    EntityHandle torch = AddMarker( *world, sceneRoot, "Torch", Vector3( 2.f, 2.f, 0.f ) );
    torch->AddComponent<Light>();
    torch->AddComponent<VenueShowLight>().Kind = VenueShowLight::Role::Static;

    VenueScene::Markers markers;
    std::string problem;
    REQUIRE( VenueScene::Collect( { scene }, venueRoot, markers, problem ) );
    const VenuePlan& plan = markers.Plan;
    CHECK( plan.Name == "Garage" );
    CHECK( plan.Bounds.Outdoor );
    CHECK( plan.Bounds.Back == doctest::Approx( -20.f ) );
    CHECK( plan.Bounds.HalfWidth == doctest::Approx( 9.f ) );
    CHECK( plan.BuildRig );
    CHECK_FALSE( plan.BuildStage );
    CHECK_FALSE( plan.BuildRoom );
    CHECK( plan.SkyTime == doctest::Approx( 20.5f ) );
    // DRU-80: the cloud coverage passes through (clamped to 0-1).
    CHECK( plan.CloudCoverage == doctest::Approx( 0.6f ) );
    CHECK( plan.HazeFroxels );
    // Out of doors it dresses as the festival.
    CHECK( plan.Style == 2 );

    // Spots in venue space (the scene root's offset in, the venue root's out); identity faces the crowd.
    REQUIRE( plan.HasMember( VenueData::Drums ) );
    CHECK( plan.Members[VenueData::Drums].Feet.x == doctest::Approx( 0.f ) );
    CHECK( plan.Members[VenueData::Drums].Feet.y == doctest::Approx( 0.8f ) );
    CHECK( plan.Members[VenueData::Drums].Feet.z == doctest::Approx( 6.2f ) );
    CHECK( plan.Members[VenueData::Drums].Yaw == 180.f );
    REQUIRE( plan.HasMember( VenueData::Guitar ) );
    CHECK( plan.Members[VenueData::Guitar].Yaw == doctest::Approx( 210.f ) );
    CHECK_FALSE( plan.HasMember( VenueData::Bass ) );
    CHECK_FALSE( plan.HasMember( VenueData::Vocals ) );
    CHECK_FALSE( plan.HasMember( VenueData::Keys ) );
    CHECK( plan.Stage.Height == doctest::Approx( 0.5f ) );
    CHECK( plan.Stage.RiserHeight == doctest::Approx( 0.3f ) );

    // The crowd: a mob on the turned rectangle's bounds, facing +x, standing at its height.
    REQUIRE( plan.Crowd.size() == 2 );
    const VenuePlan::CrowdArea& mob = plan.Crowd[0];
    CHECK( mob.Type == VenuePlan::CrowdArea::Kind::Mob );
    CHECK( mob.MinX == doctest::Approx( -2.f ).epsilon( 0.001 ) );
    CHECK( mob.MaxX == doctest::Approx( 2.f ).epsilon( 0.001 ) );
    CHECK( mob.MinZ == doctest::Approx( -13.f ).epsilon( 0.001 ) );
    CHECK( mob.MaxZ == doctest::Approx( -3.f ).epsilon( 0.001 ) );
    CHECK( mob.FloorY == doctest::Approx( 0.3f ) );
    CHECK( mob.Heads == 80 );
    CHECK( mob.Yaw == doctest::Approx( 90.f ) );
    CHECK( mob.Scatter == doctest::Approx( 0.5f ) );
    CHECK( mob.Spacing > 0.2f );
    CHECK( plan.BuildCrowd );
    // Posed: rows over the whole rectangle (not the rooms' widening wedge), at its height.
    const VenuePlan::CrowdArea& posed = plan.Crowd[1];
    CHECK( posed.Type == VenuePlan::CrowdArea::Kind::Posed );
    CHECK( posed.Heads == 20 );
    CHECK( posed.FrontHalfWidth == doctest::Approx( 3.f ).epsilon( 0.001 ) );
    CHECK( posed.Widen == 0.f );
    CHECK( posed.FloorY == doctest::Approx( 1.f ) );
    // The barricade runs in front of the crowd, behind the band.
    CHECK( plan.Stage.BarricadeZ > mob.MaxZ );
    CHECK( plan.Stage.BarricadeZ < plan.Members[VenueData::Guitar].Feet.z );

    // Screens: the feed (named, not cast) and the lyric band.
    REQUIRE( plan.Screens.size() == 1 );
    CHECK( plan.Screens[0].Source == VenuePlan::Screen::Feed::Program );
    CHECK( plan.Screens[0].Width == doctest::Approx( 3.f ) );
    CHECK( plan.Screens[0].Height == doctest::Approx( 1.5f ) );
    CHECK( plan.Screens[0].Yaw == 0.f );
    CHECK( plan.Screens[0].Emissive == doctest::Approx( 3.f ) );
    CHECK( plan.Screens[0].Centre.z == doctest::Approx( 9.f ) );
    CHECK( plan.Lyrics.Present );
    CHECK( plan.Lyrics.Width == doctest::Approx( 6.f ) );

    REQUIRE( plan.Cameras.size() == 1 );
    CHECK( plan.Cameras[0].Shot == VenuePlan::CameraSpot::Kind::Desk );
    CHECK( plan.Cameras[0].FieldOfView == doctest::Approx( 30.f ) );
    CHECK( plan.Cameras[0].Eye.z == doctest::Approx( -14.f ) );
    CHECK( plan.Cameras[0].Forward.z == doctest::Approx( 1.f ) );

    // The show cues the wash; the static torch is left alone.
    REQUIRE( markers.Lights.size() == 1 );
    CHECK( markers.Lights[0].Light == wash );
    CHECK( markers.Lights[0].Role == VenueShowLight::Role::Wash );
    CHECK( markers.Lights[0].Group == 2 );
    CHECK( markers.StaticLights == 1 );
    CHECK_FALSE( markers.HasDirectional );
}


TEST_CASE( "Venue scene: cues, reactions and sequence keys share visibility without pausing clocks" )
{
    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    Transform& root = venue->GetComponent<Transform>();
    EntityHandle scene = AddMarker( *world, root, "Scene", Vector3( 0.f ) );
    Transform& stage = scene->GetComponent<Transform>();
    scene->AddComponent<VenueInfo>();
    AddMarker( *world, stage, "Drummer", Vector3( 0.f, 1.f, 5.f ) )->AddComponent<VenueSpot>();
    EntityHandle road = AddMarker( *world, stage, "Road", Vector3( 0.f ) );
    road->AddComponent<VenueStory>().Flag = "traffic";
    EntityHandle legacy = AddMarker( *world, road->GetComponent<Transform>(), "Legacy", Vector3( 0.f ) );
    legacy->AddComponent<Model>().Deserialize( json{ { "ModelPath", "" }, { "Compact", false } } );
    EntityHandle reaction = AddMarker( *world, road->GetComponent<Transform>(), "Reaction", Vector3( 0.f ) );
    reaction->AddComponent<VenueMood>().Show = VenueMood::Shown::Good;
    EntityHandle car = AddMarker( *world, reaction->GetComponent<Transform>(), "Car", Vector3( 0.f ) );
    car->AddComponent<VenueVisibility>().Shown = 0.f;
    car->AddComponent<Sequence>().Loop = true;
    car->AddComponent<Model>();
    // A material-free model mesh also works in the headless test world.
    car->AddComponent<Mesh>( Moonlight::MeshType::Model, nullptr );
    car->AddComponent<VenueHold>();
    car->AddComponent<Light>();
    car->AddComponent<VenueCameraSpot>().SetEnabled( false );
    EntityHandle moon = AddMarker( *world, stage, "Moon", Vector3( 0.f ) );
    moon->AddComponent<Light>().LightType = Moonlight::LightType::Directional;
    moon->AddComponent<VenueStory>().Flag = "night";
    world->Simulate();

    VenueScene loaded;
    std::string problem;
    REQUIRE( loaded.Adopt( { scene }, root, problem ) );
    auto story = road->GetComponent<VenueStory>().Visuals.lock();
    auto mood = reaction->GetComponent<VenueMood>().Visuals.lock();
    REQUIRE( story );
    REQUIRE( mood );
    CHECK_FALSE( car->GetComponent<Model>().IsEnabled() );
    CHECK_FALSE( car->GetComponent<Mesh>().IsEnabled() );
    CHECK_FALSE( car->GetComponent<Light>().IsEnabled() );
    CHECK_FALSE( car->GetComponent<VenueHold>().IsEnabled() );
    CHECK( car->GetComponent<Sequence>().IsEnabled() );
    CHECK( car->IsActiveInHierarchy() );
    moon->GetComponent<VenueStory>().Visuals.lock()->SetShown( false );
    CHECK( moon->GetComponent<Light>().IsEnabled() );

    SequenceTrack track;
    track.Target = car;
    track.Component = "VenueVisibility";
    track.Property = "Shown";
    SequenceKey key;
    key.Interpolation = SequenceInterpolation::Hold;
    key.Value = Vector4( 0.f, 0.f, 0.f, 0.f );
    track.SetKey( key );
    key.Frame = 10;
    key.Value.x = 1.f;
    track.SetKey( key );
    story->SetShown( false );
    // Imported mesh entities can arrive after a legacy model was already hidden.
    EntityHandle part = AddMarker( *world, legacy->GetComponent<Transform>(), "Imported part", Vector3( 0.f ) );
    world->Simulate();
    CHECK_FALSE( legacy->IsActiveSelf() );
    CHECK_FALSE( part->IsActiveInHierarchy() );
    mood->SetShown( false );
    REQUIRE( track.Apply( 10.f ) );
    story->SetShown( true );
    world->Simulate();
    CHECK( part->IsActiveInHierarchy() );
    CHECK_FALSE( car->GetComponent<Model>().IsEnabled() );
    mood->SetShown( true );
    CHECK( car->GetComponent<Model>().IsEnabled() );
    CHECK( car->GetComponent<Mesh>().IsEnabled() );
    CHECK( car->GetComponent<VenueHold>().IsEnabled() );
    CHECK( car->GetComponent<Light>().IsEnabled() );
    CHECK_FALSE( car->GetComponent<VenueCameraSpot>().IsEnabled() );
    REQUIRE( track.Apply( 9.f ) );
    CHECK_FALSE( car->GetComponent<Model>().IsEnabled() );
    REQUIRE( track.Apply( 10.f ) );
    CHECK( car->GetComponent<Model>().IsEnabled() );
    story->SetShown( false );
    loaded.Clear();
    CHECK( car->GetComponent<Model>().IsEnabled() );
    CHECK_FALSE( car->GetComponent<VenueCameraSpot>().IsEnabled() );
}


TEST_CASE( "Venue scene: a camera spot follows its group and its fade (DRU-92)" )
{
    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    Transform& venueRoot = venue->GetComponent<Transform>();
    // A scene authored at twice the size: the rest scale is whatever the marker had when read.
    EntityHandle scene = AddMarker( *world, venueRoot, "Scene", Vector3( 0.f, 0.f, 0.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 2.f, 2.f, 2.f ) );
    Transform& sceneRoot = scene->GetComponent<Transform>();
    AddMarker( *world, sceneRoot, "Info", Vector3( 0.f, 0.f, 0.f ) )->AddComponent<VenueInfo>();
    AddMarker( *world, sceneRoot, "Drummer", Vector3( 0.f, 0.5f, 5.f ) )->AddComponent<VenueSpot>();
    AddMarker( *world, sceneRoot, "Always there", Vector3( 0.f, 2.f, -8.f ) )->AddComponent<VenueCameraSpot>().Shot = VenueCameraSpot::Kind::Custom;
    // A place that comes and goes with the story.
    EntityHandle floor = AddMarker( *world, sceneRoot, "Floor of hell", Vector3( 0.f, 0.f, 0.f ) );
    EntityHandle lake = AddMarker( *world, floor->GetComponent<Transform>(), "Lake", Vector3( -8.f, 0.6f, -4.f ) );
    VenueCameraSpot& lakeSpot = lake->AddComponent<VenueCameraSpot>();
    lakeSpot.Shot = VenueCameraSpot::Kind::Custom;
    lakeSpot.Tag = "lake";
    world->Simulate();

    VenueScene::Markers markers;
    std::string problem;
    REQUIRE( VenueScene::Collect( { scene }, venueRoot, markers, problem ) );
    const std::vector<VenuePlan::CameraSpot>& spots = markers.Plan.Cameras;
    REQUIRE( spots.size() == 2 );
    CHECK( spots[1].Tag == "lake" );
    CHECK( spots[1].Marker == lake );
    CHECK( spots[1].RestScale == doctest::Approx( 2.f ) );
    CHECK( spots[0].Shown() );
    CHECK( spots[1].Shown() );

    Transform& floorTransform = floor->GetComponent<Transform>();
    lakeSpot.SetEnabled( false );
    CHECK( spots[0].Shown() );
    CHECK_FALSE( spots[1].Shown() );
    lakeSpot.SetEnabled( true );
    floor->SetActive( false );
    world->Simulate();
    CHECK_FALSE( spots[1].Shown() );
    floor->SetActive( true );
    world->Simulate();
    CHECK( spots[1].Shown() );
    // Fading back in: on show from half its size.
    floorTransform.SetScale( Vector3( 0.4f, 0.4f, 0.4f ) );
    CHECK_FALSE( spots[1].Shown() );
    floorTransform.SetScale( Vector3( 0.6f, 0.6f, 0.6f ) );
    CHECK( spots[1].Shown() );
    floorTransform.SetScale( Vector3( 1.f, 1.f, 1.f ) );
    CHECK( spots[1].Shown() );

    // Gone with the scene, or never from one: there (nothing to ask), whatever its group says.
    lakeSpot.SetEnabled( false );
    lake->MarkForDelete();
    world->Simulate();
    CHECK( spots[1].Shown() );
    VenuePlan::CameraSpot coded;
    CHECK( coded.Shown() );
}


TEST_CASE( "Venue plan: a camera's place from a member turns with their yaw (DRU-68)" )
{
    VenuePlan plan = VenuePlan::ForStyle( 0 );
    // Facing the crowd: exactly as given (the director's framings were placed that way).
    const Vector3 front( 0.7f, 0.05f, -1.4f );
    plan.Members[VenueData::Guitar].Yaw = 180.f;
    const Vector3 same = plan.TurnOffset( VenueData::Guitar, front );
    CHECK( same.x == front.x );
    CHECK( same.y == front.y );
    CHECK( same.z == front.z );
    // Turned a quarter to face +x (yaw 90): what was in front of them (-z) is now at +x, what was
    // off to -x is now at -z, and height is kept.
    plan.Members[VenueData::Guitar].Yaw = 90.f;
    const Vector3 turned = plan.TurnOffset( VenueData::Guitar, Vector3( 0.f, 1.f, -2.f ) );
    CHECK( turned.x == doctest::Approx( 2.f ) );
    CHECK( turned.y == doctest::Approx( 1.f ) );
    CHECK( turned.z == doctest::Approx( 0.f ).epsilon( 1e-5 ) );
    const Vector3 aside = plan.TurnOffset( VenueData::Guitar, Vector3( -1.f, 0.f, 0.f ) );
    CHECK( aside.x == doctest::Approx( 0.f ).epsilon( 1e-5 ) );
    CHECK( aside.z == doctest::Approx( -1.f ) );
    // TurnWith is the same turn about their feet.
    const Vector3 feet = plan.Members[VenueData::Guitar].Feet;
    const Vector3 point = plan.TurnWith( VenueData::Guitar, feet + Vector3( 0.f, 1.f, -2.f ) );
    CHECK( point.x == doctest::Approx( feet.x + 2.f ) );
    CHECK( point.z == doctest::Approx( feet.z ).epsilon( 1e-5 ) );
    // Only that member's yaw: the others are as they were.
    const Vector3 bass = plan.TurnOffset( VenueData::Bass, front );
    CHECK( bass.x == front.x );
    CHECK( bass.z == front.z );
}


TEST_CASE( "Venue scene: exposure, a rolled camera spot and a turned lyric screen are read (DRU-70, DRU-69)" )
{
    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    Transform& venueRoot = venue->GetComponent<Transform>();
    EntityHandle scene = AddMarker( *world, venueRoot, "Scene", Vector3( 0.f, 0.f, 0.f ) );
    Transform& sceneRoot = scene->GetComponent<Transform>();
    VenueInfo& info = AddMarker( *world, sceneRoot, "Info", Vector3( 0.f, 0.f, 0.f ) )->AddComponent<VenueInfo>();
    info.Exposure = 1.5f;
    info.Haze = 2.f;
    AddMarker( *world, sceneRoot, "Drummer", Vector3( 0.f, 0.5f, 5.f ) )->AddComponent<VenueSpot>();
    VenueCameraSpot& dutch = AddMarker( *world, sceneRoot, "Dutch", Vector3( 2.f, 1.5f, -6.f ) )->AddComponent<VenueCameraSpot>();
    dutch.Shot = VenueCameraSpot::Kind::Custom;
    dutch.Roll = -20.f;
    // A lyric screen on a side wall, turned to face +x (its picture faces local -Z).
    AddMarker( *world, sceneRoot, "Karaoke", Vector3( -6.f, 3.f, 2.f ), Vector3( 0.f, -90.f, 0.f ), Vector3( 4.f, 1.f, 1.f ) )->AddComponent<VenueScreen>().Source = VenueScreen::Feed::Lyrics;

    VenueScene::Markers markers;
    std::string problem;
    REQUIRE( VenueScene::Collect( { scene }, venueRoot, markers, problem ) );
    const VenuePlan& plan = markers.Plan;
    CHECK( plan.Exposure == doctest::Approx( 1.5f ) );
    // Haze is the fog density's multiplier (indoors as given).
    CHECK( plan.HazeScale == doctest::Approx( 2.f ) );
    REQUIRE( plan.Cameras.size() == 1 );
    CHECK( plan.Cameras[0].Roll == doctest::Approx( -20.f ) );
    REQUIRE( plan.Lyrics.Present );
    CHECK( plan.Lyrics.Yaw == doctest::Approx( -90.f ) );
    CHECK( plan.Lyrics.Centre.x == doctest::Approx( -6.f ) );
    CHECK( plan.Lyrics.Width == doctest::Approx( 4.f ) );
}


TEST_CASE( "Venue wind: the stage moves through air only between its story flags" )
{
    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    Transform& root = venue->GetComponent<Transform>();
    EntityHandle scene = AddMarker( *world, root, "Road", Vector3() );
    VenueInfo& info = scene->AddComponent<VenueInfo>();
    VenueSpot& spot = AddMarker( *world, scene->GetComponent<Transform>(), "Drummer", Vector3() )->AddComponent<VenueSpot>();
    spot.WindExposure = 0.4f;
    VenueScene::Markers markers;
    std::string problem;
    const auto& wind = markers.Plan.Wind;
    info.WindDirection = Vector3( 0.f, 0.f, -7.f );
    info.WindSpeed = 48.f;
    info.WindUntil = "wreck";
    REQUIRE( VenueScene::Collect( { scene }, root, markers, problem ) );
    CHECK( wind.Sample( -2.0 ).z == doctest::Approx( -48.f ) );
    CHECK( markers.Plan.SpotOf( VenueData::Drums ).WindExposure == doctest::Approx( 0.4f ) );
    CHECK( wind.Sample( 17.0, []( const std::string& flag ) { return flag == "wreck"; } ).IsZero() );

    info.WindDirection = Vector3( 0.f, 2.f, 0.f );
    info.WindSpeed = 72.f;
    info.WindFrom = "apex";
    info.WindUntil = "landed";
    REQUIRE( VenueScene::Collect( { scene }, root, markers, problem ) );
    CHECK( wind.Sample( 0.0 ).IsZero() );
    const auto sample = [&wind]( double seconds ) {
        return wind.Sample( seconds, [seconds]( const std::string& flag ) {
            return ( flag == "apex" && seconds >= 5.0 ) || ( flag == "landed" && seconds >= 10.0 );
        } );
    };
    CHECK( sample( 4.99 ).IsZero() );
    CHECK( sample( 5.0 ).y == 72.f );
    CHECK( sample( 10.0 ).IsZero() );
    CHECK( sample( 8.0 ).y == 72.f );

    info.WindDirection = Vector3();
    REQUIRE( VenueScene::Collect( { scene }, root, markers, problem ) );
    CHECK( sample( 8.0 ).IsZero() );
    info.WindDirection = Vector3( std::numeric_limits<float>::infinity(), 0.f, 0.f );
    REQUIRE( VenueScene::Collect( { scene }, root, markers, problem ) );
    CHECK( sample( 8.0 ).IsZero() );
    info.WindDirection = Vector3::Up;
    info.WindSpeed = -5.f;
    REQUIRE( VenueScene::Collect( { scene }, root, markers, problem ) );
    CHECK( sample( 8.0 ).IsZero() );
    info.WindSpeed = 1000.f;
    info.WindGust = 2.f;
    REQUIRE( VenueScene::Collect( { scene }, root, markers, problem ) );
    CHECK( wind.Velocity.y == VenueInfo::kMaxWindSpeed );
    CHECK( wind.Gust == 1.f );
}


TEST_CASE( "Venue wind: gusts vary smoothly around the authored velocity and repeat on seek" )
{
    VenuePlan::WindSettings wind;
    wind.Velocity = Vector3( 0.f, 50.f, 0.f );
    wind.Gust = 0.2f;
    const Vector3 first = wind.Sample( 1.0 );
    CHECK( first.Length() != doctest::Approx( 50.f ) );
    CHECK( first.Cross( wind.Velocity ).Length() > 0.f );
    for( int i = 0; i < 120; ++i )
    {
        const double t = i * 0.1;
        const Vector3 v = wind.Sample( t );
        CHECK( v.Length() >= 40.f );
        CHECK( v.Length() <= 60.f );
        CHECK( v.y > 0.f );
        CHECK( ( v - wind.Sample( t + 0.001 ) ).Length() < 0.1f );
    }
    CHECK( ( first - wind.Sample( 1.0 ) ).IsZero() );
    wind.Gust = 0.f;
    CHECK( ( wind.Sample( 1.0 ) - wind.Velocity ).IsZero() );
}


TEST_CASE( "Venue scene: distance fog overrides the room and show only where authored" )
{
    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    Transform& root = venue->GetComponent<Transform>();
    EntityHandle scene = AddMarker( *world, root, "Road", Vector3( 0.f, 0.f, 0.f ) );
    VenueInfo& info = scene->AddComponent<VenueInfo>();
    info.Outdoor = true;
    info.Haze = 3.f;
    AddMarker( *world, scene->GetComponent<Transform>(), "Drummer", Vector3( 0.f, 1.f, 5.f ) )->AddComponent<VenueSpot>();
    VenueScene::Markers markers;
    std::string problem;
    REQUIRE( VenueScene::Collect( { scene }, root, markers, problem ) );
    PostProcess post;
    post.FogDensity = 0.012f;
    post.FogStartDistance = 2.f;
    post.FogMaxOpacity = 0.55f;
    StageLights::ApplyVenueFog( markers.Plan, post );
    CHECK( post.FogDensity == doctest::Approx( 0.012f ) );
    CHECK( post.FogStartDistance == 2.f );
    CHECK( post.FogMaxOpacity == doctest::Approx( 0.55f ) );

    info.FogStartDistance = 48.f;
    REQUIRE( VenueScene::Collect( { scene }, root, markers, problem ) );
    StageLights::ApplyVenueFog( markers.Plan, post );
    CHECK( post.FogStartDistance == 48.f );
    CHECK( post.FogMaxOpacity == doctest::Approx( 0.55f ) );
    CHECK( post.FogDensity == doctest::Approx( 0.0216f ) ); // Outdoor haze with Stage Lights off.

    // With the light show, the camera starts with near haze and the outdoor opacity cap.
    post.VolumetricFog = true;
    post.FogStartDistance = 1.f;
    info.FogMaxOpacity = 1.5f;
    REQUIRE( VenueScene::Collect( { scene }, root, markers, problem ) );
    StageLights::ApplyVenueFog( markers.Plan, post );
    CHECK( post.VolumetricFog );
    CHECK( post.FogStartDistance == 48.f );
    CHECK( post.FogMaxOpacity == 1.f );
    CHECK( post.FogDensity == doctest::Approx( 0.0216f ) );
}


TEST_CASE( "Venue plan: a camera spot's roll tips its up (DRU-70)" )
{
    const auto same = []( const Vector3& inA, const Vector3& inB ) { return ( inA - inB ).Length() < 1e-4f; };
    // Level: world up, square to where it looks.
    CHECK( same( VenuePlan::CameraSpot::RolledUp( Vector3( 0.f, 0.f, 1.f ), 0.f ), Vector3( 0.f, 1.f, 0.f ) ) );
    const Vector3 down = Vector3( 0.f, -0.6f, 0.8f );
    const Vector3 level = VenuePlan::CameraSpot::RolledUp( down, 0.f );
    CHECK( std::fabs( level.Dot( down ) ) < 1e-4f );
    CHECK( level.x == doctest::Approx( 0.f ).epsilon( 1e-5 ) );
    CHECK( level.y > 0.7f );
    // Looking along +z the camera's right is +x: rolled a quarter to its right, up is +x.
    CHECK( same( VenuePlan::CameraSpot::RolledUp( Vector3( 0.f, 0.f, 1.f ), 90.f ), Vector3( 1.f, 0.f, 0.f ) ) );
    CHECK( same( VenuePlan::CameraSpot::RolledUp( Vector3( 0.f, 0.f, 3.f ), -90.f ), Vector3( -1.f, 0.f, 0.f ) ) );
    // Any roll stays square to the look and turns up by that much from level.
    const Vector3 rolled = VenuePlan::CameraSpot::RolledUp( down, 30.f );
    CHECK( std::fabs( rolled.Dot( down ) ) < 1e-4f );
    CHECK( rolled.Length() == doctest::Approx( 1.f ) );
    CHECK( rolled.Dot( level ) == doctest::Approx( std::cos( 30.f * 3.14159265f / 180.f ) ) );
    // Straight up or down: no level to keep, so as the director's steep shots, the crowd's side
    // (-z) is the top looking up and upstage (+z) looking down.
    CHECK( same( VenuePlan::CameraSpot::RolledUp( Vector3( 0.f, 1.f, 0.f ), 0.f ), Vector3( 0.f, 0.f, -1.f ) ) );
    CHECK( same( VenuePlan::CameraSpot::RolledUp( Vector3( 0.f, -2.f, 0.f ), 0.f ), Vector3( 0.f, 0.f, 1.f ) ) );
}


TEST_CASE( "Venue plan: stage dressing turns by a spot's turn from the rooms (DRU-69)" )
{
    VenuePlan plan = VenuePlan::ForStyle( 0 );
    // The rooms themselves: nothing turns (the keyboard player's 155 is the rooms' own).
    for( int member = 0; member < 5; ++member )
    {
        CHECK( plan.TurnFromRoom( member ) == 0.f );
    }
    CHECK( VenuePlan::RoomYaw( VenueData::Keys ) == 155.f );
    CHECK( VenuePlan::RoomYaw( VenueData::Guitar ) == 180.f );
    // The same sense as TurnOffset: a guitarist turned to face +x (90) turns by -90.
    plan.Members[VenueData::Guitar].Yaw = 90.f;
    CHECK( plan.TurnFromRoom( VenueData::Guitar ) == doctest::Approx( -90.f ) );
    // A keyboard player squared up to the crowd turns 25 from the rooms' corner angle.
    plan.Members[VenueData::Keys].Yaw = 180.f;
    CHECK( plan.TurnFromRoom( VenueData::Keys ) == doctest::Approx( 25.f ) );
    // The short way round.
    plan.Members[VenueData::Bass].Yaw = 350.f;
    CHECK( plan.TurnFromRoom( VenueData::Bass ) == doctest::Approx( 170.f ) );
    plan.Members[VenueData::Bass].Yaw = 0.f;
    CHECK( plan.TurnFromRoom( VenueData::Bass ) == doctest::Approx( 180.f ) );
    plan.Members[VenueData::Bass].Yaw = 10.f;
    CHECK( plan.TurnFromRoom( VenueData::Bass ) == doctest::Approx( -170.f ) );
}


TEST_CASE( "Venue scene: no drummer or no VenueInfo is no venue" )
{
    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    Transform& venueRoot = venue->GetComponent<Transform>();
    EntityHandle scene = AddMarker( *world, venueRoot, "Scene", Vector3( 0.f, 0.f, 0.f ) );
    Transform& sceneRoot = scene->GetComponent<Transform>();
    AddMarker( *world, sceneRoot, "Singer", Vector3( 0.f, 0.f, 1.f ) )->AddComponent<VenueSpot>().Member = VenueSpot::Role::Vocals;

    VenueScene::Markers markers;
    std::string problem;
    CHECK_FALSE( VenueScene::Collect( { scene }, venueRoot, markers, problem ) );
    CHECK( problem.find( "VenueInfo" ) != std::string::npos );

    AddMarker( *world, sceneRoot, "Info", Vector3( 0.f, 0.f, 0.f ) )->AddComponent<VenueInfo>();
    problem.clear();
    CHECK_FALSE( VenueScene::Collect( { scene }, venueRoot, markers, problem ) );
    CHECK( problem.find( "Drummer" ) != std::string::npos );

    AddMarker( *world, sceneRoot, "Drummer", Vector3( 0.f, 0.5f, 5.f ) )->AddComponent<VenueSpot>();
    problem.clear();
    CHECK( VenueScene::Collect( { scene }, venueRoot, markers, problem ) );
    // Indoors, the club; no lyric screen, no lyric band.
    CHECK( markers.Plan.Style == 1 );
    CHECK_FALSE( markers.Plan.Lyrics.Present );
    CHECK( markers.Plan.Screens.empty() );
    CHECK( markers.Plan.Crowd.empty() );
    CHECK_FALSE( markers.Plan.BuildCrowd );
}


TEST_CASE( "Venue stream: one isolated slot, local story, cancellation and a failed replacement" )
{
    const std::string path = ".tmp/Tests/Venues/Stream.lvl";
    std::filesystem::create_directories( ".tmp/Tests/Venues" );
    std::ofstream( path ) << R"({
        "Version":2,
        "Entities":[
            { "GUID":"01", "Name":"Incoming", "Components":[
                { "Type":"Transform" }, { "Type":"VenueInfo", "Name":"Arrival" },
                { "Type":"Camera" }, { "Type":"ScriptComponent" } ] },
            { "GUID":"02", "Name":"Old kit", "Parent":"01", "Components":[
                { "Type":"Transform" }, { "Type":"VenueSpot", "Member":"Drummer" } ] },
            { "GUID":"03", "Name":"New kit", "Parent":"01", "Components":[
                { "Type":"Transform", "Position":[3,0,1] },
                { "Type":"VenueSpot", "Member":"Drummer", "Flag":"stream_test" } ] },
            { "GUID":"04", "Name":"Sleeping child", "Parent":"05", "Components":[ { "Type":"Transform" } ] },
            { "GUID":"05", "Name":"Old road", "Parent":"01", "Components":[
                { "Type":"Transform" }, { "Type":"VenueStory", "Flag":"stream_test", "WhenSet":false, "Cull":true } ] },
            { "GUID":"06", "Name":"Future light", "Parent":"01", "Components":[
                { "Type":"Transform" }, { "Type":"VenueStory", "Flag":"later", "Cull":true } ] },
            { "GUID":"07", "Name":"Hidden fall", "Parent":"01", "Components":[
                { "Type":"Transform" }, { "Type":"VenueStory", "Flag":"absent", "Cull":true } ] },
            { "GUID":"08", "Name":"Doorway", "Parent":"01", "Components":[
                { "Type":"Transform" }, { "Type":"VenueStory", "Flag":"finale/tape/doorway", "Cull":true } ] },
            { "GUID":"09", "Name":"Inside", "Parent":"08", "Components":[ { "Type":"Transform" } ] },
            { "GUID":"10", "Name":"Reverse", "Parent":"01", "Components":[
                { "Type":"Transform" }, { "Type":"VenueStory", "Flag":"stream_test", "Unless":"finale/tape/doorway", "WhenSet":false, "Cull":true } ] }
        ]
    })";

    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    venue->SetActive( false );
    Transform& root = venue->GetComponent<Transform>();
    VenueSceneStream stream;
    auto wait = [&]() {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds( 5 );
        while( !stream.Ready() && std::chrono::steady_clock::now() < deadline )
        {
            stream.Update( *world );
            world->Simulate();
            std::this_thread::yield();
        }
        REQUIRE( stream.Ready() );
    };
    stream.Request( path );
    stream.Request( path );
    wait();
    EntityHandle incoming = world->FindEntityByName( "Incoming" );
    REQUIRE( incoming );
    CHECK_FALSE( incoming->HasComponent<Camera>() );
    CHECK_FALSE( incoming->IsActiveInHierarchy() );
    CHECK( incoming->IsLoading() );
    CHECK( world->FindEntityByName( "Sleeping child" ) );
    stream.Clear();
    world->Simulate();
    CHECK_FALSE( incoming );
    CHECK( world->GetEntityCount() == 1 );

    VenueRegistry::StoryStage stage;
    stage.Set = "visit";
    stage.Flags.insert( "stream_test" );
    stage.Moments.push_back( { "time:3", { "later" } } );
    stream.Request( path + ".missing" );
    stream.Request( path, stage );
    wait();
    VenueScene scene;
    std::string problem;
    REQUIRE( scene.Load( *world, path, root, problem, &stream, &stage ) );
    CHECK( scene.EntityCount() == 7 );
    CHECK( world->FindEntityByName( "Doorway" ) );
    CHECK( world->FindEntityByName( "Inside" ) );
    CHECK( world->FindEntityByName( "Reverse" ) );
    CHECK( world->FindEntityByName( "Future light" ) );
    CHECK_FALSE( world->FindEntityByName( "Sleeping child" ) );
    CHECK_FALSE( world->FindEntityByName( "Old road" ) );
    CHECK_FALSE( world->FindEntityByName( "Hidden fall" ) );
    CHECK_FALSE( stream.Ready() );
    CHECK_FALSE( stream.Requested( path ) );
    world->Simulate();
    EntityHandle kit = scene.GetMarkers().SpotMarkers[VenueData::Drums];
    REQUIRE( kit );
    CHECK( kit->GetName() == "New kit" );
    CHECK_FALSE( kit->IsActiveInHierarchy() );
    CHECK_FALSE( VenueRegistry::Story().Has( "stream_test" ) );
    venue->SetActive( true );
    world->Simulate();
    CHECK( kit->IsActiveInHierarchy() );

    stream.Request( path + ".missing" );
    wait();
    VenueScene failed;
    CHECK_FALSE( failed.Load( *world, path + ".missing", root, problem, &stream ) );
    CHECK_FALSE( problem.empty() );
    CHECK( kit->IsActiveInHierarchy() );
    scene.Clear();
    world->Simulate();
    CHECK_FALSE( kit );
    CHECK( world->GetEntityCount() == 1 );
}


TEST_CASE( "Venue scene: a front-end visit keeps its cameras, drummer and settled set dressing without running menus" )
{
    json scene = json::parse( R"({"Entities":[{"Components":[
        {"Type":"Transform"},{"Type":"HideoutView"},{"Type":"AudioSource"},{"Type":"UISurface"},
        {"Type":"Camera"},{"Type":"UIDocument"},{"Type":"DLCMenuController"},{"Type":"SlotMachineController"}
    ]}]})" );
    VenueScene::Strip( scene, true );
    REQUIRE( scene["Entities"][0]["Components"].size() == 2 );
    CHECK( scene["Entities"][0]["Components"][1]["Type"] == "HideoutView" );

    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    Transform& root = venue->GetComponent<Transform>();
    EntityHandle home = AddMarker( *world, root, "Home", Vector3( 0.f ) );
    Transform& frame = home->GetComponent<Transform>();
    AddMarker( *world, frame, "Overview", Vector3( 0.f, 1.6f, -1.3f ) )->AddComponent<HideoutView>().FieldOfView = 59.f;
    AddMarker( *world, frame, "Band", Vector3( 0.f, 1.6f, -1.f ) )->AddComponent<HideoutZone>().Zone = "band";
    AddMarker( *world, frame, "Kit", Vector3( 1.f, 0.2f, 5.f ) )->AddComponent<HideoutDrummer>().Yaw = 135.f;
    auto boxes = AddMarker( *world, frame, "Boxes", Vector3( 0.f ) );
    boxes->AddComponent<HideoutWhen>().Show = HideoutWhen::When::MovingIn;
    auto lamp = AddMarker( *world, frame, "Lamp", Vector3( 0.f ) );
    lamp->AddComponent<HideoutWhen>().Show = HideoutWhen::When::Night;

    VenueScene::Markers markers;
    std::string problem;
    CHECK_FALSE( VenueScene::Collect( { home }, root, markers, problem ) );
    REQUIRE( VenueScene::Collect( { home }, root, markers, problem, nullptr, true ) );
    CHECK_FALSE( boxes->IsActiveSelf() );
    CHECK( lamp->IsActiveSelf() );
    CHECK_FALSE( markers.Plan.BuildStage );
    CHECK_FALSE( markers.Plan.BuildCrowd );
    CHECK( markers.Spots == 1 );
    CHECK( markers.Plan.Members[VenueData::Drums].Feet.x == doctest::Approx( 1.f ) );
    CHECK( markers.Plan.Members[VenueData::Drums].Yaw == doctest::Approx( 135.f ) );
    REQUIRE( markers.Plan.Cameras.size() == 2 );
    CHECK( markers.Plan.Cameras.front().Tag == "hideout/overview" );
    CHECK( markers.Plan.Cameras.front().FieldOfView == 59.f );
    CHECK( markers.Plan.Cameras.back().Tag == "hideout/band" );
}


TEST_CASE( "Venue scene: arena signs choose the saved band or the house lettering" )
{
    for( const std::string& name : { std::string(), std::string( "Ghost Notes" ) } )
    {
        auto world = MakeVenueWorld();
        EntityHandle venue = MakeVenueRoot( *world );
        Transform& root = venue->GetComponent<Transform>();
        auto room = AddMarker( *world, root, "Gardens", Vector3( 0.f ) );
        room->AddComponent<VenueInfo>();
        Transform& frame = room->GetComponent<Transform>();
        AddMarker( *world, frame, "Kit", Vector3( 0.f ) )->AddComponent<VenueSpot>();
        auto house = AddMarker( *world, frame, "House", Vector3( 0.f ) );
        house->AddComponent<HideoutBandName>().Show = HideoutBandName::When::Unnamed;
        auto banner = AddMarker( *world, frame, "Banner", Vector3( 0.f ) );
        banner->AddComponent<HideoutBandName>().Show = HideoutBandName::When::Named;
        banner->AddComponent<TextRenderer>();

        VenueScene::Markers markers;
        std::string problem;
        auto& profile = PlayerProfile::GetInstance();
        const std::string saved = profile.BandName;
        profile.BandName = name;
        const bool collected = VenueScene::Collect( { room }, root, markers, problem );
        profile.BandName = saved;
        REQUIRE( collected );
        CHECK( house->IsActiveSelf() == name.empty() );
        CHECK( banner->IsActiveSelf() == !name.empty() );
        if( !name.empty() ) CHECK( banner->GetComponent<TextRenderer>().Text == name );
    }
}


TEST_CASE( "Venue scene: the first basement memory predates the band" )
{
    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    Transform& root = venue->GetComponent<Transform>();
    auto home = AddMarker( *world, root, "Basement", Vector3( 0.f ) );
    Transform& frame = home->GetComponent<Transform>();
    AddMarker( *world, frame, "Overview", Vector3( 0.f ) )->AddComponent<HideoutView>();
    AddMarker( *world, frame, "Kit", Vector3( 0.f ) )->AddComponent<HideoutDrummer>();
    auto seat = AddMarker( *world, frame, "Sofa", Vector3( 1.f, 0.f, 0.f ) );
    seat->AddComponent<HideoutMember>().Seat = "bass";
    auto sheet = AddMarker( *world, frame, "TBD", Vector3( 0.f ) );
    sheet->AddComponent<HideoutBandName>().Show = HideoutBandName::When::Unnamed;
    auto sign = AddMarker( *world, frame, "Band", Vector3( 0.f ) );
    sign->AddComponent<HideoutBandName>().Show = HideoutBandName::When::Named;

    VenueRegistry::StoryStage stage;
    stage.Set = "Hideout/basement";
    VenueScene::Markers markers;
    std::string problem;
    REQUIRE( VenueScene::Collect( { home }, root, markers, problem, &stage, true ) );
    CHECK( markers.Spots == 1 );
    CHECK( markers.Plan.HasMember( VenueData::Drums ) );
    CHECK_FALSE( seat->TryGetComponent<VenueFigure>() );
    CHECK( sheet->IsActiveSelf() );
    CHECK_FALSE( sign->IsActiveSelf() );
}


TEST_CASE( "Venue scene: a scene loses its code, cameras and cores before it's instanced" )
{
    json scene = json::parse( R"({
        "Version": 2,
        "Cores": [ { "Type": "PhysicsCore" }, { "Type": "ScriptCore" } ],
        "Entities": [
            { "GUID": "1000000000000001", "Name": "Root", "Components": [ { "Type": "Transform" } ] },
            { "GUID": "1000000000000002", "Name": "Info", "Parent": "1000000000000001", "Components": [
                { "Type": "Transform" }, { "Type": "VenueInfo", "Name": "Basement" }, { "Type": "ScriptComponent" } ] },
            { "GUID": "1000000000000003", "Name": "Drummer", "Parent": "1000000000000001", "Components": [
                { "Type": "Transform", "Position": [ 1, 0.5, 4 ] }, { "Type": "VenueSpot", "Member": "Drummer" } ] },
            { "GUID": "1000000000000004", "Name": "Main Camera", "Parent": "1000000000000001", "Components": [
                { "Type": "Transform" }, { "Type": "Camera" }, { "Type": "PostProcess" }, { "Type": "AudioListener" } ] },
            { "GUID": "1000000000000005", "Name": "Menu", "Components": [ { "Type": "UIDocument" } ] }
        ]
    })" );
    const VenueScene::Stripped stripped = VenueScene::Strip( scene );
    CHECK( stripped.Cores == 2 );
    CHECK( stripped.Scripts == 1 );
    CHECK( stripped.Cameras == 1 );
    CHECK( stripped.Listeners == 1 );
    CHECK( stripped.Documents == 1 );
    CHECK_FALSE( scene.contains( "Cores" ) );
    for( const json& entity : scene["Entities"] )
    {
        for( const json& component : entity["Components"] )
        {
            const std::string type = component["Type"].get<std::string>();
            CHECK( type != "ScriptComponent" );
            CHECK( type != "Camera" );
            CHECK( type != "PostProcess" );
            CHECK( type != "AudioListener" );
            CHECK( type != "UIDocument" );
        }
    }

    // Instanced as the show does it: fresh GUIDs, no cores, under the venue root.
    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    Transform& venueRoot = venue->GetComponent<Transform>();
    SceneSerializer::LoadOptions options;
    options.RemapGUIDs = true;
    options.LoadCores = false;
    options.Parent = &venueRoot;
    std::vector<EntityHandle> roots = SceneSerializer::Deserialize( *world, scene, options );
    REQUIRE( roots.size() == 2 );
    CHECK( roots[0]->GetComponent<Transform>().GetParentTransform() == &venueRoot );
    VenueScene::Markers markers;
    std::string problem;
    REQUIRE( VenueScene::Collect( roots, venueRoot, markers, problem ) );
    CHECK( markers.Plan.Name == "Basement" );
    CHECK( markers.Plan.Members[VenueData::Drums].Feet.x == doctest::Approx( 1.f ) );
    CHECK( markers.Plan.Members[VenueData::Drums].Feet.z == doctest::Approx( 4.f ) );
    int cameras = 0;
    world->ForEachEntity( [&cameras]( Entity& inEntity ) { if( inEntity.HasComponent<Camera>() ) ++cameras; } );
    CHECK( cameras == 0 );
}


TEST_CASE( "Venue scene: a spot with a story flag is the member's only in a song that has the flag" )
{
    auto world = MakeVenueWorld();
    EntityHandle venue = MakeVenueRoot( *world );
    Transform& venueRoot = venue->GetComponent<Transform>();
    EntityHandle scene = AddMarker( *world, venueRoot, "Scene", Vector3( 0.f, 0.f, 0.f ) );
    Transform& sceneRoot = scene->GetComponent<Transform>();
    AddMarker( *world, sceneRoot, "Info", Vector3( 0.f, 0.f, 0.f ) )->AddComponent<VenueInfo>();
    AddMarker( *world, sceneRoot, "Drummer", Vector3( 0.f, 0.5f, 5.f ) )->AddComponent<VenueSpot>();
    // The desk's spot comes first in the scene, the plain one after it.
    VenueSpot& desk = AddMarker( *world, sceneRoot, "Singer at the desk", Vector3( -6.f, 1.f, 3.f ), Vector3( 0.f, 40.f, 0.f ) )->AddComponent<VenueSpot>();
    desk.Member = VenueSpot::Role::Vocals;
    desk.Flag = "at_the_desk";
    desk.Station = true;
    desk.Gear = false;
    AddMarker( *world, sceneRoot, "Singer", Vector3( 0.f, 1.f, 2.f ) )->AddComponent<VenueSpot>().Member = VenueSpot::Role::Vocals;
    VenueHold& dial = AddMarker( *world, sceneRoot, "Dial", Vector3( -6.f, 2.f, 2.6f ) )->AddComponent<VenueHold>();
    dial.Hand = VenueHold::Side::Left;

    const VenueRegistry::StoryStage before = VenueRegistry::Story();
    VenueScene::Markers markers;
    std::string problem;

    // No story, or a song without the flag: the plain spot.
    VenueRegistry::Story() = VenueRegistry::StoryStage();
    REQUIRE( VenueScene::Collect( { scene }, venueRoot, markers, problem ) );
    CHECK( markers.Plan.SpotOf( VenueData::Vocals ).Feet.x == doctest::Approx( 0.f ) );
    CHECK_FALSE( markers.Plan.SpotOf( VenueData::Vocals ).Station );
    CHECK( markers.Plan.SpotOf( VenueData::Vocals ).Gear );
    CHECK( markers.Spots == 2 );
    CHECK( markers.Holds.size() == 1 );

    // A song with the flag in one of its moments: the desk, whichever came first.
    VenueRegistry::StoryStage stage;
    stage.Set = "a-set";
    stage.Moments.push_back( { "start", { "at_the_desk" }, "", 4.0 } );
    CHECK( stage.Has( "at_the_desk" ) );
    CHECK_FALSE( stage.Has( "somewhere_else" ) );
    VenueRegistry::Story() = stage;
    REQUIRE( VenueScene::Collect( { scene }, venueRoot, markers, problem ) );
    CHECK( markers.Plan.SpotOf( VenueData::Vocals ).Feet.x == doctest::Approx( -6.f ) );
    CHECK( markers.Plan.SpotOf( VenueData::Vocals ).Station );
    CHECK_FALSE( markers.Plan.SpotOf( VenueData::Vocals ).Gear );
    CHECK( markers.Spots == 2 );
    // The marker that carries them is the desk's too.
    REQUIRE( markers.SpotMarkers[VenueData::Vocals] );
    CHECK( markers.SpotMarkers[VenueData::Vocals]->GetName() == "Singer at the desk" );

    VenueRegistry::Story() = before;
}


TEST_CASE( "Band: spoken lines are mouthed a syllable at a time" )
{
    // "Hey, Bob" and a carried syllable, then a last one with nothing after it.
    const std::vector<TimedCueData> lyrics = { { 19.76f, "Hey,#" }, { 20.0f, "Bob#" }, { 20.1f, "+" }, { 20.21f, "I'm#" }, { 24.f, "there#" } };
    const std::vector<VenueData::SpanData> notes = Band::NotesFromLyrics( lyrics );
    REQUIRE( notes.size() == 4 );
    CHECK( notes[0].m_start == doctest::Approx( 19.76f ) );
    // Shut before the next syllable starts.
    CHECK( notes[0].m_end < 20.0f );
    CHECK( notes[0].m_end > 19.76f );
    // The carried "+" says nothing new, but still ends the one before it.
    CHECK( notes[1].m_end < 20.11f );
    CHECK( notes[2].m_start == doctest::Approx( 20.21f ) );
    // The last is as long as a syllable is.
    CHECK( notes[3].m_end - notes[3].m_start == doctest::Approx( 0.32f ) );
    CHECK( Band::NotesFromLyrics( {} ).empty() );
}


TEST_CASE( "Venue cameras: authored wide spots keep rapid chart cuts and big moments on the rig" )
{
    auto world = MakeVenueWorld();
    VenuePlan plan;
    VenuePlan::CameraSpot spot;
    spot.Tag = "own/cab";
    spot.Eye = Vector3( -2.f, 3.f, -6.f );
    plan.Cameras.push_back( spot );
    spot.Tag = "own/trailer";
    spot.Eye = Vector3( 4.f, 2.f, -7.f );
    plan.Cameras.push_back( spot );
    VenueData venue;
    venue.m_cameras = { { 0.f, "directed_all" }, { 0.5f, "directed_guitar_cls" }, { 2.f, "directed_all_lt" } };
    Director director;
    director.Build( *world, plan, venue, {}, 120.f, 4.f, false, nullptr );
    REQUIRE( director.CutCount() == 2 );
    director.OnBigMoment( 0.0, 3.f );
    for( size_t i = 0; i < plan.Cameras.size(); ++i )
    {
        director.Update( i * 2.0, 1.f / 30.f );
        const Vector3 eye = director.MainCamera()->GetComponent<Transform>().GetPosition() - VenueLayout::kVenueOrigin;
        CHECK( ( eye - plan.Cameras[i].Eye ).Length() < 0.01f );
    }

    // An ordinary venue still follows the original chart, even on the same director.
    plan.Cameras.clear();
    director.Build( *world, plan, venue, {}, 120.f, 4.f, false, nullptr );
    CHECK( director.CutCount() == 3 );
}


TEST_CASE( "Venue cameras: credits stay on the live marker until the edit ends or the marker disappears" )
{
    auto world = MakeVenueWorld();
    VenuePlan plan;
    VenuePlan::CameraSpot spot;
    spot.Shot = VenuePlan::CameraSpot::Kind::Custom;
    spot.Tag = "story/daybreak/10";
    spot.Eye = Vector3( 2.f, 3.f, -7.f );
    plan.Cameras.push_back( spot );
    spot.Tag = "arrival/01";
    spot.Eye = Vector3( -2.f, 1.f, -4.f );
    EntityHandle incoming = world->CreateEntity( "Incoming room" );
    incoming->AddComponent<Transform>();
    incoming->SetActive( false );
    spot.Marker = world->CreateEntity( "Arrival" );
    spot.Marker->AddComponent<Transform>().SetParent( incoming->GetComponent<Transform>() );
    world->Simulate();
    plan.Cameras.push_back( spot );
    VenueData venue;
    venue.m_cameras = { { 0.f, "directed_all" }, { 1.f, "directed_guitar_cls" } };
    venue.m_postFx = { { 0.f, Director::kConcertLook } };
    Director director;
    director.Build( *world, plan, venue, {}, 120.f, 12.f, false, nullptr );
    director.SetStoryShots( { { "daybreak", 0. } } );
    director.OnBigMoment( 0., 3.f );
    director.Kick( 1.f );
    director.SetHighwayShown( 1.f );
    Camera& camera = director.MainCamera()->GetComponent<Camera>();
    camera.OutputSize = Vector2( 1920.f, 1080.f );
    Transform& view = director.MainCamera()->GetComponent<Transform>();
    CHECK( director.FrameRateAt( 0. ) == 12.f );
    director.SetFinaleShot( Director::kFinaleRoom, 0.f, true, "arrival/01" );
    CHECK( director.FrameRateAt( 0. ) == 0.f );
    // The new shot must work on the hand-off frame before the world applies activation.
    REQUIRE_FALSE( spot.Shown() );
    incoming->SetActive( true );
    director.Update( 0., 0.f );
    CHECK( director.CurrentLook() == "finale" );
    CHECK( director.CurrentShot() == "finale/spot/arrival/01" );
    CHECK( ( view.GetPosition() - VenueLayout::kVenueOrigin - spot.Eye ).Length() < 0.001f );
    // The subject sits above its right-hand caption, even in a wide viewport.
    const float half = std::tan( camera.GetFOV() * 0.008726646f ) * camera.GetAspectRatio();
    const float x = 0.5f + 0.5f * view.Right().Dot( spot.Forward ) / ( view.Front().Dot( spot.Forward ) * half );
    CHECK( x == doctest::Approx( 0.8f ).epsilon( 0.001f ) );
    director.SetFinaleShot( Director::kFinaleRoom, 1.f, true, "arrival/01" );
    director.Update( 2., 0.f );
    CHECK( camera.GetFOV() == doctest::Approx( spot.FieldOfView ) );
    world->Simulate();
    incoming->SetActive( false );
    director.Update( 3., 0.f );
    CHECK( director.CurrentShot() == "story/daybreak/10" );
    director.SetFinaleShot( VenueData::Keys, 0.f );
    director.Update( 4., 0.f );
    CHECK( director.CurrentShot() == "story/daybreak/10" );
    // Seat + Land takes the authored move (including its end hold), even when
    // the live player's spot would point at an off-screen stand-in.
    director.SetFinaleShot( VenueData::Vocals, 0.99f, false, "story/daybreak" );
    director.Update( 11., 0.f );
    CHECK( director.CurrentShot() == "story/daybreak/10" );
    director.Build( *world, plan, venue, {}, 120.f, 12.f, false, nullptr );
    CHECK( director.FrameRateAt( 0. ) == 12.f );
}


TEST_CASE( "Venue cameras: the finale leaves the TV before the song and follows the edit on a seek" )
{
    auto world = MakeVenueWorld();
    VenuePlan plan;
    VenuePlan::CameraSpot spot;
    spot.Shot = VenuePlan::CameraSpot::Kind::Custom;
    spot.Eye = Vector3( 2.f, 0.6f, 3.5f );
    spot.Tag = "story/campaign_finale/3.62/calm";
    plan.Cameras.push_back( spot );
    spot.Eye = Vector3( 1.4f, 0.8f, 2.8f );
    spot.Tag = "story/campaign_finale/w1";
    plan.Cameras.push_back( spot );
    spot.Eye = Vector3( 1.f, 1.3f, 2.f );
    spot.Tag = "story/campaign_finale/end";
    plan.Cameras.push_back( spot );
    Director director;
    director.Build( *world, plan, {}, {}, 120.f, 30.f, false, nullptr );
    director.SetStoryShots( { { "campaign_finale", 0. } } );
    const auto check = [&]( double seconds, float progress, size_t marker ) {
        director.SetFinaleShot( Director::kFinaleRoom, progress, false, "story/campaign_finale" );
        director.Update( seconds, 0.f );
        CHECK( director.CurrentShot() == plan.Cameras.front().Tag );
        const auto eye = director.MainCamera()->GetComponent<Transform>().GetPosition() - VenueLayout::kVenueOrigin;
        CHECK( ( eye - plan.Cameras[marker].Eye ).Length() < 0.001f );
    };
    // A longer recording doubles the time to the cut. The lead-in still lasts eight seconds.
    check( -8., 0.f, 0 );
    check( -4., 0.5f, 1 );
    check( 0., 1.f, 2 );
    check( 7.24, 1.f, 2 );
    check( -8., 0.f, 0 );
}


TEST_CASE( "Venue cameras: the credits portrait keeps each face in the upper third and turns with their spot" )
{
    VenuePlan plan = VenuePlan::ForStyle( 0 );
    for( int member = 0; member < VenueData::MemberCount; ++member )
    {
        const Vector3 head = plan.SpotOf( member ).Feet + Vector3( 0.f, 1.6f, 0.f );
        const Vector3 chest = head - Vector3( 0.f, 0.3f, 0.f );
        plan.Members[member].Yaw = 225.f;
        const Vector3 front = plan.TurnOffset( member, Vector3( 0.f, 0.f, -1.f ) );
        const Vector3 side = plan.TurnOffset( member, Vector3( 1.f, 0.f, 0.f ) );
        for( bool right : { false, true } )
        {
            float previous = 100.f;
            for( float progress : { 0.f, 0.5f, 1.f } )
            {
                const auto frame = FinaleCamera::Portrait( plan, member, head, chest, right, progress );
                const Vector3 arm = frame.Eye - frame.Target;
                CHECK( arm.Dot( front ) > 1.f );
                if( member == VenueData::Vocals )
                {
                    CHECK( arm.Dot( front ) < 1.15f );
                    CHECK( frame.Eye.y > head.y );
                }
                CHECK( ( arm.Dot( side ) > 0.f ) == right );
                CHECK( arm.Length() < previous );
                previous = arm.Length();
                const float height = Director::FramedHeight( frame.Eye, frame.Target, frame.Fov, 16.f / 9.f, head );
                REQUIRE( height > 0.f );
                CHECK( ( head.y - frame.Target.y ) / height > 0.12f );
                CHECK( ( head.y - frame.Target.y ) / height < 0.23f );
            }
        }
    }
}


TEST_CASE( "Venue cameras: the credits pullback reaches the room's own wide shot and seeks back exactly" )
{
    auto world = MakeVenueWorld();
    VenuePlan plan = VenuePlan::ForStyle( 0 );
    VenuePlan::CameraSpot last;
    last.Tag = "wide";
    last.Eye = Vector3( 0.f, 5.f, -20.f );
    last.Forward = Vector3( 0.f, 0.2f, 1.f ).Normalized();
    plan.Cameras.push_back( last );
    Director director;
    director.Build( *world, plan, {}, {}, 120.f, 12.f, false, nullptr );
    Transform& view = director.MainCamera()->GetComponent<Transform>();
    Camera& camera = director.MainCamera()->GetComponent<Camera>();
    camera.OutputSize = Vector2( 1920.f, 1080.f );
    const auto at = [&]( float u ) {
        director.SetFinaleShot( Director::kFinaleWide, u );
        director.Update( u * 12., 0.f );
        return view.GetPosition() - VenueLayout::kVenueOrigin;
    };
    const Vector3 first = at( 0.f );
    CHECK( first.z > last.Eye.z );
    CHECK( ( at( 1.f ) - last.Eye ).Length() < 0.001f );
    CHECK( view.Front().Dot( last.Forward ) > 0.999f );
    CHECK( camera.GetFOV() == doctest::Approx( last.FieldOfView ) );
    CHECK( ( at( 0.f ) - first ).Length() < 0.001f );
}
