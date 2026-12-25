#include <doctest/doctest.h>
#include <cmath>
#include "Components/Transform.h"
#include "Components/Venue/VenueMarkers.h"
#include "CoreGame/TrackList.h"
#include "Venue/StageFx.h"
#include "Venue/VenueDisplay.h"
#include "Venue/VenueKit.h"
#include "Venue/VenueScene.h"
#include "ECS/ComponentDetail.h"
#include "Engine/World.h"
#include "World/SceneSerializer.h"

// DRU-67 (VenueFx: authored effects) and DRU-66 (scene crowds: posed rows, the surfer's edge,
// --crowd-size).

namespace
{
    std::shared_ptr<World> MakeFxWorld()
    {
        auto world = std::make_shared<World>();
        world->IsLoading = false;
        return world;
    }


    EntityHandle AddAt( World& inWorld, Transform& inParent, const char* inName, const Vector3& inPosition, const Vector3& inEuler = Vector3( 0.f, 0.f, 0.f ), const Vector3& inScale = Vector3( 1.f, 1.f, 1.f ) )
    {
        EntityHandle entity = inWorld.CreateEntity( inName );
        Transform& transform = entity->AddComponent<Transform>();
        transform.SetParent( inParent );
        transform.SetPosition( inPosition );
        transform.SetRotation( inEuler );
        transform.SetScale( inScale );
        return entity;
    }


    // A minimal venue (info and drummer) under a root out where the show puts it.
    struct MiniVenue
    {
        std::shared_ptr<World> Owner = MakeFxWorld();
        EntityHandle Root;
        EntityHandle Scene;

        MiniVenue()
        {
            Root = Owner->CreateEntity( "Venue" );
            Root->AddComponent<Transform>().SetPosition( Vector3( -500.f, 0.f, 0.f ) );
            Scene = AddAt( *Owner, Root->GetComponent<Transform>(), "Scene", Vector3( 0.f, 0.f, 0.f ) );
            AddAt( *Owner, SceneRoot(), "Info", Vector3( 0.f, 0.f, 0.f ) )->AddComponent<VenueInfo>().Name = "Mini";
            AddAt( *Owner, SceneRoot(), "Drummer", Vector3( 0.f, 1.f, 6.f ) )->AddComponent<VenueSpot>();
        }

        Transform& SceneRoot() { return Scene->GetComponent<Transform>(); }
    };
}


TEST_CASE( "Venue stream: retiring a parked crowd never tears down unprocessed siblings" )
{
    auto world = MakeFxWorld();
    VenueKit kit;
    kit.Begin( *world );
    const auto floor = kit.Group( "Floor", nullptr );
    const auto row = kit.Group( "Row", &floor->GetComponent<Transform>() );
    const auto first = kit.Group( "First", &row->GetComponent<Transform>() );
    const auto last = kit.Group( "Last", &row->GetComponent<Transform>() );
    world->Simulate();
    CHECK_FALSE( kit.RetireBatch( 0 ) );
    CHECK_FALSE( kit.RetireBatch( 1 ) );
    world->Simulate();
    REQUIRE( first );
    CHECK( first->IsActiveInHierarchy() );
    CHECK_FALSE( last );
    CHECK_FALSE( kit.RetireBatch( 2 ) );
    world->Simulate();
    CHECK_FALSE( first );
    CHECK_FALSE( row );
    REQUIRE( floor );
    CHECK( kit.RetireBatch( 2 ) );
    world->Simulate();
    CHECK_FALSE( floor );
    CHECK( kit.RetireBatch( 1 ) );
}


