#include "Venue/VenuePlan.h"
#include "Venue/VenueLayout.h"
#include "Venue/VenueDisplay.h"
#include "Venue/VenueTiming.h"
#include "Components/Transform.h"
#include "Components/Venue/VenueMarkers.h"
#include "ECS/Entity.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr float kPi = 3.14159265f;

    VenuePlan::CrowdArea Area( VenuePlan::CrowdArea::Kind inType, float inMinX, float inMaxX, float inMinZ, float inMaxZ )
    {
        VenuePlan::CrowdArea area;
        area.Type = inType;
        area.MinX = inMinX;
        area.MaxX = inMaxX;
        area.MinZ = inMinZ;
        area.MaxZ = inMaxZ;
        return area;
    }


    // The cheap figures of the back of the house (Crowd::AddMob), turned a little more toward the
    // stage than the posed rows.
    VenuePlan::CrowdArea Mob( float inMinX, float inMaxX, float inMinZ, float inMaxZ, float inFloorY, float inSpacing, float inDensity, int inHeads )
    {
        VenuePlan::CrowdArea area = Area( VenuePlan::CrowdArea::Kind::Mob, inMinX, inMaxX, inMinZ, inMaxZ );
        area.FloorY = inFloorY;
        area.Spacing = inSpacing;
        area.Density = inDensity;
        area.Heads = inHeads;
        area.Turn = 0.85f;
        return area;
    }
}


Vector3 VenuePlan::WindSettings::Sample( double inSeconds, const std::function<bool( const std::string& )>& inFlagSet ) const
{
    if( Velocity.IsZero() || !std::isfinite( inSeconds ) ) return {};
    if( !From.empty() && ( !inFlagSet || !inFlagSet( From ) ) ) return {};
    if( !Until.empty() && inFlagSet && inFlagSet( Until ) ) return {};
    if( Gust == 0.f ) return Velocity;

    // A slow swell and quicker ripples. Sampling by time keeps pauses, seeks and replays exact.
    const float swell = static_cast<float>( 0.65 * std::sin( 1.7 * inSeconds ) + 0.35 * std::sin( 5.3 * inSeconds ) );
    const Vector3 drift( static_cast<float>( std::sin( 2.1 * inSeconds ) ),
        static_cast<float>( std::sin( 3.7 * inSeconds ) ), static_cast<float>( std::sin( 1.3 * inSeconds ) ) );
    // A perpendicular nudge works for vertical falls too. Keep speed independent of the turn.
    const Vector3 direction = ( Velocity + Velocity.Cross( drift ) * ( 0.25f * Gust ) ).Normalized();
    return direction * ( Velocity.Length() * ( 1.f + Gust * swell ) );
}


