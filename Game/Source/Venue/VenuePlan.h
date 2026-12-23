#pragma once
#include "ECS/EntityHandle.h"
#include "Math/Vector3.h"
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

class Transform;

// The venue's floor plan at run time (Docs/Venue-and-Band.md): where the band stands and faces,
// the stage's size, where the crowd fills the floor, the room the cameras work in, the screens,
// and which of the built-in pieces go up. VenueShow builds the show from one, and everything that
// places something belonging to a member (body, instrument, kit, mic stand, follow spot, the
// director's shots of them) reads it, so moving a spot here moves all of it. ForStyle gives the
// three procedural rooms (VenueLayout's numbers); a scene venue fills one from its markers.
//
// Venue space, as VenueLayout: metres, +x the crowd's right, +y up, +z from the crowd toward the
// back wall; the crowd at z < 0 facing +z, the band facing -z.
struct VenuePlan
{
    // Where one member stands, in VenueData::Member order (drums, guitar, bass, vocals, keys).
    struct Spot
    {
        Vector3 Feet;
        // The member's yaw (degrees about +y). Their own front is their +z, so 180 faces the
        // crowd. The drum kit is built as one unit in the drummer's frame (Band's kStrike) and
        // turns with it.
        float Yaw = 180.f;
        float SeatHeight = 0.f;
        float WindExposure = 1.f;
        // VenueSpot's: planted wide with nowhere to walk; the amp, wedges and mic stand.
        bool PowerStance = false;
        bool Gear = true;
        // VenueSpot's steering wheel (performer space); a zero radius has none.
        Vector3 Wheel;
        Vector3 WheelAxis{ 0.f, 0.5f, -0.87f };
        float WheelRadius = 0.f;
        // VenueSpot's: at a desk or console, hands on the scene's VenueHold markers.
        bool Station = false;
        // False: nobody stands here. No body, instrument, follow spot or shot of the spot.
        bool Present = true;
    };

    // The stage: a deck Height high from its front edge (z 0) back to the back wall, the drum
    // riser centre back, the overhead truss, and the barricade the photo pit runs behind.
    struct StageDims
    {
        float Height = 1.2f;
        float HalfWidth = 9.f;
        float Depth = 10.f;
        float BackWallZ = 10.6f;
        float RiserHeight = 0.6f;
        float RiserZ = 6.6f;
        float TrussHeight = 9.5f;
        float BarricadeZ = -1.6f;
    };

    // A shape on the floor seen from above (DRU-71): the floor a crowd keeps off (a scene's
    // VenueCrowdKeepOut), or a crowd area's own outline when it isn't its rectangle. The points
    // Centre + u HalfU + v HalfV (venue xz; y unused) with u and v in [-1, 1] (Box) or
    // u^2 + v^2 <= 1 (Round, an ellipse). The half-axes need not be square to each other: a marker
    // under a sheared parent stays the shape it is drawn as from above. Bottom and Top: the floor
    // heights it cuts (a crowd area whose FloorY lies between them).
    struct Footprint
    {
        enum class Shape : int { Box = 0, Round };
        Shape Form = Shape::Box;
        Vector3 Centre{ 0.f, 0.f, 0.f };
        Vector3 HalfU{ 0.5f, 0.f, 0.f };
        Vector3 HalfV{ 0.f, 0.f, 0.5f };
        float Bottom = -1e9f;
        float Top = 1e9f;

        bool Covers( float inX, float inZ ) const;
        bool CutsFloor( float inY ) const { return inY >= Bottom && inY <= Top; }
        // Its bounds in venue x and z.
        void Bounds( float& outMinX, float& outMaxX, float& outMinZ, float& outMaxZ ) const;
        // The nearest point (venue xz, y 0) inClearance metres outside it; inX, inZ unchanged
        // when they are outside already.
        Vector3 PushOut( float inX, float inZ, float inClearance ) const;
        // The same shape inMargin metres bigger on every side.
        Footprint Grown( float inMargin ) const;
        // Where inX, inZ is in its frame (u, v); false when it is flat (no area).
        bool Frame( float inX, float inZ, float& outU, float& outV ) const;
    };

