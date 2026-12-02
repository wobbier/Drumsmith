#include <doctest/doctest.h>
#include <algorithm>
#include <cmath>
#include "Components/Transform.h"
#include "Components/Venue/VenueMarkers.h"
#include "Venue/VenuePlan.h"
#include "Venue/VenueTiming.h"
#include "Venue/VenueScene.h"
#include "ECS/ComponentDetail.h"
#include "Engine/World.h"
#include "World/SceneSerializer.h"

// DRU-71: crowd areas with holes (VenueCrowdKeepOut) and outlines that aren't their rectangle.

namespace
{
    using Area = VenuePlan::CrowdArea;
    using Footprint = VenuePlan::Footprint;

    std::shared_ptr<World> MakeKeepOutWorld()
    {
        auto world = std::make_shared<World>();
        world->IsLoading = false;
        return world;
    }


    EntityHandle Place( World& inWorld, Transform& inParent, const char* inName, const Vector3& inPosition, const Vector3& inEuler = Vector3( 0.f, 0.f, 0.f ), const Vector3& inScale = Vector3( 1.f, 1.f, 1.f ) )
    {
        EntityHandle entity = inWorld.CreateEntity( inName );
        Transform& transform = entity->AddComponent<Transform>();
        transform.SetParent( inParent );
        transform.SetPosition( inPosition );
        transform.SetRotation( inEuler );
        transform.SetScale( inScale );
        return entity;
    }


    // A minimal venue (info and drummer) under a root moved off the origin, as the show puts it.
    struct KeepOutVenue
    {
        std::shared_ptr<World> Owner = MakeKeepOutWorld();
        EntityHandle Root;
        EntityHandle Scene;

        KeepOutVenue()
        {
            Root = Owner->CreateEntity( "Venue" );
            Root->AddComponent<Transform>().SetPosition( Vector3( -500.f, 0.f, 0.f ) );
            Scene = Place( *Owner, Root->GetComponent<Transform>(), "Scene", Vector3( 0.f, 0.f, 0.f ) );
            Place( *Owner, SceneRoot(), "Info", Vector3( 0.f, 0.f, 0.f ) )->AddComponent<VenueInfo>().Name = "Holes";
            Place( *Owner, SceneRoot(), "Drummer", Vector3( 0.f, 1.f, 6.f ) )->AddComponent<VenueSpot>();
        }

        Transform& SceneRoot() { return Scene->GetComponent<Transform>(); }
        Transform& VenueRoot() { return Root->GetComponent<Transform>(); }

        // A point in a marker's own space, in venue space.
        Vector3 VenuePoint( const EntityHandle& inMarker, const Vector3& inLocal )
        {
            return VenueRoot().InverseTransformPoint( inMarker->GetComponent<Transform>().TransformPoint( inLocal ) );
        }

        VenuePlan Collect()
        {
            VenueScene::Markers markers;
            std::string problem;
            REQUIRE( VenueScene::Collect( { Scene }, VenueRoot(), markers, problem ) );
            return markers.Plan;
        }
    };


    // A 10 x 6 m posed area from z -2 back to -8, its front the +z edge.
    Area PosedFloor()
    {
        Area area;
        area.Type = Area::Kind::Posed;
        area.MinX = -5.f;
        area.MaxX = 5.f;
        area.MinZ = -8.f;
        area.MaxZ = -2.f;
        area.Heads = 2000;
        area.FrontHalfWidth = 5.f;
        area.Widen = 0.f;
        return area;
    }


    Footprint Box( float inX, float inZ, float inHalfX, float inHalfZ )
    {
        Footprint box;
        box.Centre = Vector3( inX, 0.f, inZ );
        box.HalfU = Vector3( inHalfX, 0.f, 0.f );
        box.HalfV = Vector3( 0.f, 0.f, inHalfZ );
        return box;
    }
}