TEST_CASE( "Venue visibility: montage cues and seeks switch whole groups at full size" )
{
    using VenueDisplay::StepVisibility;
    // The kitchen door has a 1.5 s grow in the original show. A cut trades the
    // closed door for the propped one in the same frame, even at a paused seek.
    for( const float dt : { 0.f, 1.f / 60.f, 0.1f } )
    {
        CHECK( StepVisibility( 0.f, true, dt, 1.5f, true ) == 1.f );
        CHECK( StepVisibility( 1.f, false, dt, 1.5f, true ) == 0.f );
    }
    CHECK( StepVisibility( -1.f, true, 0.f, 1.5f, false ) == 1.f );
    CHECK( StepVisibility( 0.f, true, 0.15f, 1.5f, false ) == doctest::Approx( 0.1f ) );
    CHECK( StepVisibility( 1.f, false, 0.15f, 1.5f, false ) == doctest::Approx( 0.9f ) );
}


TEST_CASE( "Venue runtime props keep their own visibility under a hidden parent" )
{
    MiniVenue venue;
    const EntityHandle prop = AddAt( *venue.Owner, venue.SceneRoot(), "Percussion", Vector3( 0.f ) );
    const EntityHandle piece = AddAt( *venue.Owner, prop->GetComponent<Transform>(), "Jingle", Vector3( 0.f ) );
    VenueDisplay::SetShown( prop, false );
    venue.Owner->Simulate();
    CHECK_FALSE( prop->IsActiveSelf() );
    CHECK( piece->IsActiveSelf() );
    CHECK_FALSE( piece->IsActiveInHierarchy() );

    venue.Scene->SetActive( false );
    VenueDisplay::SetShown( prop, true );
    venue.Owner->Simulate();
    CHECK( prop->IsActiveSelf() );
    CHECK_FALSE( piece->IsActiveInHierarchy() );
    venue.Scene->SetActive( true );
    venue.Owner->Simulate();
    CHECK( piece->IsActiveInHierarchy() );

    venue.Scene->SetActive( false );
    venue.Owner->Simulate();
    VenueDisplay::SetShown( prop, false );
    venue.Scene->SetActive( true );
    venue.Owner->Simulate();
    CHECK_FALSE( piece->IsActiveInHierarchy() );
}


TEST_CASE( "Venue runtime props leave the draw hierarchy after flight and return on seek" )
{
    MiniVenue venue;
    const EntityHandle prop = AddAt( *venue.Owner, venue.SceneRoot(), "Wedge", Vector3( 0.f ) );
    Transform& transform = prop->GetComponent<Transform>();
    const Vector3 base( 0.3f, 0.17f, 0.225f );
    VenueDisplay::SetSize( transform, 0.5f, base );
    venue.Owner->Simulate();
    CHECK( prop->IsActiveInHierarchy() );
    CHECK( transform.GetScale().InternalVector == base.InternalVector * 0.5f );
    VenueDisplay::SetSize( transform, 0.f, base );
    venue.Owner->Simulate();
    CHECK_FALSE( prop->IsActiveInHierarchy() );
    CHECK( transform.GetScale().InternalVector == base.InternalVector * 0.5f );
    VenueDisplay::SetSize( transform, 1.f, base );
    venue.Owner->Simulate();
    CHECK( prop->IsActiveInHierarchy() );
    CHECK( transform.GetScale().InternalVector == base.InternalVector );
}