    // A rectangle of floor (axis aligned in venue xz, MinZ the back, MaxZ the edge nearest the
    // stage) the crowd fills, or keeps clear.
    struct CrowdArea
    {
        // Posed: the full figures (Crowd::Build), in rows from MaxZ back to MinZ, narrow at the
        // front (FrontHalfWidth either side of the middle) and widening by Widen a metre back, to
        // the rectangle's width. Mob: the cheap figures (Crowd::AddMob), on a grid Spacing apart
        // with Density of its spots taken. Clear: floor neither fills (a desk, an aisle, a tower).
        enum class Kind : int { Posed = 0, Mob, Clear };
        Kind Type = Kind::Mob;
        float MinX = 0.f;
        float MaxX = 0.f;
        float MinZ = 0.f;
        float MaxZ = 0.f;
        float FloorY = 0.f;            // the height they stand at (a tier of seating)
        int Heads = 0;                 // at a full house; --crowd-size scales them all
        float Spacing = 0.62f;         // Mob
        float Density = 0.8f;          // Mob
        float FrontHalfWidth = 7.5f;   // Posed
        bool DanceFloor = false;
        float Widen = 0.35f;           // Posed
        // Which way they face: Yaw (degrees, 0 faces +z), then turned Turn of the way toward
        // Focus (venue xz), the singer's spot for those off to the side.
        float Yaw = 0.f;
        float Turn = 0.8f;
        Vector3 Focus{ 0.f, 0.f, 4.f };
        // Mob: how far each figure strays from its grid spot, as a share of the usual stray.
        float Scatter = 1.f;
        // The edge the posed rows fill from and the crowd surfer is carried toward: +z (MaxZ) in
        // the rooms and by default; a scene's area can take the edge it faces (VenueCrowdArea).
        enum class Edge : int { PlusZ = 0, PlusX, MinusZ, MinusX };
        Edge Front = Edge::PlusZ;
        // How far back from the front the crowd surfer goes up (metres; 0: the rooms' rule, the
        // back of the posed rows but no further than z -12). The posed front rows of a mob set
        // it, so the surfer is carried in over the mob behind them.
        float SurfFrom = 0.f;

        // The area's own frame, from its Front edge: Depth back from the edge, Across along it
        // (positive to the right of someone facing the edge; +x for PlusZ). At is the point (at
        // FloorY) depth metres back from the middle of the edge and across along it; DepthOf and
        // AcrossOf take a venue x, z back to them.
        float Depth() const;
        float HalfAcross() const;
        Vector3 Toward() const;
        Vector3 At( float inDepth, float inAcross ) const;
        float DepthOf( float inX, float inZ ) const;
        float AcrossOf( float inX, float inZ ) const;
        // The edge a crowd facing inYaw (degrees, 0 +z, 90 +x) looks over: the nearest of the four.
        static Edge EdgeFacing( float inYaw );
        // How deep one posed row is (Crowd::BuildRows), and how far apart its people stand.
        static constexpr float kRowDepth = 0.64f;
        static constexpr float kRowSpacing = 0.58f;
        // About how many posed figures inRows rows of this area hold: its first rows thick, the
        // way Crowd::BuildRows lays them out.
        int RowCapacity( int inRows ) const;
        // A Mob area whose first inRows rows from its Front edge are posed (VenueCrowdArea's
        // PosedRows): those rows as a Posed area holding what they take of the heads (at most
        // RowCapacity), then the rest of the rectangle as the Mob it was, with the heads left.
        // inRows <= 0 or a Posed area: the area unchanged. Rows that take the whole area leave no
        // mob.
        static std::vector<CrowdArea> SplitFrontRows( const CrowdArea& inArea, int inRows );

        // DRU-71: the floor inside the rectangle nobody stands on. Shaped: the area is its
        // Outline (a scene marker's own turned rectangle, or the oval in it) rather than the whole
        // rectangle around it. Holes: the keep-outs over its floor (VenueCrowdKeepOut). A plain
        // area (neither) lays out exactly as before them.
        bool Shaped = false;
        Footprint Outline;
        std::vector<Footprint> Holes;
        bool Plain() const { return !Shaped && Holes.empty(); }
        // Someone may stand at inX, inZ: inside the outline (when Shaped) and in no hole. It does
        // not test the rectangle (the crowd surfer is carried on past a posed area's back).
        bool Holds( float inX, float inZ ) const;
        // The share of the rectangle (0..1) Holds, sampled on a fixed grid (1 when Plain).
        float OpenShare() const;

        // The posed rows' spots, as Crowd::BuildRows stands its figures: inCount at most, from
        // the Front edge back, each with its depth and the seed its looks come from (ioSeed runs
        // on across areas). A spot whose place in the rows the area doesn't hold stays empty.
        struct RowSpot
        {
            Vector3 Feet;
            float Depth = 0.f;
            uint32_t Seed = 0;
        };
        std::vector<RowSpot> LayRows( int inCount, uint32_t& ioSeed ) const;
        // A Mob's spots before it is thinned to its count (Crowd::AddMob): its grid from the +z
        // edge back, a spot taken by Density, the area holding it and inTaken (the floor already
        // stood on) false. Each with the seed its looks come from.
        std::vector<std::pair<Vector3, uint32_t>> MobSpots( uint32_t inFirstSeed, const std::function<bool( float, float )>& inTaken ) const;
        // Where across the crowd surfer is carried from inFromDepth to inToDepth on their
        // inCount-th trip: at random, but along a lane the area holds the whole way when it has
        // one (the same lane for the same trip).
        float SurfLane( float inFromDepth, float inToDepth, uint32_t inCount ) const;
    };