TEST_CASE( "Venue keep-out marker: registered, defaults change nothing, fields survive a round trip (DRU-71)" )
{
    auto it = FindComponentInfo( "VenueCrowdKeepOut" );
    REQUIRE( it != GetComponentRegistry().end() );
    CHECK( it->second.CreateFunc != nullptr );
#if USING( ME_EDITOR )
    CHECK( it->second.Folder == "Venue" );
#endif
    CHECK( VenueCrowdKeepOut().Form == VenueCrowdKeepOut::Shape::Box );
    CHECK( VenueCrowdKeepOut().Margin == doctest::Approx( 0.3f ) );
    CHECK( VenueCrowdArea().Outline == VenueCrowdArea::Shape::Bounds );
    CHECK( Area().Plain() );

    auto source = MakeKeepOutWorld();
    EntityHandle root = source->CreateEntity( "Desk" );
    root->AddComponent<Transform>();
    VenueCrowdKeepOut& keep = root->AddComponent<VenueCrowdKeepOut>();
    keep.Form = VenueCrowdKeepOut::Shape::Round;
    keep.Margin = 0.75f;
    VenueCrowdArea& area = root->AddComponent<VenueCrowdArea>();
    area.Outline = VenueCrowdArea::Shape::Oval;
    const json saved = SceneSerializer::SerializeEntities( *source, { root.Get() } );
    auto loaded = MakeKeepOutWorld();
    SceneSerializer::LoadOptions options;
    std::vector<EntityHandle> roots = SceneSerializer::Deserialize( *loaded, saved, options );
    REQUIRE( roots.size() == 1 );
    CHECK( roots[0]->GetComponent<VenueCrowdKeepOut>().Form == VenueCrowdKeepOut::Shape::Round );
    CHECK( roots[0]->GetComponent<VenueCrowdKeepOut>().Margin == doctest::Approx( 0.75f ) );
    CHECK( roots[0]->GetComponent<VenueCrowdArea>().Outline == VenueCrowdArea::Shape::Oval );
}


TEST_CASE( "Venue keep-out: a box and a round under a turned, scaled parent cut their own shape (DRU-71)" )
{
    KeepOutVenue venue;
    // A rig turned 35 degrees and stretched, carrying a box 2 x 4 and a round 3 across.
    EntityHandle rig = Place( *venue.Owner, venue.SceneRoot(), "Rig", Vector3( 4.f, 0.f, -10.f ), Vector3( 0.f, 35.f, 0.f ), Vector3( 1.5f, 1.f, 1.f ) );
    EntityHandle box = Place( *venue.Owner, rig->GetComponent<Transform>(), "Desk", Vector3( 1.f, 0.6f, 0.f ), Vector3( 0.f, 20.f, 0.f ), Vector3( 2.f, 1.2f, 4.f ) );
    box->AddComponent<VenueCrowdKeepOut>().Margin = 0.f;
    EntityHandle round = Place( *venue.Owner, rig->GetComponent<Transform>(), "Pillar", Vector3( -3.f, 3.f, 2.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 3.f, 6.f, 3.f ) );
    VenueCrowdKeepOut& pillar = round->AddComponent<VenueCrowdKeepOut>();
    pillar.Form = VenueCrowdKeepOut::Shape::Round;
    pillar.Margin = 0.f;

    const VenuePlan plan = venue.Collect();
    REQUIRE( plan.KeepOuts.size() == 2 );
    const Footprint& desk = plan.KeepOuts[0];
    const Footprint& post = plan.KeepOuts[1];
    CHECK( desk.Form == Footprint::Shape::Box );
    CHECK( post.Form == Footprint::Shape::Round );

    const auto covers = [&]( const Footprint& inShape, const EntityHandle& inMarker, const Vector3& inLocal ) {
        const Vector3 point = venue.VenuePoint( inMarker, inLocal );
        return inShape.Covers( point.x, point.z );
    };
    // The box: its own corners just inside, just outside every face, and a corner of the square
    // around it (inside the axis-aligned bounds the areas used to take, outside the box).
    CHECK( covers( desk, box, Vector3( 0.f, 0.f, 0.f ) ) );
    CHECK( covers( desk, box, Vector3( 0.48f, 0.f, 0.48f ) ) );
    CHECK( covers( desk, box, Vector3( -0.48f, 0.f, 0.48f ) ) );
    CHECK_FALSE( covers( desk, box, Vector3( 0.53f, 0.f, 0.f ) ) );
    CHECK_FALSE( covers( desk, box, Vector3( 0.f, 0.f, -0.53f ) ) );
    float minX = 0.f, maxX = 0.f, minZ = 0.f, maxZ = 0.f;
    desk.Bounds( minX, maxX, minZ, maxZ );
    const Vector3 corner = venue.VenuePoint( box, Vector3( 0.5f, 0.f, 0.5f ) );
    CHECK( corner.x <= maxX + 1e-3f );
    CHECK( corner.z <= maxZ + 1e-3f );
    CHECK_FALSE( desk.Covers( maxX - 0.05f, maxZ - 0.05f ) );
    // The round: inside its circle, outside it but inside the square around it.
    CHECK( covers( post, round, Vector3( 0.33f, 0.f, 0.33f ) ) );
    CHECK( covers( post, round, Vector3( 0.f, 0.f, -0.49f ) ) );
    CHECK_FALSE( covers( post, round, Vector3( 0.4f, 0.f, 0.4f ) ) );
    CHECK_FALSE( covers( post, round, Vector3( 0.f, 0.f, 0.52f ) ) );
    // Heights: the desk stands 1.2 m from the floor (cuts floors from -0.25 up to 1.2), the
    // pillar 6 m.
    CHECK( desk.CutsFloor( 0.f ) );
    CHECK( desk.Top == doctest::Approx( 1.2f ).epsilon( 0.001 ) );
    CHECK_FALSE( desk.CutsFloor( 2.f ) );
    CHECK( post.CutsFloor( 4.f ) );
    // A margin grows it: 0.5 m past the face is in, with the margin.
    const Footprint grown = desk.Grown( 0.6f );
    const Vector3 past = venue.VenuePoint( box, Vector3( 0.5f, 0.f, 0.f ) ) + ( venue.VenuePoint( box, Vector3( 0.5f, 0.f, 0.f ) ) - venue.VenuePoint( box, Vector3( 0.f, 0.f, 0.f ) ) ).Normalized() * 0.5f;
    CHECK_FALSE( desk.Covers( past.x, past.z ) );
    CHECK( grown.Covers( past.x, past.z ) );
    // A camera standing in either steps out of it.
    for( const Footprint* shape : { &desk, &post } )
    {
        const Vector3 out = shape->PushOut( shape->Centre.x + 0.1f, shape->Centre.z - 0.2f, 0.3f );
        CHECK_FALSE( shape->Covers( out.x, out.z ) );
        const Vector3 kept = shape->PushOut( shape->Centre.x + 50.f, shape->Centre.z, 0.3f );
        CHECK( kept.x == doctest::Approx( shape->Centre.x + 50.f ) );
    }
}