VenuePlan VenuePlan::ForStyle( int inStyle )
{
    using namespace VenueLayout;
    VenuePlan plan;
    plan.Style = inStyle;
    for( size_t i = 0; i < plan.Members.size(); ++i )
    {
        plan.Members[i].Feet = kMemberSpots[i];
        plan.Members[i].Yaw = 180.f;
        plan.Members[i].Present = true;
    }
    // The keyboard player angles in toward the band from their corner.
    plan.Members[4].Yaw = 155.f;

    plan.Stage.Height = kStageHeight;
    plan.Stage.HalfWidth = kStageHalfWidth;
    plan.Stage.Depth = kStageDepth;
    plan.Stage.BackWallZ = kBackWallZ;
    plan.Stage.RiserHeight = kRiserHeight;
    plan.Stage.RiserZ = kRiserZ;
    plan.Stage.TrussHeight = kTrussHeight;
    plan.Stage.BarricadeZ = kBarricadeZ;

    // The LED wall over the back of the stage, its lower part the karaoke band, above the
    // drummer's head (the wall spans 3.9-9.9 m).
    Screen wall;
    wall.Centre = Vector3( 0.f, 6.9f, kBackWallZ - 0.05f );
    wall.Width = 12.f;
    wall.Height = 6.f;
    wall.Source = Screen::Feed::Program;
    wall.Seams = true;
    plan.Screens.push_back( wall );
    plan.Lyrics.Present = true;
    plan.Lyrics.Centre = Vector3( 0.f, 4.75f, kBackWallZ - 0.12f );
    plan.Lyrics.Width = 11.f;

    // The posed crowd, from the barricade back: each room holds a different one.
    CrowdArea posed = Area( CrowdArea::Kind::Posed, -kCrowdHalfWidth, kCrowdHalfWidth, kCrowdBackZ, kCrowdFrontZ );
    posed.Heads = 520;
    switch( inStyle )
    {
    case 1:
    {
        // The club: packed to the bar.
        posed.MinX = -11.5f;
        posed.MaxX = 11.5f;
        posed.MinZ = -15.f;
        posed.Heads = 240;
        plan.Crowd.push_back( posed );
        plan.Crowd.push_back( Mob( -12.1f, 12.1f, -14.7f, kCrowdFrontZ, 0.f, 0.56f, 0.85f, 420 ) );
        plan.Bounds.Back = -17.f;
        plan.Bounds.Ceiling = 10.6f;
        plan.Bounds.HalfWidth = 12.5f;
        plan.Bounds.DeskZ = -13.f;
        plan.HazeScale = 1.05f;
        break;
    }
    case 2:
    {
        // The festival: a field full to the delay towers, thinning out past them into the dark.
        posed.MinX = -24.f;
        posed.MaxX = 24.f;
        posed.MinZ = -42.f;
        posed.Heads = 800;
        plan.Crowd.push_back( posed );
        plan.Crowd.push_back( Area( CrowdArea::Kind::Clear, -3.8f, 3.8f, -26.8f, -21.2f ) );
        for( float side : { -1.f, 1.f } )
        {
            for( float z : { -26.f, -40.f } )
            {
                plan.Crowd.push_back( Area( CrowdArea::Kind::Clear, side * 14.f - 0.7f, side * 14.f + 0.7f, z - 0.7f, z + 0.7f ) );
            }
        }
        plan.Crowd.push_back( Mob( -25.f, 25.f, -34.f, kCrowdFrontZ, 0.f, 0.66f, 0.8f, 900 ) );
        plan.Crowd.push_back( Mob( -28.f, 28.f, -50.f, -34.f, 0.f, 0.74f, 0.55f, 450 ) );
        plan.Crowd.push_back( Mob( -30.f, 30.f, -66.f, -50.f, 0.f, 0.85f, 0.32f, 250 ) );
        plan.Bounds.DeskZ = -24.f;
        plan.Bounds.Outdoor = true;
        plan.HazeScale = 0.45f;
        // Screens on towers flanking the stage.
        for( float side : { -1.f, 1.f } )
        {
            Screen screen;
            screen.Centre = Vector3( side * 17.f, 9.5f, 1.f );
            screen.Width = 8.f;
            screen.Height = 4.5f;
            screen.Yaw = side * 10.f;
            screen.Source = Screen::Feed::Stage;
            plan.Screens.push_back( screen );
        }
        break;
    }
    default:
    {
        // The arena: the floor full to the mixing desk and beyond, the stands up the back and
        // along the sides, aisles up the stands.
        plan.Crowd.push_back( posed );
        plan.Crowd.push_back( Area( CrowdArea::Kind::Clear, -3.6f, 3.6f, kArenaDeskZ - 2.6f, kArenaDeskZ + 2.6f ) );
        for( float x : { -14.f, -5.f, 5.f, 14.f } )
        {
            plan.Crowd.push_back( Area( CrowdArea::Kind::Clear, x - 0.5f, x + 0.5f, kArenaBackWallZ, kArenaStandsZ ) );
        }
        plan.Crowd.push_back( Mob( -14.8f, 14.8f, kArenaStandsZ + 0.6f, kCrowdFrontZ, 0.f, 0.62f, 0.8f, 900 ) );
        for( int tier = 0; tier < kArenaTiers; ++tier )
        {
            const float z0 = kArenaStandsZ - kArenaTierDepth * static_cast<float>( tier );
            plan.Crowd.push_back( Mob( -20.8f, 20.8f, z0 - kArenaTierDepth + 0.3f, z0 - 0.35f, kArenaTierRise * static_cast<float>( tier + 1 ), 0.66f, 0.72f - 0.06f * tier, 140 ) );
        }
        for( float side : { -1.f, 1.f } )
        {
            for( int tier = 0; tier < kArenaSideTiers; ++tier )
            {
                const float inner = kArenaSideStandsX + kArenaTierDepth * static_cast<float>( tier ) + 0.35f;
                const float outer = inner + kArenaTierDepth - 0.65f;
                plan.Crowd.push_back( Mob( side < 0.f ? -outer : inner, side < 0.f ? -inner : outer, kArenaStandsZ + 0.3f, -3.5f, kArenaTierRise * static_cast<float>( tier + 1 ), 0.66f, 0.6f, 80 ) );
            }
        }
        plan.Bounds.Back = kArenaBackWallZ;
        plan.Bounds.Ceiling = 18.f;
        plan.Bounds.HalfWidth = 21.f;
        plan.Bounds.DeskZ = kArenaDeskZ;
        // Screens either side of the stage, on posts.
        for( float side : { -1.f, 1.f } )
        {
            Screen screen;
            screen.Centre = Vector3( side * 14.f, 7.2f, 2.f );
            screen.Width = 6.f;
            screen.Height = 3.4f;
            screen.Yaw = side * 16.f;
            screen.Source = Screen::Feed::Stage;
            plan.Screens.push_back( screen );
        }
        break;
    }
    }
    return plan;
}