    // The room the cameras work in (Director::Room): every shot stays inside it. Back is the back
    // wall's z, Ceiling the lowest thing overhead, HalfWidth the side walls, DeskZ the mixing desk
    // the long lens shoots from. An open-air venue leaves the defaults.
    struct Room
    {
        float Back = -1000.f;
        float Ceiling = 1000.f;
        float HalfWidth = 30.f;
        float DeskZ = -22.f;
        bool Outdoor = false;
    };

    // A screen showing a feed: a plane Width x Height centred at Centre, facing the crowd (-z)
    // turned by Yaw, in a black frame. Program: the main camera's shot (Director::kProgramTexture);
    // Stage: the close-up feed (Director::kFeedTexture). Seams: an LED wall built of panels, the
    // dressing (StageSet) draws the seams a metre apart.
    struct Screen
    {
        enum class Feed : int { Program = 0, Stage };
        Vector3 Centre;
        float Width = 12.f;
        float Height = 6.f;
        float Yaw = 0.f;
        Feed Source = Feed::Program;
        bool Seams = false;
        // HDR multiplier on the picture's light.
        float Emissive = 2.2f;
    };

    // The karaoke band (LyricBoard): Width wide, centred at Centre, facing the crowd (-z) turned
    // by Yaw, as a Screen faces.
    struct LyricBand
    {
        bool Present = true;
        Vector3 Centre;
        float Width = 11.f;
        float Yaw = 0.f;
    };

    // A camera position of the venue's own (a scene's VenueCameraSpot) the director cuts to: the
    // eye and the way it looks (venue space), its vertical field of view, and the kind of shot it
    // is for. Wide, Desk and Crane spots take the place of the director's own wides, crane and
    // long lens; Close and Custom ones are extra cuts.
    struct CameraSpot
    {
        enum class Kind : int { Wide = 0, Desk, Crane, Close, Custom };
        Vector3 Eye;
        Vector3 Forward{ 0.f, 0.f, 1.f };
        float FieldOfView = 55.f;
        Kind Shot = Kind::Wide;
        std::string Tag;
        // Degrees rolled about Forward (VenueCameraSpot::Roll): positive tips the camera to its
        // right. 0 keeps the picture level.
        float Roll = 0.f;
        // The marker it was read from, and the size that marker was carried at then (its world
        // scale's largest axis; VenueScene::Collect). A place that isn't on show is scaled away
        // (a story group hidden by VenueShow::UpdateStory, a VenueMood prop), and its spots with it.
        // A spot with no marker (a plan built in code) is always there.
        EntityHandle Marker;
        float RestScale = 0.f;
        // False while the spot's marker is scaled to under half that size: the director treats
        // the spot as absent (it films a place that isn't there).
        bool Shown() const;
        // The size a marker is carried at: its world scale's largest axis.
        static float ScaleOf( Transform& inMarker );
        // The camera's up when it looks along inForward rolled inRoll degrees (positive: tipped to
        // its right). World up, kept square to inForward; looking straight up, -z (the crowd's
        // side) at 0, and +z looking straight down.
        static Vector3 RolledUp( const Vector3& inForward, float inRoll );
    };

    // The procedural room this plan dresses as (VenueShow::Style as an int): BuildRoom's
    // geometry, StageSet's room extras and barricade, StageFx's fireworks and confetti.
    int Style = 0;
    std::array<Spot, 5> Members;
    StageDims Stage;
    // In build order: every Posed area, then every Clear area, then every Mob area in turn.
    std::vector<CrowdArea> Crowd;
    // The floor a scene's crowd keeps off (VenueCrowdKeepOut, grown by its margin): each is also a
    // hole in every crowd area it overlaps, and the director keeps its cameras out of them.
    std::vector<Footprint> KeepOuts;
    Room Bounds;
    std::vector<Screen> Screens;
    LyricBand Lyrics;
    // How thick the haze hangs (StageLights::SetHazeScale): less of it out of doors.
    float HazeScale = 1.f;
    // The venue's own camera positions (none in the procedural rooms).
    std::vector<CameraSpot> Cameras;
    // How far this stage sits from the procedural rooms' (the members' middle against theirs):
    // the director's framings placed for those rooms move with it. Zero in the rooms.
    Vector3 ShotOffset{ 0.f, 0.f, 0.f };
    // The room's look. Background: the main camera's clear colour indoors, which also sets the
    // renderer's ambient light. FogColor: the light the fog scatters. Out of doors, the night
    // sky's hour, how bright its moon is and how much of it is cloud (0: no cloud pass).
    Vector3 Background{ 0.f, 0.f, 0.f };
    Vector3 FogColor{ 0.01f, 0.01f, 0.015f };
    // VenueInfo overrides, each negative to keep the room or show default.
    float FogStartDistance = -1.f;
    float FogMaxOpacity = -1.f;
    // Stops on every shot's exposure (VenueInfo::Exposure; Director::ApplyGrade). 0 in the rooms.
    float Exposure = 0.f;
    float SkyTime = 22.f;
    float MoonBrightness = 1.f;
    float CloudCoverage = 0.25f;
    // The show's haze from the froxel grid instead of the march (VenueInfo::HazeFroxels, DRU-78).
    bool HazeFroxels = false;
    // Who films the live show (VenueInfo::FootageKind as an int): 0 the crew; 1 camcorders, 2 flip
    // phones, 3 both, held by guests at the venue's guest/ camera spots (Director, "Found footage").
    int Footage = 0;
    // How the picture is drawn (VenueInfo::PictureKind as an int): 0 as shot, 1 as text (the
    // Ascii post graph; Director::ApplyVideo).
    int Picture = 0;
    // The venue is on the move (VenueInfo::Ride): how hard the cameras take the road, and the
    // story flag that ends it (empty: never).
    float Ride = 0.f;
    std::string RideUntil;
    // One airflow across the stage. Velocity points downwind in venue metres per second.
    struct WindSettings
    {
        Vector3 Velocity;
        float Gust = 0.f;
        std::string From;
        std::string Until;