TEST_CASE( "Venue FX marker: registered, defaults change nothing, fields survive a round trip (DRU-67)" )
{
    auto it = FindComponentInfo( "VenueFx" );
    REQUIRE( it != GetComponentRegistry().end() );
    CHECK( it->second.CreateFunc != nullptr );
#if USING( ME_EDITOR )
    CHECK( it->second.Folder == "Venue" );
#endif
    const VenueFx defaults;
    CHECK( defaults.Kind == VenueFx::Effect::Flame );
    CHECK( defaults.Cue == VenueFx::When::Show );
    CHECK( defaults.Size == 1.f );
    CHECK( defaults.Housing );
    CHECK( defaults.Glow );
    CHECK( defaults.ColorA.x == 0.f );
    CHECK( defaults.Spread == doctest::Approx( 6.f ) );

    auto source = MakeFxWorld();
    EntityHandle root = source->CreateEntity( "Cannon" );
    root->AddComponent<Transform>();
    VenueFx& fx = root->AddComponent<VenueFx>();
    fx.Kind = VenueFx::Effect::Confetti;
    fx.Cue = VenueFx::When::Lift;
    fx.Size = 1.5f;
    fx.Housing = false;
    fx.Glow = false;
    fx.ColorA = Vector3( 1.f, 0.f, 0.5f );
    fx.ColorB = Vector3( 0.f, 1.f, 0.25f );
    fx.Spread = 12.f;
    const json saved = SceneSerializer::SerializeEntities( *source, { root.Get() } );
    auto loaded = MakeFxWorld();
    SceneSerializer::LoadOptions options;
    std::vector<EntityHandle> roots = SceneSerializer::Deserialize( *loaded, saved, options );
    REQUIRE( roots.size() == 1 );
    const VenueFx& back = roots[0]->GetComponent<VenueFx>();
    CHECK( back.Kind == VenueFx::Effect::Confetti );
    CHECK( back.Cue == VenueFx::When::Lift );
    CHECK( back.Size == doctest::Approx( 1.5f ) );
    CHECK_FALSE( back.Housing );
    CHECK_FALSE( back.Glow );
    CHECK( back.ColorA.z == doctest::Approx( 0.5f ) );
    CHECK( back.ColorB.y == doctest::Approx( 1.f ) );
    CHECK( back.Spread == doctest::Approx( 12.f ) );
}


TEST_CASE( "Venue FX: each cue answers the show's moments as the stock effects do (DRU-67)" )
{
    using E = VenueFx::Effect;
    using W = VenueFx::When;
    using M = StageFx::Moment;
    // The stock show (cue Show): what BigMoment set off before the marker existed.
    CHECK( StageFx::Response( E::Flame, W::Show, M::Peak ) == 1.f );
    CHECK( StageFx::Response( E::Flame, W::Show, M::Lift ) == 0.f );
    CHECK( StageFx::Response( E::Flame, W::Show, M::Pyro ) == 1.f );
    CHECK( StageFx::Response( E::CO2, W::Show, M::Peak ) == doctest::Approx( 1.3f ) );
    CHECK( StageFx::Response( E::CO2, W::Show, M::Lift ) == doctest::Approx( 0.8f ) );
    CHECK( StageFx::Response( E::CO2, W::Show, M::Pyro ) == 0.f );
    CHECK( StageFx::Response( E::Sparks, W::Show, M::Peak ) == doctest::Approx( 3.5f ) );
    CHECK( StageFx::Response( E::Sparks, W::Show, M::Lift ) == 0.f );
    CHECK( StageFx::Response( E::Confetti, W::Show, M::Peak ) == 1.f );
    CHECK( StageFx::Response( E::Confetti, W::Show, M::Lift ) == 0.f );
    CHECK( StageFx::Response( E::Fireworks, W::Show, M::Peak ) == 1.f );
    CHECK( StageFx::Response( E::Fireworks, W::Show, M::Lift ) == doctest::Approx( 0.5f ) );
    // The festival's six shells: four on a peak, two on a lift.
    CHECK( StageFx::Shells( 1.f, 6 ) == 4 );
    CHECK( StageFx::Shells( 0.5f, 6 ) == 2 );
    CHECK( StageFx::Shells( 0.f, 6 ) == 0 );
    CHECK( StageFx::Shells( 1.f, 3 ) == 2 );
    CHECK( StageFx::Shells( 0.5f, 3 ) == 1 );
    CHECK( StageFx::Shells( 4.f, 3 ) == 3 );

    for( E kind : { E::Flame, E::CO2, E::Sparks, E::Confetti, E::Fireworks } )
    {
        CAPTURE( static_cast<int>( kind ) );
        // Peak: only peaks, as much as the stock show's peak.
        CHECK( StageFx::Response( kind, W::Peak, M::Peak ) == StageFx::Response( kind, W::Show, M::Peak ) );
        CHECK( StageFx::Response( kind, W::Peak, M::Lift ) == 0.f );
        CHECK( StageFx::Response( kind, W::Peak, M::Pyro ) == 0.f );
        // Lift: every lift (something, even for a kind the stock show keeps for peaks) and peak.
        CHECK( StageFx::Response( kind, W::Lift, M::Lift ) > 0.f );
        CHECK( StageFx::Response( kind, W::Lift, M::Peak ) == StageFx::Response( kind, W::Show, M::Peak ) );
        CHECK( StageFx::Response( kind, W::Lift, M::Pyro ) == 0.f );
        // Pyro: only the chart's bonus effects.
        CHECK( StageFx::Response( kind, W::Pyro, M::Pyro ) > 0.f );
        CHECK( StageFx::Response( kind, W::Pyro, M::Peak ) == 0.f );
        CHECK( StageFx::Response( kind, W::Pyro, M::Lift ) == 0.f );
    }
    // A lift shells a one-launcher venue too.
    CHECK( StageFx::Shells( StageFx::Response( E::Fireworks, W::Lift, M::Lift ), 3 ) >= 1 );
}