VenuePlan VenuePlan::Empty()
{
    VenuePlan plan;
    for( Spot& spot : plan.Members )
    {
        spot.Present = false;
    }
    plan.Lyrics.Present = false;
    plan.Screens.clear();
    plan.Crowd.clear();
    return plan;
}


const VenuePlan::Spot& VenuePlan::SpotOf( int inMember ) const
{
    return Members[static_cast<size_t>( std::clamp( inMember, 0, static_cast<int>( Members.size() ) - 1 ) )];
}


float VenuePlan::CrowdFront() const
{
    float front = -1e9f;
    for( const CrowdArea& area : Crowd )
    {
        // (A crowd filled from another edge, beside or behind the stage, isn't the front.)
        if( area.Type == CrowdArea::Kind::Posed && area.Front == CrowdArea::Edge::PlusZ ) front = std::max( front, area.MaxZ );
    }
    return front > -1e8f ? front : Stage.BarricadeZ - 0.8f;
}


VenuePlan::CrowdSize VenuePlan::SizeCrowd( int inCrowdSize ) const
{
    int posed = 0;
    int mobs = 0;
    for( const CrowdArea& area : Crowd )
    {
        if( area.Type == CrowdArea::Kind::Posed ) posed += std::max( area.Heads, 0 );
        else if( area.Type == CrowdArea::Kind::Mob ) mobs += std::max( area.Heads, 0 );
    }
    CrowdSize size;
    size.Posed = posed;
    if( inCrowdSize < 0 )
    {
        return size;
    }
    if( posed > 0 )
    {
        size.Posed = inCrowdSize;
        size.MobScale = std::clamp( static_cast<float>( inCrowdSize ) / static_cast<float>( posed ), 0.f, 4.f );
    }
    else if( mobs > 0 )
    {
        size.MobScale = std::clamp( static_cast<float>( inCrowdSize ) / static_cast<float>( mobs ), 0.f, 4.f );
    }
    return size;
}


float VenuePlan::CrowdArea::Depth() const
{
    return Front == Edge::PlusZ || Front == Edge::MinusZ ? MaxZ - MinZ : MaxX - MinX;
}


float VenuePlan::CrowdArea::HalfAcross() const
{
    return ( Front == Edge::PlusZ || Front == Edge::MinusZ ? MaxX - MinX : MaxZ - MinZ ) * 0.5f;
}