TEST_CASE( "Venue keep-out: holes cut the areas they overlap, at their floor, and shrink their heads (DRU-71)" )
{
    KeepOutVenue venue;
    // A mob of 400 on a 20 x 12 floor with its first four rows posed, a 3 x 2 desk and a pillar
    // in it; a balcony over it at 5 m the desk doesn't reach; a small area under a pool cover.
    EntityHandle floorMarker = Place( *venue.Owner, venue.SceneRoot(), "Floor", Vector3( 0.f, 0.f, -10.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 20.f, 1.f, 12.f ) );
    VenueCrowdArea& floor = floorMarker->AddComponent<VenueCrowdArea>();
    floor.HeadCount = 400;
    floor.PosedRows = 4;
    VenueCrowdArea& balcony = Place( *venue.Owner, venue.SceneRoot(), "Balcony", Vector3( 0.f, 5.f, -10.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 20.f, 1.f, 4.f ) )->AddComponent<VenueCrowdArea>();
    balcony.HeadCount = 80;
    VenueCrowdArea& pool = Place( *venue.Owner, venue.SceneRoot(), "Pool side", Vector3( 30.f, 0.f, -10.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 4.f, 1.f, 4.f ) )->AddComponent<VenueCrowdArea>();
    pool.Figures = VenueCrowdArea::Kind::Posed;
    pool.HeadCount = 30;
    Place( *venue.Owner, venue.SceneRoot(), "Desk", Vector3( 0.f, 0.6f, -12.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 3.f, 1.2f, 2.f ) )->AddComponent<VenueCrowdKeepOut>();
    VenueCrowdKeepOut& pillar = Place( *venue.Owner, venue.SceneRoot(), "Pillar", Vector3( 5.f, 1.f, -5.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 1.f, 2.f, 1.f ) )->AddComponent<VenueCrowdKeepOut>();
    pillar.Form = VenueCrowdKeepOut::Shape::Round;
    // Bigger than the pool side's whole area: nobody stands there.
    Place( *venue.Owner, venue.SceneRoot(), "Pool", Vector3( 30.f, 0.5f, -10.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 5.f, 1.f, 5.f ) )->AddComponent<VenueCrowdKeepOut>();

    const VenuePlan plan = venue.Collect();
    REQUIRE( plan.KeepOuts.size() == 3 );
    // The floor's posed rows and its mob, and the balcony; the pool side is gone.
    REQUIRE( plan.Crowd.size() == 3 );
    const Area& rows = plan.Crowd[0];
    const Area& mob = plan.Crowd[1];
    const Area& upstairs = plan.Crowd[2];
    CHECK( rows.Type == Area::Kind::Posed );
    CHECK( mob.Type == Area::Kind::Mob );
    CHECK( upstairs.FloorY == doctest::Approx( 5.f ) );
    // The pillar sits in the posed rows (z -4 .. -6.56) and the desk in the mob behind; both
    // parts carry every hole over the floor, the balcony none.
    CHECK( rows.Holes.size() == 2 );
    CHECK( mob.Holes.size() == 2 );
    CHECK( upstairs.Holes.empty() );
    CHECK( upstairs.Plain() );
    CHECK_FALSE( rows.Holds( 5.f, -5.f ) );
    CHECK_FALSE( mob.Holds( 0.f, -12.f ) );
    CHECK( mob.Holds( 0.f, -14.f ) );
    CHECK( rows.Holds( 0.f, -5.f ) );

    // The posed rows hold fewer than without the pillar, and their heads are what they hold.
    Area whole = rows;
    whole.Holes.clear();
    const int rowsDeep = static_cast<int>( std::ceil( rows.Depth() / Area::kRowDepth ) );
    CHECK( rows.RowCapacity( rowsDeep ) < whole.RowCapacity( rowsDeep ) );
    CHECK( rows.RowCapacity( rowsDeep ) > whole.RowCapacity( rowsDeep ) - 12 );
    CHECK( rows.Heads <= rows.RowCapacity( 1 << 16 ) );
    CHECK( rows.Heads + mob.Heads == 400 );
    // The mob's grid is spaced for the floor it holds: the desk takes (3.6 x 2.6) / (20 x 7.44)
    // of it, and the pillar what of its margin reaches back past z -6.56.
    const float share = mob.OpenShare();
    CHECK( share < 1.f );
    CHECK( share > 1.f - ( 3.6f * 2.6f + 1.f ) / ( 20.f * ( mob.MaxZ - mob.MinZ ) ) );
    CHECK( share < 1.f - ( 3.6f * 2.6f - 0.5f ) / ( 20.f * ( mob.MaxZ - mob.MinZ ) ) );
    // --crowd-size counts the posed figures the rows hold.
    CHECK( plan.SizeCrowd( -1 ).Posed == rows.Heads );
}