TEST_CASE( "Venue scene: VenueFx markers are collected, under whatever they hang from (DRU-67)" )
{
    MiniVenue venue;
    EntityHandle truck = AddAt( *venue.Owner, venue.SceneRoot(), "Truck", Vector3( 3.f, 0.f, 2.f ) );
    EntityHandle flame = AddAt( *venue.Owner, truck->GetComponent<Transform>(), "Flame", Vector3( 0.f, 2.f, 0.f ) );
    flame->AddComponent<VenueFx>();
    EntityHandle cannon = AddAt( *venue.Owner, venue.SceneRoot(), "Cannon", Vector3( -2.f, 3.f, 1.f ), Vector3( -40.f, 0.f, 0.f ) );
    cannon->AddComponent<VenueFx>().Kind = VenueFx::Effect::Confetti;

    VenueScene::Markers markers;
    std::string problem;
    REQUIRE( VenueScene::Collect( { venue.Scene }, venue.Root->GetComponent<Transform>(), markers, problem ) );
    REQUIRE( markers.Fx.size() == 2 );
    CHECK( markers.Fx[0] == flame );
    CHECK( markers.Fx[1] == cannon );
    // No markers: none (the stock set is VenueInfo's BuildFx, apart from these).
    MiniVenue bare;
    REQUIRE( VenueScene::Collect( { bare.Scene }, bare.Root->GetComponent<Transform>(), markers, problem ) );
    CHECK( markers.Fx.empty() );
    CHECK_FALSE( markers.Plan.BuildFx );
}