Vector3 VenuePlan::CrowdArea::Toward() const
{
    switch( Front )
    {
    case Edge::PlusX: return Vector3( 1.f, 0.f, 0.f );
    case Edge::MinusZ: return Vector3( 0.f, 0.f, -1.f );
    case Edge::MinusX: return Vector3( -1.f, 0.f, 0.f );
    default: return Vector3( 0.f, 0.f, 1.f );
    }
}


Vector3 VenuePlan::CrowdArea::At( float inDepth, float inAcross ) const
{
    // From the middle of the front edge, back along -Toward and across along its right
    // ((z, -x) of Toward: +x for a crowd facing +z).
    const Vector3 toward = Toward();
    const float midX = ( MinX + MaxX ) * 0.5f;
    const float midZ = ( MinZ + MaxZ ) * 0.5f;
    const float frontX = Front == Edge::PlusX ? MaxX : Front == Edge::MinusX ? MinX : midX;
    const float frontZ = Front == Edge::PlusZ ? MaxZ : Front == Edge::MinusZ ? MinZ : midZ;
    return Vector3( frontX - toward.x * inDepth + toward.z * inAcross, FloorY, frontZ - toward.z * inDepth - toward.x * inAcross );
}


float VenuePlan::CrowdArea::DepthOf( float inX, float inZ ) const
{
    const Vector3 front = At( 0.f, 0.f );
    const Vector3 toward = Toward();
    return ( front.x - inX ) * toward.x + ( front.z - inZ ) * toward.z;
}


float VenuePlan::CrowdArea::AcrossOf( float inX, float inZ ) const
{
    const Vector3 front = At( 0.f, 0.f );
    const Vector3 toward = Toward();
    return ( inX - front.x ) * toward.z - ( inZ - front.z ) * toward.x;
}


VenuePlan::CrowdArea::Edge VenuePlan::CrowdArea::EdgeFacing( float inYaw )
{
    float yaw = std::remainder( inYaw, 360.f );
    if( yaw >= -45.f && yaw <= 45.f ) return Edge::PlusZ;
    if( yaw > 45.f && yaw <= 135.f ) return Edge::PlusX;
    if( yaw < -45.f && yaw >= -135.f ) return Edge::MinusX;
    return Edge::MinusZ;
}


int VenuePlan::CrowdArea::RowCapacity( int inRows ) const
{
    if( inRows <= 0 )
    {
        return 0;
    }
    // As Crowd::BuildRows lays out rows that deep: a figure every kRowSpacing across, kRowDepth a
    // row, the spots taken thinning by thirds of the depth (0.95, 0.75, 0.5).
    const float span = std::min( static_cast<float>( inRows ) * kRowDepth, Depth() );
    if( !Plain() )
    {
        // With holes or an outline: the spots the rows would stand on that the area holds (the
        // grid LayRows walks).
        double held = 0.0;
        const float half = HalfAcross();
        for( int row = 0; static_cast<float>( row ) * kRowDepth < span - 1e-3f; ++row )
        {
            const float depth = static_cast<float>( row ) * kRowDepth;
            const double taken = depth < span * 0.3f ? 0.95 : depth < span * 0.65f ? 0.75 : 0.5;
            for( float x = -half; x <= half; x += kRowSpacing )
            {
                const Vector3 spot = At( depth, x );
                if( Holds( spot.x, spot.z ) ) held += taken;
            }
        }
        return static_cast<int>( std::lround( held ) );
    }
    const int perRow = static_cast<int>( std::floor( 2.f * HalfAcross() / kRowSpacing ) ) + 1;
    double taken = 0.0;
    for( int row = 0; static_cast<float>( row ) * kRowDepth < span - 1e-3f; ++row )
    {
        const float depth = static_cast<float>( row ) * kRowDepth;
        taken += depth < span * 0.3f ? 0.95 : depth < span * 0.65f ? 0.75 : 0.5;
    }
    return static_cast<int>( std::lround( taken * perRow ) );
}