TEST_CASE( "Venue keep-out: posed rows split around a hole, the rows before it as they were (DRU-71)" )
{
    Area whole = PosedFloor();
    Area holed = whole;
    // A 2 x 2 desk 2 m in, at x 1.
    holed.Holes.push_back( Box( 1.f, -5.f, 1.f, 1.f ) );
    REQUIRE_FALSE( holed.Plain() );

    uint32_t seedWhole = 1;
    uint32_t seedHoled = 1;
    const std::vector<Area::RowSpot> before = whole.LayRows( 2000, seedWhole );
    const std::vector<Area::RowSpot> after = holed.LayRows( 2000, seedHoled );
    REQUIRE( !before.empty() );
    // The same grid and the same luck: the holed rows are the whole rows less those in the hole.
    CHECK( seedWhole == seedHoled );
    size_t j = 0;
    int dropped = 0;
    for( const Area::RowSpot& spot : before )
    {
        if( j < after.size() && after[j].Seed == spot.Seed )
        {
            CHECK( after[j].Feet.x == spot.Feet.x );
            CHECK( after[j].Feet.z == spot.Feet.z );
            ++j;
        }
        else
        {
            ++dropped;
            // (Its place in the row was in the desk; its stray is at most 0.18 across, 0.15 back.)
            CHECK( std::fabs( spot.Feet.x - 1.f ) < 1.f + 0.2f );
            CHECK( std::fabs( spot.Feet.z + 5.f ) < 1.f + 0.2f );
        }
    }
    CHECK( j == after.size() );
    CHECK( dropped > 5 );
    // Nobody's place is in the desk, and the rows go on either side of it and behind it.
    bool left = false;
    bool right = false;
    bool behind = false;
    for( const Area::RowSpot& spot : after )
    {
        CHECK_FALSE( Box( 1.f, -5.f, 0.8f, 0.85f ).Covers( spot.Feet.x, spot.Feet.z ) );
        if( std::fabs( spot.Feet.z + 5.f ) < 0.5f )
        {
            left = left || spot.Feet.x < -0.2f;
            right = right || spot.Feet.x > 2.2f;
        }
        behind = behind || ( spot.Feet.z < -6.4f && std::fabs( spot.Feet.x - 1.f ) < 0.5f );
    }
    CHECK( left );
    CHECK( right );
    CHECK( behind );
    // A count the rows can't reach without the hole's spots goes deeper instead: the last of a
    // short count sits further back with the hole than without.
    uint32_t a = 1;
    uint32_t b = 1;
    const int some = static_cast<int>( before.size() / 2 );
    const std::vector<Area::RowSpot> shortWhole = whole.LayRows( some, a );
    const std::vector<Area::RowSpot> shortHoled = holed.LayRows( some, b );
    REQUIRE( static_cast<int>( shortHoled.size() ) == some );
    CHECK( shortHoled.back().Depth >= shortWhole.back().Depth );
}


