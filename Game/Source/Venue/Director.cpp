#include "Venue/Director.h"
#include "Venue/Band.h"
#include "Venue/FinaleCamera.h"
#include "Venue/VenueLayout.h"
#include "Venue/VenuePlan.h"
#include "Venue/VenueTiming.h"
#include "Components/Camera.h"
#include "Components/Graphics/PostProcess.h"
#include "Components/Lighting/Light.h"
#include "Config/GameSettings.h"
#include "Components/Transform.h"
#include <array>
#include "Core/CommandLine.h"
#include "Engine/World.h"
#include "Engine/PlayerSettings.h"
#include "CLog.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <sstream>

namespace
{
    constexpr float kPi = 3.14159265f;
    constexpr float kArrivalInterval = 1.05f;
    // The end of the arrival walk, a documentary operator spotting the band: they stop, whip the
    // camera round onto the band and crash-zoom in, overshooting and hunting back, then hold it.
    constexpr float kArrivalSettle = 0.2f;  // stopped, still looking where they were walking
    constexpr float kArrivalWhip = 0.35f;   // the pan onto the band
    constexpr float kArrivalZoomStart = kArrivalSettle + kArrivalWhip * 0.55f;  // from partway through the pan
    constexpr float kArrivalZoomPeak = 0.4f;   // the zoom's overshoot, from its start
    constexpr float kArrivalOvershoot = 0.12f; // how far past (of the zoom, in log space)
    constexpr float kArrivalHold = 1.5f;       // after the peak: the pull back, the hunt, the hold
    constexpr float kArrivalTail = kArrivalZoomStart + kArrivalZoomPeak + kArrivalHold;
    // In a story: how far out of the middle a group shot turns the band (a share of the 60% a
    // one-member shot turns its subject: the kit, at their middle, clear of the highway), and how
    // short a chart cut next to a story shot can be before it is a flash and is left out.
    constexpr float kStoryGroupLead = 0.8f;
    constexpr double kStoryCutGuard = 1.2;
    constexpr float kOwnCutGuard = 2.f;
    constexpr const char* kFinaleLook = "finale";
    constexpr const char* kTapeLook = "finale_tape";
    // A cut's name while its camera spot isn't on show and its plain shot is taken instead.
    constexpr const char* kHiddenSpotSuffix = " (spot hidden)";
    // The lens's stops for a close subject, at their most (Director::ApplyFocus).
    constexpr float kCloseStops = 1.1f;
    // The glow on a close subject (Director::CloseGlowFor): the picture's height at the nearest
    // member, in metres, where the glow starts to come down (they stand a fifth of the frame tall)
    // and where it is all the way down (they fill it); then how much of the glow that takes off,
    // and how far it raises the glow's threshold.
    constexpr float kCloseGlowFrom = 10.f;
    constexpr float kCloseGlowFull = 2.f;
    constexpr float kCloseGlowCut = 0.7f;
    constexpr float kCloseGlowLift = 0.8f;

    bool StartsWith( const std::string& inText, const char* inPrefix )
    {
        return inText.rfind( inPrefix, 0 ) == 0;
    }

    int MemberFromLetter( char inLetter )
    {
        switch( inLetter )
        {
        case 'd': return VenueData::Drums;
        case 'g': return VenueData::Guitar;
        case 'b': return VenueData::Bass;
        case 'v': return VenueData::Vocals;
        case 'k': return VenueData::Keys;
        default: return -1;
        }
    }

    int MemberFromWord( const std::string& inWord )
    {
        if( inWord == "drums" ) return VenueData::Drums;
        if( inWord == "guitar" ) return VenueData::Guitar;
        if( inWord == "bass" ) return VenueData::Bass;
        if( inWord == "vocals" ) return VenueData::Vocals;
        if( inWord == "keys" ) return VenueData::Keys;
        return -1;
    }

    std::vector<std::string> Split( const std::string& inText, char inSeparator )
    {
        std::vector<std::string> parts;
        std::stringstream stream( inText );
        std::string part;
        while( std::getline( stream, part, inSeparator ) )
        {
            if( !part.empty() ) parts.push_back( part );
        }
        return parts;
    }

    Vector3 Lerp( const Vector3& inA, const Vector3& inB, float inT )
    {
        return inA + ( inB - inA ) * inT;
    }

    // Smooth repeatable noise in [-1, 1] along a line: a wandering value, not a swinging one.
    float Wander( float inT, uint32_t inSeed )
    {
        const float whole = std::floor( inT );
        const float t = VenueTiming::Smooth( inT - whole );
        const uint32_t cell = static_cast<uint32_t>( static_cast<int32_t>( whole ) );
        const float a = VenueTiming::Noise( cell, inSeed );
        const float b = VenueTiming::Noise( cell + 1u, inSeed );
        return ( a + ( b - a ) * t ) * 2.f - 1.f;
    }

    Vector3 Orbit( const Vector3& inEye, const Vector3& inTarget, float inDegrees )
    {
        const float angle = inDegrees * kPi / 180.f;
        const Vector3 offset = inEye - inTarget;
        const float c = std::cos( angle );
        const float s = std::sin( angle );
        return inTarget + Vector3( offset.x * c - offset.z * s, offset.y, offset.x * s + offset.z * c );
    }
}


void Director::Clear()
{
    if( m_main ) m_main->MarkForDelete();
    if( m_feed ) m_feed->MarkForDelete();
    if( m_program ) m_program->MarkForDelete();
    if( m_light ) m_light->MarkForDelete();
    m_light = {};
    m_main = {};
    m_feed = {};
    m_program = {};
    m_cuts.clear();
    m_looks.clear();
    m_beats.clear();
    m_world = nullptr;
    m_band = nullptr;
    m_plan = VenuePlan();
    m_arrival.clear();
    m_peakSpots.clear();
    m_ownWides.clear();
    m_storyShots.clear();
    m_finale = {};
    m_accentPhase = -1.f;
    m_arrivalElapsed = -1.f;
    m_shotName.clear();
    m_lookName.clear();
    m_rateCue = -2;
    m_rate = 0.f;
    m_feedSince = -100.0;
    m_framedCut = -2;
    m_framedShot.clear();
    m_surferUp = false;
    m_moveTime = 0.f;
    m_hype = 0.f;
    m_kick = 0.f;
    m_bigStart = -1000.0;
    m_bigEnd = -1000.0;
    m_focus = 8.f;
    m_blur = 0.f;
    m_closeGlow = 0.f;
    m_footage = 0;
    m_spotDevice.clear();
    m_whiteBalance = 0.f;
    m_whiteBalanceTarget = 0.f;
    m_hunt = 0.f;
    m_grainFrame = -1;
    m_clipStart = 0.0;
    m_pictureOff = -1.f;
    m_lensDegrees = 0.f;
    m_hole = LensHole();
}


void Director::FollowSurfer( bool inUp, const Vector3& inPosition )
{
    if( inUp && !m_surferUp )
    {
        // Across the room from where they go up, so the shot looks over the crowd at them.
        m_surferSide = inPosition.x > 0.f ? -1.f : 1.f;
    }
    m_surferUp = inUp;
    m_surferPosition = inPosition;
}


void Director::Build( World& inWorld, const VenuePlan& inPlan, const VenueData& inVenue, const std::vector<BeatData>& inBeats, float inBpm, float inSongLength, bool inMusicVideo, const Band* inBand )
{
    Clear();
    m_world = &inWorld;
    m_band = inBand;
    m_plan = inPlan;
    auto& cameras = m_plan.Cameras;
    auto firstArrival = std::stable_partition( cameras.begin(), cameras.end(), []( const VenuePlan::CameraSpot& s ) {
        return s.Shot != VenuePlan::CameraSpot::Kind::Custom || !StartsWith( s.Tag, "arrival/" );
    } );
    m_arrival.assign( firstArrival, cameras.end() );
    cameras.erase( firstArrival, cameras.end() );
    for( size_t i = 0; i < cameras.size(); ++i )
        if( cameras[i].Shot == VenuePlan::CameraSpot::Kind::Custom && StartsWith( cameras[i].Tag, "peak/" ) ) m_peakSpots.push_back( static_cast<int>( i ) );
    std::sort( m_peakSpots.begin(), m_peakSpots.end(), [&]( int a, int b ) { return cameras[a].Tag < cameras[b].Tag; } );
    std::stable_sort( m_arrival.begin(), m_arrival.end(), []( const auto& a, const auto& b ) { return a.Tag < b.Tag; } );
    m_beats = inBeats;
    m_bpm = inBpm;
    // Found footage: the live show as the guests filmed it. The music video keeps the real cameras.
    // --venue-footage <broadcast | camcorder | phone | mixed | 0-3> tries it in any venue.
    static const std::string forcedFootage = CommandLine::GetString( "--venue-footage", "" );
    int footage = m_plan.Footage;
    if( !forcedFootage.empty() )
    {
        footage = forcedFootage == "camcorder" ? 1 : forcedFootage == "phone" ? 2 : forcedFootage == "mixed" ? 3 : forcedFootage == "broadcast" ? 0 : std::atoi( forcedFootage.c_str() );
    }
    m_footage = inMusicVideo ? 0 : std::clamp( footage, 0, 3 );
    // How the picture is drawn. --venue-picture <film | ascii> tries it in any venue.
    static const std::string forcedPicture = CommandLine::GetString( "--venue-picture", "" );
    m_picture = forcedPicture.empty() ? std::clamp( m_plan.Picture, 0, 1 ) : ( forcedPicture == "ascii" ? 1 : 0 );
    const bool mv = inMusicVideo && !inVenue.m_mvCameras.empty();
    const std::vector<TimedCueData>& cuts = mv ? inVenue.m_mvCameras : inVenue.m_cameras;
    for( size_t i = 0; i < cuts.size(); ++i )
    {
        Cut cut;
        cut.Time = cuts[i].m_time;
        cut.Name = cuts[i].m_name;
        cut.Shot = PlanFor( cut.Name, static_cast<int>( i ) );
        m_cuts.push_back( cut );
    }
    if( m_cuts.empty() )
    {
        BuildFallbackCuts( inVenue, inSongLength );
    }
    else
    {
        FillAutoCuts( inVenue, inSongLength );
    }
    for( Cut& cut : m_cuts )
    {
        DropAbsent( cut.Shot );
    }
    if( m_footage > 0 )
    {
        // No crew: no neck camera, no hero spots. Every cut is a guest's clip.
        BuildGuestCuts();
    }
    else
    {
        for( size_t i = 0; i < cameras.size(); ++i )
        {
            if( cameras[i].Shot == VenuePlan::CameraSpot::Kind::Wide && StartsWith( cameras[i].Tag, "own/" ) )
                m_ownWides.push_back( static_cast<int>( i ) );
        }
        if( m_ownWides.empty() )
        {
            AddNeckShots( inVenue );
            AddSpotCuts();
        }
        else
        {
            // A moving set already crosses the frame quickly. Keep chart cut points, but
            // let each view read before accepting another (even in a run of beat cuts).
            float next = -std::numeric_limits<float>::infinity();
            std::erase_if( m_cuts, [&]( const Cut& cut ) {
                if( cut.Time < next ) return true;
                next = cut.Time + kOwnCutGuard;
                return false;
            } );
        }
        KeepToOwnSpots();
    }
    if( CommandLine::Has( "--highway-log" ) )
    {
        // The cut list as it will play, chart cuts and the director's own.
        for( const Cut& cut : m_cuts )
        {
            // (A cut to one of the venue's camera spots names it.)
            const bool spot = cut.Shot.Frame == Framing::Spot && !m_plan.Cameras.empty();
            BRUH_FMT( "Venue: cut list %.2f s %s (framing %d%s%s)", cut.Time, cut.Name.c_str(), static_cast<int>( cut.Shot.Frame ),
                spot ? ", spot " : "", spot ? m_plan.Cameras[static_cast<size_t>( std::max( cut.Shot.Variant, 0 ) ) % m_plan.Cameras.size()].Tag.c_str() : "" );
        }
    }
    m_looks = mv && !inVenue.m_mvPostFx.empty() ? inVenue.m_mvPostFx : inVenue.m_postFx;
    if( m_footage > 0 )
    {
        // The picture is whatever each guest's device makes of it, not the chart's looks.
        m_looks.clear();
        for( const Cut& cut : m_cuts )
        {
            m_looks.push_back( { cut.Time, cut.Shot.Device == 2 ? std::string( kPhoneLook ) : std::string( kCamcorderLook ) } );
        }
    }
    else if( m_looks.empty() && m_plan.QuietLook )
    {
        BuildFallbackLooks( inVenue );
    }
    m_rateCue = -2;

    // The main camera: the screen's camera from now on (the highway draws over it).
    m_main = inWorld.CreateEntity( "Venue Camera" );
    if( m_main )
    {
        m_main->AddComponent<Transform>( "Venue Camera" );
        Camera& camera = m_main->AddComponent<Camera>();
        camera.Near = 0.1f;
        camera.Far = 400.f;
        camera.ClearColor = Vector3( 0.f, 0.f, 0.f );
        camera.ClearType = Moonlight::ClearColorType::Color;
        // Not the note highway: it lies in the same world a few hundred metres off, level with
        // the stage, and in a venue with no walls (a sky, a plain) it showed edge-on as dark
        // dashes along the horizon.
        camera.CullingMask = ~( 1u << VenueLayout::kHighwayLayer );
        camera.SetCurrent();
        PostProcess& post = m_main->AddComponent<PostProcess>();
        post.AmbientOcclusion = true;
        post.Bloom = true;
        post.BloomIntensity = 0.12f;
        post.BloomThreshold = 0.8f;
        post.VignetteIntensity = 0.35f;
        post.AutoExposure = false;
        post.FXAA = true;
        post.Fog = true;
        post.FogColor = Vector3( 0.01f, 0.01f, 0.015f );
        post.FogDensity = 0.012f;
        post.FogHeight = 0.f;
        post.FogHeightFalloff = 0.02f;
        post.FogStartDistance = 2.f;
        post.FogMaxOpacity = 0.9f;
        // The concert look's toning, faded in by its grade (off for every other look).
        post.Lut = Path( kConcertLut );
        post.LutContribution = 0.f;
    }
    // The screens' feeds: render textures at 30 frames a second, plenty for screens across a
    // hazy room, without the sun's shadows, ambient occlusion or volumetric haze.
    const auto makeFeed = [&inWorld]( const char* inName, const char* inTexture ) {
        EntityHandle entity = inWorld.CreateEntity( inName );
        if( !entity ) return entity;
        entity->AddComponent<Transform>( inName );
        Camera& camera = entity->AddComponent<Camera>();
        camera.TargetTexture = Path( inTexture );
        camera.CullingMask = ~( 1u << VenueLayout::kHighwayLayer );
        camera.UpdateInterval = 2;
        camera.Near = 0.1f;
        camera.Far = 120.f;
        camera.ClearColor = Vector3( 0.f, 0.f, 0.f );
        camera.SunShadows = false;
        camera.AmbientOcclusion = false;
        camera.VolumetricFog = false;
        PostProcess& post = entity->AddComponent<PostProcess>();
        post.AmbientOcclusion = false;
        post.Bloom = true;
        post.BloomIntensity = 0.1f;
        post.VignetteIntensity = 0.3f;
        post.Fog = false;
        post.Saturation = 1.1f;
        post.Contrast = 1.1f;
        post.Lut = Path( kConcertLut );
        post.LutContribution = 0.f;
        return entity;
    };
    m_feed = makeFeed( "Venue Feed Camera", kFeedTexture );
    m_program = makeFeed( "Venue Program Camera", kProgramTexture );
    // The program feed is what the main camera shows, so it takes the main camera's image (after
    // its post, before the highway and the UI) instead of rendering the venue again: one
    // downsample instead of a second scene (ME-414, DRU-91). In footage venues the wall then shows
    // the guest's camcorder picture, grade and scan lines included. Update still aims it, for the
    // engine's fallback when the main camera has no offscreen image.
    if( m_program && m_program->HasComponent<Camera>() )
    {
        m_program->GetComponent<Camera>().MirrorMainCamera = true;
    }
}


Director::Plan Director::PlanFor( const std::string& inName, int inIndex ) const
{
    // Rock Band 3's shot names: "coop_<who>_<framing>" and "directed_<who>[_<style>]"; RB2's note
    // cuts arrive as "auto <constraints>".
    Plan plan;
    plan.Variant = static_cast<int>( VenueTiming::Noise( static_cast<uint32_t>( inIndex ), 41u ) * 16.f );
    if( inName == "debug_wall" )
    {
        // Diagnostics (--venue-shot debug_wall): straight at the LED wall from the front of the stage.
        plan.Frame = Framing::Wall;
        return plan;
    }
    if( inName == "guitar_neck" || inName == "bass_neck" || StartsWith( inName, "solo_neck" ) )
    {
        // The neck camera (AddNeckShots; --venue-shot guitar_neck to frame it).
        plan.Subjects = { inName == "bass_neck" ? VenueData::Bass : VenueData::Guitar };
        plan.Frame = Framing::Neck;
        return plan;
    }
    if( StartsWith( inName, "cam_" ) )
    {
        // The crew's own shots by name (--venue-shot cam_crane): "cam_<kind>[_<members>][_<variant>]",
        // e.g. cam_foh_v, cam_hero_g_1, cam_reverse_d.
        const std::vector<std::string> parts = Split( inName.substr( 4 ), '_' );
        const std::string kind = parts.empty() ? std::string() : parts[0];
        for( size_t i = 1; i < parts.size(); ++i )
        {
            if( std::isdigit( static_cast<unsigned char>( parts[i][0] ) ) )
            {
                plan.Variant = std::atoi( parts[i].c_str() );
                continue;
            }
            for( char letter : parts[i] )
            {
                const int member = MemberFromLetter( letter );
                if( member >= 0 ) plan.Subjects.push_back( member );
            }
        }
        if( kind == "crane" ) plan.Frame = Framing::Crane;
        else if( kind == "dolly" ) plan.Frame = Framing::Dolly;
        else if( kind == "drone" ) plan.Frame = Framing::Drone;
        else if( kind == "orbit" ) plan.Frame = Framing::Orbit;
        else if( kind == "foh" ) plan.Frame = Framing::LongLens;
        else if( kind == "crowd" ) { plan.Frame = Framing::CrowdPov; plan.Handheld = true; }
        else if( kind == "side" ) plan.Frame = Framing::Profile;
        else if( kind == "drumtop" ) { plan.Frame = Framing::DrumTop; plan.Subjects = { VenueData::Drums }; }
        else if( kind == "drumlow" ) { plan.Frame = Framing::DrumLow; plan.Subjects = { VenueData::Drums }; }
        else if( kind == "reverse" ) plan.Frame = Framing::Behind;
        else if( kind == "hero" ) { plan.Frame = Framing::LowHero; if( plan.Subjects.empty() ) plan.Subjects = { VenueData::Vocals }; }
        else if( kind == "push" ) plan.Frame = Framing::Push;
        else if( kind == "run" ) { plan.Frame = Framing::PitRun; plan.Handheld = true; }
        return plan;
    }
    if( StartsWith( inName, "auto" ) )
    {
        return PlanAuto( inName.substr( 4 ), inIndex, 0.f );
    }
    if( StartsWith( inName, "coop_" ) )
    {
        const std::vector<std::string> parts = Split( inName.substr( 5 ), '_' );
        if( parts.empty() ) return plan;
        const std::string& who = parts[0];
        if( who == "front" ) plan.Subjects = { VenueData::Guitar, VenueData::Vocals, VenueData::Bass };
        else if( who != "all" )
        {
            for( char letter : who )
            {
                const int member = MemberFromLetter( letter );
                if( member >= 0 ) plan.Subjects.push_back( member );
            }
        }
        const std::string framing = parts.size() > 1 ? parts[1] : "near";
        const std::string detail = parts.size() > 2 ? parts[2] : "";
        if( framing == "behind" ) plan.Frame = Framing::Behind;
        else if( framing == "far" ) plan.Frame = Framing::Far;
        else if( framing == "closeup" ) plan.Frame = detail == "hand" ? Framing::CloseHand : Framing::CloseHead;
        else plan.Frame = Framing::Near;
        Vary( plan );
        return plan;
    }
    if( StartsWith( inName, "directed_" ) )
    {
        const std::string rest = inName.substr( 9 );
        const std::vector<std::string> parts = Split( rest, '_' );
        if( parts.empty() ) return plan;
        const std::string& who = parts[0];
        const std::string style = parts.size() > 1 ? parts[1] : "";
        plan.Handheld = style == "cam" || style == "lt";
        plan.Static = style == "np";
        if( who == "all" )
        {
            plan.Frame = style == "lt" ? Framing::Overhead : style == "yeah" ? Framing::Near : Framing::Far;
        }
        else if( who == "bre" || who == "brej" )
        {
            // The big rock ending: the whole band from up high, swinging round.
            plan.Frame = Framing::Overhead;
            plan.Handheld = true;
        }
        else if( who == "crowd" || who == "stagedive" || who == "crowdsurf" )
        {
            plan.Frame = Framing::Crowd;
            plan.Handheld = who != "crowd";
            if( style == "g" ) plan.Subjects = { VenueData::Guitar };
            else if( style == "b" ) plan.Subjects = { VenueData::Bass };
        }
        else if( who == "duo" )
        {
            const std::string pair = style;
            if( pair == "drums" ) plan.Subjects = { VenueData::Drums, VenueData::Vocals };
            else if( pair == "bass" ) plan.Subjects = { VenueData::Bass, VenueData::Vocals };
            else if( pair == "guitar" ) plan.Subjects = { VenueData::Guitar, VenueData::Vocals };
            else if( pair == "gb" ) plan.Subjects = { VenueData::Guitar, VenueData::Bass };
            else
            {
                for( char letter : pair )
                {
                    const int member = MemberFromLetter( letter );
                    if( member >= 0 ) plan.Subjects.push_back( member );
                }
            }
            plan.Frame = Framing::Near;
        }
        else
        {
            const int member = MemberFromWord( who );
            if( member >= 0 ) plan.Subjects = { member };
            if( style == "cls" ) plan.Frame = member == VenueData::Vocals ? Framing::CloseHead : Framing::CloseHand;
            else if( style == "kd" ) plan.Frame = Framing::Kick;
            else if( style == "np" || style == "pnt" ) plan.Frame = Framing::CloseHead;
            else if( style == "lt" ) plan.Frame = Framing::Behind;
            else plan.Frame = Framing::Near;
        }
        // The chart's own handheld and locked-off shots are shot as asked.
        if( style.empty() || who == "crowd" ) Vary( plan );
        return plan;
    }
    // Unknown names: a wide shot.
    return plan;
}