std::vector<VenuePlan::CrowdArea> VenuePlan::CrowdArea::SplitFrontRows( const CrowdArea& inArea, int inRows )
{
    if( inRows <= 0 || inArea.Type != Kind::Mob )
    {
        return { inArea };
    }
    const float cut = std::min( static_cast<float>( inRows ) * kRowDepth, inArea.Depth() );
    CrowdArea posed = inArea;
    posed.Type = Kind::Posed;
    posed.Heads = std::min( std::max( inArea.Heads, 0 ), inArea.RowCapacity( inRows ) );
    posed.FrontHalfWidth = inArea.HalfAcross();
    posed.Widen = 0.f;
    posed.SurfFrom = std::max( std::min( inArea.Depth() - 1.f, 8.f ), cut );
    CrowdArea rest = inArea;
    rest.Heads = std::max( inArea.Heads, 0 ) - posed.Heads;
    switch( inArea.Front )
    {
    case Edge::PlusZ: posed.MinZ = inArea.MaxZ - cut; rest.MaxZ = posed.MinZ; break;
    case Edge::PlusX: posed.MinX = inArea.MaxX - cut; rest.MaxX = posed.MinX; break;
    case Edge::MinusZ: posed.MaxZ = inArea.MinZ + cut; rest.MinZ = posed.MaxZ; break;
    case Edge::MinusX: posed.MaxX = inArea.MinX + cut; rest.MinX = posed.MaxX; break;
    }
    // (Less than a row's depth left is no room for a mob.)
    if( rest.Heads <= 0 || rest.Depth() < kRowDepth * 0.5f )
    {
        return { posed };
    }
    return { posed, rest };
}


bool VenuePlan::CrowdArea::Holds( float inX, float inZ ) const
{
    if( Shaped && !Outline.Covers( inX, inZ ) )
    {
        return false;
    }
    for( const Footprint& hole : Holes )
    {
        if( hole.Covers( inX, inZ ) ) return false;
    }
    return true;
}


float VenuePlan::CrowdArea::OpenShare() const
{
    if( Plain() )
    {
        return 1.f;
    }
    // Cell centres on a grid of about 200 a side (no finer than 0.1 m).
    const float width = MaxX - MinX;
    const float depth = MaxZ - MinZ;
    if( width <= 0.f || depth <= 0.f )
    {
        return 0.f;
    }
    const float step = std::max( 0.1f, std::max( width, depth ) / 200.f );
    const int across = std::max( 1, static_cast<int>( std::ceil( width / step ) ) );
    const int back = std::max( 1, static_cast<int>( std::ceil( depth / step ) ) );
    int held = 0;
    for( int i = 0; i < across; ++i )
    {
        for( int j = 0; j < back; ++j )
        {
            const float x = MinX + ( static_cast<float>( i ) + 0.5f ) * width / static_cast<float>( across );
            const float z = MinZ + ( static_cast<float>( j ) + 0.5f ) * depth / static_cast<float>( back );
            if( Holds( x, z ) ) ++held;
        }
    }
    return static_cast<float>( held ) / static_cast<float>( across * back );
}


std::vector<VenuePlan::CrowdArea::RowSpot> VenuePlan::CrowdArea::LayRows( int inCount, uint32_t& ioSeed ) const
{
    // Rows from the front back, widening toward the back of the room (FrontHalfWidth, Widen) and
    // thinning out by thirds of the depth. (In the area's own frame: depth back from its Front
    // edge, across along it; +z and x in the rooms.)
    std::vector<RowSpot> spots;
    const float widest = HalfAcross();
    const float span = Depth();
    const bool plain = Plain();
    const int count = std::max( inCount, 0 );
    for( int row = 0; static_cast<float>( row ) * kRowDepth < span - 1e-3f && static_cast<int>( spots.size() ) < count; ++row )
    {
        const float depth = static_cast<float>( row ) * kRowDepth;
        const float halfWidth = std::min( widest, FrontHalfWidth + depth * Widen );
        const float density = depth < span * 0.3f ? 0.95f : depth < span * 0.65f ? 0.75f : 0.5f;
        for( float x = -halfWidth; x <= halfWidth && static_cast<int>( spots.size() ) < count; x += kRowSpacing )
        {
            ++ioSeed;
            if( VenueTiming::Noise( ioSeed, 1u ) > density )
            {
                continue;
            }
            if( !plain )
            {
                // (The place in the row, before its stray: a keep-out's margin takes the stray.)
                const Vector3 place = At( depth, x );
                if( !Holds( place.x, place.z ) ) continue;
            }
            RowSpot spot;
            spot.Feet = At( depth - ( VenueTiming::Noise( ioSeed, 3u ) - 0.5f ) * 0.3f, x + ( VenueTiming::Noise( ioSeed, 2u ) - 0.5f ) * 0.36f );
            spot.Depth = depth;
            spot.Seed = ioSeed;
            spots.push_back( spot );
        }
    }
    return spots;
}