TEST_CASE( "Venue crowd area: the frame from each front edge (DRU-66)" )
{
    VenuePlan::CrowdArea area;
    area.MinX = -4.f;
    area.MaxX = 6.f;     // 10 wide
    area.MinZ = -12.f;
    area.MaxZ = -8.f;    // 4 deep
    area.FloorY = 0.5f;
    using Edge = VenuePlan::CrowdArea::Edge;

    // +z (the rooms): x across, back from MaxZ.
    CHECK( area.Depth() == doctest::Approx( 4.f ) );
    CHECK( area.HalfAcross() == doctest::Approx( 5.f ) );
    Vector3 p = area.At( 1.f, 2.f );
    CHECK( p.x == doctest::Approx( 3.f ) );
    CHECK( p.y == doctest::Approx( 0.5f ) );
    CHECK( p.z == doctest::Approx( -9.f ) );

    // Every edge: At and DepthOf / AcrossOf undo each other, depth 0 is on the edge, and depth
    // runs against the way the area faces.
    for( Edge edge : { Edge::PlusZ, Edge::PlusX, Edge::MinusZ, Edge::MinusX } )
    {
        CAPTURE( static_cast<int>( edge ) );
        area.Front = edge;
        const Vector3 front = area.At( 0.f, 0.f );
        const Vector3 toward = area.Toward();
        CHECK( area.DepthOf( front.x, front.z ) == doctest::Approx( 0.f ) );
        const Vector3 q = area.At( 1.5f, -0.75f );
        CHECK( area.DepthOf( q.x, q.z ) == doctest::Approx( 1.5f ) );
        CHECK( area.AcrossOf( q.x, q.z ) == doctest::Approx( -0.75f ) );
        CHECK( ( q.x - front.x ) * toward.x + ( q.z - front.z ) * toward.z == doctest::Approx( -1.5f ) );
        // The far corner of the rows is still in the rectangle.
        const Vector3 corner = area.At( area.Depth(), area.HalfAcross() );
        CHECK( corner.x >= area.MinX - 1e-4f );
        CHECK( corner.x <= area.MaxX + 1e-4f );
        CHECK( corner.z >= area.MinZ - 1e-4f );
        CHECK( corner.z <= area.MaxZ + 1e-4f );
    }
    // Facing +x: the +x edge, 4 across, 10 deep, and "right" is -z.
    area.Front = Edge::PlusX;
    CHECK( area.Depth() == doctest::Approx( 10.f ) );
    CHECK( area.HalfAcross() == doctest::Approx( 2.f ) );
    p = area.At( 0.f, 1.f );
    CHECK( p.x == doctest::Approx( 6.f ) );
    CHECK( p.z == doctest::Approx( -11.f ) );

    // The edge a yaw looks over.
    CHECK( VenuePlan::CrowdArea::EdgeFacing( 0.f ) == Edge::PlusZ );
    CHECK( VenuePlan::CrowdArea::EdgeFacing( 44.f ) == Edge::PlusZ );
    CHECK( VenuePlan::CrowdArea::EdgeFacing( 70.f ) == Edge::PlusX );
    CHECK( VenuePlan::CrowdArea::EdgeFacing( -80.f ) == Edge::MinusX );
    CHECK( VenuePlan::CrowdArea::EdgeFacing( 180.f ) == Edge::MinusZ );
    CHECK( VenuePlan::CrowdArea::EdgeFacing( -170.f ) == Edge::MinusZ );
    CHECK( VenuePlan::CrowdArea::EdgeFacing( 270.f ) == Edge::MinusX );
}