        // Sample on the song clock. Without a story all flags are unset.
        Vector3 Sample( double inSeconds, const std::function<bool( const std::string& )>& inFlagSet = {} ) const;
    };
    WindSettings Wind;
    // What a desaturating look leaves in colour (VenueInfo::KeepRed...): x reds, y blues, z how
    // far the reds reach into fire; and the story flags between which it keeps all three.
    Vector3 ColorKeep = Vector3( 0.f, 0.f, 0.f );
    std::string LightsFrom;
    std::string LightsUntil;
    // A chart without looks gets the concert look in its quiet sections (VenueInfo::QuietLook).
    bool QuietLook = true;
    // The venue's name, for the logs (a scene's VenueInfo; the rooms leave it empty).
    std::string Name;

    // Which built-in pieces go up. Stage: the deck, riser, back wall and speaker stacks. Set: the
    // dressing (StageSet). Rig: the light rig (StageLights; without it a soft key light). Fx: the
    // effects (StageFx). Crowd: the audience. Room: the procedural room around it all (Style's).
    bool BuildStage = true;
    bool BuildSet = true;
    bool BuildRig = true;
    bool BuildFx = true;
    bool BuildCrowd = true;
    bool BuildRoom = true;

    // One of the three procedural rooms (VenueShow::Style as an int), as they have always been.
    static VenuePlan ForStyle( int inStyle );
    // Nothing placed yet: no members, no lyric band, no screens, no crowd (a scene's markers fill
    // it in). A default VenuePlan has every member present at the origin.
    static VenuePlan Empty();

    bool HasMember( int inMember ) const { return inMember >= 0 && inMember < static_cast<int>( Members.size() ) && Members[inMember].Present; }
    // A member's spot (clamped to the five), present or not.
    const Spot& SpotOf( int inMember ) const;
    // What --crowd-size N (< 0: not given) makes of this crowd: the posed figures Crowd::Build
    // lays out, and the scale on every Mob area's heads (VenueShow::FillHouse). N counts the posed
    // figures when the plan has any (the rooms' front rows, a scene's Posed areas), the mobs
    // scaling with them; in a crowd of mobs alone N counts everyone. At most four times the plan.
    struct CrowdSize
    {
        int Posed = 0;
        float MobScale = 1.f;
    };
    CrowdSize SizeCrowd( int inCrowdSize ) const;
    // The front of the crowd (venue z): the nearest Posed area's front edge, else just behind
    // the barricade.
    float CrowdFront() const;
    // The middle of the present members' feet (the stage's centre as the band stands on it).
    Vector3 MemberCentre() const;
    // A point given in the frame a member facing the crowd (Yaw 180) would have, turned with
    // that member's own yaw about their feet: inPoint unchanged at Yaw 180.
    Vector3 TurnWith( int inMember, const Vector3& inPoint ) const;
    // An offset (a direction, or a camera's place from its subject) given in that frame, turned
    // with the member's yaw: inOffset unchanged at Yaw 180.
    Vector3 TurnOffset( int inMember, const Vector3& inOffset ) const;
    // The yaw the procedural rooms give a member (ForStyle): 180, the keyboard player 155.
    static float RoomYaw( int inMember );
    // How far a member's spot is turned from their yaw in the rooms (degrees about +y, + toward
    // +x as Transform's yaw): what the dressing laid out by hand for the rooms (StageSet) turns
    // by to stay with them. 0 in the rooms.
    float TurnFromRoom( int inMember ) const;
};