std::vector<std::pair<Vector3, uint32_t>> VenuePlan::CrowdArea::MobSpots( uint32_t inFirstSeed, const std::function<bool( float, float )>& inTaken ) const
{
    // (z0 is the front edge, where the seed starts.)
    const float x0 = MinX;
    const float x1 = MaxX;
    const float z0 = MaxZ;
    const float z1 = MinZ;
    // (A scene's area could ask for none: the grid would never advance.)
    const float spacing = std::max( Spacing, 0.2f );
    const bool plain = Plain();
    std::vector<std::pair<Vector3, uint32_t>> spots;
    uint32_t seed = inFirstSeed;
    for( float z = std::max( z0, z1 ); z > std::min( z0, z1 ); z -= spacing * 1.1f )
    {
        for( float x = x0; x <= x1; x += spacing )
        {
            ++seed;
            const float fx = x + ( VenueTiming::Noise( seed, 22u ) - 0.5f ) * spacing * 0.6f * Scatter;
            const float fz = z + ( VenueTiming::Noise( seed, 23u ) - 0.5f ) * spacing * 0.5f * Scatter;
            if( VenueTiming::Noise( seed, 21u ) <= Density && ( plain || Holds( fx, fz ) ) && !( inTaken && inTaken( fx, fz ) ) )
            {
                spots.push_back( { Vector3( fx, 0.f, fz ), seed } );
            }
        }
    }
    return spots;
}


float VenuePlan::CrowdArea::SurfLane( float inFromDepth, float inToDepth, uint32_t inCount ) const
{
    // The first pick is the one every area had before DRU-71; the rest try again, the later ones
    // across the whole width, for a lane clear of the holes and inside the outline from end to end
    // (swaying 0.6 m either side of it; sampled every 0.25 m along and 0.3 m across). None clear:
    // the one that is clear the furthest.
    const float near = std::min( 8.f, HalfAcross() * 2.f );
    const auto lane = [&]( uint32_t inTry ) {
        const float width = inTry < 6u ? near : HalfAcross() * 2.f;
        return ( VenueTiming::Noise( inCount, 99u + inTry ) - 0.5f ) * width;
    };
    if( Plain() )
    {
        return lane( 0u );
    }
    const float from = std::min( inFromDepth, inToDepth );
    const float to = std::max( inFromDepth, inToDepth );
    float best = lane( 0u );
    int bestHeld = -1;
    for( uint32_t attempt = 0; attempt < 16u; ++attempt )
    {
        const float across = lane( attempt );
        int held = 0;
        int samples = 0;
        for( float depth = from; depth <= to + 1e-3f; depth += 0.25f )
        {
            for( float sway : { -0.6f, -0.3f, 0.f, 0.3f, 0.6f } )
            {
                // (Past the front edge, toward the barricade, the outline doesn't reach: only the
                // holes count there.)
                const Vector3 point = At( depth, across + sway );
                bool clear = !Shaped || depth < 0.f || Outline.Covers( point.x, point.z );
                for( const Footprint& hole : Holes )
                {
                    clear = clear && !hole.Covers( point.x, point.z );
                }
                held += clear ? 1 : 0;
                ++samples;
            }
        }
        if( held == samples )
        {
            return across;
        }
        if( held > bestHeld )
        {
            bestHeld = held;
            best = across;
        }
    }
    return best;
}