TEST_CASE( "Venue keep-out: a mob's spots are its plain spots off the hole, the same every time (DRU-71)" )
{
    Area mob;
    mob.Type = Area::Kind::Mob;
    mob.MinX = -8.f;
    mob.MaxX = 8.f;
    mob.MinZ = -20.f;
    mob.MaxZ = -8.f;
    mob.Spacing = 0.7f;
    Area holed = mob;
    Footprint pillar = Box( 2.f, -14.f, 1.5f, 1.5f );
    pillar.Form = Footprint::Shape::Round;
    holed.Holes.push_back( pillar );

    const auto taken = []( float, float inZ ) { return inZ > -9.f; };
    const auto plain = mob.MobSpots( 1234u, taken );
    const auto cut = holed.MobSpots( 1234u, taken );
    REQUIRE( plain.size() > cut.size() );
    size_t j = 0;
    for( const auto& [spot, seed] : plain )
    {
        CHECK( spot.z <= -9.f );
        if( pillar.Covers( spot.x, spot.z ) ) continue;
        REQUIRE( j < cut.size() );
        CHECK( cut[j].second == seed );
        ++j;
    }
    CHECK( j == cut.size() );
    for( const auto& spot : cut )
    {
        CHECK_FALSE( pillar.Covers( spot.first.x, spot.first.z ) );
    }
    // Deterministic: the same area lays the same spots.
    const auto again = holed.MobSpots( 1234u, taken );
    REQUIRE( again.size() == cut.size() );
    for( size_t i = 0; i < cut.size(); ++i )
    {
        CHECK( again[i].second == cut[i].second );
        CHECK( again[i].first.x == cut[i].first.x );
    }
}