TEST_CASE( "Venue crowd area: a mob's posed front rows split off it (DRU-66)" )
{
    VenuePlan::CrowdArea mob;
    mob.Type = VenuePlan::CrowdArea::Kind::Mob;
    mob.MinX = -8.f;
    mob.MaxX = 8.f;      // 16 wide: 28 a row
    mob.MinZ = -14.f;
    mob.MaxZ = -4.f;     // 10 deep
    mob.Heads = 200;
    using Area = VenuePlan::CrowdArea;

    // None asked for, or a posed area: unchanged.
    REQUIRE( Area::SplitFrontRows( mob, 0 ).size() == 1 );
    CHECK( Area::SplitFrontRows( mob, 0 )[0].Type == Area::Kind::Mob );
    Area posedArea = mob;
    posedArea.Type = Area::Kind::Posed;
    REQUIRE( Area::SplitFrontRows( posedArea, 3 ).size() == 1 );
    CHECK( Area::SplitFrontRows( posedArea, 3 )[0].Heads == 200 );

    // Three rows: the front 1.92 m posed, as many as those rows hold; the rest a mob behind them.
    std::vector<Area> parts = Area::SplitFrontRows( mob, 3 );
    REQUIRE( parts.size() == 2 );
    const Area& front = parts[0];
    const Area& rest = parts[1];
    CHECK( front.Type == Area::Kind::Posed );
    CHECK( front.MaxZ == doctest::Approx( -4.f ) );
    CHECK( front.MinZ == doctest::Approx( -4.f - 3.f * Area::kRowDepth ) );
    CHECK( front.FrontHalfWidth == doctest::Approx( 8.f ) );
    CHECK( front.Widen == 0.f );
    CHECK( front.Heads == mob.RowCapacity( 3 ) );
    CHECK( front.Heads == 62 );
    CHECK( rest.Type == Area::Kind::Mob );
    CHECK( rest.MaxZ == doctest::Approx( front.MinZ ) );
    CHECK( rest.MinZ == doctest::Approx( -14.f ) );
    CHECK( front.Heads + rest.Heads == 200 );
    // The surfer goes up over the mob, 9 m back (at most 8).
    CHECK( front.SurfFrom == doctest::Approx( 8.f ) );
    CHECK( rest.SurfFrom == 0.f );

    // Few heads: all of them posed, no mob.
    Area thin = mob;
    thin.Heads = 30;
    parts = Area::SplitFrontRows( thin, 3 );
    REQUIRE( parts.size() == 1 );
    CHECK( parts[0].Type == Area::Kind::Posed );
    CHECK( parts[0].Heads == 30 );

    // More rows than the area is deep: the whole area posed.
    parts = Area::SplitFrontRows( mob, 40 );
    REQUIRE( parts.size() >= 1 );
    CHECK( parts[0].MinZ == doctest::Approx( -14.f ) );
    CHECK( parts.size() == 1 );

    // From the edge it faces: a crowd beside the stage facing -x splits along x.
    Area side = mob;
    side.Front = Area::Edge::MinusX;
    parts = Area::SplitFrontRows( side, 2 );
    REQUIRE( parts.size() == 2 );
    CHECK( parts[0].MinX == doctest::Approx( -8.f ) );
    CHECK( parts[0].MaxX == doctest::Approx( -8.f + 2.f * Area::kRowDepth ) );
    CHECK( parts[0].MinZ == doctest::Approx( -14.f ) );
    CHECK( parts[0].MaxZ == doctest::Approx( -4.f ) );
    CHECK( parts[0].FrontHalfWidth == doctest::Approx( 5.f ) );
    CHECK( parts[1].MinX == doctest::Approx( parts[0].MaxX ) );
    CHECK( parts[1].MaxX == doctest::Approx( 8.f ) );
}


TEST_CASE( "Venue plan: --crowd-size scales a scene's crowd, mobs alone included (DRU-66)" )
{
    VenuePlan plan = VenuePlan::Empty();
    VenuePlan::CrowdArea mob;
    mob.Type = VenuePlan::CrowdArea::Kind::Mob;
    mob.Heads = 150;
    plan.Crowd.push_back( mob );
    plan.Crowd.push_back( mob );

    // Not given: as authored.
    VenuePlan::CrowdSize size = plan.SizeCrowd( -1 );
    CHECK( size.Posed == 0 );
    CHECK( size.MobScale == 1.f );
    // Mobs alone: N counts everyone.
    size = plan.SizeCrowd( 150 );
    CHECK( size.Posed == 0 );
    CHECK( size.MobScale == doctest::Approx( 0.5f ) );
    size = plan.SizeCrowd( 600 );
    CHECK( size.MobScale == doctest::Approx( 2.f ) );
    CHECK( plan.SizeCrowd( 0 ).MobScale == 0.f );
    CHECK( plan.SizeCrowd( 100000 ).MobScale == doctest::Approx( 4.f ) );

    // With posed figures N counts them, and the mobs follow in proportion (as the rooms).
    VenuePlan::CrowdArea posed = mob;
    posed.Type = VenuePlan::CrowdArea::Kind::Posed;
    posed.Heads = 40;
    plan.Crowd.push_back( posed );
    size = plan.SizeCrowd( -1 );
    CHECK( size.Posed == 40 );
    CHECK( size.MobScale == 1.f );
    size = plan.SizeCrowd( 20 );
    CHECK( size.Posed == 20 );
    CHECK( size.MobScale == doctest::Approx( 0.5f ) );

    // The rooms are as they were: the arena's posed count, the house at full.
    const VenuePlan arena = VenuePlan::ForStyle( 0 );
    size = arena.SizeCrowd( -1 );
    CHECK( size.Posed > 0 );
    CHECK( size.MobScale == 1.f );
}