bool VenuePlan::Footprint::Frame( float inX, float inZ, float& outU, float& outV ) const
{
    // Solve (inX, inZ) - Centre = u HalfU + v HalfV in the xz plane.
    const float det = HalfU.x * HalfV.z - HalfV.x * HalfU.z;
    if( std::fabs( det ) < 1e-8f )
    {
        return false;
    }
    const float dx = inX - Centre.x;
    const float dz = inZ - Centre.z;
    outU = ( dx * HalfV.z - HalfV.x * dz ) / det;
    outV = ( HalfU.x * dz - dx * HalfU.z ) / det;
    return true;
}


bool VenuePlan::Footprint::Covers( float inX, float inZ ) const
{
    float u = 0.f;
    float v = 0.f;
    if( !Frame( inX, inZ, u, v ) )
    {
        return false;
    }
    return Form == Shape::Round ? u * u + v * v <= 1.f : std::fabs( u ) <= 1.f && std::fabs( v ) <= 1.f;
}


void VenuePlan::Footprint::Bounds( float& outMinX, float& outMaxX, float& outMinZ, float& outMaxZ ) const
{
    // A box reaches its corners; an ellipse Centre + HalfU cos t + HalfV sin t reaches
    // sqrt(HalfU.x^2 + HalfV.x^2) along x.
    const float x = Form == Shape::Round ? std::hypot( HalfU.x, HalfV.x ) : std::fabs( HalfU.x ) + std::fabs( HalfV.x );
    const float z = Form == Shape::Round ? std::hypot( HalfU.z, HalfV.z ) : std::fabs( HalfU.z ) + std::fabs( HalfV.z );
    outMinX = Centre.x - x;
    outMaxX = Centre.x + x;
    outMinZ = Centre.z - z;
    outMaxZ = Centre.z + z;
}


Vector3 VenuePlan::Footprint::PushOut( float inX, float inZ, float inClearance ) const
{
    float u = 0.f;
    float v = 0.f;
    if( !Covers( inX, inZ ) || !Frame( inX, inZ, u, v ) )
    {
        return Vector3( inX, 0.f, inZ );
    }
    const float lengthU = std::max( std::hypot( HalfU.x, HalfU.z ), 1e-4f );
    const float lengthV = std::max( std::hypot( HalfV.x, HalfV.z ), 1e-4f );
    if( Form == Shape::Round )
    {
        // Out along its own radius, to the rim and the clearance past it.
        const float r = std::sqrt( u * u + v * v );
        if( r < 1e-5f )
        {
            u = 1.f;
            v = 0.f;
        }
        else
        {
            u /= r;
            v /= r;
        }
        const float grow = 1.f + inClearance / std::min( lengthU, lengthV );
        u *= grow;
        v *= grow;
    }
    else if( ( 1.f - std::fabs( u ) ) * lengthU <= ( 1.f - std::fabs( v ) ) * lengthV )
    {
        // Out through the nearer side.
        u = ( u < 0.f ? -1.f : 1.f ) * ( 1.f + inClearance / lengthU );
    }
    else
    {
        v = ( v < 0.f ? -1.f : 1.f ) * ( 1.f + inClearance / lengthV );
    }
    return Vector3( Centre.x + u * HalfU.x + v * HalfV.x, 0.f, Centre.z + u * HalfU.z + v * HalfV.z );
}


VenuePlan::Footprint VenuePlan::Footprint::Grown( float inMargin ) const
{
    // (Each half-axis longer by the margin: exact for a box, a little short of a true offset for
    // a long thin ellipse. A flat axis, a wall of no depth, grows square to the other.)
    Footprint grown = *this;
    const auto grow = [inMargin]( Vector3& ioHalf, const Vector3& inOther ) {
        const float length = std::hypot( ioHalf.x, ioHalf.z );
        if( length > 1e-6f )
        {
            const float scale = std::max( length + inMargin, 0.f ) / length;
            ioHalf.x *= scale;
            ioHalf.z *= scale;
            return;
        }
        const float other = std::hypot( inOther.x, inOther.z );
        if( other > 1e-6f && inMargin > 0.f )
        {
            ioHalf = Vector3( -inOther.z / other * inMargin, 0.f, inOther.x / other * inMargin );
        }
    };
    grow( grown.HalfU, HalfV );
    grow( grown.HalfV, HalfU );
    return grown;
}