TEST_CASE( "Venue keep-out: an area fully covered holds nobody (DRU-71)" )
{
    Area area = PosedFloor();
    area.Holes.push_back( Box( 0.f, -5.f, 6.f, 4.f ) );
    CHECK( area.OpenShare() == 0.f );
    CHECK( area.RowCapacity( 100 ) == 0 );
    uint32_t seed = 1;
    CHECK( area.LayRows( 500, seed ).empty() );
    area.Type = Area::Kind::Mob;
    CHECK( area.MobSpots( 7u, nullptr ).empty() );
    // Its split leaves no posed rows; the mob behind keeps the heads but holds no floor (Collect
    // drops it on OpenShare 0).
    const std::vector<Area> parts = Area::SplitFrontRows( area, 3 );
    CHECK( parts[0].Heads == 0 );
    REQUIRE( parts.size() == 2 );
    CHECK( parts[1].OpenShare() == 0.f );
    // A wall of no depth still keeps its margin clear.
    Footprint wall = Box( 0.f, 0.f, 2.f, 0.f );
    CHECK_FALSE( wall.Covers( 0.f, 0.1f ) );
    CHECK( wall.Grown( 0.3f ).Covers( 0.f, 0.2f ) );
    CHECK_FALSE( wall.Grown( 0.3f ).Covers( 0.f, 0.4f ) );
}


TEST_CASE( "Venue keep-out: the crowd surfer's lane misses the hole, the same lane each trip (DRU-71)" )
{
    Area area = PosedFloor();
    // A pillar 2.4 m across right in the middle of where the surfer goes.
    Footprint pillar = Box( 0.f, -5.f, 1.2f, 1.2f );
    pillar.Form = Footprint::Shape::Round;
    area.Holes.push_back( pillar );
    Area plain = PosedFloor();
    for( uint32_t trip = 1; trip <= 24; ++trip )
    {
        CAPTURE( trip );
        const float lane = area.SurfLane( 5.f, -1.f, trip );
        CHECK( lane == area.SurfLane( 5.f, -1.f, trip ) );
        for( float depth = -1.f; depth <= 5.f; depth += 0.25f )
        {
            const Vector3 point = area.At( depth, lane );
            CHECK( area.Holds( point.x, point.z ) );
        }
        // A plain area's lane is the one it always had.
        CHECK( plain.SurfLane( 5.f, -1.f, trip ) == ( VenueTiming::Noise( trip, 99u ) - 0.5f ) * std::min( 8.f, plain.HalfAcross() * 2.f ) );
    }
}


TEST_CASE( "Venue keep-out: a shaped area's surfer lane stays inside its outline (DRU-71)" )
{
    Area area = PosedFloor();
    area.Shaped = true;
    // Narrower than its rectangle (the sides cut off), and a hole in the middle.
    area.Outline = Box( 0.f, -5.f, 3.f, 3.f );
    area.Holes.push_back( Box( 0.f, -4.f, 0.8f, 0.8f ) );
    for( uint32_t trip = 1; trip <= 12; ++trip )
    {
        CAPTURE( trip );
        // Carried from 5 m back to 0.4 m in front of the edge (as to a barricade).
        const float lane = area.SurfLane( 5.f, -0.4f, trip );
        for( float depth = 0.f; depth <= 5.f; depth += 0.25f )
        {
            const Vector3 point = area.At( depth, lane );
            CHECK( area.Holds( point.x, point.z ) );
        }
    }
}