TEST_CASE( "Venue scene: PosedRows and RowsFrom on a crowd area (DRU-66)" )
{
    MiniVenue venue;
    // Defaults: an all-mob area from the +Z edge, as before.
    const VenueCrowdArea defaults;
    CHECK( defaults.PosedRows == 0 );
    CHECK( defaults.RowsFrom == VenueCrowdArea::Edge::PlusZ );

    // 16 x 10 m, 200 heads, its first three rows posed.
    VenueCrowdArea& floor = AddAt( *venue.Owner, venue.SceneRoot(), "Floor", Vector3( 0.f, 0.f, -9.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 16.f, 1.f, 10.f ) )->AddComponent<VenueCrowdArea>();
    floor.HeadCount = 200;
    floor.PosedRows = 3;
    // Beside the stage, facing -x (yawed -90), filled from the edge it faces.
    VenueCrowdArea& wing = AddAt( *venue.Owner, venue.SceneRoot(), "Wing", Vector3( 12.f, 0.f, 3.f ), Vector3( 0.f, -90.f, 0.f ), Vector3( 6.f, 1.f, 3.f ) )->AddComponent<VenueCrowdArea>();
    wing.Figures = VenueCrowdArea::Kind::Posed;
    wing.HeadCount = 20;
    wing.RowsFrom = VenueCrowdArea::Edge::Facing;
    // The same (behind the floor's front), left on the +Z edge.
    VenueCrowdArea& old = AddAt( *venue.Owner, venue.SceneRoot(), "Old wing", Vector3( -12.f, 0.f, -10.f ), Vector3( 0.f, 90.f, 0.f ), Vector3( 6.f, 1.f, 3.f ) )->AddComponent<VenueCrowdArea>();
    old.Figures = VenueCrowdArea::Kind::Posed;
    old.HeadCount = 20;

    VenueScene::Markers markers;
    std::string problem;
    REQUIRE( VenueScene::Collect( { venue.Scene }, venue.Root->GetComponent<Transform>(), markers, problem ) );
    const VenuePlan& plan = markers.Plan;
    REQUIRE( plan.Crowd.size() == 4 );
    CHECK( plan.Crowd[0].Type == VenuePlan::CrowdArea::Kind::Posed );
    CHECK( plan.Crowd[0].MaxZ == doctest::Approx( -4.f ).epsilon( 0.001 ) );
    CHECK( plan.Crowd[0].FrontHalfWidth == doctest::Approx( 8.f ).epsilon( 0.001 ) );
    CHECK( plan.Crowd[1].Type == VenuePlan::CrowdArea::Kind::Mob );
    CHECK( plan.Crowd[0].Heads + plan.Crowd[1].Heads == 200 );
    CHECK( plan.Crowd[1].MaxZ == doctest::Approx( plan.Crowd[0].MinZ ) );
    CHECK( plan.Crowd[1].Spacing > 0.4f );
    // The wing's rows run from its -x edge, along its 6 m.
    CHECK( plan.Crowd[2].Front == VenuePlan::CrowdArea::Edge::MinusX );
    CHECK( plan.Crowd[2].FrontHalfWidth == doctest::Approx( 3.f ).epsilon( 0.001 ) );
    CHECK( plan.Crowd[3].Front == VenuePlan::CrowdArea::Edge::PlusZ );
    // The barricade runs in front of the floor, not the wing's +z edge beside the stage.
    CHECK( plan.Stage.BarricadeZ == doctest::Approx( -3.2f ).epsilon( 0.001 ) );
    CHECK( plan.Crowd[3].FrontHalfWidth == doctest::Approx( 1.5f ).epsilon( 0.001 ) );
    // --crowd-size against it: posed figures counted, the mob behind in proportion.
    const VenuePlan::CrowdSize size = plan.SizeCrowd( plan.Crowd[0].Heads + 40 );
    CHECK( size.Posed == plan.Crowd[0].Heads + 40 );
    CHECK( size.MobScale == doctest::Approx( 1.f ) );
}