Vector3 VenuePlan::MemberCentre() const
{
    Vector3 sum( 0.f, 0.f, 0.f );
    int count = 0;
    for( const Spot& spot : Members )
    {
        if( !spot.Present ) continue;
        sum = sum + spot.Feet;
        ++count;
    }
    return count > 0 ? sum * ( 1.f / static_cast<float>( count ) ) : sum;
}


Vector3 VenuePlan::TurnWith( int inMember, const Vector3& inPoint ) const
{
    const Spot& spot = SpotOf( inMember );
    if( spot.Yaw == 180.f )
    {
        return inPoint;
    }
    return spot.Feet + TurnOffset( inMember, inPoint - spot.Feet );
}


Vector3 VenuePlan::TurnOffset( int inMember, const Vector3& inOffset ) const
{
    const float turn = SpotOf( inMember ).Yaw - 180.f;
    if( turn == 0.f )
    {
        return inOffset;
    }
    // About +y: +z toward +x for a positive turn (as Transform's yaw).
    const float angle = turn * kPi / 180.f;
    const float c = std::cos( angle );
    const float s = std::sin( angle );
    return Vector3( inOffset.x * c + inOffset.z * s, inOffset.y, -inOffset.x * s + inOffset.z * c );
}


float VenuePlan::RoomYaw( int inMember )
{
    // As ForStyle: the keyboard player (member 4) angles in toward the band from their corner.
    return inMember == 4 ? 155.f : 180.f;
}


float VenuePlan::TurnFromRoom( int inMember ) const
{
    const float turn = std::remainder( SpotOf( inMember ).Yaw - RoomYaw( inMember ), 360.f );
    return turn <= -180.f ? turn + 360.f : turn;
}


float VenuePlan::CameraSpot::ScaleOf( Transform& inMarker )
{
    const Vector3 scale = inMarker.GetWorldScale();
    return std::max( { std::fabs( scale.x ), std::fabs( scale.y ), std::fabs( scale.z ) } );
}


Vector3 VenuePlan::CameraSpot::RolledUp( const Vector3& inForward, float inRoll )
{
    const float length = inForward.Length();
    const Vector3 ahead = length > 1e-6f ? inForward * ( 1.f / length ) : Vector3( 0.f, 0.f, 1.f );
    // The camera's right (venue +x for one looking along +z) and its level up.
    Vector3 right = Vector3::Up.Cross( ahead );
    if( right.Length() < 1e-4f )
    {
        // Straight up or down: as a camera facing +z tipped back or forward (as the director's
        // steep shots), the crowd's side (-z) the top looking up, upstage (+z) looking down.
        right = Vector3( 1.f, 0.f, 0.f );
    }
    right = right.Normalized();
    const Vector3 up = ahead.Cross( right ).Normalized();
    if( inRoll == 0.f )
    {
        return up;
    }
    // Tipped to its right: the top of the camera leans toward its right.
    const float angle = inRoll * kPi / 180.f;
    return ( up * std::cos( angle ) + right * std::sin( angle ) ).Normalized();
}


bool VenuePlan::CameraSpot::Shown( bool inPendingChanges ) const
{
    if( !Marker )
    {
        return true;
    }
    const VenueCameraSpot* spot = Marker->TryGetComponent<VenueCameraSpot>();
    if( spot && !spot->IsEnabled() ) return false;
    Transform* transform = Marker->TryGetComponent<Transform>();
    if( !VenueDisplay::Active( Marker, inPendingChanges ) ) return false;
    return RestScale <= 0.f || !transform || ScaleOf( *transform ) >= RestScale * 0.5f;
}