TEST_CASE( "Venue crowd area: a turned marker's Rectangle and Oval outlines (DRU-71)" )
{
    KeepOutVenue venue;
    // The same 8 x 4 m area turned 45 degrees three times: Bounds (as before), Rectangle, Oval.
    EntityHandle markers[3];
    const VenueCrowdArea::Shape shapes[3] = { VenueCrowdArea::Shape::Bounds, VenueCrowdArea::Shape::Rectangle, VenueCrowdArea::Shape::Oval };
    for( int i = 0; i < 3; ++i )
    {
        markers[i] = Place( *venue.Owner, venue.SceneRoot(), "Turned", Vector3( -20.f + 20.f * static_cast<float>( i ), 0.f, -12.f ), Vector3( 0.f, 45.f, 0.f ), Vector3( 8.f, 1.f, 4.f ) );
        VenueCrowdArea& area = markers[i]->AddComponent<VenueCrowdArea>();
        area.HeadCount = 50;
        area.Outline = shapes[i];
    }
    const VenuePlan plan = venue.Collect();
    REQUIRE( plan.Crowd.size() == 3 );
    const Area& bounds = plan.Crowd[0];
    const Area& rectangle = plan.Crowd[1];
    const Area& oval = plan.Crowd[2];
    CHECK( bounds.Plain() );
    CHECK( rectangle.Shaped );
    CHECK( oval.Shaped );
    // All three keep the square around the turned rectangle as their bounds.
    CHECK( rectangle.MaxX - rectangle.MinX == doctest::Approx( bounds.MaxX - bounds.MinX ) );
    // A corner of the square: the bounds hold it, the turned rectangle doesn't.
    CHECK( bounds.Holds( bounds.MaxX - 0.2f, bounds.MaxZ - 0.2f ) );
    CHECK_FALSE( rectangle.Holds( rectangle.MaxX - 0.2f, rectangle.MaxZ - 0.2f ) );
    // A corner of the rectangle itself: in the rectangle, outside the oval inside it.
    const Vector3 corner = venue.VenuePoint( markers[1], Vector3( 0.45f, 0.f, 0.45f ) );
    CHECK( rectangle.Holds( corner.x, corner.z ) );
    const Vector3 ovalCorner = venue.VenuePoint( markers[2], Vector3( 0.45f, 0.f, 0.45f ) );
    CHECK_FALSE( oval.Holds( ovalCorner.x, ovalCorner.z ) );
    CHECK( oval.Holds( oval.Outline.Centre.x, oval.Outline.Centre.z ) );
    // The rectangle's 32 square metres of the square around it; pi/4 of that the oval.
    const float square = ( rectangle.MaxX - rectangle.MinX ) * ( rectangle.MaxZ - rectangle.MinZ );
    CHECK( rectangle.OpenShare() == doctest::Approx( 32.f / square ).epsilon( 0.02 ) );
    CHECK( oval.OpenShare() == doctest::Approx( 32.f * 3.14159f / 4.f / square ).epsilon( 0.02 ) );
    // The mob in a shaped area stands inside it, spaced for the floor it has.
    for( const auto& spot : rectangle.MobSpots( 3u, nullptr ) )
    {
        CHECK( rectangle.Outline.Covers( spot.first.x, spot.first.z ) );
    }
    CHECK( rectangle.Spacing < bounds.Spacing );
}


TEST_CASE( "Venue keep-out: the same scene gives the same crowd (DRU-71)" )
{
    const auto build = []() {
        KeepOutVenue venue;
        VenueCrowdArea& floor = Place( *venue.Owner, venue.SceneRoot(), "Floor", Vector3( 0.f, 0.f, -10.f ), Vector3( 0.f, 10.f, 0.f ), Vector3( 16.f, 1.f, 10.f ) )->AddComponent<VenueCrowdArea>();
        floor.HeadCount = 300;
        floor.PosedRows = 3;
        floor.Outline = VenueCrowdArea::Shape::Rectangle;
        VenueCrowdKeepOut& keep = Place( *venue.Owner, venue.SceneRoot(), "Pillar", Vector3( -2.f, 2.f, -6.f ), Vector3( 0.f, 0.f, 0.f ), Vector3( 1.2f, 4.f, 1.2f ) )->AddComponent<VenueCrowdKeepOut>();
        keep.Form = VenueCrowdKeepOut::Shape::Round;
        return venue.Collect();
    };
    const VenuePlan first = build();
    const VenuePlan second = build();
    REQUIRE( first.Crowd.size() == second.Crowd.size() );
    for( size_t i = 0; i < first.Crowd.size(); ++i )
    {
        CHECK( first.Crowd[i].Heads == second.Crowd[i].Heads );
        CHECK( first.Crowd[i].Spacing == second.Crowd[i].Spacing );
        uint32_t a = 1;
        uint32_t b = 1;
        const auto rowsA = first.Crowd[i].LayRows( 400, a );
        const auto rowsB = second.Crowd[i].LayRows( 400, b );
        REQUIRE( rowsA.size() == rowsB.size() );
        for( size_t k = 0; k < rowsA.size(); ++k )
        {
            CHECK( rowsA[k].Feet.x == rowsB[k].Feet.x );
            CHECK( rowsA[k].Seed == rowsB[k].Seed );
        }
        CHECK( first.Crowd[i].MobSpots( 9u, nullptr ).size() == second.Crowd[i].MobSpots( 9u, nullptr ).size() );
        CHECK( first.Crowd[i].SurfLane( 6.f, 0.f, 3u ) == second.Crowd[i].SurfLane( 6.f, 0.f, 3u ) );
    }
}