void Director::DropAbsent( Plan& ioPlan ) const
{
    // The show plan already accounts for optional players and the story booking.
    const bool named = !ioPlan.Subjects.empty();
    ioPlan.Subjects.erase( std::remove_if( ioPlan.Subjects.begin(), ioPlan.Subjects.end(), [this]( int inMember ) { return inMember >= 0 && !m_plan.HasMember( inMember ); } ), ioPlan.Subjects.end() );
    const bool kit = ioPlan.Frame == Framing::Kick || ioPlan.Frame == Framing::DrumTop || ioPlan.Frame == Framing::DrumLow;
    // A close-up of nobody in particular is of the singer: with no singer it's a wide.
    const bool lonelyClose = ioPlan.Frame == Framing::CloseHead && ioPlan.Subjects.empty() && !m_plan.HasMember( VenueData::Vocals );
    if( ( named && ioPlan.Subjects.empty() ) || ( kit && !m_plan.HasMember( VenueData::Drums ) ) || lonelyClose )
    {
        ioPlan.Subjects.clear();
        ioPlan.Frame = Framing::Far;
    }
}


Director::Plan Director::PlanAuto( const std::string& inConstraints, int inIndex, float inTime ) const
{
    // An RB2 cut: a shot that suits its constraints ("only_close", "only_far", "no_close",
    // "no_behind", "focus_x"), picked repeatably from the cut's index.
    (void)inTime;
    Plan plan;
    const auto has = [&inConstraints]( const char* inWord ) { return inConstraints.find( inWord ) != std::string::npos; };
    const float roll = VenueTiming::Noise( static_cast<uint32_t>( inIndex ), 7u );
    const float roll2 = VenueTiming::Noise( static_cast<uint32_t>( inIndex ), 8u );
    plan.Variant = static_cast<int>( VenueTiming::Noise( static_cast<uint32_t>( inIndex ), 9u ) * 16.f );
    // Every member the cut focuses on is in it (two make a duo shot).
    for( const char* member : { "focus_bass", "focus_drums", "focus_guitar", "focus_vocals" } )
    {
        if( has( member ) )
        {
            plan.Subjects.push_back( MemberFromWord( std::string( member ).substr( 6 ) ) );
        }
    }
    if( plan.Subjects.empty() && !has( "only_far" ) && roll2 < 0.6f )
    {
        // Single out someone: busier members more often.
        const int members[] = { VenueData::Vocals, VenueData::Guitar, VenueData::Drums, VenueData::Bass, VenueData::Vocals, VenueData::Guitar };
        plan.Subjects = { members[static_cast<int>( roll2 / 0.6f * 6.f ) % 6] };
    }
    if( has( "only_far" ) )
    {
        plan.Frame = Framing::Far;
        plan.Subjects.clear();
    }
    else if( has( "only_close" ) )
    {
        plan.Frame = roll < 0.5f ? Framing::CloseHead : Framing::CloseHand;
    }
    else
    {
        const bool close = !has( "no_close" );
        const bool behind = !has( "no_behind" );
        if( roll < 0.35f ) plan.Frame = Framing::Near;
        else if( roll < 0.55f && close ) plan.Frame = Framing::CloseHead;
        else if( roll < 0.7f && close ) plan.Frame = Framing::CloseHand;
        else if( roll < 0.8f && behind ) plan.Frame = Framing::Behind;
        else plan.Frame = plan.Subjects.empty() ? Framing::Far : Framing::Near;
    }
    plan.Handheld = VenueTiming::Noise( static_cast<uint32_t>( inIndex ), 10u ) < 0.25f;
    // (An "only far" cut stays a wide of one kind or another; a close one stays close.)
    Vary( plan );
    return plan;
}


void Director::Vary( Plan& ioPlan )
{
    // The chart asks for a kind of shot; the crew has several ways to shoot each. Bits 2-3 of
    // the variant pick one, so a song's third wide shot isn't its first again.
    const int treatment = ( ioPlan.Variant >> 2 ) & 3;
    const bool alternate = ( ioPlan.Variant & 2 ) != 0;
    // A close-up is of one player: asked to focus on two, it takes one of them. Framing the
    // point between their heads shows whatever stands between them (an amp).
    if( ( ioPlan.Frame == Framing::CloseHead || ioPlan.Frame == Framing::CloseHand ) && ioPlan.Subjects.size() >= 2 )
    {
        const int kept = ioPlan.Subjects[static_cast<size_t>( ioPlan.Variant ) % ioPlan.Subjects.size()];
        ioPlan.Subjects = { kept };
    }
    const int subject = ioPlan.Subjects.size() == 1 ? ioPlan.Subjects[0] : -1;
    // The singer's hands aren't the story (one on the stand, one loose at their side, the next
    // player along filling the frame): a close-up of the singer is of their face, whoever asks.
    if( ioPlan.Frame == Framing::CloseHand && subject == VenueData::Vocals )
    {
        ioPlan.Frame = Framing::CloseHead;
    }
    switch( ioPlan.Frame )
    {
    case Framing::Far:
        if( ioPlan.Subjects.empty() )
        {
            if( treatment == 1 ) ioPlan.Frame = Framing::Crane;
            else if( treatment == 2 ) ioPlan.Frame = alternate ? Framing::Orbit : Framing::Drone;
            else if( treatment == 3 ) ioPlan.Frame = Framing::LongLens;
        }
        else if( treatment == 2 )
        {
            ioPlan.Frame = Framing::LongLens;
        }
        break;
    case Framing::Near:
        if( ioPlan.Subjects.empty() )
        {
            if( treatment == 1 ) ioPlan.Frame = Framing::Dolly;
            else if( treatment == 2 ) ioPlan.Frame = Framing::Profile;
        }
        else if( treatment == 3 && subject == VenueData::Drums )
        {
            ioPlan.Frame = Framing::DrumLow;
        }
        else if( treatment == 3 && ( subject == VenueData::Guitar || subject == VenueData::Bass || subject == VenueData::Vocals ) )
        {
            ioPlan.Frame = Framing::LowHero;
        }
        break;
    case Framing::CloseHand:
        if( subject == VenueData::Drums && treatment >= 2 ) ioPlan.Frame = Framing::DrumTop;
        break;
    case Framing::Crowd:
        // (Handheld crowd shots are the stage dive and the crowd surfer: they stay as they are.)
        if( ioPlan.Subjects.empty() && !ioPlan.Handheld && treatment >= 2 )
        {
            ioPlan.Frame = Framing::CrowdPov;
            ioPlan.Handheld = true;
        }
        else if( ioPlan.Subjects.empty() && !ioPlan.Handheld && treatment == 1 )
        {
            ioPlan.Frame = Framing::PitRun;
            ioPlan.Handheld = true;
        }
        break;
    case Framing::Overhead:
        if( !ioPlan.Handheld && ( treatment & 1 ) != 0 ) ioPlan.Frame = Framing::Orbit;
        break;
    default:
        break;
    }
}


const char* Director::FramingName( Framing inFraming )
{
    switch( inFraming )
    {
    case Framing::Far: return "far";
    case Framing::Near: return "near";
    case Framing::Behind: return "behind";
    case Framing::CloseHead: return "head";
    case Framing::CloseHand: return "hand";
    case Framing::Kick: return "kick";
    case Framing::Crowd: return "crowd";
    case Framing::Overhead: return "overhead";
    case Framing::Wall: return "wall";
    case Framing::Neck: return "neck";
    case Framing::Surfer: return "surfer";
    case Framing::Crane: return "crane";
    case Framing::Dolly: return "dolly";
    case Framing::Drone: return "drone";
    case Framing::Orbit: return "orbit";
    case Framing::LongLens: return "foh";
    case Framing::CrowdPov: return "crowdpov";
    case Framing::Profile: return "side";
    case Framing::DrumTop: return "drumtop";
    case Framing::DrumLow: return "drumlow";
    case Framing::LowHero: return "hero";
    case Framing::Push: return "push";
    case Framing::PitRun: return "run";
    case Framing::Spot: return "spot";
    case Framing::Arrival: return "arrival";
    case Framing::Story: return "story";
    case Framing::Finale: return "finale";
    }
    return "";
}


void Director::BuildFallbackCuts( const VenueData& inVenue, float inSongLength )
{
    // No camera cuts in the chart: cut it like a live director would. Always on a downbeat (a
    // half measure in a flurry), paced by the section: a chorus or solo every measure, a verse
    // every two, an intro or a quiet stretch every four with slow moves. A chorus opens on a
    // wide or the crane, other sections on whoever carries them; a long section ends on a wide.
    // In between it's the busiest member (the drummer on a fill, the singer on a line), never
    // the same subject and framing twice running. All from seeded noise: a song cuts the same
    // every time.
    struct Beat
    {
        float Time = 0.f;
        bool Downbeat = false;
    };
    std::vector<Beat> beats;
    if( m_beats.size() >= 8 )
    {
        for( const BeatData& beat : m_beats ) beats.push_back( { beat.m_time, beat.m_measure } );
    }
    else
    {
        const float step = 60.f / std::max( 30.f, m_bpm );
        int count = 0;
        for( float time = 0.f; time < std::max( inSongLength, 30.f ); time += step ) beats.push_back( { time, count++ % 4 == 0 } );
    }
    if( beats.empty() )
    {
        return;
    }
    // Each section, lower case, with the beat it starts on.
    struct Section
    {
        std::string Name;
        size_t Beat = 0;
    };
    std::vector<Section> sections;
    for( const TimedCueData& cue : inVenue.m_sections )
    {
        Section section;
        section.Name = cue.m_name;
        std::transform( section.Name.begin(), section.Name.end(), section.Name.begin(), []( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
        while( section.Beat + 1 < beats.size() && beats[section.Beat].Time < cue.m_time - 0.05f ) ++section.Beat;
        sections.push_back( section );
    }
    // 0 calm, 1 steady, 2 hot.
    const auto energyOf = []( const std::string& inName ) {
        const auto has = [&inName]( const char* inWord ) { return VenueTiming::Contains( inName, inWord ); };
        if( has( "chorus" ) || has( "solo" ) || has( "outro" ) || has( "ending" ) || has( "bre" ) ) return 2;
        if( has( "intro" ) || has( "bridge" ) || has( "break" ) || has( "quiet" ) || has( "spacey" ) || has( "mellow" ) || has( "interlude" ) ) return 0;
        return 1;
    };

    size_t next = 0;           // the next section to start
    int cutsInSection = 0;
    int flurry = 0;            // half-measure cuts left to run
    int lastSubject = -2;
    Framing lastFrame = Framing::Wall;
    uint32_t count = 0;
    size_t beat = 0;
    while( beat < beats.size() )
    {
        const float time = beats[beat].Time;
        bool newSection = count == 0;
        while( next < sections.size() && sections[next].Beat <= beat )
        {
            ++next;
            newSection = true;
            cutsInSection = 0;
            flurry = 0;
        }
        const std::string sectionName = next > 0 ? sections[next - 1].Name : std::string();
        const int energy = sections.empty() ? 1 : energyOf( sectionName );
        const bool chorus = VenueTiming::Contains( sectionName, "chorus" );
        const auto noise = [count]( uint32_t inSalt ) { return VenueTiming::Noise( count, inSalt ); };

        // How long this cut holds, in beats: to a downbeat, and never past the section's end.
        int hold = energy == 2 ? 4 : energy == 1 ? 8 : 16;
        if( flurry > 0 )
        {
            hold = 2;
            --flurry;
        }
        else if( energy == 2 && !newSection && noise( 54u ) < 0.18f )
        {
            // A flurry: three quick cuts on the half measure.
            flurry = 2;
            hold = 2;
        }
        size_t end = std::min( beat + static_cast<size_t>( hold ), beats.size() );
        if( hold >= 4 )
        {
            // Land on a downbeat (the tempo map's own, whatever the time signature).
            size_t snapped = end;
            while( snapped < beats.size() && snapped < end + 3 && !beats[snapped].Downbeat ) ++snapped;
            if( snapped < beats.size() && beats[snapped].Downbeat ) end = snapped;
        }
        const size_t sectionEnd = next < sections.size() ? sections[next].Beat : beats.size();
        const bool lastInSection = end >= sectionEnd;
        if( lastInSection ) end = sectionEnd;
        if( end <= beat ) end = beat + 1;
        // (A section that opens on the room doesn't need the one before it to end there too.)
        const bool nextOpensWide = next < sections.size() && ( VenueTiming::Contains( sections[next].Name, "chorus" ) || energyOf( sections[next].Name ) == 0 );
        const float length = ( end < beats.size() ? beats[end].Time : beats.back().Time + 2.f ) - time;

        Cut cut;
        cut.Time = time;
        Plan& plan = cut.Shot;
        plan.Variant = static_cast<int>( noise( 51u ) * 16.f );
        plan.Handheld = noise( 52u ) < ( energy == 2 ? 0.4f : energy == 1 ? 0.2f : 0.05f );
        const float roll = noise( 53u );
        const float roll2 = noise( 55u );
        const Framing wides[] = { Framing::Far, Framing::Crane, Framing::Drone, Framing::LongLens, Framing::Orbit, Framing::Overhead };
        const auto wide = [&]( float inRoll ) {
            Framing frame = wides[static_cast<int>( inRoll * 6.f ) % 6];
            if( frame == lastFrame ) frame = wides[( static_cast<int>( inRoll * 6.f ) + 1 ) % 6];
            return frame;
        };
        if( newSection && ( chorus || count == 0 || energy == 0 ) )
        {
            // Open on the room: the crane or a wide for a chorus, the long lens or the drone
            // coming in for a quiet start.
            plan.Frame = chorus ? ( roll < 0.5f ? Framing::Crane : wide( roll2 ) ) : ( roll < 0.4f ? Framing::LongLens : roll < 0.7f ? Framing::Drone : wide( roll2 ) );
            plan.Handheld = false;
        }
        else if( lastInSection && !nextOpensWide && cutsInSection >= 3 && flurry == 0 && lastSubject != -1 )
        {
            plan.Frame = wide( roll );
            plan.Handheld = false;
        }
        else if( flurry == 0 && hold > 2 && roll2 < ( energy == 2 ? 0.22f : 0.12f ) && lastSubject != -1 )
        {
            // The band together, or the room they're playing to.
            const Framing groups[] = { Framing::Dolly, Framing::Profile, Framing::Behind, Framing::Near, energy == 2 ? Framing::Crowd : Framing::LongLens, energy == 2 ? Framing::CrowdPov : Framing::Orbit };
            plan.Frame = groups[static_cast<int>( roll * 6.f ) % 6];
            if( plan.Frame == Framing::CrowdPov ) plan.Handheld = true;
            // The room at full tilt: half the time it's the operator running the pit.
            if( plan.Frame == Framing::Crowd && ( plan.Variant & 4 ) != 0 )
            {
                plan.Frame = Framing::PitRun;
                plan.Handheld = true;
            }
        }
        else
        {
            // Whoever's carrying this stretch: the drummer through a fill, the singer on a line,
            // the guitarist through a solo. Not whoever just had the shot, unless nobody else is
            // playing.
            const double middle = time + std::min( length, 4.f ) * 0.5;
            int subject = VenueData::Vocals;
            float best = -1e9f;
            if( m_band )
            {
                for( int member = 0; member < VenueData::MemberCount; ++member )
                {
                    if( !m_band->HasMember( member ) ) continue;
                    float score = m_band->Activity( member, middle ) + noise( 60u + static_cast<uint32_t>( member ) ) * 0.8f;
                    if( member == VenueData::Guitar && VenueTiming::Contains( sectionName, "solo" ) ) score += 2.f;
                    if( member == VenueData::Vocals && m_band->Activity( member, middle ) > 0.5f ) score += 0.5f;
                    // A fill: the drums flat out.
                    if( member == VenueData::Drums && m_band->Activity( member, middle ) > 0.85f ) score += 0.7f;
                    if( member == lastSubject ) score -= 0.9f;
                    if( score > best )
                    {
                        best = score;
                        subject = member;
                    }
                }
            }
            plan.Subjects = { subject };
            if( subject == VenueData::Drums )
            {
                const Framing frames[] = { Framing::Near, Framing::DrumLow, Framing::CloseHand, Framing::DrumTop, Framing::Kick, Framing::Behind, Framing::CloseHead, Framing::LongLens };
                plan.Frame = frames[static_cast<int>( roll * 8.f ) % 8];
            }
            else
            {
                const bool front = subject != VenueData::Keys;
                plan.Frame = roll < 0.32f ? Framing::Near : roll < 0.48f ? Framing::CloseHead : roll < 0.6f ? Framing::CloseHand
                    : roll < 0.72f ? ( front ? Framing::LowHero : Framing::Near ) : roll < 0.8f ? Framing::Behind : roll < 0.9f ? Framing::LongLens : Framing::Far;
                // The singer's hands aren't the story.
                if( subject == VenueData::Vocals && plan.Frame == Framing::CloseHand ) plan.Frame = Framing::CloseHead;
            }
            if( subject == lastSubject && plan.Frame == lastFrame )
            {
                plan.Frame = plan.Frame == Framing::Near ? Framing::CloseHead : Framing::Near;
            }
            // A quiet stretch holds still or moves slowly: no shoulder cameras in the pit.
            if( energy == 0 ) plan.Handheld = false;
        }
        lastSubject = plan.Subjects.size() == 1 ? plan.Subjects[0] : -1;
        lastFrame = plan.Frame;
        cut.Name = std::string( "fallback_" ) + FramingName( plan.Frame );
        m_cuts.push_back( cut );
        ++count;
        ++cutsInSection;
        beat = end;
    }
}


void Director::FillAutoCuts( const VenueData& inVenue, float inSongLength )
{
    // A chart cut is one shot, held until the next cut. An "auto" cut held a long while (one
    // dropped in the editor with nothing after it) hands the stretch to the director instead:
    // its own shot first, then the cuts a chart without cameras would have got there. A
    // constrained one ("auto only_close") keeps its constraints on every cut in the stretch.
    const float kLongHold = 10.f;
    const auto handsOver = [&]( const std::vector<Cut>& inCuts, size_t inCut ) {
        const float hold = inCut + 1 < inCuts.size() ? inCuts[inCut + 1].Time - inCuts[inCut].Time
            : inSongLength > 0.f ? inSongLength - inCuts[inCut].Time : kLongHold * 2.f;
        return StartsWith( inCuts[inCut].Name, "auto" ) && hold > kLongHold;
    };
    bool any = false;
    for( size_t i = 0; i < m_cuts.size() && !any; ++i )
    {
        any = handsOver( m_cuts, i );
    }
    if( !any )
    {
        return;
    }
    std::vector<Cut> chart;
    chart.swap( m_cuts );
    BuildFallbackCuts( inVenue, inSongLength );
    std::vector<Cut> crew;
    crew.swap( m_cuts );
    for( size_t i = 0; i < chart.size(); ++i )
    {
        m_cuts.push_back( chart[i] );
        if( !handsOver( chart, i ) )
        {
            continue;
        }
        const float from = chart[i].Time + 2.f;
        const float to = i + 1 < chart.size() ? chart[i + 1].Time - 1.f : std::numeric_limits<float>::max();
        const bool constrained = chart[i].Name.find_first_not_of( ' ', 4 ) != std::string::npos;
        for( size_t j = 0; j < crew.size(); ++j )
        {
            if( crew[j].Time < from || crew[j].Time > to )
            {
                continue;
            }
            Cut fill = crew[j];
            if( constrained )
            {
                fill.Name = chart[i].Name;
                fill.Shot = PlanAuto( chart[i].Name.substr( 4 ), 1000 + static_cast<int>( j ), fill.Time );
            }
            m_cuts.push_back( fill );
        }
    }
}


void Director::AddNeckShots( const VenueData& inVenue )
{
    // Through a guitar solo, every other shot of the guitarist alone is the camera on their
    // headstock, looking down the frets. A solo (PART GUITAR note 103) the cuts never single the
    // guitarist out in gets one anyway, for its middle third.
    if( !m_band || !m_band->HasMember( VenueData::Guitar ) )
    {
        return;
    }
    const auto soloAt = [&]( float inTime ) -> int {
        for( size_t i = 0; i < inVenue.m_guitarSolos.size(); ++i )
        {
            if( inTime >= inVenue.m_guitarSolos[i].m_start - 0.05f && inTime < inVenue.m_guitarSolos[i].m_end ) return static_cast<int>( i );
        }
        // Charts without solo markers: the guitarist's play_solo state (or a "solo" section).
        if( inVenue.m_guitarSolos.empty() && m_band->StateOf( VenueData::Guitar, inTime ) == "play_solo" ) return 0;
        return -1;
    };
    std::vector<bool> soloHasNeck( std::max<size_t>( 1, inVenue.m_guitarSolos.size() ), false );
    int lastSolo = -1;
    int count = 0;
    for( Cut& cut : m_cuts )
    {
        const int solo = soloAt( cut.Time );
        if( solo < 0 )
        {
            lastSolo = -1;
            continue;
        }
        if( solo != lastSolo )
        {
            lastSolo = solo;
            count = 0;
        }
        // Only close-ish shots of the guitarist alone; the chart's wide and no-close cuts stay so.
        const bool wide = cut.Shot.Frame == Framing::Behind || cut.Shot.Frame == Framing::Far || VenueTiming::Contains( cut.Name, "no_close" ) || VenueTiming::Contains( cut.Name, "only_far" );
        if( cut.Shot.Subjects.size() != 1 || cut.Shot.Subjects[0] != VenueData::Guitar || wide )
        {
            continue;
        }
        if( count++ % 2 == 1 )
        {
            cut.Shot.Frame = Framing::Neck;
            cut.Shot.Handheld = false;
            cut.Name += " neck";
            soloHasNeck[solo] = true;
        }
    }
    for( size_t i = 0; i < inVenue.m_guitarSolos.size(); ++i )
    {
        const VenueData::SpanData& solo = inVenue.m_guitarSolos[i];
        const float length = solo.m_end - solo.m_start;
        if( soloHasNeck[i] || length < 6.f )
        {
            continue;
        }
        // In for the middle third (five seconds at most), then back to the shot it interrupted.
        const float in = solo.m_start + length / 3.f;
        const float out = in + std::min( length / 3.f, 5.f );
        auto at = std::upper_bound( m_cuts.begin(), m_cuts.end(), in, []( float t, const Cut& c ) { return t < c.Time; } );
        Cut resume;
        const bool interrupts = at != m_cuts.begin() && ( at == m_cuts.end() || at->Time > out );
        if( interrupts )
        {
            resume = *( at - 1 );
            resume.Time = out;
        }
        Cut neck;
        neck.Time = in;
        neck.Name = "solo_neck";
        neck.Shot.Subjects = { VenueData::Guitar };
        neck.Shot.Frame = Framing::Neck;
        at = m_cuts.insert( at, neck );
        if( interrupts )
        {
            m_cuts.insert( at + 1, resume );
        }
    }
}


const VenuePlan::CameraSpot* Director::SpotFor( VenuePlan::CameraSpot::Kind inKind, int inPick ) const
{
    std::vector<const VenuePlan::CameraSpot*> spots;
    for( const VenuePlan::CameraSpot& spot : m_plan.Cameras )
    {
        if( spot.Shot == inKind ) spots.push_back( &spot );
    }
    // The pick among them all, or the next on show after it: another spot of the kind hiding or
    // showing doesn't move a shot held on this one.
    for( size_t step = 0; step < spots.size(); ++step )
    {
        const VenuePlan::CameraSpot* spot = spots[( static_cast<size_t>( std::max( inPick, 0 ) ) + step ) % spots.size()];
        if( spot->Shown() ) return spot;
    }
    return nullptr;
}


bool Director::AvoidHiddenSpot( Plan& ioPlan, const Cut* inCut ) const
{
    if( ioPlan.Frame != Framing::Spot || m_plan.Cameras.empty() )
    {
        return false;
    }
    const VenuePlan::CameraSpot& spot = m_plan.Cameras[static_cast<size_t>( std::max( ioPlan.Variant, 0 ) ) % m_plan.Cameras.size()];
    if( spot.Shown() )
    {
        return false;
    }
    if( inCut && inCut->HasPlain )
    {
        ioPlan = inCut->Plain;
        return true;
    }
    // Nothing to go back to: a wide of whoever it was on, held by the same hand.
    Plan plain;
    plain.Frame = Framing::Far;
    plain.Subjects = ioPlan.Subjects;
    plain.Variant = ioPlan.Variant;
    plain.Handheld = ioPlan.Handheld;
    plain.Device = ioPlan.Device;
    ioPlan = plain;
    return true;
}


Vector3 Director::FromMember( int inMember, const Vector3& inOffset ) const
{
    if( inMember < 0 || inMember == VenueData::Drums )
    {
        return inOffset;
    }
    return m_plan.TurnOffset( inMember, inOffset );
}


Vector3 Director::SpotTarget( const VenuePlan::CameraSpot& inSpot, const Vector3* inSubject ) const
{
    // Along the spot's own aim, as far off as the subject (or the band's middle) is.
    const Vector3 toward = ( inSubject ? *inSubject : m_plan.MemberCentre() + Vector3( 0.f, 1.3f, 0.f ) ) - inSpot.Eye;
    const float reach = std::max( toward.Dot( inSpot.Forward ), 2.f );
    return inSpot.Eye + inSpot.Forward * reach;
}


void Director::AddSpotCuts()
{
    // The venue's own close and custom positions are extra cuts: about a quarter of the cuts (not
    // the guitar's neck camera, the surfer's, the wall or a run in) go to one, the spots taking
    // turns. A cut of someone only goes to a spot aimed at them; a cut of the band or the room
    // to any, on whoever its aim lands nearest.
    std::vector<int> extras;
    std::vector<int> aimedAt;
    std::vector<int> cutaways;
    for( size_t i = 0; i < m_plan.Cameras.size(); ++i )
    {
        const VenuePlan::CameraSpot& spot = m_plan.Cameras[i];
        if( spot.Shot != VenuePlan::CameraSpot::Kind::Close && spot.Shot != VenuePlan::CameraSpot::Kind::Custom ) continue;
        if( spot.Shot == VenuePlan::CameraSpot::Kind::Custom && ( StartsWith( spot.Tag, "peak/" ) || StartsWith( spot.Tag, "story/" ) ) ) continue;
        // A guest's spot is only for the footage the guests shoot (BuildGuestCuts).
        if( StartsWith( spot.Tag, "guest/" ) || StartsWith( spot.Tag, "finale/" ) ) continue;
        if( spot.Shot == VenuePlan::CameraSpot::Kind::Custom && StartsWith( spot.Tag, "cutaway/" ) )
        {
            cutaways.push_back( static_cast<int>( i ) );
            continue;
        }
        int nearest = -1;
        float best = 0.35f;
        for( int member = 0; member < VenueData::MemberCount; ++member )
        {
            if( !m_plan.HasMember( member ) ) continue;
            const Vector3 toward = m_plan.Members[member].Feet + Vector3( 0.f, 1.3f, 0.f ) - spot.Eye;
            const float along = toward.Dot( spot.Forward );
            if( along <= 0.5f ) continue;
            const float off = ( toward - spot.Forward * along ).Length() / along;
            if( off < best )
            {
                best = off;
                nearest = member;
            }
        }
        extras.push_back( static_cast<int>( i ) );
        aimedAt.push_back( nearest );
    }
    if( extras.empty() && cutaways.empty() )
    {
        return;
    }
    size_t turn = 0;
    size_t nextCutaway = 0;
    float cutawayAfter = 15.f;
    for( size_t i = 0; i < m_cuts.size(); ++i )
    {
        Cut& cut = m_cuts[i];
        Plan& shot = cut.Shot;
        // A brief look around the venue on an automatic group shot. Keep
        // chart direction, individual performances and crane shots intact.
        if( !cutaways.empty() && cut.Time >= cutawayAfter && i + 1 < m_cuts.size()
            && StartsWith( cut.Name, "fallback_" ) && shot.Subjects.empty()
            && ( shot.Frame == Framing::LongLens || shot.Frame == Framing::Dolly || shot.Frame == Framing::Orbit
                || shot.Frame == Framing::Crowd || shot.Frame == Framing::CrowdPov || shot.Frame == Framing::Near
                || shot.Frame == Framing::Behind || shot.Frame == Framing::Profile ) )
        {
            const float duration = m_cuts[i + 1].Time - cut.Time;
            if( duration >= 1.25f && duration <= 5.f )
            {
                cut.Plain = shot;
                cut.HasPlain = true;
                shot = Plan();
                shot.Frame = Framing::Spot;
                shot.Variant = cutaways[nextCutaway++ % cutaways.size()];
                cutawayAfter = cut.Time + 20.f;
                continue;
            }
        }
        if( shot.Frame == Framing::Neck || shot.Frame == Framing::Surfer || shot.Frame == Framing::Wall || shot.Frame == Framing::Push
            || VenueTiming::Noise( static_cast<uint32_t>( i ), 131u ) >= 0.25f )
        {
            continue;
        }
        for( size_t tried = 0; tried < extras.size(); ++tried )
        {
            const size_t pick = ( turn + tried ) % extras.size();
            const int member = aimedAt[pick];
            const bool fits = shot.Subjects.empty() || std::find( shot.Subjects.begin(), shot.Subjects.end(), member ) != shot.Subjects.end();
            if( !fits ) continue;
            m_cuts[i].Plain = shot;
            m_cuts[i].HasPlain = true;
            shot.Frame = Framing::Spot;
            shot.Variant = extras[pick];
            shot.Handheld = false;
            shot.Static = false;
            shot.Subjects.clear();
            if( member >= 0 ) shot.Subjects.push_back( member );
            turn = pick + 1;
            break;
        }
    }
}


void Director::KeepToOwnSpots()
{
    // The spots tagged own/ and whom each is aimed at (as AddSpotCuts finds it).
    std::array<std::vector<int>, VenueData::MemberCount> owned;
    std::vector<int> any;
    for( size_t i = 0; i < m_plan.Cameras.size(); ++i )
    {
        const VenuePlan::CameraSpot& spot = m_plan.Cameras[i];
        if( spot.Shot == VenuePlan::CameraSpot::Kind::Wide || !StartsWith( spot.Tag, "own/" ) ) continue;
        int nearest = -1;
        float best = 0.35f;
        for( int member = 0; member < VenueData::MemberCount; ++member )
        {
            if( !m_plan.HasMember( member ) ) continue;
            const Vector3 toward = m_plan.Members[member].Feet + Vector3( 0.f, 1.3f, 0.f ) - spot.Eye;
            const float along = toward.Dot( spot.Forward );
            if( along <= 0.5f ) continue;
            const float off = ( toward - spot.Forward * along ).Length() / along;
            if( off < best )
            {
                best = off;
                nearest = member;
            }
        }
        if( nearest >= 0 )
        {
            owned[nearest].push_back( static_cast<int>( i ) );
            any.push_back( static_cast<int>( i ) );
        }
    }
    if( any.empty() && m_ownWides.empty() )
    {
        return;
    }
    // Every close framing of such a member (and a close one of nobody in particular, which would
    // be the singer's or a point on a stage) becomes the next of their spots in turn.
    std::array<size_t, VenueData::MemberCount> turn{};
    size_t anyTurn = 0;
    size_t wideTurn = 0;
    for( Cut& cut : m_cuts )
    {
        Plan& shot = cut.Shot;
        bool close = true;
        switch( shot.Frame )
        {
        case Framing::Near: case Framing::Behind: case Framing::CloseHead: case Framing::CloseHand:
        case Framing::Profile: case Framing::LowHero: case Framing::Push:
            break;
        default:
            close = false;
            break;
        }
        int member = -1;
        if( close && ( m_ownWides.empty() || shot.Subjects.size() == 1 ) )
        {
            for( int subject : shot.Subjects )
            {
                if( subject >= 0 && subject < VenueData::MemberCount && !owned[subject].empty() )
                {
                    member = subject;
                    break;
                }
            }
        }
        int pick = -1;
        if( member >= 0 )
        {
            pick = owned[member][turn[member]++ % owned[member].size()];
        }
        else if( !any.empty() && shot.Subjects.empty() && ( shot.Frame == Framing::CloseHead || shot.Frame == Framing::CloseHand || shot.Frame == Framing::LowHero ) )
        {
            pick = any[anyTurn++ % any.size()];
            for( int who = 0; who < VenueData::MemberCount; ++who )
            {
                if( std::find( owned[who].begin(), owned[who].end(), pick ) != owned[who].end() ) member = who;
            }
        }
        if( pick < 0 && !m_ownWides.empty() )
        {
            // No safe generic stage, pit or orbit here. A group view also covers a
            // missing member or a chart request for a camera this set doesn't have.
            pick = m_ownWides[wideTurn++ % m_ownWides.size()];
        }
        if( pick < 0 )
        {
            continue;
        }
        if( !cut.HasPlain )
        {
            cut.Plain = shot;
            cut.HasPlain = true;
        }
        shot.Frame = Framing::Spot;
        shot.Variant = pick;
        shot.Handheld = false;
        shot.Static = false;
        shot.Subjects.clear();
        if( member >= 0 ) shot.Subjects.push_back( member );
    }
}


int Director::DeviceFor( const VenuePlan::CameraSpot& inSpot ) const
{
    if( VenueTiming::Contains( inSpot.Tag, "@phone" ) ) return 2;
    if( VenueTiming::Contains( inSpot.Tag, "@dv" ) || VenueTiming::Contains( inSpot.Tag, "@camcorder" ) ) return 1;
    if( m_footage == 1 || m_footage == 2 ) return m_footage;
    // Mixed: about one guest in three has only their phone.
    uint32_t hash = 2166136261u;
    for( char c : inSpot.Tag ) hash = ( hash ^ static_cast<uint8_t>( c ) ) * 16777619u;
    return VenueTiming::Noise( hash, 141u ) < 0.35f ? 2 : 1;
}


void Director::BuildGuestCuts()
{
    // Nobody hired a crew: the show is the guests' clips. The chart's cuts still say when the
    // picture changes (each one a different guest pressing REC), but where the camera stands is a
    // guest/ spot (one aimed at the shot's subject when there is one), or someone in the crowd
    // holding a camera up. Cuts closer than a clip can be are merged.
    std::vector<int> guests;
    std::vector<int> aimedAt;
    m_spotDevice.assign( m_plan.Cameras.size(), 0 );
    for( size_t i = 0; i < m_plan.Cameras.size(); ++i )
    {
        const VenuePlan::CameraSpot& spot = m_plan.Cameras[i];
        if( !StartsWith( spot.Tag, "guest/" ) ) continue;
        m_spotDevice[i] = DeviceFor( spot );
        int nearest = -1;
        float best = 0.4f;
        for( int member = 0; member < VenueData::MemberCount; ++member )
        {
            if( !m_plan.HasMember( member ) ) continue;
            const Vector3 toward = m_plan.Members[member].Feet + Vector3( 0.f, 1.3f, 0.f ) - spot.Eye;
            const float along = toward.Dot( spot.Forward );
            if( along <= 0.5f ) continue;
            const float off = ( toward - spot.Forward * along ).Length() / along;
            if( off < best )
            {
                best = off;
                nearest = member;
            }
        }
        guests.push_back( static_cast<int>( i ) );
        aimedAt.push_back( nearest );
    }
    // The opening is a clip too.
    if( m_cuts.empty() || m_cuts.front().Time > 0.01f )
    {
        Cut opening;
        opening.Name = "guest_opening";
        m_cuts.insert( m_cuts.begin(), opening );
    }
    constexpr float kShortestClip = 1.6f;
    std::vector<Cut> clips;
    for( const Cut& cut : m_cuts )
    {
        if( clips.empty() || cut.Time - clips.back().Time >= kShortestClip ) clips.push_back( cut );
    }
    int last = -1;
    int previous = -1;
    for( size_t i = 0; i < clips.size(); ++i )
    {
        const Plan asked = clips[i].Shot;
        Plan shot;
        shot.Handheld = true;
        const uint32_t seed = static_cast<uint32_t>( i );
        if( guests.empty() || VenueTiming::Noise( seed, 151u ) < 0.18f )
        {
            // Held up over the heads a few rows back.
            shot.Frame = Framing::CrowdPov;
            shot.Variant = asked.Variant;
            shot.Subjects = asked.Subjects;
            shot.Device = m_footage == 1 || m_footage == 2 ? m_footage : ( VenueTiming::Noise( seed, 152u ) < 0.6f ? 2 : 1 );
            clips[i].Name = "guest_crowd";
            clips[i].Shot = shot;
            continue;
        }
        // Half the time a spot on the shot's subject; never the last two clips' guests when there's
        // a choice. (The guests film what they like: the chart only nudges them.)
        const bool follow = VenueTiming::Noise( seed, 154u ) < 0.5f;
        std::vector<size_t> choices;
        for( int pass = follow ? 0 : 1; pass < 3 && choices.empty(); ++pass )
        {
            for( size_t k = 0; k < guests.size(); ++k )
            {
                const int recent = static_cast<int>( k );
                if( pass < 2 && guests.size() > 2 && ( recent == last || recent == previous ) ) continue;
                if( pass == 2 && recent == last && guests.size() > 1 ) continue;
                const bool onSubject = asked.Subjects.empty() || std::find( asked.Subjects.begin(), asked.Subjects.end(), aimedAt[k] ) != asked.Subjects.end();
                if( pass > 0 || onSubject ) choices.push_back( k );
            }
        }
        if( choices.empty() ) choices.push_back( 0 );
        const size_t pick = choices[static_cast<size_t>( VenueTiming::Noise( seed, 153u ) * static_cast<float>( choices.size() ) ) % choices.size()];
        previous = last;
        last = static_cast<int>( pick );
        shot.Frame = Framing::Spot;
        shot.Variant = guests[pick];
        if( aimedAt[pick] >= 0 ) shot.Subjects.push_back( aimedAt[pick] );
        shot.Device = m_spotDevice[guests[pick]];
        clips[i].Name = m_plan.Cameras[guests[pick]].Tag;
        clips[i].Shot = shot;
        // While that guest's spot isn't on show: held up in the crowd instead.
        clips[i].Plain = Plan();
        clips[i].Plain.Frame = Framing::CrowdPov;
        clips[i].Plain.Handheld = true;
        clips[i].Plain.Variant = asked.Variant;
        clips[i].Plain.Subjects = asked.Subjects;
        clips[i].Plain.Device = shot.Device;
        clips[i].HasPlain = true;
    }
    m_cuts = clips;
}


Director::VideoLook Director::VideoFor( int inVideo )
{
    // In the picture's own pixels (the camera renders at the device's lines).
    VideoLook look;
    if( inVideo == 1 )
    {
        // MiniDV: colour smeared a few pixels right, a sharpened edge with a halo, highlights that
        // clip and streak sideways, coloured noise in the dark, a tear when the tape starts.
        look.Bleed = 4.f;
        look.Sharpen = 0.7f;
        look.Smear = 0.55f;
        look.Noise = 0.07f;
        look.Glitch = 0.6f;
    }
    else if( inVideo == 2 )
    {
        // A 2006 phone: QVGA at best, its colour a quarter of that, blocks wherever it moves.
        look.Bleed = 2.f;
        look.Sharpen = 0.25f;
        look.Smear = 0.3f;
        look.Block = 2.f;
        look.Noise = 0.13f;
    }
    return look;
}


void Director::Operate( const Plan& inPlan, int inCutIndex, float inHeld, float inDeltaTime, float& ioFov )
{
    const uint32_t clip = static_cast<uint32_t>( std::max( inCutIndex, 0 ) );
    const float held = std::max( inHeld, 0.f );
    // The zoom rocker (camcorders; the phones have none): every few seconds the guest zooms in on
    // something or back out, and the eased framing makes it a zoom. Some clips start on a zoom.
    if( inPlan.Device == 1 )
    {
        const float every = 2.2f + 3.f * VenueTiming::Noise( clip, 161u );
        const int step = static_cast<int>( held / every ) + ( VenueTiming::Noise( clip, 163u ) < 0.3f ? 1 : 0 );
        if( step > 0 )
        {
            const float zoom = std::exp2( ( VenueTiming::Noise( clip * 16u + static_cast<uint32_t>( step ), 162u ) - 0.62f ) * 1.6f );
            ioFov *= std::clamp( zoom, 0.4f, 1.25f );
        }
    }
    // The auto exposure after REC: it opens up too far and hunts back. The phones take longer.
    const bool phone = inPlan.Device == 2;
    const float rate = phone ? 1.6f : 2.6f;
    m_hunt = ( phone ? 0.9f : 0.6f ) * std::exp( -held * rate ) * std::cos( held * ( phone ? 5.f : 8.f ) );
    // Getting bumped by someone dancing past.
    if( VenueTiming::Noise( clip, 181u ) < 0.4f )
    {
        const float at = 0.8f + 4.f * VenueTiming::Noise( clip, 182u );
        if( held >= at && held - std::max( inDeltaTime, 0.f ) < at )
        {
            Kick( 0.9f );
        }
    }
}


float Director::LensOverscan() const
{
    // The bend reaches about four tenths of its radius, the ripples a little more: at 24 degrees
    // the camera films 1.3 times wider. (Past that the lens pass folds the picture back on itself.)
    return 1.f + 0.3f * std::clamp( m_lensDegrees / 24.f, 0.f, 1.f );
}


float Director::HoleShadowAngle( float inDistance )
{
    // What a camera hovering at a distance sees of a Schwarzschild hole: the sine of the black's
    // angle is sqrt(27)/2 r sqrt(1 - 1/r), under a right angle outside the photon sphere and
    // over it inside.
    const float distance = std::max( inDistance, 1.f );
    const float sine = std::min( 2.5980762f / distance * std::sqrt( 1.f - 1.f / distance ), 1.f );
    return distance >= 1.5f ? std::asin( sine ) : 3.14159265f - std::asin( sine );
}


float Director::HoleDistanceFor( float inAngle )
{
    // The angle falls steadily as the distance grows: halve the bracket.
    const float angle = std::clamp( inAngle, 0.002f, 3.14159265f );
    float low = 1.f;
    float high = 2000.f;
    for( int i = 0; i < 48; ++i )
    {
        const float middle = 0.5f * ( low + high );
        ( HoleShadowAngle( middle ) > angle ? low : high ) = middle;
    }
    return 0.5f * ( low + high );
}


void Director::ApplyVideo( double inSeconds, float inHeld, const Vector3& inEye, const Vector3& inTarget )
{
    if( !m_main || !m_main->HasComponent<PostProcess>() )
    {
        return;
    }
    PostProcess& post = m_main->GetComponent<PostProcess>();
    const bool video = m_grade.Video > 0;
    // The passes over the picture, in order: gravity's lens, the home video's, the picture as
    // text, then the set switching off.
    const bool ascii = m_picture == 1;
    const bool off = m_pictureOff >= 0.f;
    const bool lens = ( m_lensDegrees > 0.01f || m_hole.Traced ) && m_main->HasComponent<Camera>();
    const bool fringe = lens && m_lensDegrees > 0.01f;
    const auto lists = [&post]( const char* inGraph ) {
        const std::string wanted = Path( inGraph ).GetLocalPathString();
        return std::any_of( post.Graphs.begin(), post.Graphs.end(), [&wanted]( const Path& inPath ) { return inPath.GetLocalPathString() == wanted; } );
    };
    if( lens != lists( kLensGraph ) || fringe != lists( kFringeGraph ) || video != lists( kCamcorderGraph ) || ascii != lists( kAsciiGraph ) || off != lists( kPictureOffGraph )
        || post.Graphs.size() != static_cast<size_t>( ( lens ? 1 : 0 ) + ( fringe ? 1 : 0 ) + ( video ? 1 : 0 ) + ( ascii ? 1 : 0 ) + ( off ? 1 : 0 ) ) )
    {
        post.Graphs.clear();
        if( lens ) post.Graphs.push_back( Path( kLensGraph ) );
        if( fringe ) post.Graphs.push_back( Path( kFringeGraph ) );
        if( video ) post.Graphs.push_back( Path( kCamcorderGraph ) );
        if( ascii ) post.Graphs.push_back( Path( kAsciiGraph ) );
        if( off ) post.Graphs.push_back( Path( kPictureOffGraph ) );
    }
    if( lens )
    {
        // Where the mass is from the lens: right, up and ahead of the camera as it now stands
        // (its roll and sway included), so the pass can work in the camera's own directions.
        Transform& transform = m_main->GetComponent<Transform>();
        Camera& camera = m_main->GetComponent<Camera>();
        const bool traced = m_hole.Traced && m_hole.Horizon > 0.f;
        const Vector3 offset = m_lensAt - transform.GetWorldPosition();
        const Vector3 toMass = traced ? m_hole.Toward.Normalized() : offset.Normalized();
        const auto seenFrom = [&transform]( const Vector3& inWorld ) {
            return Vector4( inWorld.Dot( transform.Right() ), inWorld.Dot( transform.Up() ), inWorld.Dot( transform.Front() ), 0.f );
        };
        // The camera films wider than the shot while the lens bends (LensOverscan): the view is
        // the middle of its picture.
        const float overscan = LensOverscan();
        const Vector4 view( std::tan( camera.GetFOV() * 3.14159265f / 360.f ) / overscan, std::max( camera.GetAspectRatio(), 0.1f ), overscan, 0.f );
        const float radians = m_lensDegrees * 3.14159265f / 180.f;
        const float seconds = std::fmod( m_lensSeconds, 600.f );
        Moonlight::ShaderGraphParams& params = post.GraphParams.ByGraph[Path( kLensGraph ).GetLocalPathString()];
        params.Set( "Mass", seenFrom( toMass ) );
        params.Set( "Radius", Vector4( radians ) );
        params.Set( "Ripple", Vector4( m_lensRipple ) );
        params.Set( "Lens", view );
        params.Set( "Seconds", Vector4( seconds ) );
        // The hole itself: how far from it the camera hangs, in its horizon's radii. From where
        // the camera stands it takes so much of the sky; the story's crossing may take more.
        float distance = 1000.f;
        float angle = 0.f;
        if( traced )
        {
            const float stands = std::max( m_hole.Stands / m_hole.Horizon, 1.5f );
            angle = std::max( HoleShadowAngle( stands ), std::clamp( m_hole.Cross, 0.f, 1.f ) * 3.14159265f );
            distance = HoleDistanceFor( angle );
        }
        params.Set( "Fall", Vector4( distance, traced ? 1.f : 0.f, std::clamp( m_hole.Red, 0.f, 1.f ), 0.f ) );
        // What is near the camera falls with it: left unbent as the black comes to be a good part of the sky.
        params.Set( "Near", Vector4( std::max( m_hole.Near, 0.f ), VenueTiming::Smooth( ( angle * 180.f / 3.14159265f - 38.f ) / 20.f ), 0.f, 0.f ) );
        params.Set( "Axis", seenFrom( m_hole.Axis.Normalized() ) );
        params.Set( "Disk", Vector4( m_hole.DiskInner, std::max( m_hole.DiskOuter, m_hole.DiskInner + 0.1f ), m_hole.DiskHeat, 0.f ) );
        params.Set( "Light", Vector4( m_hole.Tint.x, m_hole.Tint.y, m_hole.Tint.z, 1.f ) );
        params.Set( "Pole", seenFrom( m_hole.Pole.Normalized() ) );
        params.Set( "Centre", seenFrom( m_hole.Centre.Normalized() ) );
        params.Set( "Sky", Vector4( m_hole.Stars, m_hole.MilkyWay, 0.f, 0.f ) );
        if( fringe )
        {
            // (After the lens pass the picture is the view itself.)
            Moonlight::ShaderGraphParams& parting = post.GraphParams.ByGraph[Path( kFringeGraph ).GetLocalPathString()];
            parting.Set( "Mass", seenFrom( toMass ) );
            parting.Set( "Radius", Vector4( radians ) );
            parting.Set( "Ripple", Vector4( m_lensRipple ) );
            parting.Set( "Lens", Vector4( view.x, view.y, 1.f, 0.f ) );
            parting.Set( "Seconds", Vector4( seconds ) );
        }
    }
    if( ascii )
    {
        // The text crawls: each cell picks between its brightness's two glyphs anew six times a second.
        static const float kRows = CommandLine::GetFloat( "--venue-ascii-rows", 0.f );
        Moonlight::ShaderGraphParams& params = post.GraphParams.ByGraph[Path( kAsciiGraph ).GetLocalPathString()];
        params.Set( "Shuffle", Vector4( static_cast<float>( std::fmod( std::max( inSeconds, 0.0 ) * 6.0, 100000.0 ) ) ) );
        if( kRows > 0.f )
        {
            params.Set( "Rows", Vector4( kRows ) );
        }
    }
    if( off )
    {
        post.GraphParams.ByGraph[Path( kPictureOffGraph ).GetLocalPathString()].Set( "Seconds", Vector4( m_pictureOff ) );
    }
    if( video )
    {
        const VideoLook look = VideoFor( m_grade.Video );
        // The REC break: the first couple of frames of a clip are black, then the tape tears for a
        // moment as it gets up to speed (camcorders; a phone just starts).
        const float held = std::max( inHeld, 0.f );
        const float black = m_footage > 0 && held < 0.08f ? 1.f : 0.f;
        const float tear = m_footage > 0 ? look.Glitch * std::max( 0.f, 1.f - ( held - 0.08f ) / 0.3f ) : 0.f;
        const int frame = m_grainFrame >= 0 ? m_grainFrame : static_cast<int>( inSeconds * 30.0 );
        Moonlight::ShaderGraphParams& params = post.GraphParams.ByGraph[Path( kCamcorderGraph ).GetLocalPathString()];
        params.Set( "Bleed", Vector4( look.Bleed ) );
        params.Set( "Sharpen", Vector4( look.Sharpen ) );
        params.Set( "Smear", Vector4( look.Smear ) );
        params.Set( "Block", Vector4( look.Block ) );
        params.Set( "Noise", Vector4( look.Noise ) );
        params.Set( "Break", Vector4( black > 0.f ? 1.f : std::min( tear, 0.98f ) ) );
        params.Set( "Seed", Vector4( static_cast<float>( frame % 997 ) ) );
        // The date stamp: camcorders only (the phones never stamped), when the player wants it.
        static const bool kForceStamp = CommandLine::Has( "--venue-datestamp" );
        const bool stamp = m_grade.Video == 1 && ( kForceStamp || GameSettings::GetInstance().VenueDateStamp );
        params.Set( "Stamp", Vector4( stamp ? 1.f : 0.f ) );
        params.Set( "StampDate", Vector4( m_stampDate ) );
        params.Set( "StampYear", Vector4( m_stampYear ) );
        params.Set( "StampClock", Vector4( std::floor( m_stampClock + static_cast<float>( std::max( inSeconds, 0.0 ) ) ) ) );
    }
    // The light on top of the camcorder: hot on whatever is a couple of metres off, gone by six.
    if( m_grade.Light > 0.01f && !m_light && m_world )
    {
        m_light = m_world->CreateEntity( "Venue Camera Light" );
        if( m_light )
        {
            m_light->AddComponent<Transform>( "Venue Camera Light" );
            Light& light = m_light->AddComponent<Light>();
            light.LightType = Moonlight::LightType::Spot;
            light.Color = Vector3( 1.f, 0.9f, 0.74f );
            light.Range = 6.5f;
            light.InnerConeAngle = 14.f;
            light.OuterConeAngle = 34.f;
            light.CastShadows = false;
        }
    }
    if( m_light )
    {
        m_light->GetComponent<Light>().Intensity = m_grade.Light;
        Transform& transform = m_light->GetComponent<Transform>();
        // Just above the lens, aimed with it.
        transform.SetPosition( VenueLayout::kVenueOrigin + inEye + Vector3( 0.f, 0.06f, 0.f ) );
        transform.LookAt( VenueLayout::kVenueOrigin + inTarget );
    }
}


float Director::BandLift() const
{
    return m_band ? m_band->Lift() : 0.f;
}


Vector3 Director::SubjectPoint( const Plan& inPlan, bool inHead ) const
{
    if( inPlan.Subjects.empty() || !m_band )
    {
        return OnStage( Vector3( 0.f, 2.7f, 4.2f ) );
    }
    Vector3 sum( 0.f, 0.f, 0.f );
    int count = 0;
    for( int member : inPlan.Subjects )
    {
        if( member < 0 ) continue;
        sum = sum + ( inHead ? m_band->HeadOf( member ) : m_band->ChestOf( member ) );
        ++count;
    }
    return count > 0 ? sum * ( 1.f / static_cast<float>( count ) ) : OnStage( Vector3( 0.f, 2.7f, 4.2f ) );
}


void Director::Contain( Vector3& ioEye, bool inAmongCrowd, float inCeilingMargin ) const
{
    // Out of the floor a scene keeps clear (a pillar, a desk: VenueCrowdKeepOut) unless over its
    // top: a camera among the crowd steps out of the pillar it would stand in. (First, so the
    // pit and the room below still have the last word.)
    for( const VenuePlan::Footprint& keep : m_plan.KeepOuts )
    {
        if( ioEye.y < keep.Bottom || ioEye.y > keep.Top + 0.3f ) continue;
        const Vector3 out = keep.PushOut( ioEye.x, ioEye.z, 0.3f );
        ioEye.x = out.x;
        ioEye.z = out.z;
    }
    // Low cameras stay out of the audience: in the photo pit between the barricade and the stage,
    // or up over their heads. The limit eases back as the camera rises (free by about 4.6 m), so
    // a jib booming up out of the pit moves off over the crowd without a jump.
    if( !inAmongCrowd )
    {
        const float over = std::max( 0.f, ioEye.y - 3.f ) / 1.6f;
        const float limit = m_plan.Stage.BarricadeZ + 0.3f - over * over * 40.f;
        ioEye.z = std::max( ioEye.z, limit );
    }
    // And all stay inside the room: in front of the back wall, under the rig, between the walls.
    ioEye.z = std::max( ioEye.z, m_room.Back + 1.5f );
    if( m_room.Ceiling < 900.f )
    {
        ioEye.y = std::min( ioEye.y, m_room.Ceiling - inCeilingMargin );
    }
    if( ioEye.z < 0.f )
    {
        ioEye.x = std::clamp( ioEye.x, -( m_room.HalfWidth - 1.f ), m_room.HalfWidth - 1.f );
    }
}


void Director::Frame( const Plan& inPlan, float inHeld, Vector3& outEye, Vector3& outTarget, float& outFov, Vector3* outUp, float* outRoll ) const
{
    // A shot in venue space: where the camera sits and looks, then how it moves while held.
    const float side = ( inPlan.Variant % 2 == 0 ) ? -1.f : 1.f;
    const float alt = ( inPlan.Variant & 2 ) != 0 ? 1.f : 0.f;
    const int subject = inPlan.Subjects.size() == 1 ? inPlan.Subjects[0] : -1;
    const bool duo = inPlan.Subjects.size() >= 2;
    const float held = std::max( inHeld, 0.f );
    // The move's progress: most of it in the first few seconds, then it keeps creeping rather
    // than coming to rest, however long the shot is held.
    const float progress = inPlan.Static ? 0.f : std::min( 1.f - std::exp( -held / 5.f ) + held * 0.03f, 3.f );
    float drift = 0.f;    // degrees of orbit over the shot
    float dolly = 0.f;    // metres toward the target over the shot
    bool amongCrowd = false;
    // A camera spot of the venue's own: where its author put it, not kept to the room.
    bool authored = false;
    // Its roll (VenuePlan::CameraSpot::Roll), handed back in outRoll.
    float roll = 0.f;
    if( outRoll ) *outRoll = 0.f;
    const auto pick = [this, &inPlan]( VenuePlan::CameraSpot::Kind inKind ) { return SpotFor( inKind, inPlan.Variant ); };
    if( outUp ) *outUp = Vector3::Up;
    Vector3 headstock;
    Vector3 body;
    Vector3 face;
    Vector3 edge;
    if( inPlan.Frame == Framing::Neck && m_band && m_band->NeckOf( subject >= 0 ? subject : VenueData::Guitar, headstock, body, face, edge ) )
    {
        // Mounted out past the headstock and up off the fretboard, looking down the length of the
        // neck at an angle to the body, the player beyond it. Rolled with the guitar, no drift, no
        // easing: it's bolted on, and the guitar's float is what keeps it smooth.
        face = face.Normalized();
        edge = edge.Normalized();
        const Vector3 along = ( body - headstock ).Normalized();
        outEye = headstock - along * 0.14f + face * 0.2f + edge * 0.02f;
        outTarget = Lerp( headstock, body, 0.55f ) + edge * 0.05f;
        outFov = 60.f;
        if( outUp ) *outUp = ( edge * 0.7f + face * 0.3f ).Normalized();
        return;
    }
    // The drummer's shots are placed for a drummer facing the crowd and turn with their spot.
    const Vector3 drums = m_plan.SpotOf( VenueData::Drums ).Feet + Vector3( 0.f, BandLift(), 0.f );
    switch( inPlan.Frame )
    {
    case Framing::Finale:
    {
        if( const auto& tape = m_finale.Tape; tape.Recording )
        {
            outEye = tape.Eye;
            outTarget = tape.Target;
            outFov = tape.Fov;
            if( outRoll ) *outRoll = tape.Roll;
            return;
        }
        if( subject >= 0 )
        {
            const auto portrait = FinaleCamera::Portrait( m_plan, subject, m_band->HeadOf( subject ), m_band->ChestOf( subject ),
                m_finale.Right, m_finale.Progress );
            outEye = portrait.Eye;
            outTarget = portrait.Target;
            outFov = portrait.Fov;
            // Let this close lens cross the inferred barricade. In a wraparound audience
            // (drive-in) it can otherwise clamp the lens right inside the keyboardist.
            // Respect the physical keep-outs and leave clearance under the basement joists.
            Contain( outEye, true, 0.22f );
            return;
        }
        const auto* spot = inPlan.FinaleSpot;
        if( spot )
        {
            outEye = spot->Eye;
            outTarget = SpotTarget( *spot, nullptr );
            // A tracking lens is carried by the actor's path. Its transform
            // at scene collection predates both the lap and the story gates.
            if( spot->Marker && StartsWith( spot->Tag, "finale/ride/" ) )
            {
                auto& lens = spot->Marker->GetComponent<Transform>();
                outEye = lens.GetWorldPosition() - VenueLayout::kVenueOrigin;
                outTarget = lens.TransformPoint( Vector3( 0.f, 0.f, 3.f ) ) - VenueLayout::kVenueOrigin;
            }
            outFov = spot->FieldOfView;
            if( outRoll ) *outRoll = spot->Roll;
        }
        else
        {
            // A procedural fallback room has no markers.
            outEye = OnStage( Vector3( 0.f, 6.4f, -17.f ) );
            Contain( outEye, true );
            outTarget = m_plan.MemberCentre() + Vector3( 0.f, 2.f, 0.f );
            outFov = 54.f;
        }
        if( m_finale.Member == kFinaleWide )
        {
            const auto wide = FinaleCamera::Pullback( m_plan, { outEye, outTarget, outFov },
                m_main->GetComponent<Camera>().GetAspectRatio(), m_finale.Progress );
            outEye = wide.Eye;
            outTarget = wide.Target;
            outFov = wide.Fov;
        }
        return;
    }
    case Framing::Arrival:
    {
        const int last = static_cast<int>( m_arrival.size() ) - 1;
        // A glide follows the authored path all the way to its final composition.
        // Spend the walk's usual pan and zoom time easing to rest instead.
        const float phase = inPlan.Handheld
            ? std::clamp( held / kArrivalInterval, 0.f, static_cast<float>( last ) )
            : last * VenueTiming::Smooth( held / ( last * kArrivalInterval + kArrivalTail ) );
        const int i = std::min( static_cast<int>( phase ), last - 1 );
        const float u = phase - i;
        const auto& a = m_arrival[std::max( i - 1, 0 )];
        const auto& b = m_arrival[i];
        const auto& c = m_arrival[i + 1];
        const auto& d = m_arrival[std::min( i + 2, last )];
        const auto walk = [u]( const Vector3& a, const Vector3& b, const Vector3& c, const Vector3& d ) {
            const float u2 = u * u, u3 = u2 * u;
            return b * ( 2.f*u3 - 3.f*u2 + 1.f ) + ( c-a ) * ( 0.5f*(u3 - 2.f*u2 + u) )
                 + c * ( 3.f*u2 - 2.f*u3 ) + ( d-b ) * ( 0.5f*(u3-u2) );
        };
        outEye = walk( a.Eye, b.Eye, c.Eye, d.Eye );
        const Vector3 ahead = walk( a.Forward, b.Forward, c.Forward, d.Forward );
        const float step = held * ( 1.72f * 2.f * kPi );
        const float gain = inPlan.Handheld ? std::min( phase, 1.f ) * std::min( last - phase, 1.f ) : 0.f;
        outEye.y += gain * 0.025f * std::sin( step );
        const Vector3 walking = ahead.Length() > 0.01f ? ahead.Normalized() : b.Forward;
        outTarget = outEye + walking * 10.f;
        if( outUp ) *outUp = ( Vector3::Up + b.Forward.Cross( Vector3::Up ) * ( gain * 0.012f * std::sin( step * 0.5f ) ) ).Normalized();
        outFov = b.FieldOfView + ( c.FieldOfView - b.FieldOfView ) * VenueTiming::Smooth( u );
        if( !inPlan.Handheld ) return;
        const float tail = held - static_cast<float>( last ) * kArrivalInterval;
        const bool anyone = std::any_of( m_plan.Members.begin(), m_plan.Members.end(), []( const VenuePlan::Spot& s ) { return s.Present; } );
        if( tail <= 0.f || !anyone )
        {
            return;
        }
        // Stopped at the last mark: whip round onto the band, landing a little off them, and
        // crash-zoom in, overshooting, then pull back and nudge the framing onto them.
        const Vector3 centre = m_plan.MemberCentre();
        const Vector3 band = centre + Vector3( 0.f, 1.3f, 0.f );
        const float distance = std::max( ( band - outEye ).Length(), 1.f );
        const Vector3 toBand = ( band - outEye ) * ( 1.f / distance );
        const Vector3 across = toBand.Cross( Vector3::Up ).Length() > 1e-3f ? toBand.Cross( Vector3::Up ).Normalized() : Vector3( 1.f, 0.f, 0.f );
        const float whip = VenueTiming::Smooth( ( tail - kArrivalSettle ) / kArrivalWhip );
        const float zoomTime = tail - kArrivalZoomStart;
        const float reframe = VenueTiming::Smooth( ( zoomTime - kArrivalZoomPeak * 0.7f ) / 0.5f );
        const Vector3 miss = ( across * 0.35f + Vector3( 0.f, 0.25f, 0.f ) ) * ( distance * 0.035f * ( 1.f - reframe ) );
        const Vector3 aim = Lerp( walking, ( band + miss - outEye ).Normalized(), whip );
        outTarget = outEye + ( aim.Length() > 1e-3f ? aim.Normalized() : toBand ) * distance;
        // Zoomed in to the band's width plus a little room (assuming a 16:9 picture), in log space
        // so the push reads even. The zoom is a spring let go from rest: it builds up like a
        // zoom rocker, overshoots, pulls back and hunts once before it settles.
        float spread = 0.f;
        for( const VenuePlan::Spot& spot : m_plan.Members )
        {
            if( !spot.Present ) continue;
            spread = std::max( spread, Vector3( spot.Feet.x - centre.x, 0.f, spot.Feet.z - centre.z ).Length() );
        }
        const float halfWidth = spread * 0.85f + 1.f;
        const float wide = std::tan( outFov * 0.5f * kPi / 180.f );
        const float tight = std::min( wide, halfWidth / distance / ( 16.f / 9.f ) );
        const float ring = kPi / kArrivalZoomPeak;
        const float damping = ring * std::log( 1.f / kArrivalOvershoot ) / kPi;
        const float s = std::max( zoomTime, 0.f );
        const float push = 1.f - std::exp( -damping * s ) * ( std::cos( ring * s ) + damping / ring * std::sin( ring * s ) );
        outFov = 2.f * std::atan( wide * std::pow( tight / wide, push ) ) * 180.f / kPi;
        return;
    }
    case Framing::Far:
        if( subject >= 0 )
        {
            outTarget = SubjectPoint( inPlan, false );
            outEye = outTarget + FromMember( subject, Vector3( side * 3.f, 1.4f, -9.f ) );
            outFov = 30.f;
        }
        else if( const VenuePlan::CameraSpot* spot = pick( VenuePlan::CameraSpot::Kind::Wide ) )
        {
            // The venue's own wide: held, creeping in.
            outEye = spot->Eye;
            outTarget = SpotTarget( *spot, nullptr );
            outFov = spot->FieldOfView;
            roll = spot->Roll;
            authored = true;
            drift = 2.f * side;
            dolly = 1.f;
            break;
        }
        else
        {
            outTarget = OnStage( Vector3( 0.f, 2.8f, 4.5f ) );
            outEye = OnStage( alt > 0.f ? Vector3( side * 9.f, 5.5f, -13.f ) : Vector3( side * 1.5f, 6.4f, -17.f ) );
            outTarget.y -= 0.6f;
            outFov = 42.f;
        }
        drift = 6.f * side;
        dolly = 1.5f;
        break;
    case Framing::Overhead:
        outTarget = OnStage( Vector3( 0.f, 2.f, 4.f ) );
        outEye = OnStage( Vector3( side * 6.f, 9.5f, -7.f ) );
        outFov = 55.f;
        drift = 14.f * side;
        break;
    case Framing::Near:
        if( subject >= 0 || duo )
        {
            outTarget = SubjectPoint( inPlan, false ) + Vector3( 0.f, 0.15f, 0.f );
            const float distance = duo ? 5.f : subject == VenueData::Drums ? 3.4f : 3.f;
            outEye = outTarget + FromMember( subject, Vector3( side * ( 1.2f + alt ), 0.25f - alt * 0.5f, -distance ) );
            outFov = duo ? 48.f : 42.f;
        }
        else
        {
            outTarget = OnStage( Vector3( 0.f, 2.6f, 4.f ) );
            outEye = OnStage( Vector3( side * 3.f, 2.2f - alt * 0.5f, -3.4f ) );
            outFov = 62.f;
        }
        drift = 5.f * side;
        dolly = 0.6f;
        break;
    case Framing::Behind:
        if( subject >= 0 && subject != VenueData::Drums )
        {
            // Over their shoulder at the crowd they're playing to, rising a little as it's held.
            const Vector3 chest = SubjectPoint( inPlan, false );
            outEye = chest + FromMember( subject, Vector3( side * 0.75f, 0.55f + 0.35f * std::min( progress, 1.5f ), 2.3f ) );
            outTarget = chest + FromMember( subject, Vector3( -side * 1.2f, -0.3f, -12.f ) );
            outFov = 54.f;
            dolly = 0.4f;
        }
        else if( subject == VenueData::Drums )
        {
            // From behind the throne, over the drummer's head and the kit at the whole room.
            outEye = AtDrums( drums + Vector3( side * 0.9f, 1.95f, 1.8f ) );
            outTarget = AtDrums( Vector3( -side * 1.f, 1.7f, -10.f ) );
            outFov = 62.f;
            drift = 5.f * side;
        }
        else
        {
            // Along the back of the stage, the band's backs against the lit crowd.
            const float travel = std::min( progress, 2.f );
            outEye = OnStage( Vector3( side * ( 2.6f - 1.6f * travel ), 3.6f + 0.3f * travel, 9.8f ) );
            outTarget = OnStage( Vector3( 0.f, 1.8f, -6.f ) );
            outFov = 66.f;
        }
        break;
    case Framing::CloseHead:
    {
        // (No subject: the singer, where there is one; DropAbsent makes it a wide otherwise.)
        const bool singer = subject < 0 && !duo && m_band && m_band->HasMember( VenueData::Vocals );
        outTarget = subject >= 0 || duo ? SubjectPoint( inPlan, true )
            : singer ? m_band->HeadOf( VenueData::Vocals ) : OnStage( Vector3( 0.f, 2.9f, 1.6f ) );
        outEye = outTarget + FromMember( singer ? VenueData::Vocals : subject, Vector3( side * 0.7f, 0.05f - alt * 0.2f, -1.4f ) );
        outFov = 32.f;
        drift = 7.f * side;
        break;
    }
    case Framing::Neck:    // no guitar to ride: a close-up of the hands instead
    case Framing::CloseHand:
        if( subject == VenueData::Drums )
        {
            outTarget = m_band ? m_band->HandsOf( subject ) : AtDrums( drums + Vector3( 0.f, 0.9f, -0.5f ) );
            outEye = AtDrums( drums + Vector3( side * 1.4f, 1.6f, -1.2f ) );
            outFov = 40.f;
        }
        else
        {
            outTarget = m_band && subject >= 0 ? m_band->HandsOf( subject ) : SubjectPoint( inPlan, false );
            outEye = outTarget + FromMember( subject, Vector3( side * 0.5f, 0.25f, -1.1f ) );
            outFov = 34.f;
        }
        drift = 6.f * side;
        break;
    case Framing::Kick:
        outTarget = AtDrums( drums + Vector3( 0.f, 0.45f, -0.6f ) );
        outEye = AtDrums( drums + Vector3( side * 0.4f, 0.35f, -2.2f ) );
        outFov = 46.f;
        dolly = 0.3f;
        break;
    case Framing::Wall:
        outTarget = Vector3( m_plan.ShotOffset.x, 6.9f + m_plan.ShotOffset.y, m_plan.Stage.BackWallZ );
        outEye = OnStage( Vector3( 0.f, 5.5f, -4.f ) );
        outFov = 50.f;
        break;
    case Framing::Crowd:
        outEye = subject >= 0 ? SubjectPoint( inPlan, true ) + Vector3( side * 0.6f, 0.4f, 0.8f ) : OnStage( Vector3( side * 4.f, 3.6f, 0.4f ) );
        outTarget = OnStage( Vector3( -side * 2.f, 1.4f, -12.f ) );
        outFov = 60.f;
        drift = 10.f * side;
        break;
    case Framing::Surfer:
    {
        // Up on a camera platform at the front of the pit, off to one side and looking down on
        // them so they read against the crowd rather than among its raised arms, panning with them
        // from the back of the room to the barricade: zoomed in while they're far off (about
        // four metres of crowd across the frame), widening as they come.
        outEye = Vector3( m_surferSide * 2.5f, 5.2f, m_plan.Stage.BarricadeZ + 1.2f );
        outTarget = m_surferPosition;
        const float distance = std::max( ( outTarget - outEye ).Length(), 0.5f );
        outFov = std::clamp( 2.f * std::atan( 2.f / distance ) * 180.f / kPi, 20.f, 65.f );
        break;
    }
    case Framing::Crane:
    {
        // A jib arm: from low in the pit it booms up and back over the crowd's heads, the band
        // shrinking into the whole stage (the alternate take comes down the same arc into the pit).
        float boom = std::min( progress * 0.75f, 1.2f );
        if( alt > 0.f ) boom = 1.f - std::min( boom, 1.f );
        if( const VenuePlan::CameraSpot* spot = pick( VenuePlan::CameraSpot::Kind::Crane ) )
        {
            // The venue's own crane position: the arm rises into it from lower and further in
            // (the alternate take comes down out of it).
            const float rest = 1.f - std::min( boom, 1.f );
            const Vector3 flat = Vector3( spot->Forward.x, 0.f, spot->Forward.z ).Length() > 1e-3f ? Vector3( spot->Forward.x, 0.f, spot->Forward.z ).Normalized() : Vector3( 0.f, 0.f, 1.f );
            outEye = spot->Eye + Vector3( 0.f, -2.2f * rest, 0.f ) + flat * ( 2.f * rest );
            outEye.y = std::max( outEye.y, 0.8f );
            outTarget = SpotTarget( *spot, nullptr );
            outFov = spot->FieldOfView;
            roll = spot->Roll;
            authored = true;
            break;
        }
        outEye = OnStage( Vector3( side * ( 5.f - 3.f * boom ), 2.f + 6.5f * std::sqrt( boom ), -1.2f - 9.8f * boom * boom ) );
        outTarget = OnStage( Vector3( 0.f, 2.7f - 0.4f * boom, 4.2f ) );
        outFov = 58.f - 12.f * std::min( boom, 1.f );
        break;
    }
    case Framing::Dolly:
    {
        // On a track along the pit rail, below the deck's edge: the front line from underneath,
        // the rig behind them, sliding past at walking pace.
        const float x = side * std::clamp( -6.5f + held * 0.8f, -6.5f, 6.5f );
        outEye = Vector3( x + m_plan.ShotOffset.x, 1.7f, m_plan.Stage.BarricadeZ + 0.4f );
        outTarget = OnStage( Vector3( x * 0.35f, 2.75f, 3.8f ) );
        outFov = 52.f;
        break;
    }
    case Framing::Drone:
    {
        // Flown in from the back of the house over the crowd, sinking toward the stage.
        const float top = std::min( m_room.Ceiling - 2.5f, 13.f );
        const float start = std::max( m_room.Back + 4.f, -40.f );
        outEye = Vector3( side * ( 4.f - std::min( held * 0.25f, 4.f ) ), top - std::min( held * 0.35f, 4.f ), std::min( start + held * 2.4f, -7.f ) );
        outTarget = OnStage( Vector3( 0.f, 2.4f, 5.f ) );
        outFov = 55.f;
        break;
    }
    case Framing::Orbit:
    {
        // High and slow round the front of the stage.
        const float angle = side * std::min( 30.f + held * 2.5f, 75.f ) * kPi / 180.f;
        const float height = std::min( m_room.Ceiling - 2.5f, 10.f );
        outTarget = OnStage( Vector3( 0.f, 2.2f, 3.5f ) );
        outEye = Vector3( outTarget.x + std::sin( angle ) * 15.f, height, outTarget.z - std::cos( angle ) * 15.f );
        outFov = 50.f;
        break;
    }
    case Framing::LongLens:
    {
        // From the mixing desk on a long lens: the stage flattened against its lights, the
        // crowd's heads and hands soft in the foreground. A slow zoom in while it's held.
        amongCrowd = true;
        if( const VenuePlan::CameraSpot* spot = pick( VenuePlan::CameraSpot::Kind::Desk ) )
        {
            outEye = spot->Eye;
            roll = spot->Roll;
            authored = true;
        }
        else
        {
            outEye = Vector3( side * 1.6f + m_plan.ShotOffset.x, 2.7f, std::max( m_room.DeskZ + 1.4f, m_room.Back + 2.f ) );
        }
        outTarget = subject >= 0 || duo ? SubjectPoint( inPlan, false ) + Vector3( 0.f, 0.2f, 0.f ) : OnStage( Vector3( 0.f, 2.7f, 4.f ) );
        const float distance = std::max( ( outTarget - outEye ).Length(), 1.f );
        const float half = subject >= 0 ? 1.5f : duo ? 2.4f : 3.3f;
        outFov = std::clamp( 2.f * std::atan( half / distance ) * 180.f / kPi, 5.f, 34.f ) * ( 1.f - 0.08f * std::min( progress, 1.5f ) );
        break;
    }
    case Framing::CrowdPov:
        // In the crowd a few rows back, on tiptoe: the stage through everyone's raised hands.
        amongCrowd = true;
        outEye = Vector3( side * 2.2f + m_plan.ShotOffset.x, 1.95f, -6.2f + m_plan.ShotOffset.z );
        outTarget = OnStage( Vector3( -side * 0.8f, 3.f, 2.5f ) );
        outFov = 58.f;
        dolly = 0.3f;
        break;
    case Framing::Profile:
        // From the wings across the stage: the band in a line, the crowd beyond the edge.
        outEye = OnStage( Vector3( side * 8.4f, 2.55f, 0.9f + 0.5f * std::min( progress, 2.f ) ) );
        outTarget = OnStage( Vector3( -side * 4.5f, 2.35f, 3.4f ) );
        outFov = 60.f;
        break;
    case Framing::DrumTop:
    {
        // Straight down on the kit from the rig, sinking toward it and turning slowly. The top
        // of the picture is upstage.
        outEye = AtDrums( drums + Vector3( side * 0.25f, 4.4f - 0.5f * std::min( progress, 1.5f ), -0.55f ) );
        outTarget = AtDrums( drums + Vector3( 0.f, 0.75f, -0.45f ) );
        outFov = 50.f;
        const float turn = side * ( 8.f + 6.f * progress ) * kPi / 180.f;
        if( outUp )
        {
            *outUp = Vector3( std::sin( turn ), 0.f, std::cos( turn ) );
            if( m_plan.SpotOf( VenueData::Drums ).Yaw != 180.f ) *outUp = AtDrums( drums + *outUp ) - drums;
        }
        break;
    }
    case Framing::DrumLow:
        // Low at the front of the riser, the drummer through the cymbals.
        outTarget = ( m_band && m_band->HasMember( VenueData::Drums ) ? m_band->HeadOf( VenueData::Drums ) : drums + Vector3( 0.f, 1.25f, 0.f ) ) + Vector3( 0.f, -0.2f, 0.f );
        outEye = AtDrums( drums + Vector3( side * 1.35f, 0.95f, -1.75f ) );
        outFov = 40.f;
        drift = 9.f * side;
        dolly = 0.3f;
        break;
    case Framing::LowHero:
    {
        // Down on the deck by their monitor, looking up: the player against the rig overhead.
        const bool there = m_band && subject >= 0 && m_band->HasMember( subject );
        const Vector3 feet = there ? m_band->FeetOf( subject ) : m_plan.SpotOf( VenueData::Vocals ).Feet;
        outTarget = ( there ? m_band->HeadOf( subject ) : feet + Vector3( 0.f, 1.7f, 0.f ) ) + Vector3( 0.f, -0.3f, 0.f );
        outEye = feet + FromMember( there ? subject : VenueData::Vocals, Vector3( side * 0.85f, 0.32f, -1.3f ) );
        outFov = 50.f;
        drift = 6.f * side;
        dolly = 0.25f;
        break;
    }
    case Framing::Push:
    {
        // A run in from over the crowd to the lip of the stage, most of it in the first second.
        const float run = 1.f - std::exp( -held / 1.1f );
        outEye = OnStage( Lerp( Vector3( side * 1.5f, 5.6f, -12.f ), Vector3( side * 0.6f, 2.7f, -1.3f ), run ) );
        outTarget = OnStage( Vector3( 0.f, 2.6f, 4.f ) );
        outFov = 56.f;
        break;
    }
    case Framing::PitRun:
    {
        // An operator at a half sprint down the photo pit with the camera on their shoulder,
        // like a reality show's crew chasing someone backstage: the lens ahead of them and turned
        // into the front row, faces going by at arm's length. At the end of the pit they slow,
        // swing round across the crowd and come back. The cut lands on them well into the run.
        constexpr float kHalfRun = 7.f;     // short of the tripods parked at the pit's ends
        constexpr float kTopSpeed = 2.7f;   // metres a second
        // A rounded triangle wave, not a sine: they hold close to the top speed across the whole
        // front of the crowd (over 84% of it for the middle four fifths of the pit) and only brake
        // in the last metre or so. The cut finds them at speed, a second and a half short of centre.
        constexpr float kSharp = 0.95f;     // 0: a sine's long slowing .. 1: an instant turn
        const float span = std::asin( kSharp );
        const float phase = -0.8f + held * kTopSpeed * span / ( kSharp * kHalfRun );
        const float swing = kSharp * std::sin( phase );
        const float x = side * kHalfRun * std::asin( swing ) / span;
        const float pace = side * std::cos( phase ) / std::sqrt( 1.f - swing * swing );    // of the top speed, signed along the pit
        outEye = Vector3( x + m_plan.ShotOffset.x, 1.55f, m_plan.Stage.BarricadeZ + 0.5f );
        outTarget = Vector3( x + m_plan.ShotOffset.x + pace * 1.6f, 1.6f, m_plan.CrowdFront() - 2.2f );
        outFov = 66.f;
        break;
    }
    case Framing::Story:
    {
        // A story shot: its spot, moving to its end spot over the hold (eased at both ends, or
        // tagged "lin" at one speed throughout).
        const StoryShot& shot = m_storyShots[static_cast<size_t>( std::max( inPlan.Variant, 0 ) ) % std::max<size_t>( m_storyShots.size(), 1 )];
        const VenuePlan::CameraSpot& a = m_plan.Cameras[shot.Spot];
        const VenuePlan::CameraSpot& b = m_plan.Cameras[shot.End >= 0 ? shot.End : shot.Spot];
        const float share = held / std::max( static_cast<float>( shot.Until - shot.From ), 0.1f );
        const float u = shot.Linear ? std::clamp( share, 0.f, 1.f ) : VenueTiming::Smooth( share );
        Vector3 forward;
        if( shot.Via.empty() )
        {
            outEye = Lerp( a.Eye, b.Eye, u );
            forward = Lerp( a.Forward, b.Forward, u );
            outFov = a.FieldOfView + ( b.FieldOfView - a.FieldOfView ) * u;
            roll = a.Roll + std::remainder( b.Roll - a.Roll, 360.f ) * u;
        }
        else
        {
            // Through the spots on the way: a Catmull-Rom curve, the ends held as their own
            // neighbours, so the camera passes through each one without stopping.
            std::vector<const VenuePlan::CameraSpot*> path;
            path.push_back( &a );
            for( int via : shot.Via ) path.push_back( &m_plan.Cameras[via] );
            if( shot.End >= 0 ) path.push_back( &b );
            const int last = static_cast<int>( path.size() ) - 1;
            const float along = u * static_cast<float>( last );
            const int k = std::clamp( static_cast<int>( along ), 0, last - 1 );
            const float t = along - static_cast<float>( k );
            const VenuePlan::CameraSpot& p1 = *path[k];
            const VenuePlan::CameraSpot& p2 = *path[k + 1];
            // The neighbours past either end: the end itself (the move eases out of and into
            // rest), or for a move at one speed the next step carried on, so evenly spaced spots
            // in a line are passed at exactly that speed from the first frame to the last.
            VenuePlan::CameraSpot p0 = *path[std::max( k - 1, 0 )];
            VenuePlan::CameraSpot p3 = *path[std::min( k + 2, last )];
            if( shot.Linear && k == 0 )
            {
                p0.Eye = p1.Eye * 2.f - p2.Eye;
                p0.Forward = p1.Forward * 2.f - p2.Forward;
                p0.FieldOfView = 2.f * p1.FieldOfView - p2.FieldOfView;
                p0.Roll = 2.f * p1.Roll - p2.Roll;
            }
            if( shot.Linear && k + 2 > last )
            {
                p3.Eye = p2.Eye * 2.f - p1.Eye;
                p3.Forward = p2.Forward * 2.f - p1.Forward;
                p3.FieldOfView = 2.f * p2.FieldOfView - p1.FieldOfView;
                p3.Roll = 2.f * p2.Roll - p1.Roll;
            }
            const float t2 = t * t;
            const float t3 = t2 * t;
            const float w0 = 0.5f * ( -t3 + 2.f * t2 - t );
            const float w1 = 0.5f * ( 3.f * t3 - 5.f * t2 + 2.f );
            const float w2 = 0.5f * ( -3.f * t3 + 4.f * t2 + t );
            const float w3 = 0.5f * ( t3 - t2 );
            outEye = p0.Eye * w0 + p1.Eye * w1 + p2.Eye * w2 + p3.Eye * w3;
            forward = p0.Forward * w0 + p1.Forward * w1 + p2.Forward * w2 + p3.Forward * w3;
            outFov = std::clamp( p0.FieldOfView * w0 + p1.FieldOfView * w1 + p2.FieldOfView * w2 + p3.FieldOfView * w3, 2.f, 120.f );
            // Each roll taken the short way round from p1's.
            const auto shortWay = [&p1]( float inRoll ) { return p1.Roll + std::remainder( inRoll - p1.Roll, 360.f ); };
            roll = shortWay( p0.Roll ) * w0 + p1.Roll * w1 + shortWay( p2.Roll ) * w2 + shortWay( p3.Roll ) * w3;
        }
        // The target is the focus point: where the shot's "f" says, else well ahead.
        float reach = 10.f;
        if( shot.FocusFrom > 0.f || shot.FocusTo > 0.f )
        {
            const float from = shot.FocusFrom > 0.f ? shot.FocusFrom : shot.FocusTo;
            const float to = shot.FocusTo > 0.f ? shot.FocusTo : shot.FocusFrom;
            reach = from + ( to - from ) * u;
        }
        outTarget = outEye + ( forward.Length() > 1e-3f ? forward.Normalized() : a.Forward ) * reach;
        authored = true;
        break;
    }
    case Framing::Spot:
    {
        // One of the venue's own close or custom positions (AddSpotCuts), held, on its subject
        // when it has one.
        if( m_plan.Cameras.empty() )
        {
            outTarget = SubjectPoint( inPlan, false );
            outEye = outTarget + Vector3( 0.f, 0.5f, -6.f );
            outFov = 45.f;
            break;
        }
        const VenuePlan::CameraSpot& spot = m_plan.Cameras[static_cast<size_t>( std::max( inPlan.Variant, 0 ) ) % m_plan.Cameras.size()];
        const Vector3 chest = SubjectPoint( inPlan, false );
        outEye = spot.Eye;
        outTarget = SpotTarget( spot, subject >= 0 || duo ? &chest : nullptr );
        outFov = spot.FieldOfView;
        roll = spot.Roll;
        authored = true;
        drift = 2.f * side;
        dolly = 0.3f;
        break;
    }
    }
    if( !authored ) Contain( outEye, amongCrowd );
    // The generic move: an orbit and a push in.
    outEye = Orbit( outEye, outTarget, drift * progress );
    const Vector3 toward = ( outTarget - outEye ).Normalized();
    outEye = outEye + toward * ( dolly * progress );
    if( !authored ) Contain( outEye, amongCrowd );
    if( outRoll ) *outRoll = roll;
}


float Director::LeadSideFor( const Plan& inPlan, const Vector3& inEye, const Vector3& inTarget ) const
{
    // In a story the band is the story, under a highway that is up nearly all song: the director's
    // own group shots turn the band a third of the way out to one side (their middle, the kit,
    // clear of the highway; the side by the cut), and the drummer's own shots (the kick, over the
    // kit, low through the cymbals) all the way, as a one-member shot is. A concert keeps those
    // framed as they are. (Only as far as the highway is up as the cut is taken: in a rest they
    // stay centred.)
    if( !m_storyShots.empty() && m_highwayShown > 0.f )
    {
        const bool whole = inPlan.Subjects.empty();
        const float side = ( inPlan.Variant % 2 == 0 ? 1.f : -1.f ) * m_highwayShown;
        if( inPlan.Frame == Framing::Kick || inPlan.Frame == Framing::DrumTop || inPlan.Frame == Framing::DrumLow )
        {
            return side;
        }
        if( whole && ( inPlan.Frame == Framing::Far || inPlan.Frame == Framing::LongLens || inPlan.Frame == Framing::Drone || inPlan.Frame == Framing::Orbit
            || inPlan.Frame == Framing::Behind || inPlan.Frame == Framing::Spot ) )
        {
            return side * kStoryGroupLead;
        }
        // One of the venue's own spots on one member: as a one-member shot.
        if( inPlan.Frame == Framing::Spot && inPlan.Subjects.size() == 1 )
        {
            return side;
        }
    }
    // One member, framed on them: not wide group shots, the guitar's neck camera (bolted on),
    // from behind, the kick drum or the crowd.
    const bool framed = inPlan.Frame == Framing::Near || inPlan.Frame == Framing::CloseHead || inPlan.Frame == Framing::CloseHand || inPlan.Frame == Framing::Far
        || inPlan.Frame == Framing::LowHero || inPlan.Frame == Framing::LongLens;
    if( !framed || inPlan.Subjects.size() != 1 || inPlan.Subjects[0] < 0 || !m_band || !m_band->HasMember( inPlan.Subjects[0] ) )
    {
        return 0.f;
    }
    // A sideways axis across the picture (either way: the side is relative to it, then turned
    // back through it, so which way the screen's right is doesn't matter).
    const Vector3 ahead = Vector3( inTarget.x - inEye.x, 0.f, inTarget.z - inEye.z );
    if( ahead.Length() < 1e-3f )
    {
        return 0.f;
    }
    const Vector3 across = ahead.Normalized().Cross( Vector3::Up ).Normalized();
    // Looking toward +across puts them on the -across side, looking into the frame over the
    // highway. Looking down the lens: their side of the stage.
    const int member = inPlan.Subjects[0];
    const float looking = m_band->GazeOf( member ).Dot( across );
    if( std::fabs( looking ) > 0.12f )
    {
        return looking > 0.f ? 1.f : -1.f;
    }
    const float standing = ( m_plan.SpotOf( member ).Feet - Vector3( 0.f, 0.f, 0.f ) ).Dot( across );
    if( std::fabs( standing ) > 0.5f )
    {
        return standing > 0.f ? -1.f : 1.f;
    }
    return inPlan.Variant % 2 == 0 ? 1.f : -1.f;
}


Vector3 Director::LeadRoom( const Vector3& inEye, const Vector3& inTarget, float inSide, float inFov, float inAspect )
{
    // Turn the aim (about the vertical, through the eye) toward inSide * across, far enough that
    // the subject, who was dead centre, sits 60% of the way out from the middle on the other side:
    // past the highway's edge at head height, inside the frame.
    constexpr float kOut = 0.6f;
    const Vector3 toward = inTarget - inEye;
    const Vector3 ahead( toward.x, 0.f, toward.z );
    const float reach = ahead.Length();
    if( reach < 1e-3f )
    {
        return inTarget;
    }
    const Vector3 forward = ahead * ( 1.f / reach );
    const Vector3 across = forward.Cross( Vector3::Up ).Normalized();
    const float halfWidth = std::tan( inFov * 0.5f * 3.14159265f / 180.f ) * std::max( inAspect, 0.1f );
    // (A side short of 1 turns that share of the way: a lead easing in.)
    const float angle = std::atan( kOut * halfWidth ) * std::min( std::fabs( inSide ), 1.f );
    const Vector3 turned = ( forward * std::cos( angle ) + across * ( ( inSide < 0.f ? -1.f : 1.f ) * std::sin( angle ) ) ) * reach;
    return inEye + Vector3( turned.x, toward.y, turned.z );
}


Director::Grade Director::GradeFor( const std::string& inLook )
{
    // Rock Band's post-processing looks, as the engine's grading can make them.
    Grade grade;
    if( inLook == kTapeLook )
    {
        // The band's little wide camera, kept at game resolution. No guest date stamp,
        // interlacing, render-target rebuild or stepped venue clock for a short insert.
        grade.Temperature = 0.12f;
        grade.Contrast = 1.10f;
        grade.Saturation = 1.08f;
        grade.Exposure = 0.38f;
        grade.Bloom = 0.85f;
        grade.Vignette = 0.28f;
        grade.Grain = 0.055f;
        return grade;
    }
    if( inLook == kFinaleLook )
    {
        // Carry the same print through all the rooms. A trace of the concert LUT gives
        // the mids its rose cast and the highlights its cream, keeping the band's colours.
        grade.Temperature = 0.24f;
        grade.Tint = 0.035f;
        grade.Lut = 0.1f;
        grade.Contrast = 1.04f;
        grade.Exposure = 0.05f;
        grade.Bloom = 1.4f;
        grade.Vignette = 0.4f;
        grade.Grain = 0.043f;
        return grade;
    }
    const auto has = [&inLook]( const char* inWord ) { return inLook.find( inWord ) != std::string::npos; };
    // Found footage's devices (and --venue-look dv_2004 / phone_2006 anywhere).
    if( inLook == kCamcorderLook )
    {
        // A 2004 MiniDV camcorder at night: standard definition, gain cranked up, the blacks
        // crushed but noisy, highlights clipping hard (they streak in the graph rather than glow),
        // little vignette, and the light on top.
        grade.Saturation = 0.9f;
        grade.Contrast = 1.16f;
        grade.Tint = 0.04f;
        grade.Exposure = 0.3f;
        grade.Bloom = 0.45f;
        grade.BloomThreshold = 1.1f;
        grade.Vignette = 0.12f;
        grade.Grain = 0.05f;
        grade.Video = 1;
        grade.Lines = 480.f;
        grade.Light = 30.f;
        return grade;
    }
    if( inLook == kPhoneLook )
    {
        // A 2006 flip phone: fifteen frames a second, washed out and magenta, its gain pumping.
        grade.Saturation = 0.72f;
        grade.Contrast = 1.22f;
        grade.Temperature = 0.08f;
        grade.Tint = 0.2f;
        grade.Exposure = 0.45f;
        grade.Bloom = 0.6f;
        grade.BloomThreshold = 0.9f;
        grade.Vignette = 0.3f;
        grade.Grain = 0.09f;
        grade.ColorBits = 6;
        grade.FrameRate = 15.f;
        grade.Video = 2;
        grade.Lines = 480.f;
        return grade;
    }
    if( inLook.empty() || StartsWith( inLook, "ProFilm_a" ) )
    {
        // The everyday look: a concert film's, a little contrast, the lights blooming, the
        // corners falling off.
        grade.Contrast = 1.04f;
        grade.Bloom = 1.25f;
        grade.Vignette = 0.38f;
        return grade;
    }
    if( StartsWith( inLook, "ProFilm_b" ) ) { grade.Contrast = 1.12f; grade.Temperature = 0.12f; return grade; }
    if( has( "psychedelic" ) ) { grade.Saturation = 1.7f; grade.Tint = 0.4f; grade.Bloom = 2.5f; return grade; }
    if( has( "mirror" ) ) { grade.Contrast = 1.15f; grade.Saturation = 1.2f; return grade; }
    if( has( "sepia" ) ) { grade.Saturation = 0.f; grade.Temperature = 0.75f; grade.Contrast = 1.1f; grade.Vignette = 0.55f; return grade; }
    // The concert look: a live feed on an arena screen (black and white toned rose and cream by
    // the LUT, washed out and glowing, grainy, stepping at 12 frames a second). Rock Band's black
    // and white looks all play as this.
    if( has( "concert" ) || has( "silvertone" ) || has( "b+w" ) || has( "_bw" ) || has( "photocopy" ) )
    {
        grade.Saturation = 0.f;
        grade.Contrast = 1.15f;
        grade.Exposure = 0.1f;
        grade.Bloom = 2.2f;
        grade.Vignette = 0.55f;
        grade.Lut = 1.f;
        grade.Grain = 0.11f;
        grade.FrameRate = 12.f;
        return grade;
    }
    if( has( "photo_negative" ) ) { grade.Saturation = 0.f; grade.Contrast = 1.6f; grade.Tint = -0.3f; return grade; }
    if( has( "posterize" ) ) { grade.ColorBits = 3; grade.Saturation = 1.3f; return grade; }
    if( has( "shitty_tv" ) ) { grade.Saturation = 0.55f; grade.Contrast = 1.3f; grade.ColorBits = 4; grade.Dither = 0.6f; grade.Vignette = 0.7f; return grade; }
    if( has( "security" ) ) { grade.Saturation = 0.f; grade.Tint = -0.5f; grade.Contrast = 1.25f; grade.ColorBits = 4; grade.Vignette = 0.6f; return grade; }
    if( has( "16mm" ) ) { grade.Saturation = 0.75f; grade.Contrast = 1.18f; grade.Temperature = 0.3f; grade.Dither = 0.35f; grade.Vignette = 0.6f; return grade; }
    if( StartsWith( inLook, "video_a" ) ) { grade.Saturation = 0.85f; grade.Contrast = 1.12f; grade.Tint = -0.12f; grade.Vignette = 0.45f; return grade; }
    if( has( "blue_filter" ) ) { grade.Temperature = -0.65f; grade.Saturation = 0.9f; return grade; }
    if( has( "desat_blue" ) ) { grade.Saturation = 0.35f; grade.Temperature = -0.45f; return grade; }
    if( has( "contrast_red" ) ) { grade.Contrast = 1.4f; grade.Temperature = 0.5f; grade.Tint = 0.25f; return grade; }
    if( has( "contrast_green" ) ) { grade.Contrast = 1.4f; grade.Tint = -0.45f; return grade; }
    if( has( "contrast_blue" ) ) { grade.Contrast = 1.4f; grade.Temperature = -0.5f; return grade; }
    if( has( "contrast" ) ) { grade.Contrast = 1.42f; grade.Saturation = 1.15f; return grade; }
    if( has( "horror" ) ) { grade.Saturation = 0.2f; grade.Contrast = 1.5f; grade.Temperature = -0.3f; grade.Vignette = 0.8f; return grade; }
    if( has( "trails" ) || has( "woosh" ) ) { grade.Bloom = 3.f; grade.Saturation = has( "desat" ) ? 0.4f : 1.2f; grade.ColorBits = has( "posterize" ) ? 4 : 0; return grade; }
    if( has( "bloom" ) || has( "bright" ) ) { grade.Bloom = 4.f; grade.Exposure = has( "bright" ) ? 0.5f : 0.f; return grade; }
    return grade;
}


void Director::ApplyGrade( float inDeltaTime )
{
    if( !m_main || !m_main->HasComponent<PostProcess>() )
    {
        return;
    }
    // Looks cut in quickly but not in one frame.
    const float ease = 1.f - std::exp( -inDeltaTime * 12.f );
    const auto toward = [ease]( float& ioValue, float inTarget ) { ioValue += ( inTarget - ioValue ) * ease; };
    toward( m_grade.Saturation, m_gradeTarget.Saturation );
    toward( m_grade.Contrast, m_gradeTarget.Contrast );
    toward( m_grade.Temperature, m_gradeTarget.Temperature );
    toward( m_grade.Tint, m_gradeTarget.Tint );
    toward( m_grade.Bloom, m_gradeTarget.Bloom );
    toward( m_grade.Vignette, m_gradeTarget.Vignette );
    toward( m_grade.Exposure, m_gradeTarget.Exposure );
    toward( m_grade.Dither, m_gradeTarget.Dither );
    toward( m_grade.Lut, m_gradeTarget.Lut );
    toward( m_grade.Grain, m_gradeTarget.Grain );
    toward( m_grade.BloomThreshold, m_gradeTarget.BloomThreshold );
    // A camcorder's auto white balance settles on each new clip.
    m_whiteBalance += ( m_whiteBalanceTarget - m_whiteBalance ) * ( 1.f - std::exp( -inDeltaTime * 3.f ) );
    m_grade.ColorBits = m_gradeTarget.ColorBits;
    m_grade.FrameRate = m_gradeTarget.FrameRate;
    m_grade.Video = m_gradeTarget.Video;
    m_grade.Lines = m_gradeTarget.Lines;
    m_grade.Light = m_gradeTarget.Light;
    PostProcess& post = m_main->GetComponent<PostProcess>();
    post.Saturation = m_grade.Saturation;
    // What the look leaves in colour: the venue's, or everything for a "lights" story shot. It
    // snaps with a cut to such a shot and back (Earth and heaven share a scene), else eases.
    const Vector3 keep = m_shotLights ? Vector3( 1.f, 1.f, 1.f ) : m_keepTarget;
    m_keep = m_shotLights != m_keptLights ? keep : m_keep + ( keep - m_keep ) * ease;
    m_keptLights = m_shotLights;
    post.SaturationKeepRed = m_keep.x;
    post.SaturationKeepBlue = m_keep.y;
    post.SaturationKeepWarmth = m_keep.z;
    post.Contrast = m_grade.Contrast;
    post.Temperature = m_grade.Temperature + m_whiteBalance;
    post.Tint = m_grade.Tint;
    // (In daylight most of the picture is past a night's threshold: only what is really bright
    // glows, and less. So it is when a member fills the frame: ApplyCloseGlow.)
    // --venue-bloom <scale> scales the glow (0: none), to tell a burnt-out light from a glow.
    static const float kBloomScale = std::max( CommandLine::GetFloat( "--venue-bloom", 1.f ), 0.f );
    post.BloomIntensity = 0.12f * m_grade.Bloom * ( 1.f - 0.6f * m_daylight ) * ( 1.f - kCloseGlowCut * m_closeGlow ) * kBloomScale;
    post.BloomThreshold = m_grade.BloomThreshold + 0.6f * m_daylight + kCloseGlowLift * m_closeGlow;
    post.VignetteIntensity = m_grade.Vignette;
    post.ExposureCompensation = m_grade.Exposure + m_closeExposure + m_hunt + m_plan.Exposure;
    post.FilmGrain = m_grade.Grain;
    // A home video's standard definition: the venue renders that many lines tall and is scaled up
    // soft. (Changing the scale rebuilds the camera's targets, so only when it really changes.)
    if( m_main->HasComponent<Camera>() )
    {
        Camera& camera = m_main->GetComponent<Camera>();
        // In a cloud flight the whole frame can be pale mist. Keep enough
        // grain for the look without obscuring slow changes in the wisps.
        if( camera.ProceduralSky.SceneUnderClouds )
        {
            post.FilmGrain *= 1.f - 0.8f * VenueTiming::Smooth( camera.ProceduralSky.ViewerAltitude / 400.f );
        }
        const float height = camera.GetViewportSize().y;
        const float scale = m_grade.Lines > 0.f ? std::clamp( m_grade.Lines / std::max( height, 1.f ), 0.1f, 1.f ) : 1.f;
        if( std::fabs( camera.RenderScale - scale ) > 0.02f || ( scale >= 1.f && camera.RenderScale != 1.f ) )
        {
            camera.RenderScale = scale;
            camera.Upscale = Moonlight::UpscaleFilter::Bilinear;
        }
    }
    post.EraColorBits = m_grade.ColorBits;
    post.EraDither = m_grade.Dither;
    post.LutContribution = m_grade.Lut;
}


float Director::FrameRateAt( double inSeconds ) const
{
    static const std::string forcedLook = CommandLine::GetString( "--venue-look", "" );
    if( m_finale.Member != kFinaleOff && forcedLook.empty() ) return 0.f;
    size_t index = 0;
    const TimedCueData* look = forcedLook.empty() ? VenueTiming::CueAt( m_looks, inSeconds, &index ) : nullptr;
    const int cue = !forcedLook.empty() ? -3 : look ? static_cast<int>( index ) : -1;
    if( cue != m_rateCue )
    {
        m_rateCue = cue;
        m_rate = GradeFor( !forcedLook.empty() ? forcedLook : look ? look->m_name : std::string() ).FrameRate;
    }
    return m_rate;
}


void Director::SetFeedStepRate( float inStepRate, float inFrameSeconds )
{
    // Frames per step, 2 (the smooth venue's rate) at the least. The feed then renders on about every step.
    const int interval = inStepRate > 0.f && inFrameSeconds > 0.f ? std::clamp( static_cast<int>( std::lround( 1.f / ( inStepRate * inFrameSeconds ) ) ), 2, 30 ) : 2;
    for( EntityHandle* feed : { &m_feed, &m_program } )
    {
        if( *feed && ( *feed )->HasComponent<Camera>() )
        {
            ( *feed )->GetComponent<Camera>().UpdateInterval = interval;
        }
    }
}


void Director::SetGrainFrame( int inFrame )
{
    m_grainFrame = inFrame;
    for( EntityHandle* camera : { &m_main, &m_program } )
    {
        if( *camera && ( *camera )->HasComponent<PostProcess>() )
        {
            ( *camera )->GetComponent<PostProcess>().FilmGrainFrame = inFrame;
        }
    }
}


void Director::BuildFallbackLooks( const VenueData& inVenue )
{
    // The concert look through each quiet stretch, back to the default grade after it.
    bool inLook = false;
    for( const TimedCueData& section : inVenue.m_sections )
    {
        std::string name = section.m_name;
        std::transform( name.begin(), name.end(), name.begin(), []( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
        const bool quiet = VenueTiming::Contains( name, "intro" ) || VenueTiming::Contains( name, "bridge" ) || VenueTiming::Contains( name, "breakdown" )
            || VenueTiming::Contains( name, "quiet" ) || VenueTiming::Contains( name, "spacey" );
        if( quiet != inLook )
        {
            m_looks.push_back( { section.m_time, quiet ? std::string( kConcertLook ) : std::string() } );
            inLook = quiet;
        }
    }
}


void Director::UpdateFeed( double inSeconds, float inDeltaTime, int inCutIndex )
{
    if( !m_feed || !m_band )
    {
        return;
    }
    // A close-up for the wall, re-chosen every two measures: the main shot's member when it has
    // one, else whoever's carrying the song.
    const double beatLength = 60.0 / std::max( 30.f, m_bpm );
    if( inSeconds - m_feedSince > beatLength * 8.0 || inSeconds < m_feedSince )
    {
        m_feedSince = inSeconds;
        int subject = -1;
        if( inCutIndex >= 0 && m_cuts[inCutIndex].Shot.Subjects.size() == 1 )
        {
            subject = m_cuts[inCutIndex].Shot.Subjects[0];
        }
        if( subject < 0 || !m_band->HasMember( subject ) )
        {
            float best = -1.f;
            for( int member = 0; member < VenueData::MemberCount; ++member )
            {
                const float score = m_band->Activity( member, inSeconds + 1.0 ) * ( member == VenueData::Vocals ? 1.6f : 1.f ) + VenueTiming::Noise( static_cast<uint32_t>( inSeconds ), member ) * 0.7f;
                if( m_band->HasMember( member ) && score > best )
                {
                    best = score;
                    subject = member;
                }
            }
        }
        m_feedSubject = std::max( 0, subject );
        m_feedVariant = static_cast<int>( VenueTiming::Noise( static_cast<uint32_t>( inSeconds * 3.0 ), 77u ) * 4.f );
    }
    const Vector3 head = m_band->HeadOf( m_feedSubject );
    const float side = m_feedVariant % 2 == 0 ? -1.f : 1.f;
    const bool wide = m_feedVariant == 3;
    const Vector3 target = wide ? m_band->ChestOf( m_feedSubject ) : head + Vector3( 0.f, -0.1f, 0.f );
    // Keep the screen feed above the cymbals when it cuts to the seated drummer.
    const float height = m_feedSubject == VenueData::Drums ? ( wide ? 0.82f : 0.45f ) : -0.5f;
    const Vector3 eye = target + FromMember( m_feedSubject, Vector3( side * 1.1f, height, wide ? -3.2f : -1.8f ) );
    const float t = static_cast<float>( inSeconds );
    const Vector3 shake( 0.02f * std::sin( t * 1.9f ), 0.015f * std::sin( t * 2.6f ), 0.f );
    // Eased per second, not per frame, so it tracks the same at any frame rate.
    const float dt = std::clamp( inDeltaTime, 0.f, 0.1f );
    m_feedEye = Lerp( m_feedEye, eye + shake, 1.f - std::exp( -dt * 6.f ) );
    m_feedTarget = Lerp( m_feedTarget, target, 1.f - std::exp( -dt * 9.f ) );
    Transform& transform = m_feed->GetComponent<Transform>();
    transform.SetPosition( VenueLayout::kVenueOrigin + m_feedEye );
    transform.LookAt( VenueLayout::kVenueOrigin + m_feedTarget );
    Camera& camera = m_feed->GetComponent<Camera>();
    (void)camera;
}


void Director::SetStoryShots( const std::vector<std::pair<std::string, double>>& inLanding )
{
    m_storyShots.clear();
    const auto& spots = m_plan.Cameras;
    for( const auto& [flag, at] : inLanding )
    {
        StoryShot shot;
        float hold = 5.f;
        std::vector<std::pair<int, int>> vias;    // (order, spot)
        for( size_t i = 0; i < spots.size(); ++i )
        {
            const std::string& tag = spots[i].Tag;
            const std::string head = "story/" + flag;
            if( spots[i].Shot != VenuePlan::CameraSpot::Kind::Custom || tag.compare( 0, head.size(), head ) != 0 || ( tag.size() > head.size() && tag[head.size()] != '/' ) )
            {
                continue;
            }
            bool end = false;
            bool hand = false;
            bool aerial = false;
            bool eyes = false;
            bool lights = false;
            bool linear = false;
            bool calm = false;
            float lead = 0.f;
            float ride = 0.f;
            float sky = -1.f;
            float seconds = -1.f;
            float focus = 0.f;
            int via = -1;
            size_t from = head.size();
            while( from < tag.size() )
            {
                const size_t next = std::min( tag.find( '/', from + 1 ), tag.size() );
                const std::string part = tag.substr( from + 1, next - from - 1 );
                const bool numbered = part.size() > 1 && ( std::isdigit( static_cast<unsigned char>( part[1] ) ) || part[1] == '.' );
                if( part == "end" ) end = true;
                else if( part == "hand" ) hand = true;
                else if( part == "heli" ) aerial = true;
                else if( part == "pov" ) eyes = true;
                else if( part == "lights" ) lights = true;
                else if( part == "lin" ) linear = true;
                else if( part == "calm" ) calm = true;
                else if( part == "leadl" ) lead = -1.f;
                else if( part == "leadr" ) lead = 1.f;
                else if( part.compare( 0, 3, "sky" ) == 0 && part.size() > 3 ) sky = static_cast<float>( std::atof( part.c_str() + 3 ) );
                else if( part.compare( 0, 4, "ride" ) == 0 ) ride = part.size() > 4 ? static_cast<float>( std::atof( part.c_str() + 4 ) ) : 1.f;
                else if( part[0] == 'w' && numbered ) via = std::atoi( part.c_str() + 1 );
                else if( part[0] == 'f' && numbered ) focus = static_cast<float>( std::atof( part.c_str() + 1 ) );
                else if( !part.empty() && ( std::isdigit( static_cast<unsigned char>( part[0] ) ) || part[0] == '.' ) ) seconds = static_cast<float>( std::atof( part.c_str() ) );
                from = next;
            }
            if( via >= 0 )
            {
                vias.emplace_back( via, static_cast<int>( i ) );
                continue;
            }
            if( end )
            {
                shot.End = static_cast<int>( i );
                shot.FocusTo = focus;
                continue;
            }
            shot.Spot = static_cast<int>( i );
            shot.Handheld = hand;
            shot.Aerial = aerial;
            shot.Eyes = eyes;
            shot.Lights = lights;
            shot.Linear = linear;
            shot.Calm = calm;
            shot.Lead = lead;
            shot.Ride = ride;
            shot.Sky = sky;
            shot.FocusFrom = focus;
            if( seconds > 0.f ) hold = seconds;
        }
        std::sort( vias.begin(), vias.end() );
        for( const auto& [order, spot] : vias ) shot.Via.push_back( spot );
        if( shot.Spot < 0 )
        {
            continue;
        }
        shot.From = at;
        shot.Until = at + hold;
        m_storyShots.push_back( shot );
    }
    std::sort( m_storyShots.begin(), m_storyShots.end(), []( const StoryShot& a, const StoryShot& b ) { return a.From < b.From; } );
}


void Director::OnBigMoment( double inSeconds, float inHoldSeconds )
{
    // The hero shots are the crew's: the guests just keep filming.
    if( m_footage > 0 )
    {
        return;
    }
    m_bigStart = inSeconds;
    m_bigEnd = inSeconds + std::max( inHoldSeconds, 0.f );
}


float Director::BlurFor( const Plan& inPlan )
{
    // How soft the background goes, as a blur radius in pixels at 1080p for things far behind
    // the subject: the tighter the shot, the softer. Wide shots, the neck camera and the crowd
    // surfer's shot keep everything sharp.
    switch( inPlan.Frame )
    {
    case Framing::Near: return inPlan.Subjects.empty() ? 0.f : 6.f;
    case Framing::CloseHead:
    case Framing::CloseHand: return 9.f;
    case Framing::Kick:
    case Framing::DrumLow: return 7.f;
    case Framing::LowHero: return 6.f;
    case Framing::LongLens: return 8.f;
    case Framing::Finale: return inPlan.Subjects.empty() ? inPlan.Blur : 10.f;
    case Framing::Story: return inPlan.Blur;
    default: return 0.f;
    }
}


float Director::LensFor( const Plan& inPlan )
{
    switch( inPlan.Frame )
    {
    case Framing::PitRun: return 0.8f;
    case Framing::Neck: return 0.6f;
    case Framing::CrowdPov: return 0.8f;
    case Framing::Arrival: return inPlan.Handheld ? 0.6f : 0.f;
    case Framing::Finale: return inPlan.Handheld ? 0.48f : 0.f;
    default: return 0.f;
    }
}


bool Director::OfFrontLine( const Plan& inPlan ) const
{
    switch( inPlan.Frame )
    {
    case Framing::Far: case Framing::Near: case Framing::Behind: case Framing::CloseHead: case Framing::CloseHand:
    case Framing::Neck: case Framing::LowHero: case Framing::LongLens: case Framing::Finale:
        break;
    default:
        return false;
    }
    if( inPlan.Subjects.empty() )
    {
        // A close-up or a hero angle of nobody in particular is of the singer.
        return ( inPlan.Frame == Framing::CloseHead || inPlan.Frame == Framing::LowHero ) && m_band && m_band->HasMember( VenueData::Vocals );
    }
    return std::find( inPlan.Subjects.begin(), inPlan.Subjects.end(), static_cast<int>( VenueData::Drums ) ) == inPlan.Subjects.end();
}


void Director::ApplyFocus( const Plan& inPlan, const Vector3& inEye, const Vector3& inSubject, float inFov, bool inCut, float inDeltaTime )
{
    if( !m_main || !m_main->HasComponent<PostProcess>() )
    {
        return;
    }
    // A focus puller on the subject: the distance and the blur ease (snapped on a cut), and the
    // aperture is whatever gives this shot's blur at its lens and distance, so a long lens from
    // the desk and a wide one in the pit both leave the lights behind the player as soft discs.
    const float focus = std::clamp( ( inSubject - inEye ).Length(), 0.3f, 200.f );
    const float blur = BlurFor( inPlan );
    if( inCut )
    {
        m_focus = focus;
        m_blur = blur;
    }
    else
    {
        const float dt = std::clamp( inDeltaTime, 0.f, 0.1f );
        m_focus += ( focus - m_focus ) * ( 1.f - std::exp( -dt * 5.f ) );
        m_blur += ( blur - m_blur ) * ( 1.f - std::exp( -dt * 6.f ) );
    }
    // The rig is balanced for the wide picture: up close the same light on a white shirt burns
    // out, so the nearer the subject the further the lens is stopped down (eased with the focus).
    // A venue lit by its own lights, without the rig, has no follow spot that hot on the band:
    // what lights them is the scene's own, balanced for the picture as it is, and stopped down
    // the guitarist, bassist, singer and keys were in the dark (DRU-68). So the director's own
    // framings of them aren't. (The drummer's shots, the venue's own camera spots and story
    // shots keep it: they were framed and lit with it, and the Backyard's kit has a worklight of
    // its own that would burn out.)
    m_closeExposure = m_plan.BuildRig || !OfFrontLine( inPlan ) ? -kCloseStops * ( 1.f - VenueTiming::Smooth( ( m_focus - 1.5f ) / 10.f ) ) : 0.f;
    PostProcess& post = m_main->GetComponent<PostProcess>();
    // Ghosts are see-through, and what is see-through takes the blur of whatever is behind it
    // (Engine/Docs/Depth-of-Field.md): a lens focused on a ghost leaves the ghost soft. So the
    // director's own shots of a ghost band keep everything sharp; a story shot's focus is its
    // author's, on something solid.
    const bool ghosts = m_band && m_band->Ghosted() && inPlan.Frame != Framing::Story;
    post.DepthOfField = m_blur > 0.3f && !ghosts && !CommandLine::Has( "--venue-no-dof" );
    if( !post.DepthOfField )
    {
        return;
    }
    // The engine's thin lens (Engine/Docs/Depth-of-Field.md): at infinity the blur radius is
    // f^2 * height / ( 2 N ( focus - f ) sensor ), with f from the field of view. Solved for N.
    const float sensor = post.DoFSensorHeight * 0.001f;
    const float focal = sensor / ( 2.f * std::tan( std::clamp( inFov, 2.f, 120.f ) * 0.5f * kPi / 180.f ) );
    const float reach = std::max( m_focus - focal, 0.05f );
    post.DoFFocusDistance = m_focus;
    post.DoFAperture = std::clamp( focal * focal * 1080.f / ( 2.f * m_blur * reach * sensor ), 0.7f, 22.f );
    post.DoFMaxBlurRadius = 20.f;
}


float Director::FramedHeight( const Vector3& inEye, const Vector3& inTarget, float inFov, float inAspect, const Vector3& inPoint )
{
    const Vector3 aim = inTarget - inEye;
    if( aim.Length() < 1e-3f )
    {
        return -1.f;
    }
    const Vector3 forward = aim.Normalized();
    const Vector3 side = forward.Cross( Vector3::Up );
    const Vector3 right = side.Length() > 1e-3f ? side.Normalized() : Vector3( 1.f, 0.f, 0.f );
    const Vector3 up = right.Cross( forward );
    const float half = std::tan( std::clamp( inFov, 2.f, 120.f ) * 0.5f * kPi / 180.f );
    const Vector3 to = inPoint - inEye;
    const float depth = to.Dot( forward );
    // In the picture, with a figure's own height and width to spare: the point is a chest, and
    // a member half out of the frame's edge is still most of what is in it.
    if( depth < 0.2f || std::fabs( to.Dot( up ) ) > depth * half + 0.9f || std::fabs( to.Dot( right ) ) > depth * half * std::max( inAspect, 0.1f ) + 0.4f )
    {
        return -1.f;
    }
    return 2.f * depth * half;
}


float Director::CloseGlowFor( float inFramedHeight, float inStops )
{
    if( inFramedHeight < 0.f )
    {
        return 0.f;
    }
    // Where the lens is stopped down for a close subject (ApplyFocus) the stop has taken the glow
    // down with the rest of the picture, and the rooms' close-ups are balanced with that: only
    // the stops not taken are made up here.
    const float open = std::clamp( 1.f - inStops / kCloseStops, 0.f, 1.f );
    return ( 1.f - VenueTiming::Smooth( ( inFramedHeight - kCloseGlowFull ) / ( kCloseGlowFrom - kCloseGlowFull ) ) ) * open;
}


void Director::ApplyCloseGlow( const Vector3& inEye, const Vector3& inTarget, float inFov, bool inCut, float inDeltaTime )
{
    // The glow is balanced for the wide picture, as the rig is (ApplyFocus). Its threshold sits
    // under a lit white: on a figure a tenth of the frame tall that is a soft halo, and on one
    // that fills the frame it is most of the picture glowing at once, every level of the blur
    // adding to the next. Kickstart My Heart's roof guitarist, white fur under their key, was a
    // featureless white shape through the solo's black and white (the concert look has the most
    // glow of any) and lost their face in colour, with nothing burnt out underneath. So the more
    // of the frame the nearest member takes, the less glow there is and the brighter a thing has
    // to be to have any: the lamps behind them keep theirs. How much of the frame they take is
    // measured from where they are, not read off the shot's kind or its focus: a story shot is
    // focused wherever its author aimed it.
    float close = 0.f;
    if( m_band && m_main && m_main->HasComponent<Camera>() )
    {
        const float aspect = m_main->GetComponent<Camera>().GetAspectRatio();
        for( int member = 0; member < VenueData::MemberCount; ++member )
        {
            if( m_band->HasMember( member ) )
            {
                close = std::max( close, CloseGlowFor( FramedHeight( inEye, inTarget, inFov, aspect, m_band->ChestOf( member ) ), -m_closeExposure ) );
            }
        }
    }
    // Eased as the focus is, so a member walking into the picture doesn't step the glow; snapped on a cut.
    m_closeGlow = inCut ? close : m_closeGlow + ( close - m_closeGlow ) * ( 1.f - std::exp( -std::clamp( inDeltaTime, 0.f, 0.1f ) * 5.f ) );
}


void Director::SetFinaleShot( int inMember, float inProgress, bool inRight, const std::string& inTag, float inFocus,
    const FinaleTape::View& inTape )
{
    // A seat on a story move identifies the name only. The singer on the truck is
    // an authored stunt double, while the playing singer's driver spot is hidden.
    m_finale.Member = inMember >= 0 && StartsWith( inTag, "story/" ) ? kFinaleRoom : inMember;
    m_finale.Progress = std::clamp( inProgress, 0.f, 1.f );
    m_finale.Focus = inFocus;
    m_finale.Right = inRight;
    m_finale.Tag = inTag;
    m_finale.Tape = inTape;
}


bool Director::ChooseFinale( Plan& outPlan )
{
    // Missing or temporarily hidden coverage leaves the active venue directing the scene.
    // Look in the arrival path too, which Build separates from the ordinary cut list.
    if( m_finale.Member == kFinaleOff ) return false;
    if( const auto* tape = CurrentTape() )
    {
        // The hand and lens share a path. Easing it again would let go of the camera.
        outPlan.Bolted = true;
        outPlan.Handheld = true;
        outPlan.Eyes = true;
        m_shotName = "finale/tape/";
        m_shotName += tape->Name;
    }
    else if( m_finale.Member >= 0 )
    {
        if( !m_band || !m_band->HasMember( m_finale.Member ) ) return false;
        outPlan.Subjects = { m_finale.Member };
        m_shotName = "finale/";
        m_shotName += VenueData::MemberName( m_finale.Member );
    }
    else
    {
        const bool wide = m_finale.Member == kFinaleWide;
        // A story/<flag> edit calls for the full move, with its waypoints and focus pull.
        if( !wide && StartsWith( m_finale.Tag, "story/" ) ) return false;
        const bool steady = StartsWith( m_finale.Tag, "finale/ride/" ) &&
            PlayerSettings::Get().GetDocument().at( "Accessibility" ).at( "ReduceMotion" ) == true;
        if( !m_finale.Tag.empty() && !steady )
        {
            const auto& spots = StartsWith( m_finale.Tag, "arrival/" ) ? m_arrival : m_plan.Cameras;
            for( const auto& spot : spots )
            {
                if( spot.Tag == m_finale.Tag && spot.Shown( true ) )
                {
                    outPlan.FinaleSpot = &spot;
                    break;
                }
            }
        }
        if( !wide && !steady && !outPlan.FinaleSpot ) return false;
        if( !outPlan.FinaleSpot )
        {
            for( const auto& spot : m_plan.Cameras )
            {
                if( spot.Shot == VenuePlan::CameraSpot::Kind::Wide && spot.Shown( true ) )
                {
                    outPlan.FinaleSpot = &spot;
                    break;
                }
            }
        }
        outPlan.Bolted = true;
        outPlan.Blur = m_finale.Focus > 0.f && outPlan.FinaleSpot ? 17.f : 0.f;
        m_shotName = wide ? "finale/wide/" : "finale/spot/";
        if( outPlan.FinaleSpot ) m_shotName += outPlan.FinaleSpot->Tag;
    }
    outPlan.Frame = Framing::Finale;
    return true;
}


void Director::Update( double inSeconds, float inDeltaTime )
{
    if( !m_main )
    {
        return;
    }
    const double cutGuard = m_ownWides.empty() ? kStoryCutGuard : kOwnCutGuard;
    // --venue-shot <name> holds one shot (a cut name) for the whole song, to frame it.
    static const std::string forcedShot = CommandLine::GetString( "--venue-shot", "" );
    static const std::string forcedLook = CommandLine::GetString( "--venue-look", "" );
    const float dt = std::clamp( inDeltaTime, 0.f, 0.1f );
    int index = -1;
    Plan plan;
    float held = 0.f;
    if( !forcedShot.empty() )
    {
        plan = PlanFor( forcedShot, 0 );
        if( StartsWith( forcedShot, "spot:" ) )
        {
            const auto& spots = m_plan.Cameras;
            const auto it = std::find_if( spots.begin(), spots.end(), [&]( const auto& s ) { return s.Tag == forcedShot.substr( 5 ); } );
            if( it != spots.end() )
            {
                plan = Plan();
                plan.Frame = Framing::Spot;
                plan.Variant = static_cast<int>( it - spots.begin() );
                plan.Static = true;
                if( static_cast<size_t>( plan.Variant ) < m_spotDevice.size() && m_spotDevice[plan.Variant] > 0 )
                {
                    plan.Device = m_spotDevice[plan.Variant];
                    plan.Handheld = true;
                }
            }
        }
        DropAbsent( plan );
        held = static_cast<float>( inSeconds );
        m_shotName = forcedShot;
    }
    else if( ChooseFinale( plan ) )
    {
        // Stable over chart cuts, score events and crowd reactions. Switching sides is a cut.
        index = std::numeric_limits<int>::min() + ( m_finale.Right ? 1 : 0 );
    }
    else
    {
        auto it = std::upper_bound( m_cuts.begin(), m_cuts.end(), static_cast<float>( inSeconds ), []( float t, const Cut& c ) { return t < c.Time; } );
        if( it == m_cuts.begin() && m_footage > 0 && !m_cuts.empty() )
        {
            // The count-in: the first guest's already filming.
            index = 0;
            plan = m_cuts[0].Shot;
            held = static_cast<float>( inSeconds ) + 10.f;
            m_shotName = m_cuts[0].Name;
            if( AvoidHiddenSpot( plan, &m_cuts[0] ) ) m_shotName += kHiddenSpotSuffix;
        }
        else if( it == m_cuts.begin() )
        {
            plan.Frame = Framing::Far;
            held = static_cast<float>( inSeconds ) + 10.f;
            m_shotName = "opening";
        }
        else
        {
            index = static_cast<int>( it - m_cuts.begin() ) - 1;
            // A cut that would show for less than cutGuard before a story shot takes the
            // screen is a flash: the shot before it holds on instead (and the one before that,
            // when it is as close).
            for( bool flash = true; flash && index > 0; )
            {
                flash = false;
                const double start = m_cuts[index].Time;
                for( const StoryShot& shot : m_storyShots )
                {
                    if( shot.From > start && shot.From - start < cutGuard )
                    {
                        flash = true;
                        --index;
                        break;
                    }
                }
            }
            plan = m_cuts[index].Shot;
            held = static_cast<float>( inSeconds ) - m_cuts[index].Time;
            m_shotName = m_cuts[index].Name;
            // A camera spot whose place isn't on show now (a story group hidden) is never cut to:
            // the cut's plain shot instead, named apart so going from one to the other is a cut.
            if( AvoidHiddenSpot( plan, &m_cuts[index] ) ) m_shotName += kHiddenSpotSuffix;
        }
        // A big moment gets a hero shot: the crane going up over the crowd, a run in to the
        // band, or over the band at the crowd, the same one for the same moment. The guitar's
        // neck camera keeps the screen.
        if( inSeconds >= m_bigStart && inSeconds < m_bigEnd && plan.Frame != Framing::Neck && m_footage == 0 && m_ownWides.empty() )
        {
            const uint32_t moment = static_cast<uint32_t>( std::max( 0.0, m_bigStart ) * 2.0 );
            const int pick = static_cast<int>( VenueTiming::Noise( moment, 91u ) * 3.f ) % 3;
            plan = Plan();
            plan.Frame = pick == 0 ? Framing::Crane : pick == 1 ? Framing::Push : Framing::Behind;
            plan.Variant = static_cast<int>( VenueTiming::Noise( moment, 92u ) * 2.f );
            index = -4;
            held = static_cast<float>( inSeconds - m_bigStart );
            m_shotName = pick == 0 ? "big_moment_crane" : pick == 1 ? "big_moment_push" : "big_moment_reverse";
        }
        std::vector<int> peaks;
        if( m_accentPhase >= 0.f && m_accentPhase < 1.f && HasPeakShots() && plan.Frame != Framing::Neck && m_footage == 0 )
        {
            // (Only those on show.)
            for( int peak : m_peakSpots )
            {
                if( m_plan.Cameras[peak].Shown() ) peaks.push_back( peak );
            }
        }
        if( !peaks.empty() )
        {
            const size_t pick = std::min( static_cast<size_t>( m_accentPhase * peaks.size() ), peaks.size() - 1 );
            plan = Plan();
            plan.Frame = Framing::Spot;
            plan.Handheld = true;
            plan.Variant = peaks[pick];
            m_shotName = m_plan.Cameras[plan.Variant].Tag;
            index = -4;
            held = 0.f;
        }
        // A crowd surfer takes the shot until they reach the barricade.
        if( m_surferUp )
        {
            plan = Plan();
            plan.Frame = Framing::Surfer;
            plan.Handheld = true;
            index = -3;
            held = 0.f;
            m_shotName = "follow_surfer";
        }
    }
    if( forcedShot.empty() && m_finale.Member == kFinaleOff && m_arrival.size() >= 2 )
    {
        const float duration = static_cast<float>( m_arrival.size() - 1 ) * kArrivalInterval + kArrivalTail;
        if( m_arrivalElapsed < 0.f ) m_arrivalElapsed = inSeconds <= 0.5 ? 0.f : duration;
        else if( std::abs( inSeconds - m_arrivalLastSongTime ) > std::max( 3., 4. * inDeltaTime ) ) m_arrivalElapsed = duration;
        else m_arrivalElapsed = std::min( duration, m_arrivalElapsed + std::max( inDeltaTime, 0.f ) );
        m_arrivalLastSongTime = inSeconds;
        if( m_arrivalElapsed < duration )
        {
            index = -5;
            plan = Plan();
            plan.Frame = Framing::Arrival;
            plan.Handheld = !StartsWith( m_arrival.front().Tag, "arrival/glide/" );
            m_shotName = "venue_arrival";
        }
    }
    // A story shot holds the screen over everything (the arrival too).
    if( forcedShot.empty() && plan.Frame != Framing::Finale )
    {
        for( size_t i = 0; i < m_storyShots.size(); ++i )
        {
            const StoryShot& shot = m_storyShots[i];
            // A chart cut coming less than cutGuard after the story shot ends would show the
            // cut already in progress for a moment: the story shot holds (at its end) until it.
            double until = shot.Until;
            const auto next = std::upper_bound( m_cuts.begin(), m_cuts.end(), static_cast<float>( shot.Until ), []( float t, const Cut& c ) { return t < c.Time; } );
            // A linear camera rides moving scenery. Holding its last frame lets the ledge
            // run through the lens (over 100 metres in a second at the bottom of the pit).
            if( !shot.Linear && next != m_cuts.end() && next->Time - shot.Until < cutGuard )
            {
                until = next->Time;
            }
            // Leave the last composition up through the edit instead of cutting away for
            // a second at the end of an authored move. A travelling rig must still let go.
            const auto& tag = m_plan.Cameras[shot.Spot].Tag;
            const bool finaleHold = !shot.Linear && m_finale.Member == kFinaleRoom && StartsWith( m_finale.Tag, "story/" )
                && tag.compare( 0, m_finale.Tag.size(), m_finale.Tag ) == 0
                && ( tag.size() == m_finale.Tag.size() || tag[m_finale.Tag.size()] == '/' );
            // The edit clock moves the camera away from the TV during the lead-in
            // and holds the kit in frame until the next cut.
            const bool finaleOpening = finaleHold && shot.From == 0.0;
            if( finaleOpening || ( inSeconds >= shot.From && ( inSeconds < until || finaleHold ) ) )
            {
                plan = Plan();
                plan.Frame = Framing::Story;
                plan.Variant = static_cast<int>( i );
                plan.Handheld = shot.Handheld;
                plan.Aerial = shot.Aerial;
                plan.Eyes = shot.Eyes;
                plan.Lights = shot.Lights;
                plan.Ride = shot.Ride;
                plan.Sky = shot.Sky;
                plan.Bolted = shot.Linear || finaleOpening;
                plan.Blur = shot.FocusFrom > 0.f || shot.FocusTo > 0.f ? 11.f : 0.f;
                plan.Static = true;
                index = -6 - static_cast<int>( i );
                held = finaleOpening ? m_finale.Progress * static_cast<float>( shot.Until - shot.From )
                                     : static_cast<float>( inSeconds - shot.From );
                m_shotName = m_plan.Cameras[shot.Spot].Tag;
            }
        }
    }
    // Found footage: whatever takes the screen is still in some guest's hands, on the device the
    // clip is being shot on.
    if( m_footage > 0 && plan.Device == 0 && plan.Frame != Framing::Finale )
    {
        const TimedCueData* clipLook = VenueTiming::CueAt( m_looks, inSeconds );
        plan.Device = clipLook && clipLook->m_name == kPhoneLook ? 2 : 1;
        plan.Handheld = plan.Frame != Framing::Neck;
    }
    // The shot's move runs on its own clock, a little faster when the show is worked up: started
    // from the time since the cut, so a seek lands mid-move. (A held shot follows the song clock,
    // so a capture at a time always frames the same.)
    const bool cut = index != m_framedCut || m_shotName != m_framedShot;
    // --highway-log: each cut as it's taken.
    static const bool kLogCuts = CommandLine::Has( "--highway-log" );
    if( cut && kLogCuts )
    {
        const bool spot = plan.Frame == Framing::Spot && !m_plan.Cameras.empty();
        BRUH_FMT( "Venue: cut at %.2f s to %s (framing %d, variant %d%s%s)", inSeconds, m_shotName.c_str(), static_cast<int>( plan.Frame ), plan.Variant,
            spot ? ", spot " : "", spot ? m_plan.Cameras[static_cast<size_t>( std::max( plan.Variant, 0 ) ) % m_plan.Cameras.size()].Tag.c_str() : "" );
    }
    if( !forcedShot.empty() || cut )
    {
        m_moveTime = std::max( held, 0.f );
    }
    else
    {
        m_moveTime += dt * ( 1.f + 0.5f * m_hype );
    }
    if( cut )
    {
        // When this clip started: a shot that holds its own clock at zero (the surfer's) still ages.
        m_clipStart = inSeconds - std::max( held, 0.f );
    }
    const float clipAge = static_cast<float>( inSeconds - m_clipStart );
    Vector3 eye;
    Vector3 target;
    float fov = 45.f;
    Vector3 up = Vector3::Up;
    float spotRoll = 0.f;
    Frame( plan, plan.Frame == Framing::Arrival ? m_arrivalElapsed : plan.Frame == Framing::Story ? held : m_moveTime, eye, target, fov, &up, &spotRoll );
    if( plan.Device > 0 )
    {
        if( cut )
        {
            // Each guest's camera has its own idea of white (the same guest, the same idea).
            const uint32_t who = plan.Frame == Framing::Spot ? static_cast<uint32_t>( plan.Variant ) : 1000u + static_cast<uint32_t>( std::max( index, 0 ) );
            m_whiteBalanceTarget = ( VenueTiming::Noise( who, 191u ) - 0.45f ) * 0.55f;
            // Its clock: the night of the party, give or take a few minutes, unless nobody ever
            // set it (blinking 12:00 since they took it out of the box).
            if( VenueTiming::Noise( who, 201u ) < 0.3f )
            {
                m_stampDate = 101.f;
                m_stampYear = 2000.f;
                m_stampClock = 600.f * VenueTiming::Noise( who, 202u ) - static_cast<float>( m_clipStart );
            }
            else
            {
                m_stampDate = 704.f;
                m_stampYear = 2004.f;
                m_stampClock = ( 23.f * 60.f + 12.f + 6.f * VenueTiming::Noise( who, 203u ) ) * 60.f;
            }
        }
        Operate( plan, index, clipAge, dt, fov );
    }
    else
    {
        m_hunt = 0.f;
        m_whiteBalanceTarget = 0.f;
    }
    // A fisheye swells the middle of the picture: the shot is taken that much wider, so what it
    // framed is still what's in the middle. The lens changes with the cut.
    const float lensLook = LensFor( plan );
    float lens = lensLook;
    if( lens > 0.f )
    {
        // The bend is a fixed angle over the picture's diagonal (Tonemap.frag), but a zoom lens
        // straightens out as it zooms in: bent past the picture's own field of view, a zoomed shot
        // swells like a magnifying glass. So the lens never bends more than the diagonal the shot
        // sees, which leaves a wide shot as it was and eases the bend off down a zoom (a crash
        // zoom ends near straight). At that bend the middle keeps the framed scale exactly.
        const float aspect = m_main->HasComponent<Camera>() ? m_main->GetComponent<Camera>().GetAspectRatio() : 16.f / 9.f;
        // Keep both ends of the sofa on a narrower screen. Backing up would separate
        // the lens from the singer's hand, so keep the horizontal coverage down to 4:3.
        if( CurrentTape() && aspect < 16.f / 9.f )
        {
            const float widen = ( 16.f / 9.f ) / std::max( aspect, 4.f / 3.f );
            fov = 2.f * std::atan( std::tan( fov * 0.5f * kPi / 180.f ) * widen ) * 180.f / kPi;
        }
        const float diagonal = std::tan( fov * 0.5f * kPi / 180.f ) * std::sqrt( aspect * aspect + 1.f );
        lens = std::min( lens, diagonal / Moonlight::PostProcessSettings::LensDistortionAngle( 1.f ) );
        fov = 2.f * std::atan( std::tan( fov * 0.5f * kPi / 180.f ) * Moonlight::PostProcessSettings::LensDistortionZoom( lens ) ) * 180.f / kPi;
    }
    if( m_main->HasComponent<PostProcess>() )
    {
        PostProcess& post = m_main->GetComponent<PostProcess>();
        post.LensDistortion = lens;
        // The colour fringe is the cheap glass's edge: it eases off with the bend.
        post.LensFringe = lensLook > 0.f ? 0.6f * lens / lensLook : 0.f;
    }
    // What the lens is focused on: the subject, before the aim is turned off it for lead room.
    Vector3 subject = target;
    const bool portrait = plan.Frame == Framing::Finale && !plan.Subjects.empty();
    // The highway runs up the middle of the screen: a one-member shot puts its subject off to the
    // side they're looking away from, so they look across the frame and aren't hidden under it.
    // The side is chosen on the cut and held, so a turn of the head doesn't swing the shot.
    if( cut )
    {
        m_leadSide = LeadSideFor( plan, eye, target );
    }
    if( m_leadSide != 0.f )
    {
        target = LeadRoom( eye, target, m_leadSide, fov, m_main->GetComponent<Camera>().GetAspectRatio() );
    }
    // A story shot tagged leadl / leadr: its subject (the middle of its view) is turned out to that
    // side of the picture as far as the highway is over it, eased, so the drums coming in after a
    // rest turn the camera rather than jump it. (LeadRoom's side is the way the aim turns, across
    // the forward and up: the picture's left, so the subject goes to the right.)
    if( ( plan.Frame == Framing::Story && !m_storyShots.empty() ) || plan.Frame == Framing::Finale )
    {
        // A portrait stays aligned with its name even through a rest. Leave more space
        // around the group in the pullback so the outside players stay in the picture.
        const float side = m_finale.Right ? 1.f : -1.f;
        // The front-end overview already composes the entire room. Panning it like a
        // portrait would lose the sofa and the members sitting on its outside edge.
        const float lead = plan.Frame == Framing::Story ? m_storyShots[plan.Variant].Lead
            : CurrentTape() ? side * m_finale.Tape.Lead
            : StartsWith( m_finale.Tag, "hideout/" ) ? 0.f
            : m_finale.Member == kFinaleWide ? side * 0.58f : side;
        const float want = portrait ? lead : lead * m_highwayShown;
        m_storyLead = cut ? want : m_storyLead + ( want - m_storyLead ) * ( 1.f - std::exp( -dt * 1.5f ) );
        if( std::fabs( m_storyLead ) > 1e-3f )
        {
            target = LeadRoom( eye, target, m_storyLead, fov, m_main->GetComponent<Camera>().GetAspectRatio() );
        }
    }
    // The framing tracks the members' live positions, which bob, headbang and strum: following
    // them exactly shakes the whole picture. Ease toward it instead (the aim a little quicker
    // than the dolly), and snap on a cut.
    if( cut )
    {
        m_framedCut = index;
        m_framedShot = m_shotName;
        m_eye = eye;
        m_target = target;
        m_up = up;
        m_fov = fov;
    }
    else if( plan.Frame == Framing::Neck || plan.Frame == Framing::Arrival || plan.Bolted )
    {
        // The neck camera is bolted to the guitar, like a GoPro on the headstock: no easing, it
        // moves exactly as the guitar does. The guitar floats on its strap (Band::SwingInstrument),
        // which is what keeps the picture from snapping. A story shot that keeps pace with
        // something ("lin": riding a ledge of hell up past the band at 32 m/s) is bolted too:
        // eased, it trails what it rides with by metres.
        m_eye = eye;
        m_target = target;
        m_up = up;
        m_fov = fov;
    }
    else
    {
        m_eye = Lerp( m_eye, eye, 1.f - std::exp( -dt * 2.5f ) );
        m_target = Lerp( m_target, target, 1.f - std::exp( -dt * 4.f ) );
        m_up = up;
        m_fov += ( fov - m_fov ) * ( 1.f - std::exp( -dt * 4.f ) );
    }
    eye = m_eye;
    target = m_target;
    up = m_up;
    // A venue camera spot's roll, about the aim as eased and led (VenuePlan::CameraSpot::Roll).
    if( spotRoll != 0.f ) up = VenuePlan::CameraSpot::RolledUp( target - eye, spotRoll );
    fov = m_fov;
    if( portrait )
    {
        // Focus on the plane through the eyes. Especially in ultrawide the distance down
        // the optical axis is shorter than the distance to the face off to one side.
        const Vector3 forward = ( target - eye ).Normalized();
        subject = eye + forward * ( m_band->HeadOf( plan.Subjects[0] ) - eye ).Dot( forward );
    }
    // At arm's length the band's centre is several metres behind the subject.
    // Project the marked distance onto the final axis after making room for the lanes.
    if( plan.Frame == Framing::Finale && plan.FinaleSpot && m_finale.Focus > 0.f )
    {
        const auto& spot = *plan.FinaleSpot;
        const auto axis = ( target - eye ).Normalized();
        subject = eye + axis * ( spot.Forward.Dot( axis ) * m_finale.Focus );
    }
    ApplyFocus( plan, eye, subject, fov, cut, dt );
    ApplyCloseGlow( eye, target, fov, cut, dt );
    const bool bolted = plan.Frame == Framing::Neck || ( plan.Frame == Framing::Arrival && !plan.Handheld ) || plan.Frame == Framing::Finale;
    const float t = static_cast<float>( inSeconds );
    // Handheld shots sway on top of the eased framing, so the easing doesn't damp the sway: a
    // camera on a shoulder, wandering rather than swinging, tipping a little, and less steady
    // the more the show is worked up.
    if( plan.Handheld && !bolted )
    {
        // A guest is shakier than a camera operator.
        const float sway = ( 0.7f + 0.9f * m_hype ) * ( plan.Device > 0 ? 1.5f : 1.f );
        eye = eye + Vector3( 0.035f * Wander( t * 0.9f, 1u ) + 0.012f * Wander( t * 2.7f, 2u ), 0.028f * Wander( t * 1.1f, 3u ) + 0.01f * Wander( t * 3.1f, 4u ), 0.02f * Wander( t * 0.7f, 5u ) ) * sway;
        // The aim wanders with the distance: the same few degrees at any range.
        const float reach = std::clamp( ( target - eye ).Length(), 1.f, 40.f ) * 0.012f;
        target = target + Vector3( Wander( t * 0.8f, 6u ) + 0.35f * Wander( t * 2.3f, 7u ), 0.8f * Wander( t * 1.f, 8u ) + 0.3f * Wander( t * 2.9f, 9u ), 0.f ) * ( reach * sway );
        const Vector3 ahead = ( target - eye ).Normalized();
        const Vector3 across = ahead.Cross( up );
        if( across.Length() > 1e-3f )
        {
            const float roll = ( 1.1f * Wander( t * 0.6f, 10u ) + 0.35f * Wander( t * 2.2f, 11u ) ) * sway * kPi / 180.f;
            up = ( up + across.Normalized() * std::tan( roll ) ).Normalized();
        }
    }
    // The running operator's footfalls, by the ground covered (so none while they turn): the
    // camera drops and jars on each step, rocks from foot to foot and tips with it.
    if( plan.Frame == Framing::PitRun )
    {
        const float step = eye.x / 1.05f * kPi;
        const float fall = std::fabs( std::sin( step ) );
        eye = eye + Vector3( 0.f, 0.07f * fall - 0.035f, 0.035f * std::sin( step ) );
        target = target + Vector3( 0.f, 0.16f * std::sin( step * 2.f + 0.9f ) + 0.07f * std::sin( step * 4.f ), 0.f );
        const Vector3 across = ( target - eye ).Normalized().Cross( up );
        if( across.Length() > 1e-3f )
        {
            up = ( up + across.Normalized() * std::tan( 2.2f * std::sin( step + 0.4f ) * kPi / 180.f ) ).Normalized();
        }
    }
    m_shotLights = plan.Lights;
    m_shotSky = plan.Sky;
    // From a helicopter (a story shot tagged "heli"): an operator in the door on a long lens.
    // The aim hunts for the subject and overshoots, the airframe buzzes through the picture, the
    // horizon rolls with the aircraft, and the zoom breathes and now and then punches in.
    if( plan.Aerial && !bolted )
    {
        const float reach = std::clamp( ( target - eye ).Length(), 1.f, 80.f );
        // The hunting is a share of the frame, so a tight lens keeps its subject in the picture.
        const float hunt = std::min( fov * 0.09f, 1.8f ) * kPi / 180.f;
        eye = eye + Vector3( 0.4f * Wander( t * 0.3f, 36u ), 0.3f * Wander( t * 0.4f, 37u ), 0.35f * Wander( t * 0.25f, 38u ) );
        target = target + Vector3( Wander( t * 0.45f, 30u ) + 0.55f * Wander( t * 1.3f, 31u ) + 0.2f * Wander( t * 3.4f, 42u ),
                                   0.7f * Wander( t * 0.55f, 32u ) + 0.45f * Wander( t * 1.6f, 33u ) + 0.2f * Wander( t * 3.9f, 43u ), 0.f ) * ( reach * hunt );
        target = target + Vector3( Wander( t * 21.f, 34u ), Wander( t * 26.f, 35u ), 0.f ) * ( reach * hunt * 0.09f );
        const Vector3 across = ( target - eye ).Normalized().Cross( up );
        if( across.Length() > 1e-3f )
        {
            const float roll = ( 3.f * Wander( t * 0.35f, 39u ) + 0.8f * Wander( t * 1.9f, 40u ) + 0.25f * Wander( t * 17.f, 44u ) ) * kPi / 180.f;
            up = ( up + across.Normalized() * std::tan( roll ) ).Normalized();
        }
        // The zoom: breathing all the time, and about one slot in three a quick punch in that
        // eases back out.
        const float slot = t / 2.7f;
        const float since = ( slot - std::floor( slot ) ) * 2.7f;
        const float punch = VenueTiming::Noise( static_cast<uint32_t>( static_cast<int32_t>( std::floor( slot ) ) ), 45u ) > 0.64f
            ? std::min( since / 0.18f, 1.f ) * std::exp( -std::max( since - 0.18f, 0.f ) * 1.1f ) : 0.f;
        fov *= 1.f + 0.07f * Wander( t * 0.5f, 41u ) - 0.22f * punch;
    }
    // The venue on the move (SetRide): the road comes up through whatever the camera is mounted
    // on. A fine buzz, the slow heave and lean of the suspension, and every second or so a joint
    // in the road: a knock that drops the picture and rings out.
    m_ride += ( m_rideTarget - m_ride ) * ( 1.f - std::exp( -dt * 3.f ) );
    // A story shot's own ride ("ride") is there from its first frame: it is a cut.
    const float ride = std::max( m_ride, plan.Ride );
    if( ride > 0.01f && !bolted && !plan.Aerial )
    {
        const float reach = std::clamp( ( target - eye ).Length(), 1.f, 60.f );
        const float slot = t / 0.87f;
        const float cell = std::floor( slot );
        const float since = ( slot - cell ) * 0.87f;
        const float size = VenueTiming::Noise( static_cast<uint32_t>( static_cast<int32_t>( cell ) ), 28u );
        const float bump = size > 0.35f ? ( size - 0.35f ) * 1.5f * std::exp( -since * 8.f ) * std::sin( since * 34.f ) : 0.f;
        eye = eye + Vector3( 0.006f * Wander( t * 31.f, 20u ) + 0.03f * Wander( t * 0.8f, 25u ),
                             0.007f * Wander( t * 37.f, 21u ) + 0.035f * Wander( t * 1.3f, 23u ) + 0.015f * Wander( t * 3.7f, 24u ) - 0.05f * bump,
                             0.004f * Wander( t * 29.f, 22u ) ) * ride;
        target = target + Vector3( 0.0022f * Wander( t * 27.f, 26u ) + 0.004f * Wander( t * 2.1f, 46u ),
                                   0.0028f * Wander( t * 33.f, 27u ) + 0.005f * Wander( t * 1.7f, 47u ) + 0.012f * bump, 0.f ) * ( reach * ride );
        const Vector3 across = ( target - eye ).Normalized().Cross( up );
        if( across.Length() > 1e-3f )
        {
            const float roll = ( 0.6f * Wander( t * 1.1f, 48u ) + 0.25f * Wander( t * 4.3f, 49u ) + 0.12f * Wander( t * 23.f, 50u ) + 0.7f * bump ) * ride * kPi / 180.f;
            up = ( up + across.Normalized() * std::tan( roll ) ).Normalized();
        }
    }
    // A jolt (Kick): a quick rattle that settles in under half a second.
    m_kick *= std::exp( -dt * 7.5f );
    if( m_kick > 0.01f && !bolted )
    {
        const float shake = 0.05f * std::min( m_kick, 2.f );
        eye = eye + Vector3( Wander( t * 23.f, 12u ), Wander( t * 27.f, 13u ), 0.f ) * shake;
        target = target + Vector3( Wander( t * 19.f, 14u ), Wander( t * 25.f, 15u ), 0.f ) * ( shake * 1.5f );
    }
    // The picture pushes in a touch on each beat when the show is up, harder on the downbeat.
    // Not while a look steps the venue: at twelve frames a second a pulse is just a flicker.
    // Nor on a story shot tagged calm (a quiet room after the song's last note).
    const bool calm = plan.Frame == Framing::Story && !m_storyShots.empty() && m_storyShots[static_cast<size_t>( std::max( plan.Variant, 0 ) ) % m_storyShots.size()].Calm;
    if( m_hype > 0.01f && !bolted && !calm && plan.Frame != Framing::Surfer && FrameRateAt( inSeconds ) <= 0.f )
    {
        double beat = 0.0;
        int measureBeat = 0;
        VenueTiming::BeatAt( m_beats, m_bpm, inSeconds, beat, measureBeat );
        const float since = static_cast<float>( beat - std::floor( beat ) );
        const float pulse = std::exp( -since * 5.f ) * ( measureBeat == 0 ? 1.f : 0.45f ) * m_hype;
        fov *= 1.f - 0.012f * pulse;
    }
    // --venue-eye "x,y,z,tx,ty,tz[,fov]": a free camera in venue space, to inspect the set.
    static const std::string kFreeEye = CommandLine::GetString( "--venue-eye", "" );
    if( !kFreeEye.empty() )
    {
        const std::vector<std::string> parts = Split( kFreeEye, ',' );
        if( parts.size() >= 6 )
        {
            eye = Vector3( std::stof( parts[0] ), std::stof( parts[1] ), std::stof( parts[2] ) );
            target = Vector3( std::stof( parts[3] ), std::stof( parts[4] ), std::stof( parts[5] ) );
            up = Vector3::Up;
            fov = parts.size() >= 7 ? std::stof( parts[6] ) : 60.f;
            m_main->GetComponent<PostProcess>().DepthOfField = false;
        }
    }
    // Looking nearly straight up or down, "up" says nothing about which way the top of the
    // picture goes: the horizon is whatever the last centimetre of handheld sway or of a moving
    // subject makes it, and the picture spins. Within about 25 degrees of vertical the top of
    // the frame eases over to a fixed heading instead: the camera faces upstage and tips back
    // (or forward), so straight overhead the crowd's side is the top of the picture.
    {
        const Vector3 ahead = ( target - eye ).Normalized();
        const float steep = VenueTiming::Smooth( ( std::fabs( ahead.y ) - 0.9f ) / 0.07f );
        if( steep > 0.f )
        {
            const Vector3 tipped( 0.f, 0.f, ahead.y > 0.f ? -1.f : 1.f );
            up = ( up + ( tipped - up ) * steep ).Normalized();
        }
    }
    Transform& transform = m_main->GetComponent<Transform>();
    transform.SetPosition( VenueLayout::kVenueOrigin + eye );
    transform.LookAt( VenueLayout::kVenueOrigin + target, up );
    Camera& camera = m_main->GetComponent<Camera>();
    // Through someone's eyes, their own arm starts a few centimetres from the lens: the usual
    // near plane sliced it off in a straight edge across the picture.
    camera.Near = plan.Eyes ? 0.02f : 0.1f;
    // (Wider than the shot while gravity's lens bends the picture: it takes the shot out of the middle.)
    camera.SetFOV( 2.f * std::atan( std::tan( fov * 0.5f * kPi / 180.f ) * LensOverscan() ) * 180.f / kPi );

    const TimedCueData* look = VenueTiming::CueAt( m_looks, inSeconds );
    std::string lookName = !forcedLook.empty() ? forcedLook : look ? look->m_name : std::string();
    if( forcedLook.empty() && m_finale.Member != kFinaleOff )
    {
        lookName = CurrentTape() ? kTapeLook : kFinaleLook;
    }
    else if( forcedLook.empty() && plan.Device > 0 )
    {
        // Found footage: the picture is the device the clip is shot on.
        lookName = plan.Device == 2 ? kPhoneLook : kCamcorderLook;
    }
    if( lookName != m_lookName || m_lookName.empty() || ( cut && lookName == kTapeLook ) )
    {
        m_lookName = lookName;
        m_gradeTarget = GradeFor( lookName );
        if( lookName == kTapeLook && CurrentTape() )
        {
            m_gradeTarget.Exposure += m_finale.Tape.Exposure;
            // The yard is lit from behind. Use the little light above the
            // camcorder, with a lower setting for the cup right at the lens.
            switch( CurrentTape()->Bit )
            {
                case FinaleTape::Action::PoolDare: m_gradeTarget.Light = 1.4f; break;
                case FinaleTape::Action::LastCup:  m_gradeTarget.Light = 2.0f; break;
                case FinaleTape::Action::CrashIn:  m_gradeTarget.Light = 5.5f; break;
                default: break;
            }
        }
        if( lookName == kFinaleLook || lookName == kTapeLook ) m_grade = m_gradeTarget;
    }
    ApplyGrade( inDeltaTime );
    ApplyVideo( inSeconds, clipAge, eye, target );
    UpdateFeed( inSeconds, inDeltaTime, index );
    if( m_program )
    {
        // The program feed films what the main camera shows, graded the same: in its own shot the
        // wall is black (a camera never samples its own image), so a wide shot puts the show on
        // the wall one level deep.
        Transform& program = m_program->GetComponent<Transform>();
        program.SetPosition( transform.GetPosition() );
        program.SetRotation( transform.GetRotation() );
        m_program->GetComponent<Camera>().SetFOV( fov );
        PostProcess& post = m_program->GetComponent<PostProcess>();
        post.Saturation = m_grade.Saturation;
        post.Contrast = m_grade.Contrast * 1.05f;
        post.Temperature = m_grade.Temperature;
        post.Tint = m_grade.Tint;
        post.EraColorBits = m_grade.ColorBits;
        post.ExposureCompensation = m_grade.Exposure + m_plan.Exposure;
        post.LutContribution = m_grade.Lut;
        post.FilmGrain = m_grade.Grain;
    }
}
