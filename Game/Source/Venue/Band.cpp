#include "Venue/Band.h"
#include "CoreGame/BandRoster.h"
#include "Venue/Fursuit.h"
#include "Venue/People.generated.h"
#include "Venue/Puppet.h"
#include "Venue/VenueKit.h"
#include "Venue/VenueLayout.h"
#include "Venue/VenuePlan.h"
#include "Venue/VenueTiming.h"
#include "Components/Transform.h"
#include "Components/Graphics/Mesh.h"
#include "Components/Graphics/Model.h"
#include "Graphics/Material.h"
#include "Materials/StandardMaterial.h"
#include "Core/CommandLine.h"
#include "CLog.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>

namespace
{
    constexpr float kPi = 3.14159265f;
    constexpr float kDeg = kPi / 180.f;
    constexpr float kStickLength = 0.4f; // butt to bead centre
    constexpr float kBead = 0.005f;
    constexpr float kRackPitch = -18.f; // baked into both meshes in InstrumentAssets/build.py
    // The grip: the hand holds the stick this far from its tip (a quarter up from the butt).
    constexpr float kStickReach = 0.3f;
    // Free Bird's plea: how long the singer takes to turn to the gates before the hand goes up
    // (VenueShow blends the band into a story pose over this long).
    constexpr float kReachTurn = 2.5f;
    // The kit taken (Band::SetPull), in seconds after its flag: when each piece lets go (by
    // DrumPiece: the cymbals first, the kick last), the stands and throne, when the drummer starts
    // to come off the throne, and the sticks (left, right), the last things to go. Nothing goes
    // in the first 0.8 s: that is how long a thing strains before it does (Band::Torn).
    constexpr float kKitSnap[10] = { 2.05f, 1.3f, 1.65f, 1.4f, 1.5f, 1.75f, 0.85f, 1.f, 1.15f, 1.9f };
    constexpr float kHardwareSnap = 1.9f;
    constexpr float kKitUnseat = 1.9f;
    constexpr float kStickSnap[2] = { 2.3f, 2.5f };
    // How long a thing strains toward the pull before it lets go (Band::Torn).
    constexpr float kTornStrain = 0.8f;
    // The kit decaying (band_kit_decays; Band::KitGone): how soon after its last note a piece is
    // torn off; and for the pieces with nothing left to play when the flag lands, how long
    // after it the first goes and how far apart they go, in this order (the cymbals first).
    constexpr float kDecayAfterNote = 0.12f;
    constexpr float kDecayFirst = 0.9f;
    constexpr float kDecayApart = 0.75f;
    constexpr int kDecayOrder[9] = { 7, 8, 6, 1, 3, 4, 5, 2, 0 };   // crash 2, ride, crash 1, hi-hat, toms, floor tom, snare, kick
    // ...and after the last piece: the stands and the throne, and the sticks (left, right).
    constexpr float kDecayHardware = 0.15f;
    constexpr float kDecaySticks[2] = { 0.5f, 0.7f };
    // How much longer than anything else torn away a piece of a decaying kit is on its way.
    constexpr float kDecayLinger = 1.6f;
    // How far a stick's tip is from its shoulder (level) before the drummer leans for it.
    constexpr float kComfort = 0.74f;
    // The drummer's hip joints, seated: on the throne (its top is at 0.58), sunk in a little.
    constexpr float kSeatHeight = 0.67f;
    // Where a guitar or bass hangs, from just above the hips, the bass further across so its
    // longer neck stays in reach. z is the furthest out it hangs: each player wears it against
    // their own belly (HangDepth), which is nearer on all but the biggest.
    const glm::vec3 kGuitarHang( 0.04f, 0.09f, 0.30f );
    const glm::vec3 kBassHang( 0.12f, 0.09f, 0.33f );
    // How the instrument sits on the strap: the neck up to the player's left, yawed forward, the
    // face rolled up toward their eyes (degrees).
    constexpr float kNeckRise = -24.f;
    constexpr float kNeckYaw = 14.f;
    constexpr float kFaceRoll = -8.f;
    // The singer's stand (the mic comes to their mouth), and where their hand holds it: under
    // the mic's clip.
    constexpr float kMicStandZ = 0.42f;
    constexpr float kMicStandHeight = 1.47f;
    const glm::vec3 kMicGrip( 0.f, kMicStandHeight - 0.05f, kMicStandZ );
    // The hand mic: its grille's centre up the handle from the palm, and how far that sits off
    // the lips (the grille's 3.1 cm radius leaves about 2 cm).
    constexpr float kHandMicGrille = 0.11f;
    constexpr float kHandMicLips = 0.05f;

    glm::quat Axis( float inDegrees, const glm::vec3& inAxis )
    {
        return glm::angleAxis( inDegrees * kDeg, inAxis );
    }

    const glm::vec3 kX( 1.f, 0.f, 0.f );
    const glm::vec3 kY( 0.f, 1.f, 0.f );
    const glm::vec3 kZ( 0.f, 0.f, 1.f );


    // How far ahead of the spine's base a guitar or bass hangs (inHang's x and y) for its back to
    // rest on this character's front: the torso's measured profile (People::Person::Front)
    // against the body's back as it sits on the strap, a finger's width clear.
    float HangDepth( const float ( &inFront )[People::kFrontCount], const glm::vec3& inHang, float inHeight )
    {
        // The instrument body's back, in its own space (neck along -x, face +z).
        constexpr float kBack = -0.0645f;
        constexpr float kBodyNear = -0.08f;
        constexpr float kBodyFar = 0.30f;
        constexpr float kBodyHalfHeight = 0.165f;
        constexpr float kClear = 0.012f;
        constexpr float kSpineBase = 0.07f;   // Performer's SpineBase above the hips
        const glm::quat toBody = glm::conjugate( Axis( kNeckRise, kZ ) * Axis( kNeckYaw, kY ) * Axis( kFaceRoll, kX ) );
        const float perMetre = ( toBody * kZ ).z;
        float depth = 0.1f;
        for( int pass = 0; pass < 6; ++pass )
        {
            for( int i = 0; i < People::kFrontCount; ++i )
            {
                for( float across = -0.08f; across < 0.09f; across += 0.08f )
                {
                    const glm::vec3 skin = glm::vec3( across, People::kFrontBase + People::kFrontStep * static_cast<float>( i ) - kSpineBase, inFront[i] ) * inHeight;
                    const glm::vec3 local = toBody * ( skin - glm::vec3( inHang.x, inHang.y, depth ) );
                    if( local.x < kBodyNear || local.x > kBodyFar || std::fabs( local.y ) > kBodyHalfHeight ) continue;
                    const float into = local.z - ( kBack - kClear );
                    if( into > 0.f ) depth += into / perMetre;
                }
            }
        }
        return std::min( depth, inHang.z );
    }

    // How far forward each member pitches in a fall's dive, degrees about their hips (90 is
    // flat out face down, past it head first). The kit and keys follow their players.
    float DivePitch( int inMember )
    {
        switch( inMember )
        {
        case VenueData::Drums: return 158.f;
        case VenueData::Guitar: return 163.f;
        case VenueData::Bass: return 169.f;
        case VenueData::Vocals: return 174.f;
        case VenueData::Keys: return 154.f;
        default: return 0.f;
        }
    }

    // A pull's dive (StoryPose::Pulled): each goes head first along the line to what pulls, a few
    // degrees off it their own way, and they are strung out along it, the lighter further on.
    float PullTilt( int inMember )
    {
        switch( inMember )
        {
        case VenueData::Drums: return -9.f;
        case VenueData::Guitar: return 5.f;
        case VenueData::Bass: return -4.f;
        case VenueData::Vocals: return 8.f;
        case VenueData::Keys: return 2.f;
        default: return 0.f;
        }
    }


    float PullAhead( int inMember )
    {
        switch( inMember )
        {
        case VenueData::Guitar: return 1.5f;
        case VenueData::Bass: return 0.5f;
        case VenueData::Vocals: return 2.8f;
        case VenueData::Keys: return 1.f;
        default: return 0.f;
        }
    }

    // The bird (Band::SetBird): the fall's band as one shape on the kit, laid out in the kit's
    // space (the drummer's: the throne at the origin, the kit toward +z, their right +x, up +y).
    // The kit goes over nose first (the kick drum's front head leading), its top to the house,
    // and the members lie in the plane of the kit's floor: seen from the house, the kit and the
    // drummer are the body and head, the guitarist and bassist the wings, the singer the tail.
    struct BirdShape
    {
        const char* Name;
        float Pitch;       // degrees the kit is turned over about its own x, nose down
        bool Prone;        // the members face the kit's floor (else its top)
        float Sweep;       // degrees the wings lie back from straight out to the sides
        float Dihedral;    // degrees the wings rise toward their tips, off the kit's floor
        float WingLegs;    // degrees each of a wing's legs spreads from the line of its body
        float TailLegs;    // the same for the singer's: the tail's fork
        float Nod;         // the members' heads: up to see ahead (negative), or tucked
    };
    constexpr BirdShape kBirdShapes[] = {
        // Gliding down nose first, belly to the ground: the kit tipped forward and the drummer
        // still facing the house over it, the others face down over the ground coming up.
        { "glide", 28.f, true, 32.f, 12.f, 26.f, 24.f, -24.f },
        // Head first, the kit's top to the house, the wings swept back along the body.
        { "stoop", 100.f, false, 42.f, 0.f, 14.f, 10.f, 14.f },
        // Head first, the wings straight out: from the house a cross more than a bird.
        { "eagle", 100.f, false, 12.f, 0.f, 30.f, 22.f, 14.f },
    };
    constexpr int kBirdShapeCount = static_cast<int>( sizeof( kBirdShapes ) / sizeof( kBirdShapes[0] ) );
    // What each holds on to: an upright of the kit's hardware (DrumHardware.obj: its axis the
    // kit's +y), the two hands one above the other on it. The guitarist holds the ride's stand,
    // the bassist the hi-hat's, the singer the throne's post from behind.
    struct BirdHold
    {
        glm::vec3 Post;    // where the upright stands (y unused)
        float Low;         // the lower hand's height on it (the right), and the upper's (the left)
        float High;
    };
    constexpr BirdHold kRideHold{ glm::vec3( 0.72f, 0.f, 0.76f ), 0.36f, 0.56f };
    constexpr BirdHold kHiHatHold{ glm::vec3( -0.44f, 0.f, 0.56f ), 0.38f, 0.58f };
    constexpr BirdHold kThroneHold{ glm::vec3( 0.f, 0.f, -0.04f ), 0.22f, 0.42f };
    constexpr float kBirdPalm = 0.03f;        // the palm's centre off the upright's middle
    constexpr float kHoldReach = 0.47f;       // the shoulders back from the hands, along the body
    constexpr float kShoulderHeight = 1.39f;  // the shoulders over the feet, standing straight
    // The front of the kick drum's head, which leads: it comes down a metre over the middle of the
    // band's spots (in Free Bird's hell, where the road breaks open under them).
    constexpr glm::vec3 kKickFront( 0.f, 0.31f, 1.14f );
    constexpr float kNoseHeight = 1.f;
    // They take hold over the fall's first seconds: from kBirdGather in, for kBirdForming.
    constexpr float kBirdGather = 0.6f;
    constexpr float kBirdForming = 4.4f;


    // A beat-locked pulse: 1 on the beat, easing to 0 over it.
    float Pulse( double inBeat, double inPower = 2.0 )
    {
        const double fraction = inBeat - std::floor( inBeat );
        return static_cast<float>( std::pow( 1.0 - fraction, inPower ) );
    }

    // The same pulse rising over the first 15% of the beat instead of jumping: for the stringed
    // players, whose guitar necks swing with it (and carry the neck camera).
    float SoftPulse( double inBeat )
    {
        constexpr double kRise = 0.15;
        const double fraction = inBeat - std::floor( inBeat );
        if( fraction < kRise )
        {
            const double t = fraction / kRise;
            return static_cast<float>( t * t * ( 3.0 - 2.0 * t ) );
        }
        const double fall = ( fraction - kRise ) / ( 1.0 - kRise );
        return static_cast<float>( ( 1.0 - fall ) * ( 1.0 - fall ) );
    }

    // Head centres, cymbal pivots and pedal targets, in the drummer's space (the throne at the origin, the kit at +z).
    const glm::vec3 kStrike[10] = {
        glm::vec3( 0.12f, 0.06f, 0.52f ),    // Kick (the pedal)
        glm::vec3( -0.44f, 0.97f, 0.56f ),   // HiHat
        glm::vec3( -0.16f, 0.74f, 0.6f ),    // Snare
        glm::vec3( -0.15f, 0.95f, 0.82f ),   // Tom1
        glm::vec3( 0.18f, 0.95f, 0.82f ),    // Tom2
        glm::vec3( 0.52f, 0.68f, 0.52f ),    // FloorTom
        glm::vec3( -0.6f, 1.26f, 0.98f ),    // Crash1
        glm::vec3( 0.55f, 1.30f, 1.04f ),    // Crash2
        glm::vec3( 0.72f, 1.04f, 0.76f ),    // Ride
        glm::vec3( -0.26f, 0.05f, 0.44f ),   // HiHatPedal
    };

    VenueData::DrumPiece PieceFor( PadId inPad )
    {
        using Piece = VenueData::DrumPiece;
        switch( inPad )
        {
        case PadId::Bass: return Piece::Kick;
        case PadId::HiHatPedal: return Piece::HiHatPedal;
        case PadId::ClosedHiHat:
        case PadId::OpenHiHat: return Piece::HiHat;
        case PadId::Snare: return Piece::Snare;
        case PadId::HighTom: return Piece::Tom1;
        case PadId::MidTom: return Piece::Tom2;
        case PadId::FloorTom: return Piece::FloorTom;
        case PadId::Crash1: return Piece::Crash1;
        case PadId::Ride: return Piece::Ride;
        default: return Piece::Crash2;
        }
    }

    // The shortest distance between two segments (a to b, c to d).
    float Between( const glm::vec3& inA, const glm::vec3& inB, const glm::vec3& inC, const glm::vec3& inD )
    {
        const glm::vec3 u = inB - inA;
        const glm::vec3 v = inD - inC;
        const glm::vec3 w = inA - inC;
        const float a = glm::dot( u, u );
        const float b = glm::dot( u, v );
        const float c = glm::dot( v, v );
        const float d = glm::dot( u, w );
        const float e = glm::dot( v, w );
        const float det = a * c - b * b;
        float s = det > 1e-8f ? std::clamp( ( b * e - c * d ) / det, 0.f, 1.f ) : 0.f;
        float t = c > 1e-8f ? std::clamp( ( b * s + e ) / c, 0.f, 1.f ) : 0.f;
        s = a > 1e-8f ? std::clamp( ( b * t - d ) / a, 0.f, 1.f ) : 0.f;
        return glm::length( w + u * s - v * t );
    }

    bool IsCymbal( VenueData::DrumPiece inPiece )
    {
        using Piece = VenueData::DrumPiece;
        return inPiece == Piece::HiHat || inPiece == Piece::Crash1 || inPiece == Piece::Crash2 || inPiece == Piece::Ride;
    }

    // Bead centre at contact, expressed relative to the head centre or cymbal pivot.
    glm::vec3 HandSpot( VenueData::DrumPiece inPiece, int inHand )
    {
        using Piece = VenueData::DrumPiece;
        const float side = inHand == 0 ? -1.f : 1.f;
        switch( inPiece )
        {
        case Piece::Snare: return glm::vec3( side * 0.045f, kBead, inHand == 0 ? -0.02f : 0.01f );
        case Piece::Tom1:
        case Piece::Tom2: return Axis( kRackPitch, kX ) * glm::vec3( side * 0.035f, kBead, -0.02f );
        case Piece::FloorTom: return glm::vec3( side * 0.045f, kBead, 0.f );
        case Piece::HiHat:
        case Piece::Crash1:
        case Piece::Crash2:
        case Piece::Ride:
        {
            // Strike the near edge of a crash, the bow of the ride and the outer third
            // of the hat. Work in the plate's plane before applying its stand angle.
            const bool ride = inPiece == Piece::Ride;
            const bool hat = inPiece == Piece::HiHat;
            const float radius = hat ? 0.18f : ride ? 0.28f : inPiece == Piece::Crash1 ? 0.23f : 0.24f;
            const float fraction = ride ? 0.52f : hat ? 0.68f : 0.9f;
            const float tilt = hat ? 0.f : ride ? 15.f : inPiece == Piece::Crash1 ? -12.f : 10.f;
            const glm::quat plate = Axis( tilt, kZ );
            const glm::vec3 centre = kStrike[static_cast<int>( inPiece )];
            glm::vec3 nearSide = glm::inverse( plate ) * ( glm::vec3( side * 0.19f, centre.y, 0.03f ) - centre );
            nearSide.y = 0.f;
            const float bow = 0.024f * ( 1.f - fraction ) * ( 1.f - fraction );
            return plate * ( glm::normalize( nearSide ) * ( radius * fraction ) + kY * ( bow + kBead ) );
        }
        default: return glm::vec3( 0.f );
        }
    }

    // Two pieces struck together: the one lower in this order takes the left hand. The kit from
    // left to right, except that the right hand crosses over to the hi-hat (a backbeat is the
    // left hand on the snare under the right on the hi-hat).
    float HandOrder( VenueData::DrumPiece inPiece )
    {
        using Piece = VenueData::DrumPiece;
        switch( inPiece )
        {
        case Piece::HiHat: return 0.05f;
        case Piece::Tom1: return -0.1f;
        default: return kStrike[static_cast<int>( inPiece )].x;
        }
    }
}


void Band::Clear()
{
    for( Member& member : m_members )
    {
        member = Member();
    }
    for( auto& strokes : m_strokes ) strokes.clear();
    m_strokeCursor = {};
    for( KitPiece& piece : m_kit ) piece = KitPiece();
    m_sections.clear();
    m_vocalNotes.clear();
    m_vocalPhrases.clear();
    m_singalong.clear();
    m_percussion.clear();
    m_percussionHits.clear();
    m_beats.clear();
    m_drumTimes.clear();
    m_stage = nullptr;
    m_lastSeconds = -1000.0;
    m_endTime = 1e9f;
    m_ghosted.clear();
    m_ghost = 0.f;
    m_backlit = 0.f;
    m_fall = 0.f;
    m_fallSeconds = 0.f;
    m_dive = 0.f;
    m_bird = false;
    m_birdShape = 0;
    m_birdSeconds = 0.f;
    m_birdForm = 0.f;
    m_air = 0.f;
    m_aloft = 0.f;
    m_down = 0.f;
    m_emergence = 1.f;
    m_reach = 0.f;
    m_shield = 0.f;
    m_reachSeconds = 0.f;
    m_storied = false;
    m_pull = glm::vec3( 0.f, 400.f, 0.f );
    m_pullWorld = Vector3( 0.f, 400.f, 0.f );
    m_stripped = -1.f;
    m_kitTaken = -1.f;
    m_kitDecay = -1.f;
    m_kitLast.fill( -1e9f );
    m_pulled = false;
    m_stretch = 0.f;
}


void Band::StoryPlacement( int inIndex, StoryPose inPose, float inSeconds, Vector3& outPosition, Vector3& outRotation, float& outScale, bool inBackline ) const
{
    const Member& member = m_members[inIndex];
    const float t = std::max( inSeconds, 0.f );
    const float phase = member.Phase + static_cast<float>( inIndex ) * 1.7f;
    outPosition = member.Spot;
    outRotation = Vector3( 0.f, member.Yaw, 0.f );
    outScale = 1.f;
    // Floor gear stays upright as they rise. Down hides it until the players sit up.
    // (Pulled: the kit and the keys go over with their players; an amp or a stand left on the
    // floor stays there until it is torn off it. Adrift: as floating.)
    const bool stays = inPose == StoryPose::Rising || inPose == StoryPose::Floating || inPose == StoryPose::Adrift || inPose == StoryPose::Down
        || ( inPose == StoryPose::Pulled && inIndex != VenueData::Drums && inIndex != VenueData::Keys );
    if( inBackline && stays )
    {
        outScale = inPose == StoryPose::Floating || inPose == StoryPose::Adrift ? 0.001f : 1.f;
        return;
    }
    switch( inPose )
    {
    case StoryPose::Hidden:
        outScale = 0.001f;
        break;
    case StoryPose::Struck:
    {
        // The bolt hits the raised hand. A second jolt catches them on the rebound.
        const float second = std::max( t - 0.4f, 0.f );
        const float recoil = std::exp( -3.f * t ) * std::sin( 12.f * t )
            + 0.65f * std::exp( -4.f * second ) * std::sin( 15.f * second );
        const float tip = VenueTiming::Smooth( t / 1.4f );
        const float side = inIndex % 2 == 0 ? -1.f : 1.f;
        outPosition.y += 1.2f + 0.32f * recoil - 0.35f * tip;
        outPosition.x += side * ( 0.18f * recoil + 0.45f * tip );
        outRotation.x += -36.f * recoil + 28.f * tip;
        outRotation.z += side * ( 22.f * recoil + 31.f * tip );
        if( inIndex == VenueData::Vocals && !inBackline )
        {
            outRotation.y += 180.f - 45.f * tip;
            // For the paired flashes the hand stays at the point of contact as the feet swing out.
            const glm::quat turn = Quaternion::FromEulerDegrees( outRotation ).InternalQuat;
            const glm::quat start = Axis( member.Yaw + 180.f, kY );
            const glm::vec3 hand( -0.05f, 2.07f, 0.4f );
            outPosition = outPosition + Vector3( ( start * hand - turn * hand ) * ( 1.f - tip ) );
        }
        break;
    }
    case StoryPose::Falling:
    {
        // Each tumbles their own way, drifting about their spot, and pulls back toward playing
        // as the seconds go: by about ten they're back in their places.
        const float settle = std::exp( -t / 6.f );
        outRotation.x += settle * 55.f * std::sin( t * 0.9f + phase );
        outRotation.y += settle * ( inIndex % 2 == 0 ? 1.f : -1.f ) * 40.f * t / ( 1.f + t * 0.2f );
        outRotation.z += settle * 40.f * std::cos( t * 0.7f + phase );
        outPosition = outPosition + Vector3( settle * 1.4f * std::sin( t * 0.5f + phase ), 1.2f + settle * 1.5f * std::sin( t * 0.8f + phase * 2.f ), settle * 1.f * std::cos( t * 0.6f + phase ) );
        // A long fall (Free Bird's, down through the circles) never comes to rest: once they
        // have their places they still ride the air, each a little out of step with the others.
        const float riding = 1.f - settle;
        outPosition.y += riding * 0.22f * std::sin( t * 0.7f + phase );
        outPosition.x += riding * 0.12f * std::sin( t * 0.31f + phase * 1.3f );
        outRotation.x += riding * 3.5f * std::sin( t * 0.45f + phase );
        outRotation.z += riding * 4.f * std::cos( t * 0.38f + phase );
        break;
    }
    case StoryPose::Rising:
        // Boots leave the floor: up slowly at first, then away, swaying.
        outPosition.y += 0.35f * t * t + 0.4f * std::sin( t * 0.8f + phase ) * std::min( t, 1.f );
        outRotation.z += 6.f * std::sin( t * 0.6f + phase );
        break;
    case StoryPose::Down:
        // Match CRASH_LYING in make_story_afterlife. Lift clear of the bodies before
        // turning upright, with the head leading the feet.
        if( inIndex == VenueData::Drums )
            outPosition += Vector3( 0.3f, 0.f, 0.6f );
        outRotation.x = -90.f + 14.f * VenueTiming::Smooth( t / 4.f );
        outPosition.y += 0.14f + 0.55f * VenueTiming::Smooth( t / 4.f );
        break;
    case StoryPose::Aloft:
        // Lifted off the ground with everything they play, and riding the air there (what
        // Falling settles into, without the tumble first).
        // (Gently: the last chorus is shot close on each of them, from where they hang.)
        outPosition.y += 1.2f + 0.16f * std::sin( t * 0.7f + phase );
        outPosition.x += 0.06f * std::sin( t * 0.31f + phase * 1.3f );
        outRotation.x += 2.5f * std::sin( t * 0.45f + phase );
        outRotation.z += 2.5f * std::cos( t * 0.38f + phase );
        break;
    case StoryPose::Reach:
    case StoryPose::Shield:
        // Aloft and holding still: they hang there (the singer's hands do the work: UpdateVocals).
        // The singer has turned their back on the house to face the gates, upstage and above
        // the band (the turn is the blend into the pose).
        outPosition.y += 1.2f;
        if( inIndex == VenueData::Vocals && !inBackline )
        {
            outRotation.y += 180.f;
        }
        break;
    case StoryPose::Floating:
        outPosition.y += 0.6f + 0.25f * std::sin( t * 0.6f + phase );
        outPosition.x += 0.2f * std::sin( t * 0.23f + phase );
        outRotation.x += 4.f * std::sin( t * 0.4f + phase );
        outRotation.z += 5.f * std::cos( t * 0.35f + phase );
        break;
    case StoryPose::Pulled:
    {
        // Off the floor and tumbling as it takes them, then round to face what pulls (the dive's
        // pitch, SetStoryState, puts them head first at it), strung out along the way there.
        const glm::vec3 to = m_pull - member.Spot.InternalVector;
        const float level = std::sqrt( to.x * to.x + to.z * to.z );
        const glm::vec3 toward = glm::dot( to, to ) > 1e-6f ? glm::normalize( to ) : kY;
        float turn = level > 1e-3f ? std::atan2( to.x, to.z ) / kDeg - member.Yaw : 0.f;
        turn -= 360.f * std::floor( ( turn + 180.f ) / 360.f );
        // (Straight behind them: one goes round by the left and the next by the right.)
        if( std::fabs( turn ) > 150.f )
        {
            turn = ( inIndex % 2 == 0 ? 1.f : -1.f ) * std::fabs( turn );
        }
        const float lifted = VenueTiming::Smooth( t / 1.4f );
        const float settle = std::exp( -t / 3.4f );
        outRotation.y += turn * VenueTiming::Smooth( t / 4.5f );
        outRotation.x += lifted * settle * 40.f * std::sin( t * 1.3f + phase ) + ( 1.f - settle ) * 3.f * std::sin( t * 0.45f + phase );
        outRotation.z += lifted * settle * 34.f * std::cos( t * 1.f + phase ) + ( 1.f - settle ) * 5.f * std::cos( t * 0.38f + phase );
        outPosition = outPosition + Vector3( toward * ( PullAhead( inIndex ) * VenueTiming::Smooth( t / 5.f ) ) )
            + Vector3( ( 1.f - settle ) * 0.16f * std::sin( t * 0.31f + phase * 1.3f ), 1.3f * lifted + ( 1.f - settle ) * 0.2f * std::sin( t * 0.7f + phase ), 0.f );
        // Drawn in toward the line they fall along as well as out along it (what a pull that
        // grows as they near it does to anything): nearly half the way in from where they stood.
        glm::vec3 middle( 0.f );
        float present = 0.f;
        for( const Member& other : m_members )
        {
            if( other.Present )
            {
                middle += other.Spot.InternalVector;
                present += 1.f;
            }
        }
        if( present > 0.f )
        {
            glm::vec3 across = member.Spot.InternalVector - middle / present;
            across -= toward * glm::dot( across, toward );
            outPosition = outPosition - Vector3( across * ( 0.44f * VenueTiming::Smooth( ( t - 1.f ) / 5.f ) ) );
        }
        break;
    }
    case StoryPose::Adrift:
    {
        // Weightless: turning slowly over, each their own way, and never still. Whatever threw
        // them here is still in them for the first seconds.
        // (Thrown: end over end, a turn or two each, slower and slower until it has left them:
        // whole turns, so they come out of it the way up they went in.)
        const float spent = 1.f - std::exp( -t / ( 1.5f + 0.25f * static_cast<float>( inIndex ) ) );
        const float side = inIndex % 2 == 0 ? 1.f : -1.f;
        outPosition.y += 0.9f + 0.3f * std::sin( t * 0.4f + phase );
        outPosition.x += 0.35f * std::sin( t * 0.21f + phase * 1.3f );
        outPosition.z += 0.3f * std::cos( t * 0.17f + phase );
        outRotation.x += 22.f * std::sin( t * 0.23f + phase ) + ( inIndex % 3 == 0 ? 720.f : 360.f ) * ( spent - 1.f );
        outRotation.y += 30.f * std::sin( t * 0.13f + phase * 0.7f );
        outRotation.z += 26.f * std::cos( t * 0.19f + phase * 1.4f ) + side * 360.f * ( spent - 1.f );
        break;
    }
    default:
        break;
    }
}


void Band::SetStoryState( StoryPose inFrom, float inFromSeconds, StoryPose inTo, float inToSeconds, float inBlend, float inGhost )
{
    const float blend = std::clamp( inBlend, 0.f, 1.f );
    // Out of hiding (or into it) is a pop, not a grow.
    const bool pop = inFrom == StoryPose::Hidden || inTo == StoryPose::Hidden;
    const float u = pop ? 1.f : blend;
    // The legs lose their footing on contact. The gear and the headfirst pitch follow at the apex.
    const auto falling = []( StoryPose pose ) { return pose == StoryPose::Struck || pose == StoryPose::Falling || pose == StoryPose::Pulled; };
    m_fall = ( falling( inTo ) ? u : 0.f ) + ( falling( inFrom ) ? 1.f - u : 0.f );
    const auto plunging = []( StoryPose pose ) { return pose == StoryPose::Falling || pose == StoryPose::Pulled; };
    const float plunge = ( plunging( inTo ) ? u : 0.f ) + ( plunging( inFrom ) ? 1.f - u : 0.f );
    m_fallSeconds = plunging( inTo ) ? inToSeconds : plunging( inFrom ) ? inFromSeconds : 0.f;
    // (A pull's dive: they tumble for a second or so, flailing, and are head first by seven.)
    m_pulled = inTo == StoryPose::Pulled || ( inFrom == StoryPose::Pulled && inTo != StoryPose::Falling );
    m_dive = plunge * ( m_pulled ? VenueTiming::Smooth( ( m_fallSeconds - 1.2f ) / 6.f ) : VenueTiming::Smooth( m_fallSeconds / 8.f ) );
    m_birdForm = m_bird ? plunge * VenueTiming::Smooth( ( std::min( m_fallSeconds, m_birdSeconds ) - kBirdGather ) / kBirdForming ) : 0.f;
    // In the air with what they play (a fall, or carried aloft): no floor under them, so nothing
    // that only stands on one comes along. The rug and the mic stands are gone, the singer's mic
    // is in their hand.
    const auto airborne = []( StoryPose inPose ) { return inPose == StoryPose::Struck || inPose == StoryPose::Falling || inPose == StoryPose::Aloft || inPose == StoryPose::Reach || inPose == StoryPose::Shield
        || inPose == StoryPose::Pulled || inPose == StoryPose::Adrift; };
    m_air = ( airborne( inTo ) ? u : 0.f ) + ( airborne( inFrom ) ? 1.f - u : 0.f );
    // Hanging in the air without the fall's tumble: the legs float (FloatPose).
    const auto aloft = []( StoryPose inPose ) { return inPose == StoryPose::Aloft || inPose == StoryPose::Reach || inPose == StoryPose::Shield || inPose == StoryPose::Adrift; };
    m_aloft = ( aloft( inTo ) ? u : 0.f ) + ( aloft( inFrom ) ? 1.f - u : 0.f );
    const float previousDown = m_down;
    const float previousEmergence = m_emergence;
    m_emergence = inTo == StoryPose::Down && inFrom == StoryPose::Hidden ? blend : 1.f;
    m_down = ( inTo == StoryPose::Down ? u : 0.f ) + ( inFrom == StoryPose::Down ? 1.f - u : 0.f );
    // The singer's plea: the free hand goes up toward the light over about a second and a half
    // (Reach), then comes across in front of the eyes in about half a second (Shield); whatever
    // follows takes it down again as it blends in.
    // (Reach first turns the singer round to the gates, kReachTurn seconds: the hand goes up after.)
    const auto up = []( StoryPose inPose, float inHeld ) { return inPose == StoryPose::Shield ? 1.f : inPose == StoryPose::Reach ? VenueTiming::Smooth( ( inHeld - kReachTurn ) / 1.6f ) : 0.f; };
    const auto shade = []( StoryPose inPose, float inHeld ) { return inPose == StoryPose::Shield ? VenueTiming::Smooth( inHeld / 0.6f ) : 0.f; };
    const bool pleading = inTo == StoryPose::Reach || inTo == StoryPose::Shield;
    const float release = inTo == StoryPose::Struck ? VenueTiming::Smooth( ( inToSeconds - 0.5f ) / 0.5f ) : u;
    m_reach = pleading ? up( inTo, inToSeconds ) : up( inFrom, inFromSeconds ) * ( 1.f - release );
    m_shield = pleading ? shade( inTo, inToSeconds ) : shade( inFrom, inFromSeconds ) * ( 1.f - release );
    m_reachSeconds = inToSeconds;
    m_storied = true;
    for( int index = 0; index < VenueData::MemberCount; ++index )
    {
        Member& member = m_members[index];
        if( !member.Present || !member.Group )
        {
            continue;
        }
        if( m_down > 0.5f )
        {
            // Update has solved this frame's playing pose. Ease from the body's
            // sprawl to those hand and pedal targets before the instruments appear.
            const float play = VenueTiming::Smooth( 2.f * ( 1.f - m_down ) );
            Performer::Pose pose = member.Pose;
            pose.Nod *= play;
            pose.Lean *= play;
            pose.Turn *= play;
            pose.Side *= play;
            pose.Mouth *= play;
            pose.HeadTurn = glm::mix( -18.f * ( 1.f - m_emergence ), pose.HeadTurn, play );
            pose.Crouch *= play;
            pose.Offset *= play;
            if( pose.Seated )
                pose.SeatHeight = glm::mix( 0.94f * member.Body.Height(), pose.SeatHeight, play );
            for( int side = 0; side < 2; ++side )
            {
                const float sign = side == 0 ? -1.f : 1.f;
                Performer::Arm& arm = pose.Arms[side];
                const glm::vec3 loose( side == 0 ? -0.58f : 0.31f, side == 0 ? 0.93f : 0.78f, 0.06f );
                arm.Target = glm::mix( loose, member.Body.Hand( side ), play );
                arm.Reach = true;
                arm.Grip *= play;
                Performer::Leg& leg = pose.Legs[side];
                leg.Spread = glm::mix( 7.f, leg.Spread, play );
                leg.Target = glm::mix( glm::vec3( sign * 0.2f, 0.f, 0.f ), leg.Target, play );
            }
            member.Body.Apply( pose );
        }
        // The dive pitches a member forward about their hips, each rocking a little in the air.
        float target = DivePitch( index );
        if( m_pulled )
        {
            // Head first along the line to what pulls: forward by as far as that is off straight up.
            const glm::vec3 to = m_pull - member.Spot.InternalVector;
            const float rise = glm::dot( to, to ) > 1e-6f ? std::asin( std::clamp( glm::normalize( to ).y, -1.f, 1.f ) ) / kDeg : 90.f;
            target = 90.f - rise + PullTilt( index );
        }
        const float pitch = m_dive * ( target + ( target > 0.f ? 6.f * std::sin( m_fallSeconds * 0.5f + member.Phase ) : 0.f ) );
        const auto place = [u, index, inFrom, inFromSeconds, inTo, inToSeconds, this]( Transform& ioTransform, bool inBackline, float inPitch ) {
            Vector3 fromPosition, fromRotation, toPosition, toRotation;
            float fromScale = 1.f, toScale = 1.f;
            StoryPlacement( index, inFrom, inFromSeconds, fromPosition, fromRotation, fromScale, inBackline );
            StoryPlacement( index, inTo, inToSeconds, toPosition, toRotation, toScale, inBackline );
            const Vector3 position = fromPosition + ( toPosition - fromPosition ) * u;
            const Vector3 rotation = fromRotation + ( toRotation - fromRotation ) * u;
            const float scale = fromScale + ( toScale - fromScale ) * u;
            ioTransform.SetScale( Vector3( scale, scale, scale ) );
            const Member& carried = m_members[index];
            if( inPitch == 0.f && !carried.Carried )
            {
                ioTransform.SetPosition( position );
                ioTransform.SetRotation( rotation );
                return;
            }
            const glm::quat upright = Quaternion::FromEulerDegrees( rotation ).InternalQuat;
            const glm::quat dived = upright * Axis( inPitch, kX );
            const glm::vec3 hips( 0.f, 1.f, 0.f );
            glm::vec3 at = position.InternalVector + upright * hips - dived * hips;
            glm::quat turn = dived;
            if( carried.Carried )
            {
                // On whatever carries their spot: the pose turned with it about the spot.
                const glm::vec3 spot = carried.Spot.InternalVector;
                at = spot + carried.CarryTurn * ( at - spot ) + ( inBackline ? glm::vec3( 0.f ) : carried.Jolt );
                turn = carried.CarryTurn * turn;
            }
            ioTransform.SetPosition( Vector3( at ) );
            ioTransform.SetRotation( Quaternion( turn ) );
        };
        place( member.Group->GetComponent<Transform>(), false, pitch );
        if( member.Backline )
        {
            // Keep the kit and keys under the hands as their players turn over.
            place( member.Backline->GetComponent<Transform>(), true, ( index == VenueData::Keys || index == VenueData::Drums ) ? pitch : 0.f );
        }
        if( m_birdForm > 0.f )
        {
            PlaceBird( index );
        }
        // In a fall the amps and wedges come loose: each drifts out from the band and about,
        // turning over and over its own way. The mic stands are gone.
        for( const Member::LoosePiece& piece : member.Loose )
        {
            if( !piece.Entity )
            {
                continue;
            }
            const float t = m_fallSeconds;
            const float seed = piece.Seed;
            glm::vec3 outward( piece.Rest.x, 0.f, piece.Rest.z );
            outward = glm::dot( outward, outward ) > 1e-6f ? glm::normalize( outward ) : -kZ;
            const glm::vec3 drift = outward * 0.9f + glm::vec3( 0.5f * std::sin( t * 0.37f + seed * 5.f ), 0.6f + 0.8f * std::sin( t * 0.29f + seed * 9.f ), 0.4f * std::cos( t * 0.23f + seed * 3.f ) );
            const glm::vec3 axis = glm::normalize( glm::vec3( std::sin( seed * 7.f ), std::cos( seed * 11.f ), std::sin( seed * 13.f + 1.f ) ) + glm::vec3( 0.f, 0.f, 0.01f ) );
            const float rate = 28.f + 30.f * ( 0.5f + 0.5f * std::sin( seed * 17.f ) );
            const glm::quat spin = glm::angleAxis( rate * kDeg * t, axis );
            Transform& loose = piece.Entity->GetComponent<Transform>();
            // (Further out round the bird, which spreads its wings where they would tumble.)
            const glm::vec3 clear = outward * ( 2.2f * m_birdForm ) + glm::vec3( 0.f, 1.2f * m_birdForm, 0.f );
            glm::vec3 at = piece.Rest.InternalVector + drift * plunge + clear;
            glm::quat turned = piece.Turn * glm::slerp( glm::quat( 1.f, 0.f, 0.f, 0.f ), spin, plunge );
            // Stripped: the first things to go, torn off the floor toward what pulls.
            float size = 1.f;
            if( m_stripped >= 0.f && member.Backline )
            {
                at = piece.Rest.InternalVector;
                turned = piece.Turn;
                Torn( member.Backline->GetComponent<Transform>(), m_stripped, 0.82f + 0.7f * seed, seed, at, turned, size );
            }
            loose.SetPosition( Vector3( at ) );
            loose.SetRotation( Quaternion( turned ) );
            loose.SetScale( piece.Scale * size );
        }
        if( member.MicStand )
        {
            float stand = std::max( 0.001f, 1.f - m_air );
            Transform& micStand = member.MicStand->GetComponent<Transform>();
            glm::vec3 at = member.MicStandAt.InternalVector;
            glm::quat turned = Axis( index == VenueData::Drums ? -65.f : 0.f, kY );
            if( m_stripped >= 0.f && member.Backline )
            {
                // Torn off the floor with the rest, before the air would have had it vanish.
                Torn( member.Backline->GetComponent<Transform>(), m_stripped, 0.85f + 0.3f * member.Phase / 6.3f, member.Phase, at, turned, stand );
            }
            micStand.SetPosition( Vector3( at ) );
            micStand.SetRotation( Quaternion( turned ) );
            micStand.SetScale( Vector3( stand, stand, stand ) );
        }
        if( member.Rug )
        {
            const float rug = std::max( 0.001f, 1.f - m_air );
            member.Rug->GetComponent<Transform>().SetScale( Vector3( 1.1f * rug, 0.005f, 1.f * rug ) );
        }
    }

    // The ghost: every material of the band and what they play, see-through, pale and glowing at
    // its edges (StandardMaterial::Rim), only its outermost surface drawn (Shell). Each material's own look is kept the first time, to go
    // back to. The instruments' models load after the band is built, so while there is a ghost
    // the band is looked over again for materials that have turned up since.
    inGhost = std::clamp( inGhost, 0.f, 1.f );
    bool found = false;
    if( inGhost > 0.f )
    {
        for( size_t index = 0; index < m_members.size(); ++index )
        {
            const Member& member = m_members[index];
            if( !member.Present || !member.Group )
            {
                continue;
            }
            found = GatherGhosted( member.Group->GetComponent<Transform>(), index == VenueData::Vocals, member.Body.Root() ) || found;
            if( member.Backline )
            {
                found = GatherGhosted( member.Backline->GetComponent<Transform>() ) || found;
            }
        }
    }
    // Through the plea the singer's hand is up against the light from heaven and seen from their
    // own eyes: backlit, they are a dark, nearly solid shape with the light breaking round the
    // fingers, not a pale glow lost in it.
    const float backlit = std::clamp( std::max( m_reach, m_shield ), 0.f, 1.f );
    if( !found && previousDown == m_down && previousEmergence == m_emergence
        && std::fabs( inGhost - m_ghost ) < 1e-3f && std::fabs( backlit - m_backlit ) < 1e-3f )
    {
        return;
    }
    m_ghost = inGhost;
    m_backlit = backlit;
    const Vector3 glow( 0.45f, 0.7f, 1.f );
    for( const GhostedMaterial& entry : m_ghosted )
    {
        const SharedPtr<Moonlight::Material> material = entry.Material.lock();
        StandardMaterial* standard = material ? dynamic_cast<StandardMaterial*>( material.get() ) : nullptr;
        if( !standard )
        {
            continue;
        }
        material->SetRenderMode( inGhost > 0.f || entry.Transparent ? Moonlight::RenderingMode::Transparent : Moonlight::RenderingMode::Opaque );
        // A faint glow all over; the rim carries the rest (more than this blooms the band into a blob in a dark scene).
        float opacity = entry.Opacity * ( 1.f - 0.3f * inGhost );
        Vector3 emissive = entry.Emissive + ( glow * 0.7f - entry.Emissive ) * inGhost;
        float rim = entry.Rim + ( 1.f - entry.Rim ) * inGhost;
        if( entry.Singer && backlit > 0.f )
        {
            opacity += ( entry.Opacity * 0.97f - opacity ) * backlit;
            emissive = emissive * ( 1.f - 0.92f * backlit );
            rim *= 1.f - 0.6f * backlit;
        }
        if( inGhost > 0.f && m_down > 0.f )
        {
            // The instruments materialise only as their players take hold of them.
            if( entry.Body )
            {
                opacity *= m_emergence * ( 1.f - 0.17f * m_down );
                emissive += glow * ( 0.70f * m_down );
            }
            else
                opacity *= VenueTiming::Smooth( 1.f - 2.f * m_down );
        }
        standard->SetOpacity( opacity );
        standard->SetEmissiveColor( emissive );
        standard->SetRim( rim );
        // Only the ghost's outside shows (StandardMaterial::Shell): not the far side of a body
        // through its near side, the arm behind the chest, a guitar's back through its front.
        // (What was see-through before it was a ghost stays as it was drawn.)
        standard->SetShell( inGhost > 0.f && !entry.Transparent ? true : entry.Shell );
    }
}


bool Band::GatherGhosted( Transform& inRoot, bool inSinger, Transform* inBody )
{
    bool found = false;
    // Only the performer fades in with the body. The instrument and backline follow.
    const bool body = &inRoot == inBody;
    const auto gather = [this, &found, inSinger, body]( const SharedPtr<Moonlight::Material>& material ) {
        StandardMaterial* standard = material ? dynamic_cast<StandardMaterial*>( material.get() ) : nullptr;
        const bool known = std::any_of( m_ghosted.begin(), m_ghosted.end(), [&material]( const GhostedMaterial& entry ) { return entry.Material.lock() == material; } );
        if( standard && !known )
        {
            m_ghosted.push_back( { material, standard->EmissiveColor, standard->Opacity, material->RenderMode == Moonlight::RenderingMode::Transparent, standard->Rim, standard->Shell, inSinger, body } );
            found = true;
        }
    };
    std::vector<Transform*> open = { &inRoot };
    while( !open.empty() )
    {
        Transform* at = open.back();
        open.pop_back();
        const EntityHandle& owner = at->Parent;
        if( owner && owner->HasComponent<Mesh>() )
        {
            gather( owner->GetComponent<Mesh>().MeshMaterial );
        }
        // A compact model (the players themselves) keeps its meshes to itself, not on entities.
        if( owner && owner->HasComponent<Model>() )
        {
            for( Model::RenderPart& part : owner->GetComponent<Model>().GetRenderParts() )
            {
                if( part.Renderer )
                {
                    gather( part.Renderer->MeshMaterial );
                }
            }
        }
        for( Transform* child : at->GetChildren() )
        {
            if( child == inBody )
                found = GatherGhosted( *child, inSinger, inBody ) || found;
            else
                open.push_back( child );
        }
    }
    return found;
}


void Band::Build( VenueKit& inKit, Transform* inStage, const VenuePlan& inPlan, const VenueData& inVenue, const std::vector<NoteData>& inNotes, const std::vector<BeatData>& inBeats, float inBpm )
{
    Clear();
    m_stage = inStage;
    m_beats = inBeats;
    m_bpm = inBpm;
    m_sections = inVenue.m_sections;
    m_vocalNotes = inVenue.m_vocalNotes;
    // Spoken lines (lyrics with no notes to sing them on): the singer mouths the syllables.
    if( m_vocalNotes.empty() )
    {
        m_vocalNotes = NotesFromLyrics( inVenue.m_lyrics );
    }
    m_vocalPhrases = inVenue.m_vocalPhrases;
    m_singalong = inVenue.m_singalong;
    DerivePercussion( inVenue );
    for( const NoteData& note : inNotes )
    {
        m_drumTimes.push_back( note.m_triggerTime );
    }
    std::sort( m_drumTimes.begin(), m_drumTimes.end() );

    for( int index = 0; index < VenueData::MemberCount; ++index )
    {
        Member& member = m_members[index];
        member.States = inVenue.m_bandStates[index];
        member.Phase = VenueTiming::Noise( 17u, static_cast<uint32_t>( index ) ) * 6.f;
        member.Spot = inPlan.SpotOf( index ).Feet;
        member.Yaw = inPlan.SpotOf( index ).Yaw;
        member.SeatHeight = inPlan.SpotOf( index ).SeatHeight;
        member.PowerStance = inPlan.SpotOf( index ).PowerStance;
        member.Gear = inPlan.SpotOf( index ).Gear;
        member.Station = inPlan.SpotOf( index ).Station;
        member.Wheel = inPlan.SpotOf( index ).Wheel.InternalVector;
        member.WheelAxis = inPlan.SpotOf( index ).WheelAxis.InternalVector;
        member.WheelRadius = inPlan.SpotOf( index ).WheelRadius;
    }
    m_members[VenueData::Guitar].Strums = inVenue.m_guitarStrums;
    m_members[VenueData::Bass].Strums = inVenue.m_bassStrums;
    m_members[VenueData::Keys].Strums = inVenue.m_keysStrums;
    m_members[VenueData::Guitar].Frets = inVenue.m_guitarFrets;
    m_members[VenueData::Bass].Frets = inVenue.m_bassFrets;
    m_members[VenueData::Guitar].Maps = inVenue.m_guitarMaps;
    m_members[VenueData::Bass].Maps = inVenue.m_bassMaps;
    m_members[VenueData::Keys].KeyHands = { inVenue.m_keysLeftHand, inVenue.m_keysRightHand };
    for( const TimedCueData& event : inVenue.m_songEvents )
    {
        if( event.m_name == "music_end" || event.m_name == "end" )
        {
            m_endTime = std::min( m_endTime, event.m_time );
        }
    }
    const bool keys = !inVenue.m_keysStrums.empty() || !inVenue.m_bandStates[VenueData::Keys].empty();

    // Strokes: the chart's drum animation notes, else worked out from its gems.
    for( const VenueData::DrumHitData& hit : inVenue.m_drumHits )
    {
        m_strokes[static_cast<int>( hit.m_limb )].push_back( Stroke{ hit.m_time, hit.m_piece, hit.m_soft } );
    }
    if( inVenue.m_drumHits.empty() )
    {
        DeriveStrokes( inNotes );
    }
    else
    {
        // Animation notes carry no pedals: the chart's kick and hi-hat pedal gems drive the feet.
        for( const NoteData& note : inNotes )
        {
            if( note.m_editorLane == PadId::HiHatPedal ) m_strokes[static_cast<int>( Limb::LeftFoot )].push_back( Stroke{ note.m_triggerTime, Piece::HiHatPedal, false } );
        }
        if( m_strokes[static_cast<int>( Limb::RightFoot )].empty() )
        {
            for( const NoteData& note : inNotes )
            {
                if( note.m_editorLane == PadId::Bass ) m_strokes[static_cast<int>( Limb::RightFoot )].push_back( Stroke{ note.m_triggerTime, Piece::Kick, false } );
            }
        }
    }
    // Open hi-hats: a hand's hi-hat stroke inside one of the chart's pedal-up spans (animation
    // note 25), or on an open hi-hat gem.
    std::vector<float> openGems;
    for( const NoteData& note : inNotes )
    {
        if( note.m_editorLane == PadId::OpenHiHat ) openGems.push_back( note.m_triggerTime );
    }
    std::sort( openGems.begin(), openGems.end() );
    const auto hatOpenAt = [&inVenue, &openGems]( float inTime ) {
        auto span = std::upper_bound( inVenue.m_hiHatOpen.begin(), inVenue.m_hiHatOpen.end(), inTime, []( float t, const VenueData::SpanData& s ) { return t < s.m_start; } );
        if( span != inVenue.m_hiHatOpen.begin() && inTime < ( span - 1 )->m_end )
        {
            return true;
        }
        const auto gem = std::lower_bound( openGems.begin(), openGems.end(), inTime - 0.015f );
        return gem != openGems.end() && *gem <= inTime + 0.015f;
    };
    int openHats = 0;
    for( int hand = 0; hand < 2; ++hand )
    {
        for( Stroke& stroke : m_strokes[hand] )
        {
            stroke.Open = stroke.Target == Piece::HiHat && hatOpenAt( stroke.Time );
            openHats += stroke.Open ? 1 : 0;
        }
    }
    int crashes[2] = { 0, 0 };
    for( auto& strokes : m_strokes )
    {
        std::stable_sort( strokes.begin(), strokes.end(), []( const Stroke& a, const Stroke& b ) { return a.Time < b.Time; } );
        for( const Stroke& stroke : strokes )
        {
            if( stroke.Target == Piece::Crash1 ) ++crashes[0];
            else if( stroke.Target == Piece::Crash2 ) ++crashes[1];
        }
    }
    if( CommandLine::Has( "--band-debug" ) )
    {
        BRUH_FMT( "Drummer strokes: %s, left hand %d, right hand %d, crashes left %d right %d, open hi-hats %d", inVenue.m_drumHits.empty() ? "from the gems" : "animation notes",
            static_cast<int>( m_strokes[0].size() ), static_cast<int>( m_strokes[1].size() ), crashes[0], crashes[1], openHats );
    }
    DeriveFallbacks( inNotes );
    // When each piece of the kit is played for the last time (KitGone): the pedal is the hi-hat's.
    m_kitLast.fill( -1e9f );
    for( const auto& strokes : m_strokes )
    {
        for( const Stroke& stroke : strokes )
        {
            float& last = m_kitLast[static_cast<int>( stroke.Target == Piece::HiHatPedal ? Piece::HiHat : stroke.Target )];
            last = std::max( last, stroke.Time );
        }
    }
    m_kitLast[static_cast<int>( Piece::HiHatPedal )] = m_kitLast[static_cast<int>( Piece::HiHat )];

    // The characters the cast picks from: those no picked member on stage is (all of them when
    // nobody is picked, so a song's cast is what it always was).
    const auto onStage = [&]( int inIndex ) { return ( inIndex != VenueData::Keys || keys ) && inPlan.HasMember( inIndex ); };
    std::vector<uint32_t> castable;
    for( int model = 0; model < People::kCount; ++model )
    {
        bool picked = false;
        for( int index = 0; index < VenueData::MemberCount; ++index )
        {
            picked = picked || ( onStage( index ) && Picks[index].Model == model );
        }
        if( !picked ) castable.push_back( static_cast<uint32_t>( model ) );
    }
    if( castable.empty() )
    {
        for( int model = 0; model < People::kCount; ++model ) castable.push_back( static_cast<uint32_t>( model ) );
    }

    for( int index = 0; index < VenueData::MemberCount; ++index )
    {
        if( ( index == VenueData::Keys && !keys ) || !inPlan.HasMember( index ) )
        {
            continue;
        }
        Member& member = m_members[index];
        member.Present = true;
        member.Group = inKit.Group( VenueData::MemberName( index ), inStage, member.Spot );
        if( !member.Group )
        {
            member.Present = false;
            continue;
        }
        Transform& group = member.Group->GetComponent<Transform>();
        // Everything a member has (their kit, instrument, mic stand) is built in their own frame,
        // their front +z: it turns with them.
        group.SetRotation( Vector3( 0.f, member.Yaw, 0.f ) );
        member.Backline = inKit.Group( "Backline", inStage, member.Spot );
        if( member.Backline )
        {
            member.Backline->GetComponent<Transform>().SetRotation( Vector3( 0.f, member.Yaw, 0.f ) );
        }
        // Each a character of their own in an atlas of their own, a different cast every song
        // (the same every time it's played): a step through each list that visits all of it
        // before repeating.
        Performer::Look look;
        const uint32_t song = CastSeed >= 0 ? static_cast<uint32_t>( CastSeed ) : static_cast<uint32_t>( m_drumTimes.size() ) + static_cast<uint32_t>( m_bpm );
        const auto pick = [song, index]( uint32_t inCount, uint32_t inSalt ) {
            uint32_t step = 1 + ( song + inSalt ) % inCount;
            while( std::gcd( step, inCount ) != 1 ) ++step;
            return ( song + inSalt + static_cast<uint32_t>( index ) * step ) % inCount;
        };
        // A picked member is who the player made them.
        const Pick& chosen = Picks[index];
        const bool picked = BandRoster::BodyWears( chosen.Model, chosen.Skin );
        member.Model = picked ? chosen.Model : static_cast<int>( castable[pick( static_cast<uint32_t>( castable.size() ), 7u )] );
        look.ModelPath = BandRoster::BodyModel( member.Model );
        look.TexturePath = picked ? BandRoster::SkinTexture( chosen.Skin ) : VenueKit::Skin( pick( VenueKit::SkinCount(), 0u ) );
        if( picked )
        {
            look.Colors = chosen.Colors;
            look.Attachments = chosen.Attachments;
        }
        if( CommandLine::Has( "--band-debug" ) )
        {
            BRUH_FMT( "Band: %s is %s in %s%s", VenueData::MemberName( index ), look.ModelPath.c_str(), look.TexturePath.c_str(), picked ? " (the player's pick)" : "" );
        }
        member.Body.Build( inKit, &group, Vector3( 0.f, 0.f, 0.f ), 0.f, look );
        switch( index )
        {
        case VenueData::Drums: BuildDrums( inKit, member ); break;
        case VenueData::Guitar: BuildStringed( inKit, member, false ); break;
        case VenueData::Bass: BuildStringed( inKit, member, true ); break;
        case VenueData::Vocals: BuildVocals( inKit, member ); break;
        case VenueData::Keys: BuildKeys( inKit, member ); break;
        default: break;
        }
    }
    // Backing vocals from the harmony parts, once it's known who's on stage.
    DeriveHarmonies( inVenue );
}


std::vector<VenueData::SpanData> Band::NotesFromLyrics( const std::vector<TimedCueData>& inLyrics )
{
    constexpr float kLongest = 0.32f;    // a syllable with nothing after it
    constexpr float kShortest = 0.07f;
    constexpr float kGap = 0.03f;        // the mouth shuts this long before the next
    std::vector<VenueData::SpanData> notes;
    for( size_t index = 0; index < inLyrics.size(); ++index )
    {
        const TimedCueData& syllable = inLyrics[index];
        // ("+" carries the syllable before it on: nothing new is said.)
        if( syllable.m_name.empty() || syllable.m_name == "+" || syllable.m_name == "+#" )
        {
            continue;
        }
        float end = syllable.m_time + kLongest;
        if( index + 1 < inLyrics.size() )
        {
            end = std::min( end, inLyrics[index + 1].m_time - kGap );
        }
        notes.push_back( { syllable.m_time, std::max( end, syllable.m_time + kShortest ), VenueData::Vocals } );
    }
    return notes;
}


namespace
{
    // Every StandardMaterial under a transform (a compact model keeps its meshes to itself).
    template<typename TVisit>
    void EachStandardMaterial( Transform& inRoot, const TVisit& inVisit )
    {
        std::vector<Transform*> open = { &inRoot };
        while( !open.empty() )
        {
            Transform* at = open.back();
            open.pop_back();
            const EntityHandle& owner = at->Parent;
            if( owner && owner->HasComponent<Mesh>() )
            {
                if( StandardMaterial* standard = dynamic_cast<StandardMaterial*>( owner->GetComponent<Mesh>().MeshMaterial.get() ) )
                {
                    inVisit( *standard );
                }
            }
            if( owner && owner->HasComponent<Model>() )
            {
                for( Model::RenderPart& part : owner->GetComponent<Model>().GetRenderParts() )
                {
                    StandardMaterial* standard = part.Renderer ? dynamic_cast<StandardMaterial*>( part.Renderer->MeshMaterial.get() ) : nullptr;
                    if( standard )
                    {
                        inVisit( *standard );
                    }
                }
            }
            for( Transform* child : at->GetChildren() )
            {
                open.push_back( child );
            }
        }
    }
}


void Band::SetStretch( float inAmount, float inGathered, float inSplit, float inSwirl )
{
    // How much faster the end nearer the pull lengthens, per metre, and how much a body thins
    // as it lengthens (0.5 would keep its volume: a little more, so it goes to a thread).
    constexpr float kGradient = 0.5f;
    constexpr float kThin = 0.62f;
    inAmount = std::max( inAmount, 0.f );
    if( inAmount <= 0.f && m_stretch <= 0.f )
    {
        return;
    }
    // The colour strands' turns round a thread, per metre of it, and how far ahead of a chest
    // the gather point is as far off as the stretch has drawn (about the hands held out ahead,
    // in a dive).
    constexpr float kTwist = 0.11f;
    constexpr float kGatherAhead = 0.15f;
    m_stretch = inAmount;
    // Where they are gathered: ahead of the middle of the band on the way to the pull, as far
    // as the stretch has drawn a point kGatherAhead in front of a chest.
    glm::vec3 middle( 0.f );
    int present = 0;
    for( Member& member : m_members )
    {
        if( member.Present && member.Group )
        {
            middle += member.Group->GetComponent<Transform>().TransformPoint( Vector3( member.Body.Chest() ) ).InternalVector;
            ++present;
        }
    }
    Vector3 gather( 0.f, 0.f, 0.f );
    float gathered = 0.f;
    glm::vec3 axis( 0.f );
    if( present > 0 && inGathered > 0.f )
    {
        middle /= static_cast<float>( present );
        const glm::vec3 way = m_pullWorld.InternalVector - middle;
        const float length = glm::length( way );
        if( length > 1e-3f )
        {
            const float ahead = kGatherAhead + inAmount * ( std::exp( kGradient * kGatherAhead ) - 1.f ) / kGradient;
            axis = way / length;
            gather = Vector3( middle + axis * std::min( ahead, length ) );
            gathered = std::min( inGathered, 1.f );
        }
    }
    // Once the heads meet, draw the trailing ends onto the same axis as the
    // last quarter turn unwinds. Story placement resets the groups each frame.
    const float close = m_pulled ? 0.92f * VenueTiming::Smooth( ( gathered - 0.9f ) * 10.f )
        * VenueTiming::Smooth( 1.f - 4.f * inSwirl ) : 0.f;
    for( Member& member : m_members )
    {
        if( !member.Present || !member.Group )
        {
            continue;
        }
        // About their own chest, where they are now (the story pose has placed them).
        Transform& group = member.Group->GetComponent<Transform>();
        Vector3 centre = group.TransformPoint( Vector3( member.Body.Chest() ) );
        if( close > 0.f )
        {
            const glm::vec3 offset = middle - centre.InternalVector;
            const Vector3 shift( ( offset - axis * glm::dot( axis, offset ) ) * close );
            group.SetWorldPosition( group.GetWorldPosition() + shift );
            centre = centre + shift;
        }
        // Their shoulders land on the gather point, where a body is still at its widest, so the
        // threads are thick where they meet; the head and whatever arm is held out ahead go on
        // from the point as one thread, all of the band's together. And the whole of them runs
        // to it, from the feet: a straight thread from where their legs trail to the point.
        constexpr float reach = 0.28f;
        constexpr float from = -1.f;
        // What goes on from the point is drawn out much further: one line, on toward the pull.
        constexpr float kRun = 12.f;
        EachStandardMaterial( group, [&]( StandardMaterial& ioMaterial ) {
            ioMaterial.SetStretchGradient( kGradient );
            ioMaterial.SetStretchThin( kThin );
            ioMaterial.SetStretchSplit( inSplit, kTwist );
            ioMaterial.SetStretchGather( gathered, gather, reach, from, inSwirl, kRun );
            ioMaterial.SetStretch( inAmount, centre, m_pullWorld );
        } );
    }
}


bool Band::BodiesReady()
{
    for( Member& member : m_members )
    {
        if( member.Present && !member.Body.IsReady() )
        {
            return false;
        }
    }
    return true;
}


std::vector<int> Band::SpareModels() const
{
    std::vector<int> spare;
    for( int model = 0; model < People::kCount; ++model )
    {
        const bool taken = std::any_of( m_members.begin(), m_members.end(), [model]( const Member& inMember ) { return inMember.Present && inMember.Model == model; } );
        if( !taken ) spare.push_back( model );
    }
    return spare;
}


void Band::DeriveStrokes( const std::vector<NoteData>& inNotes )
{
    // Hands from the chart's gems: of two struck together the one further left takes the left
    // hand (HandOrder); alone, cymbals and the right-hand toms take the right hand, the snare and
    // the left crash the left (both alternate in fast runs); the kick is the right foot and the hi-hat pedal the left.
    std::vector<const NoteData*> notes;
    for( const NoteData& note : inNotes ) notes.push_back( &note );
    std::stable_sort( notes.begin(), notes.end(), []( const NoteData* a, const NoteData* b ) { return a->m_triggerTime < b->m_triggerTime; } );
    std::vector<Piece> pieces;
    pieces.reserve( notes.size() );
    for( const NoteData* note : notes ) pieces.push_back( PieceFor( note->m_editorLane ) );
    ChooseCrashes( notes, pieces );

    float lastHand[2] = { -10.f, -10.f };
    Piece lastPiece[2] = { Piece::Snare, Piece::HiHat };
    for( size_t i = 0; i < notes.size(); )
    {
        const float time = notes[i]->m_triggerTime;
        std::vector<std::pair<Piece, bool>> hands;
        size_t j = i;
        for( ; j < notes.size() && notes[j]->m_triggerTime - time < 0.015f; ++j )
        {
            const Piece piece = pieces[j];
            const bool soft = notes[j]->m_velocity <= 40;
            if( piece == Piece::Kick ) m_strokes[static_cast<int>( Limb::RightFoot )].push_back( Stroke{ time, piece, soft } );
            else if( piece == Piece::HiHatPedal ) m_strokes[static_cast<int>( Limb::LeftFoot )].push_back( Stroke{ time, piece, soft } );
            else hands.push_back( { piece, soft } );
        }
        i = j;
        if( hands.empty() )
        {
            continue;
        }
        std::stable_sort( hands.begin(), hands.end(), []( const auto& a, const auto& b ) { return HandOrder( a.first ) < HandOrder( b.first ); } );
        int hand = 0;
        if( hands.size() >= 2 )
        {
            m_strokes[0].push_back( Stroke{ time, hands.front().first, hands.front().second } );
            m_strokes[1].push_back( Stroke{ time, hands.back().first, hands.back().second } );
            lastHand[0] = lastHand[1] = time;
            lastPiece[0] = hands.front().first;
            lastPiece[1] = hands.back().first;
            continue;
        }
        const Piece piece = hands.front().first;
        const bool fast0 = time - lastHand[0] < 0.14f;
        const bool fast1 = time - lastHand[1] < 0.14f;
        if( ( IsCymbal( piece ) && piece != Piece::Crash1 ) || piece == Piece::FloorTom || piece == Piece::Tom2 )
        {
            hand = fast1 && !fast0 ? 0 : 1;
        }
        else
        {
            hand = fast0 && !fast1 ? 1 : 0;
        }
        // A fill across the toms alternates.
        if( piece != Piece::Snare && !IsCymbal( piece ) && lastPiece[hand] != piece && time - lastHand[hand] < 0.2f && time - lastHand[1 - hand] > 0.05f )
        {
            hand = 1 - hand;
        }
        m_strokes[hand].push_back( Stroke{ time, piece, hands.front().second } );
        lastHand[hand] = time;
        lastPiece[hand] = piece;
    }
}


void Band::ChooseCrashes( const std::vector<const NoteData*>& inNotes, std::vector<Piece>& ioPieces ) const
{
    // A chart with one crash lane (a Rock Band green cymbal says "a crash", not which) has every
    // crash as Crash1. Pick a side for each from what's played around it, as a drummer would: the
    // crash beside the cymbal keeping time (the left one over the hi-hat, the right one by the
    // ride), the right one off the end of a fill down the toms; a run of crashes stays on one
    // cymbal, and with nothing else to go by the runs take turns. A chart that uses both lanes
    // has made its own choice.
    bool left = false;
    bool right = false;
    for( size_t i = 0; i < inNotes.size(); ++i )
    {
        left = left || inNotes[i]->m_editorLane == PadId::Crash1;
        right = right || inNotes[i]->m_editorLane == PadId::Crash2;
    }
    if( left == right )
    {
        return;
    }
    constexpr float kAround = 2.5f;    // the groove a crash belongs to
    constexpr float kRun = 0.7f;       // crashes this close are one run
    constexpr float kFill = 0.4f;      // a tom this soon before leads into the crash
    float lastCrash = -100.f;
    Piece lastSide = Piece::Crash2;
    size_t from = 0;
    for( size_t i = 0; i < inNotes.size(); ++i )
    {
        if( inNotes[i]->m_editorLane != PadId::Crash1 && inNotes[i]->m_editorLane != PadId::Crash2 )
        {
            continue;
        }
        const float time = inNotes[i]->m_triggerTime;
        Piece side = lastSide;
        if( time - lastCrash > kRun )
        {
            while( from < i && inNotes[from]->m_triggerTime < time - kAround ) ++from;
            int hats = 0;
            int rides = 0;
            Piece lead = Piece::Kick;
            for( size_t k = from; k < inNotes.size() && inNotes[k]->m_triggerTime < time + kAround; ++k )
            {
                const float at = inNotes[k]->m_triggerTime;
                if( ioPieces[k] == Piece::HiHat ) ++hats;
                else if( ioPieces[k] == Piece::Ride ) ++rides;
                if( at < time - 0.015f && at > time - kFill && ( ioPieces[k] == Piece::Tom1 || ioPieces[k] == Piece::Tom2 || ioPieces[k] == Piece::FloorTom ) )
                {
                    lead = ioPieces[k];
                }
            }
            if( lead == Piece::Tom2 || lead == Piece::FloorTom ) side = Piece::Crash2;
            else if( lead == Piece::Tom1 ) side = Piece::Crash1;
            else if( rides > hats ) side = Piece::Crash2;
            else if( hats > rides ) side = Piece::Crash1;
            else side = lastSide == Piece::Crash1 ? Piece::Crash2 : Piece::Crash1;
        }
        ioPieces[i] = side;
        lastSide = side;
        lastCrash = time;
    }
}


void Band::DeriveFallbacks( const std::vector<NoteData>& inNotes )
{
    // States from sections where the chart's PART tracks have none: intense choruses and solos,
    // gentle intros; the guitarist takes the solos.
    const auto stateFor = []( int inMember, const std::string& inSection ) {
        using VenueTiming::Contains;
        if( Contains( inSection, "solo" ) ) return std::string( inMember == VenueData::Guitar ? "play_solo" : "play" );
        if( Contains( inSection, "chorus" ) || Contains( inSection, "big" ) || Contains( inSection, "loud" ) ) return std::string( "intense" );
        if( Contains( inSection, "intro" ) || Contains( inSection, "quiet" ) || Contains( inSection, "spacey" ) ) return std::string( "mellow" );
        return std::string( "play" );
    };
    const float first = m_drumTimes.empty() ? 0.f : m_drumTimes.front();
    const float last = m_drumTimes.empty() ? 0.f : m_drumTimes.back();
    for( int index = 0; index < VenueData::MemberCount; ++index )
    {
        Member& member = m_members[index];
        if( !member.States.empty() )
        {
            continue;
        }
        member.States.push_back( { 0.f, "idle" } );
        if( m_sections.empty() )
        {
            member.States.push_back( { std::max( 0.f, first - 1.f ), "play" } );
        }
        for( const TimedCueData& section : m_sections )
        {
            member.States.push_back( { section.m_time, stateFor( index, section.m_name ) } );
        }
        member.States.push_back( { last + 1.5f, "idle" } );
    }

    // Strums on the half beat wherever the drums play, for charts without guitar or bass parts.
    for( int index : { VenueData::Guitar, VenueData::Bass } )
    {
        Member& member = m_members[index];
        if( !member.Strums.empty() || m_drumTimes.empty() )
        {
            continue;
        }
        const float beat = 60.f / std::max( 30.f, m_bpm );
        std::vector<float> beats;
        if( m_beats.size() >= 2 )
        {
            for( size_t i = 0; i + 1 < m_beats.size(); ++i )
            {
                beats.push_back( m_beats[i].m_time );
                beats.push_back( ( m_beats[i].m_time + m_beats[i + 1].m_time ) * 0.5f );
            }
        }
        else
        {
            for( float time = 0.f; time < last + 2.f; time += beat * 0.5f ) beats.push_back( time );
        }
        size_t cursor = 0;
        for( size_t i = 0; i < beats.size(); ++i )
        {
            const float time = beats[i];
            while( cursor < m_drumTimes.size() && m_drumTimes[cursor] < time - beat * 2.f ) ++cursor;
            const bool drumsPlaying = cursor < m_drumTimes.size() && m_drumTimes[cursor] < time + beat * 2.f;
            // The bass plays the beats, the guitar every half beat.
            const bool onBeat = index == VenueData::Guitar || i % 2 == 0;
            if( drumsPlaying && onBeat ) member.Strums.push_back( time );
        }
    }

    // The singer sings through the verses and choruses of charts without vocals: three beats on,
    // one off.
    if( m_vocalNotes.empty() && !m_drumTimes.empty() )
    {
        const auto sings = [this, first, last]( float inTime ) {
            if( inTime < first + 4.f || inTime > last - 2.f ) return false;
            const TimedCueData* section = VenueTiming::CueAt( m_sections, inTime );
            if( !section ) return m_sections.empty();
            return !VenueTiming::Contains( section->m_name, "solo" ) && !VenueTiming::Contains( section->m_name, "intro" ) && !VenueTiming::Contains( section->m_name, "outro" );
        };
        const float beat = 60.f / std::max( 30.f, m_bpm );
        for( size_t i = 0; i < m_beats.size(); ++i )
        {
            const float time = m_beats[i].m_time;
            if( i % 4 != 3 && sings( time ) && ( i / 16 ) % 2 == 0 )
            {
                m_vocalNotes.push_back( { time, time + beat * 0.8f, VenueData::Vocals } );
            }
        }
    }
}


namespace
{
    // What stands on the floor is parented to the member's backline (their own group if it failed).
    template<typename TMember>
    Transform& FloorOf( TMember& ioMember )
    {
        return ( ioMember.Backline ? ioMember.Backline : ioMember.Group )->template GetComponent<Transform>();
    }
}


void Band::BuildMicStand( VenueKit& inKit, Member& ioMember, const Vector3& inPosition, float inHeight )
{
    if( ioMember.SeatHeight > 0.f || !ioMember.Gear ) return;
    ioMember.MicStand = inKit.Group( "MicStand", &FloorOf( ioMember ), inPosition );
    ioMember.MicStandAt = inPosition;
    if( !ioMember.MicStand ) return;
    Transform& stand = ioMember.MicStand->GetComponent<Transform>();
    // Runtime OBJ compensates for the importer Z flip; the mic faces the performer (-Z).
    // Keep the floor pivot and horizontal dimensions; only adapt its height for backing vocals.
    EntityHandle model = inKit.Prop( "Assets/Models/Instruments/Runtime/MicStand.obj",
        Vector3( 0.f, 0.f, 0.f ), 1.f, 0.f, &stand );
    if( model ) model->GetComponent<Transform>().SetScale( Vector3( 1.f, inHeight / kMicStandHeight, 1.f ) );
}


void Band::BuildDrums( VenueKit& inKit, Member& ioMember )
{
    Transform& group = ioMember.Group->GetComponent<Transform>();
    // The kit stands on the floor: the drummer leaves it there (SetStoryState). The sticks go with them.
    Transform& floor = FloorOf( ioMember );
    ioMember.Rug = inKit.Box( Vector3( 0.05f, 0.005f, 0.45f ), Vector3( 2.2f, 0.01f, 2.f ), Vector3( 0.25f, 0.04f, 0.04f ), &floor );
    ioMember.Hardware = inKit.Prop( "Assets/Models/Instruments/Runtime/DrumHardware.obj", Vector3( 0.f, 0.f, 0.f ), 1.f, 0.f, &floor );
    // Each exported piece has a local origin for hit squash / cymbal wobble. The hardware
    // stays stationary, and head centres remain on the same IK strike targets.
    const auto piece = [&]( Piece inPiece, const char* inName, const glm::vec3& inCentre, bool inCymbal ) {
        KitPiece& part = m_kit[static_cast<int>( inPiece )];
        const std::string path = std::string( "Assets/Models/Instruments/Runtime/" ) + inName + ".obj";
        part.Entity = inKit.Prop( path.c_str(), Vector3( inCentre ), 1.f, 0.f, &floor );
        part.Cymbal = inCymbal;
        part.Rest = Vector3( 0.f, 0.f, 0.f );
        part.Scale = Vector3( 1.f, 1.f, 1.f );
        part.At = Vector3( inCentre );
    };
    piece( Piece::Kick, "Kick", glm::vec3( 0.f, 0.31f, 0.9f ), false );
    piece( Piece::Snare, "Snare", kStrike[2] - glm::vec3( 0.f, 0.069f, 0.f ), false );
    piece( Piece::Tom1, "Tom1", kStrike[3] - Axis( kRackPitch, kX ) * kY * 0.104f, false );
    piece( Piece::Tom2, "Tom2", kStrike[4] - Axis( kRackPitch, kX ) * kY * 0.114f, false );
    piece( Piece::FloorTom, "FloorTom", kStrike[5] - glm::vec3( 0.f, 0.214f, 0.f ), false );
    piece( Piece::HiHat, "HiHat", kStrike[1], true );
    piece( Piece::Crash1, "Crash1", kStrike[6], true );
    piece( Piece::Crash2, "Crash2", kStrike[7], true );
    piece( Piece::Ride, "Ride", kStrike[8], true );
    for( int side = 0; side < 2; ++side )
    {
        ioMember.Sticks[side] = inKit.Prop( "Assets/Models/Instruments/Runtime/Drumstick.obj", Vector3( 0.f, 0.f, 0.f ), 1.f, 0.f, &group );
    }
    // Keep the post clear of the left wrist over the snare and aim the grille back at the singer.
    BuildMicStand( inKit, ioMember, Vector3( -0.43f, 0.f, 0.15f ), 1.25f );
    if( ioMember.MicStand ) ioMember.MicStand->GetComponent<Transform>().SetRotation( Vector3( 0.f, -94.f, 0.f ) );
}


void Band::BuildStringed( VenueKit& inKit, Member& ioMember, bool inBass )
{
    Transform& group = ioMember.Group->GetComponent<Transform>();
    ioMember.Instrument = inKit.Group( inBass ? "Bass" : "Guitar", &group );
    if( !ioMember.Instrument ) return;
    Transform& guitar = ioMember.Instrument->GetComponent<Transform>();
    // Authored to the same body origin, -X neck and +Z face as the hand/neck camera targets.
    ioMember.StringScale = inBass ? 0.81f : 0.648f;
    const auto& front = ioMember.Model == Fursuit::kBody ? Fursuit::kFront : People::kPeople[ioMember.Model].Front;
    ioMember.HangDepth = HangDepth( front, inBass ? kBassHang : kGuitarHang, ioMember.Body.Height() );
    if( CommandLine::Has( "--band-debug" ) )
    {
        BRUH_FMT( "Band: the %s hangs %.3f m ahead of the spine", inBass ? "bass" : "guitar", ioMember.HangDepth );
    }
    inKit.Prop( inBass ? "Assets/Models/Instruments/Runtime/Bass.obj" : "Assets/Models/Instruments/Runtime/Guitar.obj",
        Vector3( 0.f, 0.f, 0.f ), 1.f, 0.f, &guitar );
    if( ioMember.SeatHeight > 0.f || !ioMember.Gear ) return;
    // An amp behind them.
    const float side = inBass ? 1.f : -1.f;
    Transform& floor = FloorOf( ioMember );
    // One piece, about its middle: it comes loose and tumbles in a fall (SetStoryState).
    const Vector3 ampAt( side * 0.4f, 0.55f, -1.5f );
    EntityHandle amp = inKit.Group( "Amp", &floor, ampAt );
    if( amp )
    {
        Transform& cabinet = amp->GetComponent<Transform>();
        inKit.Prop( inBass ? "Assets/Models/Venue/BandBassAmp.obj" : "Assets/Models/Venue/BandGuitarAmp.obj",
            Vector3( 0.f, -ampAt.y, 0.f ), 1.f, 0.f, &cabinet );
        // Pilot lamp on the head's faceplate, picked out even in a blackout.
        inKit.Piece( Moonlight::MeshType::Sphere, Vector3( inBass ? 0.235f : 0.295f, inBass ? 0.425f : 0.387f, 0.169f ),
            Vector3( 0.018f, 0.018f, 0.012f ), Vector3( 1.f, 0.1f, 0.05f ), &cabinet, Vector3( 2.f, 0.2f, 0.1f ) );
        ioMember.Loose.push_back( { amp, ampAt, glm::quat( 1.f, 0.f, 0.f, 0.f ), inBass ? 0.37f : 0.81f } );
    }
    BuildMicStand( inKit, ioMember, Vector3( 0.f, 0.f, 0.55f ), 1.46f );
}


void Band::BuildVocals( VenueKit& inKit, Member& ioMember )
{
    BuildMicStand( inKit, ioMember, Vector3( 0.f, 0.f, kMicStandZ ), kMicStandHeight );
    // A pair of monitor wedges at the singer's feet.
    Transform& group = ioMember.Group->GetComponent<Transform>();
    // A mic for their hand: the stand doesn't come with them into the air (hidden until then).
    ioMember.HandMic = inKit.Group( "HandMic", &group );
    if( ioMember.HandMic )
    {
        Transform& mic = ioMember.HandMic->GetComponent<Transform>();
        inKit.Prop( "Assets/Models/Instruments/Runtime/HandMic.obj", Vector3( 0.f, 0.f, 0.f ), 1.f, 0.f, &mic );
        mic.SetScale( Vector3( 0.001f, 0.001f, 0.001f ) );
    }
    if( ioMember.SeatHeight > 0.f || !ioMember.Gear ) return;
    // Percussion for the vocal part's tambourine and cowbell sections, hidden until played. In
    // its own space a tambourine's disc lies flat (y up), a cowbell's mouth points down -y.
    if( !m_percussion.empty() )
    {
        using Shape = Moonlight::MeshType;
        ioMember.Tambourine = inKit.Group( "Tambourine", &group );
        if( ioMember.Tambourine )
        {
            Transform& tambourine = ioMember.Tambourine->GetComponent<Transform>();
            inKit.Piece( Shape::Cylinder, Vector3( 0.f, 0.f, 0.f ), Vector3( 0.24f, 0.045f, 0.24f ), Vector3( 0.4f, 0.22f, 0.09f ), &tambourine );
            inKit.Piece( Shape::Cylinder, Vector3( 0.f, 0.012f, 0.f ), Vector3( 0.21f, 0.025f, 0.21f ), Vector3( 0.85f, 0.82f, 0.7f ), &tambourine );
            for( int jingle = 0; jingle < 5; ++jingle )
            {
                const float angle = 0.4f + 1.1f * static_cast<float>( jingle );
                inKit.Piece( Shape::Cylinder, Vector3( 0.12f * std::cos( angle ), 0.f, 0.12f * std::sin( angle ) ), Vector3( 0.045f, 0.012f, 0.045f ), Vector3( 0.8f, 0.78f, 0.72f ), &tambourine );
            }
            tambourine.SetScale( Vector3( 0.001f, 0.001f, 0.001f ) );
        }
        ioMember.Cowbell = inKit.Group( "Cowbell", &group );
        if( ioMember.Cowbell )
        {
            Transform& cowbell = ioMember.Cowbell->GetComponent<Transform>();
            inKit.Box( Vector3( 0.f, -0.06f, 0.f ), Vector3( 0.09f, 0.14f, 0.06f ), Vector3( 0.32f, 0.32f, 0.34f ), &cowbell );
            inKit.Box( Vector3( 0.f, 0.04f, 0.f ), Vector3( 0.03f, 0.08f, 0.03f ), Vector3( 0.1f, 0.1f, 0.1f ), &cowbell );
            cowbell.SetScale( Vector3( 0.001f, 0.001f, 0.001f ) );
        }
    }
    for( float x : { -0.6f, 0.6f } )
    {
        const Vector3 wedgeAt( x, 0.18f, 1.15f );
        EntityHandle wedge = inKit.Box( wedgeAt, Vector3( 0.6f, 0.34f, 0.45f ), Vector3( 0.04f, 0.04f, 0.04f ), &FloorOf( ioMember ) );
        if( wedge )
        {
            wedge->GetComponent<Transform>().SetRotation( Quaternion( Axis( 35.f, kX ) ) );
            ioMember.Loose.push_back( { wedge, wedgeAt, Axis( 35.f, kX ), x < 0.f ? 0.13f : 0.59f, wedge->GetComponent<Transform>().GetScale() } );
        }
    }

}


void Band::BuildKeys( VenueKit& inKit, Member& ioMember )
{
    ioMember.Keyboard = inKit.Prop( "Assets/Models/Instruments/Runtime/Keyboard.obj",
        Vector3( 0.f, 0.f, 0.f ), 1.f, 0.f, &FloorOf( ioMember ) );
}


std::string Band::StateOf( int inMember, double inSeconds ) const
{
    if( inMember < 0 || inMember >= VenueData::MemberCount )
    {
        return "idle";
    }
    const TimedCueData* state = VenueTiming::CueAt( m_members[inMember].States, inSeconds );
    return state ? state->m_name : std::string( "idle" );
}


float Band::AtSingalong( int inMember, double inSeconds ) const
{
    // 1 through a member's singalong span, easing from and back to 0 over the 0.4 s around it.
    constexpr float kEase = 0.4f;
    const float t = static_cast<float>( inSeconds );
    auto it = std::upper_bound( m_singalong.begin(), m_singalong.end(), t + kEase, []( float time, const VenueData::SpanData& s ) { return time < s.m_start; } );
    float nearest = kEase;
    while( it != m_singalong.begin() )
    {
        --it;
        if( t - it->m_start > 30.f )
        {
            break;
        }
        if( it->m_member == inMember )
        {
            nearest = std::min( nearest, std::max( { 0.f, it->m_start - t, t - it->m_end } ) );
        }
    }
    return 1.f - VenueTiming::Smooth( nearest / kEase );
}


bool Band::Singing( int inMember, double inSeconds, float* outOpen ) const
{
    const auto& spans = inMember == VenueData::Vocals ? m_vocalNotes : m_singalong;
    auto it = std::upper_bound( spans.begin(), spans.end(), static_cast<float>( inSeconds ), []( float t, const VenueData::SpanData& s ) { return t < s.m_start; } );
    while( it != spans.begin() )
    {
        --it;
        if( inMember != VenueData::Vocals && it->m_member != inMember )
        {
            continue;
        }
        if( inSeconds <= it->m_end )
        {
            if( outOpen )
            {
                // Open on the note's attack, then a wobble through it.
                const float age = static_cast<float>( inSeconds - it->m_start );
                *outOpen = std::clamp( 0.45f + 0.45f * std::exp( -age * 6.f ) + 0.15f * std::sin( age * 19.f ), 0.f, 1.f );
            }
            return true;
        }
        if( inMember == VenueData::Vocals || inSeconds - it->m_end > 30.f )
        {
            break;
        }
    }
    if( outOpen ) *outOpen = 0.f;
    return false;
}


float Band::Activity( int inMember, double inSeconds ) const
{
    if( !HasMember( inMember ) )
    {
        return 0.f;
    }
    const auto count = []( const std::vector<float>& inTimes, double inFrom, double inTo ) {
        return static_cast<float>( VenueTiming::After( inTimes, inTo ) - VenueTiming::After( inTimes, inFrom ) );
    };
    switch( inMember )
    {
    case VenueData::Drums: return std::min( 1.f, count( m_drumTimes, inSeconds - 1.0, inSeconds + 1.0 ) / 14.f );
    case VenueData::Vocals: return Singing( inMember, inSeconds ) || Singing( inMember, inSeconds + 0.5 ) || Singing( inMember, inSeconds - 0.5 ) ? 1.f : 0.f;
    default: return std::min( 1.f, count( m_members[inMember].Strums, inSeconds - 1.0, inSeconds + 1.0 ) / 8.f );
    }
}


glm::vec3 Band::StrikePoint( Piece inPiece, int inHand ) const
{
    const glm::vec3 point = kStrike[static_cast<int>( inPiece )];
    return inHand == 0 || inHand == 1 ? point + HandSpot( inPiece, inHand ) : point;
}


glm::vec3 Band::StickTip( int inLimb, double inSeconds, float& outLift ) const
{
    // A stroke at a time: the tip bounces off the last piece to a ready height, crosses to the
    // next piece early and waits over it, then winds up and whips down onto the note. The time
    // between the two sets how high it can go; a crash gets a bigger swing, a ghost note a
    // small one. outLift is the tip's height over the pieces (the returned point less it lies
    // on them): the hand rises by a part of it and the wrist does the rest.
    constexpr float kReady = 0.09f;      // the tip's height over a piece, waiting
    constexpr float kRebound = 0.1f;     // seconds up off the head
    constexpr float kSwing = 0.28f;      // seconds of wind-up and downstroke
    constexpr float kIdle = 2.5f;        // a longer gap goes by way of the rest
    constexpr float kLeadIn = 0.7f;      // from the rest to a note
    const auto& strokes = m_strokes[inLimb];
    const float t = static_cast<float>( inSeconds );
    auto it = std::upper_bound( strokes.begin(), strokes.end(), t, []( float inTime, const Stroke& s ) { return inTime < s.Time; } );
    const Stroke* next = it != strokes.end() ? &*it : nullptr;
    const Stroke* prev = it != strokes.begin() ? &*( it - 1 ) : nullptr;
    // At rest the sticks hover side by side over the snare.
    const glm::vec3 rest = StrikePoint( Piece::Snare, inLimb ) + glm::vec3( inLimb == 0 ? -0.04f : 0.07f, 0.f, -0.06f );

    glm::vec3 from = prev ? StrikePoint( prev->Target, inLimb ) : rest;
    float fromTime = prev ? prev->Time : -1000.f;
    bool bounced = prev != nullptr;
    if( next && next->Time - fromTime > kIdle && next->Time - t < kLeadIn )
    {
        from = rest;
        fromTime = next->Time - kLeadIn;
        bounced = false;
    }
    else if( !next || next->Time - fromTime > kIdle )
    {
        // Nothing to play for a while: off the last piece and back to the rest.
        const float since = t - fromTime;
        outLift = kReady * std::sin( std::clamp( since / kRebound, 0.f, 1.f ) * kPi * 0.5f );
        glm::vec3 tip = glm::mix( from, rest, VenueTiming::Smooth( ( since - 0.05f ) / 0.45f ) );
        tip.y += outLift;
        return tip;
    }

    const glm::vec3 to = StrikePoint( next->Target, inLimb );
    const float gap = std::max( 0.03f, next->Time - fromTime );
    const bool accent = next->Target == Piece::Crash1 || next->Target == Piece::Crash2;
    const float height = std::clamp( gap * 0.6f, 0.04f, accent ? 0.38f : 0.26f ) * ( next->Soft ? 0.45f : 1.f );
    const float ready = std::min( kReady, height * 0.6f );
    const float rebound = std::min( kRebound, gap * 0.25f );
    const float swing = std::min( kSwing, gap * 0.55f );
    const float since = t - fromTime;
    const float until = next->Time - t;
    if( until < swing )
    {
        // Up for the first part, then down faster and faster: it lands moving.
        const float w = 1.f - until / swing;
        constexpr float kTop = 0.55f;
        const float fall = ( w - kTop ) / ( 1.f - kTop );
        outLift = w < kTop ? ready + ( height - ready ) * VenueTiming::Smooth( w / kTop ) : height * ( 1.f - fall * fall );
    }
    else
    {
        outLift = bounced ? ready * std::sin( std::clamp( since / rebound, 0.f, 1.f ) * kPi * 0.5f ) : ready;
    }
    // Across as soon as it's off the head, there before the downstroke.
    const float start = rebound * 0.3f;
    const float arrive = gap - swing * 0.4f;
    const float travel = 0.12f + 0.45f * glm::length( to - from );
    glm::vec3 tip = glm::mix( from, to, VenueTiming::Smooth( ( since - start ) / std::max( 0.02f, std::min( arrive - start, travel ) ) ) );
    tip.y += outLift;
    return tip;
}


float Band::StrumPhase( const Member& inMember, double inSeconds, int& outCount ) const
{
    // -1 .. 1: the strumming hand's place, down on even strums and up on odd ones.
    const size_t after = VenueTiming::After( inMember.Strums, inSeconds );
    outCount = static_cast<int>( after );
    if( after == 0 )
    {
        return 0.f;
    }
    const float since = static_cast<float>( inSeconds ) - inMember.Strums[after - 1];
    if( since > 0.6f )
    {
        return 0.f;
    }
    const float stroke = VenueTiming::Smooth( since / 0.07f );
    const float from = ( after % 2 == 1 ) ? 1.f : -1.f;
    const float settle = std::exp( -std::max( 0.f, since - 0.25f ) * 6.f );
    return ( from - 2.f * from * stroke ) * settle;
}


void Band::UpdateDrums( Member& ioMember, double inSeconds, double inBeat, float inEnergy, float inDeltaTime )
{
    Performer::Pose& pose = ioMember.Pose;
    pose = Performer::Pose();
    pose.Seated = true;
    pose.SeatHeight = kSeatHeight;
    const std::string state = StateOf( VenueData::Drums, inSeconds );
    const bool intense = VenueTiming::Contains( state, "intense" );
    const bool idle = state == "idle" || state == "idle_realtime";
    const float pulse = Pulse( inBeat );
    pose.Lean = 12.f + ( intense ? 8.f * pulse : 2.f * pulse );
    pose.Nod = idle ? 4.f * std::sin( static_cast<float>( inSeconds ) * 0.7f + ioMember.Phase ) : ( intense ? 26.f : 9.f ) * pulse - 4.f;
    pose.HeadTurn = idle ? 20.f * std::sin( static_cast<float>( inSeconds ) * 0.31f + ioMember.Phase ) : 0.f;
    float open = 0.f;
    if( Singing( VenueData::Drums, inSeconds, &open ) )
    {
        pose.Mouth = open;
        pose.HeadTurn = -35.f;    // toward the mic, on their left
        pose.Nod = -4.f;
    }

    // Kit reactions as strokes land.
    const Stroke* contact[2] = {};
    for( int limb = 0; limb < 4; ++limb )
    {
        const auto& strokes = m_strokes[limb];
        size_t& cursor = m_strokeCursor[limb];
        if( inSeconds < m_lastSeconds )
        {
            cursor = 0;
        }
        while( cursor < strokes.size() && strokes[cursor].Time <= inSeconds )
        {
            if( inSeconds - strokes[cursor].Time < 0.25 )
            {
                KitPiece& piece = m_kit[static_cast<int>( strokes[cursor].Target == Piece::HiHatPedal ? Piece::HiHat : strokes[cursor].Target )];
                if( limb < 2 && inSeconds - strokes[cursor].Time < 0.04 )
                {
                    contact[limb] = &strokes[cursor];
                }
                piece.HitTime = strokes[cursor].Time;
                piece.Wobble = std::max( piece.Wobble, strokes[cursor].Soft ? 0.45f : 1.f );
                // The pedal (a foot stroke on the hi-hat) closes it again.
                piece.Loose = strokes[cursor].Open ? 1.f : 0.f;
            }
            ++cursor;
        }
    }
    UpdateKit( inSeconds, inDeltaTime );
    // Hands: the stick tips follow the strokes; the hand sits a stick's length behind each tip.
    float lift[2] = { 0.f, 0.f };
    glm::vec3 tips[2];
    for( int side = 0; side < 2; ++side )
    {
        tips[side] = StickTip( side, inSeconds, lift[side] );
        // Show contact for one rendered frame even when the note fell between frames.
        // Use the actual reacting surface, including squash during a fast roll.
        if( contact[side] )
        {
            const Piece target = contact[side]->Target;
            const KitPiece& piece = m_kit[static_cast<int>( target )];
            if( piece.Entity )
            {
                const Transform& mesh = piece.Entity->GetComponent<Transform>();
                const glm::vec3 centre = piece.At.InternalVector;
                const glm::vec3 local = StrikePoint( target, side ) - centre;
                tips[side] = centre + mesh.GetRotation().InternalQuat * ( mesh.GetScale().InternalVector * local );
                lift[side] = 0.f;
            }
        }
    }
    // The body goes with the hands across the kit: turned and tipped toward where they are, and
    // leaning in for what's far away (a crash). Where they are is averaged from a little behind
    // now to a little ahead, so the body moves smoothly and leads the sticks slightly.
    glm::vec3 reach( 0.f );
    glm::vec3 stretch( 0.f );
    float twist = 0.f;
    constexpr int kSamples = 6;
    for( int sample = 0; sample < kSamples; ++sample )
    {
        const double at = inSeconds - 0.12 + 0.08 * sample;
        for( int side = 0; side < 2; ++side )
        {
            float unused = 0.f;
            const glm::vec3 tip = StickTip( side, at, unused );
            reach += tip;
            // Further than the arm and stick go from a shoulder sitting square: the body makes
            // up the difference, toward the piece.
            const float outward = side == 0 ? -1.f : 1.f;
            const glm::vec3 away( tip.x - outward * 0.19f, 0.f, tip.z - 0.03f );
            const float distance = glm::length( away );
            if( distance > kComfort )
            {
                stretch += away * ( ( distance - kComfort ) / distance );
                twist += ( distance - kComfort ) * ( outward * away.x < 0.f ? outward : 0.f );
            }
        }
    }
    reach /= static_cast<float>( kSamples * 2 );
    stretch /= static_cast<float>( kSamples );
    twist /= static_cast<float>( kSamples );
    // (A turn is positive toward the figure's right, +x.)
    pose.Turn = std::clamp( reach.x * 30.f - twist * 55.f, -38.f, 38.f );
    pose.Side = std::clamp( reach.x * 10.f + stretch.x * 30.f, -13.f, 13.f );
    pose.Lean = std::min( pose.Lean + stretch.z * 38.f, 25.f );
    // Leaning in, the head stays up: they're looking at what they're reaching for.
    pose.Nod *= 1.f - std::clamp( glm::length( stretch ) / 0.2f, 0.f, 0.7f );
    if( !idle && pose.Mouth <= 0.f )
    {
        // Eyes on the kit, toward the hands (unless they're at the mic).
        pose.HeadTurn = std::clamp( reach.x * 30.f, -25.f, 25.f );
    }
    // A kick rocks the shoulders.
    {
        const auto& kicks = m_strokes[static_cast<int>( Limb::RightFoot )];
        auto it = std::upper_bound( kicks.begin(), kicks.end(), static_cast<float>( inSeconds ), []( float t, const Stroke& s ) { return t < s.Time; } );
        if( it != kicks.begin() )
        {
            pose.Lean += 2.5f * std::exp( -( static_cast<float>( inSeconds ) - ( it - 1 )->Time ) / 0.12f );
        }
    }
    // Feet: on the kick and hi-hat pedals, the ball of the foot over each one's middle.
    for( int side = 0; side < 2; ++side )
    {
        const glm::vec3 pedal = StrikePoint( side == 0 ? Piece::HiHatPedal : Piece::Kick );
        pose.Legs[side].Reach = true;
        pose.Legs[side].Target = pedal + glm::vec3( 0.f, 0.015f, -0.05f );
        pose.Legs[side].Pole = glm::vec3( side == 0 ? -0.25f : 0.1f, 0.5f, 1.f );
    }
    const auto footFor = [&]( Limb inLimb, float inHold ) {
        const auto& strokes = m_strokes[static_cast<int>( inLimb )];
        auto it = std::upper_bound( strokes.begin(), strokes.end(), static_cast<float>( inSeconds ), []( float t, const Stroke& s ) { return t < s.Time; } );
        float toe = inHold;
        if( it != strokes.begin() )
        {
            const float since = static_cast<float>( inSeconds ) - ( it - 1 )->Time;
            toe = std::max( toe, 24.f * std::exp( -since / 0.07f ) );
        }
        if( it != strokes.end() )
        {
            const float until = it->Time - static_cast<float>( inSeconds );
            if( until < 0.08f ) toe = std::max( toe, -10.f * ( 1.f - until / 0.08f ) );
        }
        return toe;
    };
    pose.Legs[1].Toe = footFor( Limb::RightFoot, 0.f );
    // With no pedal part of its own the hi-hat foot keeps time, heel bouncing on the beat.
    pose.Legs[0].Toe = footFor( Limb::LeftFoot, m_strokes[static_cast<int>( Limb::LeftFoot )].empty() ? ( idle ? 8.f : 6.f + 9.f * pulse ) : 4.f );
    // The kit taken (SetPull): as the last of it goes the drummer comes up off the throne, the
    // feet off the pedals, and is one more of them in the air.
    const KitTimes kitGone = KitGone( inSeconds );
    static const bool kKitDebug = CommandLine::Has( "--band-debug" );
    if( kKitDebug && m_kitDecay >= 0.f && static_cast<int>( inSeconds ) != static_cast<int>( m_lastSeconds ) )
    {
        // When each thing goes, as the song's seconds: kick, hi-hat, snare, toms, floor tom, crashes, ride; stands; sticks.
        const float now = static_cast<float>( inSeconds );
        BRUH_FMT( "Kit decaying at %.2f: kick %.2f hat %.2f snare %.2f toms %.2f %.2f %.2f crashes %.2f %.2f ride %.2f, stands %.2f, sticks %.2f %.2f", now,
            now - kitGone[0], now - kitGone[1], now - kitGone[2], now - kitGone[3], now - kitGone[4], now - kitGone[5], now - kitGone[6], now - kitGone[7], now - kitGone[8],
            now - kitGone[kKitHardware], now - kitGone[kKitSticks], now - kitGone[kKitSticks + 1] );
    }
    const float unseat = VenueTiming::Smooth( kitGone[kKitUnseated] / 0.8f );
    if( unseat > 0.f )
    {
        pose.SeatHeight += ( 0.9f * ioMember.Body.Height() - pose.SeatHeight ) * unseat;
        pose.Lean *= 1.f - unseat;
        for( int side = 0; side < 2; ++side )
        {
            const float s = side == 0 ? -1.f : 1.f;
            pose.Legs[side].Target += ( glm::vec3( s * 0.14f, 0.02f, 0.04f ) - pose.Legs[side].Target ) * unseat;
            pose.Legs[side].Pole = glm::vec3( s * 0.2f, 0.f, 1.f );
            pose.Legs[side].Toe += ( 30.f - pose.Legs[side].Toe ) * unseat;
        }
        if( unseat >= 1.f )
        {
            pose.Seated = false;
            pose.Legs[0].Reach = pose.Legs[1].Reach = false;
        }
    }
    // The body first: the arms reach from wherever it puts the chest.
    DivePose( ioMember, pose, true );
    ioMember.Body.Stand( pose );
    // Each stick points away from its own shoulder, pivoting in the hand: the hand goes up by a
    // part of the tip's lift and the wrist cocks the stick back for the rest. A hand reaching
    // across the body (the right, to the hi-hat) comes at its piece from further forward, so it
    // passes ahead of the other hand, not through it.
    constexpr float kGripRise = 0.1f;     // the hand above the tip as it lands
    constexpr float kArm = 0.6f;          // as far from the shoulder as the palm goes
    constexpr float kHandLift = 0.22f;    // of the tip's lift
    const glm::vec3 chest = ioMember.Body.Chest();
    const glm::quat spine = ioMember.Body.SpineRotation();
    glm::vec3 toward[2];
    float handHeight[2];
    const auto handAt = [&]( int inSide ) {
        const float sine = std::clamp( ( handHeight[inSide] - tips[inSide].y ) / kStickReach, -0.85f, 0.8f );
        const glm::vec3 stick = toward[inSide] * std::sqrt( 1.f - sine * sine ) - kY * sine;
        glm::vec3 hand = tips[inSide] - stick * kStickReach;
        // Out of the arm's reach: bring the hand in toward the line from the shoulder to the
        // tip, where it's nearest.
        const glm::vec3 shoulder = ioMember.Body.Shoulder( inSide );
        const float over = VenueTiming::Smooth( ( glm::length( hand - shoulder ) - ( kArm - 0.08f ) ) / 0.1f );
        if( over > 0.f )
        {
            const glm::vec3 direct = tips[inSide] - glm::normalize( tips[inSide] - shoulder ) * kStickReach;
            hand = tips[inSide] + glm::normalize( glm::mix( hand, direct, over ) - tips[inSide] ) * kStickReach;
        }
        return hand;
    };
    for( int side = 0; side < 2; ++side )
    {
        const float outward = side == 0 ? -1.f : 1.f;
        const float across = std::max( 0.f, -outward * tips[side].x - 0.05f );
        glm::vec3 origin = chest + spine * glm::vec3( outward * 0.16f, 0.f, 0.f );
        origin.z += 0.05f + across * 0.9f;
        glm::vec3 away = tips[side] - origin;
        away.y = 0.f;
        // Keep the grips outside the beads in a relaxed V. Ease the angle off on
        // long reaches and when the right hand crosses over to the hi-hat.
        const float spread = 32.f * ( 1.f - VenueTiming::Smooth( ( glm::length( away ) - 0.45f ) / 0.45f ) )
            * ( 1.f - VenueTiming::Smooth( across / 0.25f ) );
        toward[side] = Axis( -outward * spread, kY ) * ( glm::dot( away, away ) > 1e-6f ? glm::normalize( away ) : kZ );
        // No higher than the arm can hold it: a high cymbal is struck from below its edge.
        handHeight[side] = std::min( tips[side].y - lift[side] + kGripRise, chest.y + 0.12f ) + kHandLift * lift[side];
    }
    // One hand over the other (a backbeat under the hi-hat hand): keep the upper one clear.
    {
        const glm::vec3 hands[2] = { handAt( 0 ), handAt( 1 ) };
        const int upper = hands[0].y > hands[1].y ? 0 : 1;
        const glm::vec3 apart = hands[upper] - hands[1 - upper];
        const float level = std::sqrt( apart.x * apart.x + apart.z * apart.z );
        const float needed = 0.19f * ( 1.f - VenueTiming::Smooth( ( level - 0.12f ) / 0.1f ) );
        if( apart.y < needed )
        {
            handHeight[upper] += needed - apart.y;
        }
    }
    for( int side = 0; side < 2; ++side )
    {
        const glm::vec3 hand = handAt( side );
        const glm::vec3 stick = glm::normalize( tips[side] - hand );
        Performer::Arm& arm = pose.Arms[side];
        arm.Reach = true;
        arm.Target = hand;
        const float outward = side == 0 ? -1.f : 1.f;
        arm.Pole = spine * glm::vec3( outward * 0.32f, -1.f, -0.25f );
        arm.ClearTorso = true;
        // Matched grip. Roll the palms slightly inward and run the shaft from
        // the little-finger side of the hand out between the thumb and index.
        const glm::vec3 lateral = glm::cross( kY, stick );
        const glm::vec3 across = glm::dot( lateral, lateral ) > 1e-6f ? glm::normalize( lateral ) : glm::cross( kY, toward[side] );
        const glm::vec3 knuckles = Axis( -outward * 32.f, stick ) * ( outward * across );
        arm.Fingers = 0.26f * stick + knuckles;
        arm.Palm = outward * glm::cross( knuckles, stick );
        arm.StickGrip = true;
        arm.Grip = 1.f;
        // The sticks are the last of the kit to go: then the hand is empty.
        if( kitGone[kKitSticks + side] >= 0.f )
        {
            EmptyHand( ioMember, VenueData::Drums, side, kitGone[kKitSticks + side], arm );
        }
    }
    ioMember.Body.Apply( pose );
    static const bool kDebug = CommandLine::Has( "--band-debug" );
    if( kDebug )
    {
        // How near one arm (forearm and stick) comes to the other.
        float apart = 10.f;
        int nearest = 0;
        glm::vec3 chain[2][3];
        for( int side = 0; side < 2; ++side )
        {
            chain[side][0] = ioMember.Body.Elbow( side );
            chain[side][1] = ioMember.Body.Hand( side );
            chain[side][2] = tips[side];
        }
        for( int i = 0; i < 2; ++i )
        {
            for( int j = 0; j < 2; ++j )
            {
                const float gap = Between( chain[0][i], chain[0][i + 1], chain[1][j], chain[1][j + 1] );
                if( gap < apart )
                {
                    apart = gap;
                    nearest = i * 2 + j;
                }
            }
        }
        if( apart < 0.09f )
        {
            static const char* const kPairs[] = { "forearms", "left forearm, right stick", "left stick, right forearm", "sticks" };
            BRUH_FMT( "Drummer arms %.3f apart at t=%.2f (%s)", apart, inSeconds, kPairs[nearest] );
        }
        // Twice a second, and whenever a hand falls short of where its stick needs it.
        const bool tick = static_cast<int>( inSeconds * 2.0 ) != static_cast<int>( m_lastSeconds * 2.0 );
        for( int side = 0; side < 2; ++side )
        {
            const glm::vec3 h = ioMember.Body.Hand( side );
            const glm::vec3 s = ioMember.Body.Shoulder( side );
            if( !tick && glm::length( h - pose.Arms[side].Target ) < 0.03f )
            {
                continue;
            }
            BRUH_FMT( "Drummer %d t=%.2f tip(%.2f %.2f %.2f) target(%.2f %.2f %.2f) hand(%.2f %.2f %.2f) shoulder(%.2f %.2f %.2f) lift %.2f lean %.0f side %.0f turn %.0f short %.3f", side, inSeconds,
                tips[side].x, tips[side].y, tips[side].z, pose.Arms[side].Target.x, pose.Arms[side].Target.y, pose.Arms[side].Target.z, h.x, h.y, h.z, s.x, s.y, s.z, lift[side], pose.Lean, pose.Side, pose.Turn,
                glm::length( h - pose.Arms[side].Target ) );
        }
    }
    for( int side = 0; side < 2; ++side )
    {
        if( ioMember.Sticks[side] )
        {
            const glm::vec3 hand = ioMember.Body.Hand( side );
            const glm::vec3 along = glm::normalize( tips[side] - hand );
            // Anchor the bead and let the grip slide along the shaft as the wrist solves.
            glm::vec3 at = tips[side] - along * ( kStickLength * 0.5f );
            glm::quat turned = Puppet::FromTo( kY, along );
            // Torn out of the hand (SetPull), end over end.
            float size = 1.f;
            if( kitGone[kKitSticks + side] > -kTornStrain && ioMember.Group )
            {
                Torn( ioMember.Group->GetComponent<Transform>(), kitGone[kKitSticks + side] + kTornStrain, kTornStrain, 0.21f + 0.47f * static_cast<float>( side ), at, turned, size, nullptr,
                    m_kitDecay >= 0.f ? kDecayLinger : 1.f );
            }
            Puppet::PlacePiece( ioMember.Sticks[side], at, turned );
            ioMember.Sticks[side]->GetComponent<Transform>().SetScale( size );
        }
    }

    // The kit taken (SetPull): cymbals first, then the drums, the stands and the kick, each torn
    // off toward what pulls; or decaying, each piece as its last note has been played (KitGone).
    // (Every frame, so a seek back stands it all up again.)
    if( ioMember.Backline )
    {
        Transform& floor = ioMember.Backline->GetComponent<Transform>();
        // (Decaying, a piece is longer on its way: the last of them are still in sight, going
        // ahead of the band, when the picture cuts to wherever that is.)
        const float linger = m_kitDecay >= 0.f ? kDecayLinger : 1.f;
        const auto take = [&]( const EntityHandle& inEntity, const glm::vec3& inAt, const glm::quat& inRest, bool inKeepTurn, float inGone, float inSeed ) {
            if( !inEntity )
            {
                return;
            }
            Transform& transform = inEntity->GetComponent<Transform>();
            glm::vec3 at = inAt;
            glm::quat turned = inKeepTurn ? transform.GetRotation().InternalQuat : inRest;
            float size = 1.f;
            float strain = 0.f;
            const bool gone = Torn( floor, inGone + kTornStrain, kTornStrain, inSeed, at, turned, size, &strain, linger );
            transform.SetPosition( Vector3( at ) );
            if( !inKeepTurn || gone || strain > 0.f )
            {
                transform.SetRotation( Quaternion( turned ) );
            }
            if( inKeepTurn || gone )
            {
                transform.SetScale( Vector3( size, size, size ) );
            }
        };
        for( int i = 0; i < static_cast<int>( m_kit.size() ); ++i )
        {
            const KitPiece& piece = m_kit[i];
            take( piece.Entity, piece.At.InternalVector, Quaternion::FromEulerDegrees( piece.Rest ).InternalQuat, piece.Cymbal, kitGone[i], 0.11f + 0.097f * static_cast<float>( i ) );
        }
        take( ioMember.Hardware, glm::vec3( 0.f ), glm::quat( 1.f, 0.f, 0.f, 0.f ), false, kitGone[kKitHardware], 0.77f );
    }
    (void)inEnergy;
}


Transform* Band::KickTransform() const
{
    const EntityHandle& kick = m_kit[static_cast<int>( Piece::Kick )].Entity;
    return kick ? kick->TryGetComponent<Transform>() : nullptr;
}


void Band::UpdateKit( double inSeconds, float inDeltaTime )
{
    for( int i = 0; i < static_cast<int>( m_kit.size() ); ++i )
    {
        KitPiece& piece = m_kit[i];
        if( !piece.Entity )
        {
            continue;
        }
        Transform& transform = piece.Entity->GetComponent<Transform>();
        if( piece.Cymbal )
        {
            // A struck cymbal rocks on its stand.
            piece.Wobble *= std::exp( -inDeltaTime * 2.2f );
            // The hi-hat's cymbals are clamped together: struck closed they barely move, struck open
            // the top one rocks, though less than a crash on its stand.
            const float swing = piece.Wobble * ( i == static_cast<int>( Piece::HiHat ) ? 1.5f + 3.f * piece.Loose : 7.f ) * std::sin( static_cast<float>( inSeconds - piece.HitTime ) * 16.f );
            transform.SetRotation( piece.Rest + Vector3( swing, 0.f, swing * 0.6f ) );
        }
        else if( i != static_cast<int>( Piece::Kick ) )
        {
            piece.Wobble *= std::exp( -inDeltaTime * 18.f );
            transform.SetScale( Vector3( 1.f + 0.012f * piece.Wobble, 1.f - 0.025f * piece.Wobble, 1.f + 0.012f * piece.Wobble ) );
        }
        else
        {
            piece.Wobble *= std::exp( -inDeltaTime * 14.f );
            transform.SetScale( Vector3( 1.f + 0.02f * piece.Wobble, 1.f + 0.02f * piece.Wobble, 1.f + 0.05f * piece.Wobble ) );
        }
    }
}


void Band::SwingInstrument( Member& ioMember, const glm::vec3& inOffset, glm::vec3& ioPosition, glm::quat& ioRotation, float inDeltaTime )
{
    // Follow the torso promptly, with some strap swing rather than filtering out the beat.
    // The neck camera rides this transform, so excessive lag makes its movement feel detached.
    constexpr float kHoldRate = 14.f;
    constexpr float kHoldDamping = 0.75f;
    constexpr float kSwayRate = 10.f;
    constexpr float kSwayDamping = 0.65f;
    const glm::vec3 at = ioPosition - inOffset;
    if( !ioMember.GuitarHung )
    {
        ioMember.GuitarAt = at;
        ioMember.GuitarVelocity = glm::vec3( 0.f );
        ioMember.GuitarTilt = ioRotation;
        ioMember.GuitarSpin = glm::vec3( 0.f );
        ioMember.GuitarHung = true;
    }
    else
    {
        // Small fixed steps, so the springs behave the same at any frame rate (and through the
        // venue's stepped clock).
        const float dt = std::clamp( inDeltaTime, 0.f, 0.1f );
        const int steps = std::max( 1, static_cast<int>( std::ceil( dt * 240.f ) ) );
        const float h = dt / static_cast<float>( steps );
        for( int i = 0; i < steps; ++i )
        {
            ioMember.GuitarVelocity += ( ( at - ioMember.GuitarAt ) * ( kHoldRate * kHoldRate ) - ioMember.GuitarVelocity * ( 2.f * kHoldDamping * kHoldRate ) ) * h;
            ioMember.GuitarAt += ioMember.GuitarVelocity * h;
            // The tilt still to go, as an axis times an angle (the short way round).
            glm::quat error = ioRotation * glm::conjugate( ioMember.GuitarTilt );
            if( error.w < 0.f ) error = -error;
            const glm::vec3 axis( error.x, error.y, error.z );
            const float sine = glm::length( axis );
            const glm::vec3 togo = sine > 1e-6f ? axis * ( 2.f * std::atan2( sine, error.w ) / sine ) : axis * 2.f;
            ioMember.GuitarSpin += ( togo * ( kSwayRate * kSwayRate ) - ioMember.GuitarSpin * ( 2.f * kSwayDamping * kSwayRate ) ) * h;
            const float turn = glm::length( ioMember.GuitarSpin ) * h;
            if( turn > 1e-7f )
            {
                ioMember.GuitarTilt = glm::normalize( glm::angleAxis( turn, ioMember.GuitarSpin / ( turn / h ) ) * ioMember.GuitarTilt );
            }
        }
    }
    ioPosition = ioMember.GuitarAt + inOffset;
    ioRotation = ioMember.GuitarTilt;
}


void Band::UpdateStringed( Member& ioMember, int inIndex, double inSeconds, double inBeat, float inEnergy, float inDeltaTime )
{
    Performer::Pose& pose = ioMember.Pose;
    pose = Performer::Pose();
    const std::string state = StateOf( inIndex, inSeconds );
    const bool intense = VenueTiming::Contains( state, "intense" );
    const bool mellow = state == "mellow";
    const bool idle = state == "idle" || state == "idle_realtime";
    const float soloing = ioMember.Solo;
    const float t = static_cast<float>( inSeconds );
    const float pulse = SoftPulse( inBeat );
    ioMember.Energy += ( ( intense ? 1.f : idle ? 0.1f : mellow ? 0.3f : 0.6f ) - ioMember.Energy ) * 0.05f;
    const float energy = ioMember.Energy;
    pose.Legs[0].Spread = 5.f + 9.f * energy;
    pose.Legs[1].Spread = 5.f + 9.f * energy;
    pose.Crouch = 0.03f * pulse * energy + 0.06f * energy;
    pose.Lean = 6.f + 10.f * energy * pulse;
    pose.Nod = ( idle ? 3.f : 8.f + 26.f * energy * energy ) * pulse - 5.f;
    pose.Side = mellow ? 5.f * std::sin( static_cast<float>( inBeat ) * kPi * 0.5f ) : 0.f;
    pose.HeadTurn = idle ? 25.f * std::sin( t * 0.4f + ioMember.Phase ) : 6.f * std::sin( t * 0.9f + ioMember.Phase );
    pose.Turn = inIndex == VenueData::Guitar ? -8.f : 8.f;
    if( soloing > 0.f )
    {
        // Out front and leaning back into it, walked into over a moment.
        pose.Lean += ( -8.f + 4.f * pulse - pose.Lean ) * soloing;
        pose.Offset = glm::vec3( inIndex == VenueData::Guitar ? -0.3f : 0.3f, 0.f, 1.1f ) * soloing;
        pose.Nod += ( -12.f + 10.f * pulse - pose.Nod ) * soloing;
    }
    float open = 0.f;
    if( Singing( inIndex, inSeconds, &open ) )
    {
        pose.Mouth = open;
    }
    // Leaning into their mic for a singalong, eased in and out around it. Not mid-solo: the
    // soloist is out front.
    const float atMic = AtSingalong( inIndex, inSeconds ) * ( 1.f - soloing );
    if( atMic > 0.f )
    {
        pose.Lean += ( 10.f - pose.Lean ) * atMic;
        pose.Nod += ( -6.f - pose.Nod ) * atMic;
        pose.Offset += ( glm::vec3( 0.f, 0.f, 0.12f ) - pose.Offset ) * atMic;
        pose.Turn *= 1.f - atMic;
    }
    if( ioMember.SeatHeight > 0.f )
    {
        pose.Seated = true;
        pose.SeatHeight = ioMember.SeatHeight;
        pose.Offset = glm::vec3( 0.f );
    }
    else if( ioMember.PowerStance )
    {
        // Planted wide where there's nowhere to walk (a solo is played where they stand): the
        // feet well apart, the knees bent and dipping on the beat, leaning back into it and
        // the head banging.
        pose.Legs[0].Spread = pose.Legs[1].Spread = 30.f + 4.f * energy;
        pose.Crouch = 0.13f + 0.05f * energy + 0.05f * pulse * energy;
        pose.Lean = -9.f + 12.f * energy * pulse + 4.f * soloing * pulse;
        pose.Nod = ( 6.f + 30.f * energy ) * pulse - 10.f;
        pose.Offset = glm::vec3( 0.f );
    }
    CarryPose( ioMember, pose );
    DivePose( ioMember, pose, false );
    ioMember.Body.Stand( pose );

    // The guitar hangs off the torso, its neck up and to the player's left.
    const glm::quat spine = ioMember.Body.SpineRotation();
    const float neckAngle = kNeckRise - 10.f * energy * pulse * ( 1.f - soloing ) - 24.f * soloing;
    // Damped (SwingInstrument): the hands below reach for where the guitar is, not where the
    // torso would hold it, so they stay on the strings and the neck camera rides it steadily.
    glm::quat guitarRotation = spine * Axis( neckAngle, kZ ) * Axis( kNeckYaw, kY ) * Axis( kFaceRoll, kX );
    glm::vec3 hang = inIndex == VenueData::Bass ? kBassHang : kGuitarHang;
    if( ioMember.HangDepth > 0.f ) hang.z = ioMember.HangDepth;
    glm::vec3 guitarPosition = ioMember.Body.SpineBase() + spine * hang;
    if( ioMember.Instrument )
    {
        SwingInstrument( ioMember, pose.Offset, guitarPosition, guitarRotation, inDeltaTime );
    }
    // Stripped (SetPull): it strains away from them on its strap, their hands still on it, and
    // then it is gone and their hands are empty.
    float guitarSize = 1.f;
    float strain = 0.f;
    const float snap = StripSnap( inIndex );
    const bool taken = ioMember.Instrument && ioMember.Group
        && Torn( ioMember.Group->GetComponent<Transform>(), m_stripped, snap, ioMember.Phase + 0.3f, guitarPosition, guitarRotation, guitarSize, &strain );
    if( ioMember.Instrument )
    {
        ioMember.Instrument->GetComponent<Transform>().SetScale( Vector3( guitarSize, guitarSize, guitarSize ) );
    }
    if( taken )
    {
        Puppet::PlacePiece( ioMember.Instrument, guitarPosition, guitarRotation );
        for( int side = 0; side < 2; ++side )
        {
            EmptyHand( ioMember, inIndex, side, m_stripped - snap, pose.Arms[side] );
        }
        // (No strings under the hands: the head comes up to watch it go, then to where they are going.)
        pose.Nod += ( -18.f - pose.Nod ) * std::exp( -( m_stripped - snap ) / 0.8f );
        ioMember.Body.Apply( pose );
        return;
    }
    int count = 0;
    const float strum = idle ? 0.f : StrumPhase( ioMember, inSeconds, count );
    // The chart's hand positions (notes 40-59) when it has them, else a new spot every few strums.
    float fret = VenueTiming::Noise( static_cast<uint32_t>( count / 6 ), static_cast<uint32_t>( inIndex ) );
    if( !ioMember.Frets.empty() )
    {
        auto it = std::upper_bound( ioMember.Frets.begin(), ioMember.Frets.end(), static_cast<float>( inSeconds ), []( float t, const VenueData::SpanData& s ) { return t < s.m_start; } );
        if( it != ioMember.Frets.begin() )
        {
            fret = static_cast<float>( ( it - 1 )->m_member ) / 19.f;
        }
    }
    // The chart's hand and strum maps ("[map HandMap_Chord_A]", "[map StrumMap_SlapBass]"): a
    // fixed chord shape near the nut, chords throughout, single notes, open strings, a solo's
    // runs; slapping over the neck pickup.
    const auto mapOf = [&ioMember, inSeconds]( const char* inPrefix ) -> std::string {
        size_t index = 0;
        if( !VenueTiming::CueAt( ioMember.Maps, inSeconds, &index ) ) return std::string();
        for( size_t i = index + 1; i-- > 0; )
        {
            if( ioMember.Maps[i].m_name.rfind( inPrefix, 0 ) == 0 ) return ioMember.Maps[i].m_name.substr( std::strlen( inPrefix ) );
        }
        return std::string();
    };
    const std::string hand = mapOf( "HandMap_" );
    const bool slap = mapOf( "StrumMap_" ) == "SlapBass";
    float wrap = 0.f;     // a chord shape: the hand wraps further round the neck
    float lift = 0.f;     // open strings: the hand comes off the fretboard as they're struck
    if( hand.rfind( "Chord_", 0 ) == 0 && hand.size() > 6 )
    {
        // Open chord shapes sit in the first few frets.
        const char root = hand[6];
        fret = ( root == 'E' ? 1.f : root == 'C' || root == 'F' ? 2.f : 2.5f ) / 19.f;
        wrap = 1.f;
    }
    else if( hand == "AllChords" )
    {
        wrap = 1.f;
    }
    else if( hand == "NoChords" )
    {
        fret = std::clamp( fret + 0.025f * static_cast<float>( count % 3 - 1 ), 0.f, 1.f );
    }
    else if( hand == "Solo" )
    {
        fret = std::clamp( fret + 0.05f * ( static_cast<float>( count % 4 ) - 1.5f ), 0.f, 1.f );
    }
    else if( hand.rfind( "DropD", 0 ) == 0 )
    {
        fret = std::min( fret, 0.15f );
        lift = 0.035f * std::fabs( strum );
    }
    Performer::Arm& strumArm = pose.Arms[1];
    strumArm.Reach = true;
    strumArm.Target = guitarPosition + guitarRotation * ( slap ? glm::vec3( -0.06f, 0.1f * strum, 0.09f ) : glm::vec3( 0.1f, 0.07f * strum, 0.08f ) );
    strumArm.Pole = spine * glm::vec3( 1.f, -0.35f, 0.65f );
    strumArm.ClearTorso = true;
    // The palm over the strings, the fingers hanging down across them (a pick in them).
    strumArm.Fingers = guitarRotation * glm::vec3( -0.6f, -0.8f, 0.f );
    strumArm.Palm = guitarRotation * glm::vec3( 0.f, 0.f, -1.f );
    strumArm.Grip = slap ? 0.3f : 0.6f;
    Performer::Arm& fretArm = pose.Arms[0];
    fretArm.Reach = true;
    // Match the authored nut-to-saddle distance and equal-tempered fret spacing.
    const float scale = ioMember.StringScale;
    const float nut = 0.17f - scale;
    const float handFret = 0.5f + 13.5f * fret;
    const float handX = nut + scale * ( 1.f - std::pow( 2.f, -handFret / 12.f ) );
    // The palm cups the neck's lower edge from underneath, the fingers reaching round the front
    // of it and curling back onto the fretboard: further round for a chord, off it as open
    // strings ring.
    fretArm.Target = guitarPosition + guitarRotation * glm::vec3( handX, -0.045f - lift, 0.01f + 0.012f * wrap );
    fretArm.Pole = spine * glm::vec3( -0.8f, -0.6f, 0.6f );
    fretArm.ClearTorso = true;
    fretArm.Fingers = guitarRotation * glm::vec3( 0.f, 0.35f, 1.f );
    fretArm.Palm = guitarRotation * glm::vec3( 0.f, 1.f, 0.f );
    fretArm.Grip = 0.6f + 0.2f * wrap - 6.f * lift;
    // Slide the strap position when either palm would overextend. Both contacts move with
    // the instrument, so even a short performer can keep the charted fret and pick position.
    // (Not while it is being torn away: then it is the arms that are drawn out after it.)
    const float reach = ( 0.95f + 0.6f * strain ) * ioMember.Body.ArmLength();
    glm::vec3 shift( 0.f );
    for( int pass = 0; pass < 3; ++pass )
    {
        for( int side = 0; side < 2; ++side )
        {
            const glm::vec3 delta = pose.Arms[side].Target + shift - ioMember.Body.Shoulder( side );
            const float distance = glm::length( delta );
            if( distance > reach ) shift -= delta * ( ( distance - reach ) / distance );
        }
    }
    Puppet::PlacePiece( ioMember.Instrument, guitarPosition + shift, guitarRotation );
    fretArm.Target += shift;
    strumArm.Target += shift;
    BirdHands( ioMember, inIndex, pose, inSeconds );
    ioMember.Body.Apply( pose );
    static const bool debugReach = CommandLine::Has( "--band-debug" );
    if( debugReach && ioMember.Body.IsReady() )
    {
        const float left = glm::distance( ioMember.Body.Hand( 0 ), fretArm.Target );
        const float right = glm::distance( ioMember.Body.Hand( 1 ), strumArm.Target );
        if( left > 0.03f || right > 0.03f || int( inSeconds * 2 ) != int( m_lastSeconds * 2 ) )
        {
            BRUH_FMT( "%s hand error at %.2fs, fret %.3fm, pick %.3fm", inIndex == VenueData::Bass ? "Bass" : "Guitar",
                inSeconds, left, right );
        }
    }
    (void)inEnergy;
}


void Band::DerivePercussion( const VenueData& inVenue )
{
    // Sections from the vocal part's cues ("[tambourine_start]" ... "[tambourine_end]"), and the
    // hits (notes 96/97). Hits outside any section get a tambourine section of their own.
    m_percussionHits = inVenue.m_vocalPercussion;
    const auto kindOf = []( const std::string& inName ) {
        return inName.find( "cowbell" ) != std::string::npos ? Percussion::Cowbell : inName.find( "clap" ) != std::string::npos ? Percussion::Clap : Percussion::Tambourine;
    };
    for( size_t i = 0; i < inVenue.m_vocalCues.size(); ++i )
    {
        const TimedCueData& cue = inVenue.m_vocalCues[i];
        if( cue.m_name.find( "_start" ) == std::string::npos ) continue;
        PercussionSpan span;
        span.Start = cue.m_time;
        span.End = 1e9f;
        span.Kind = kindOf( cue.m_name );
        for( size_t j = i + 1; j < inVenue.m_vocalCues.size(); ++j )
        {
            if( inVenue.m_vocalCues[j].m_name.find( "_end" ) != std::string::npos && kindOf( inVenue.m_vocalCues[j].m_name ) == span.Kind )
            {
                span.End = inVenue.m_vocalCues[j].m_time;
                break;
            }
        }
        m_percussion.push_back( span );
    }
    const auto covered = [this]( float inTime ) {
        for( const PercussionSpan& span : m_percussion )
        {
            if( inTime >= span.Start - 0.05f && inTime <= span.End + 0.05f ) return true;
        }
        return false;
    };
    std::vector<PercussionSpan> loose;
    for( float hit : m_percussionHits )
    {
        if( covered( hit ) ) continue;
        if( !loose.empty() && hit - loose.back().End < 2.f ) loose.back().End = hit + 0.4f;
        else loose.push_back( { hit - 0.4f, hit + 0.4f, Percussion::Tambourine } );
    }
    m_percussion.insert( m_percussion.end(), loose.begin(), loose.end() );
    std::sort( m_percussion.begin(), m_percussion.end(), []( const PercussionSpan& a, const PercussionSpan& b ) { return a.Start < b.Start; } );
}


void Band::DeriveHarmonies( const VenueData& inVenue )
{
    // Backing vocals from the harmony parts, for charts whose VENUE has no singalong notes:
    // HARM2 to the guitarist, HARM3 to the bassist (or whoever else has a mic), each run of notes
    // without a long rest one singalong.
    if( !m_singalong.empty() )
    {
        return;
    }
    std::array<bool, VenueData::MemberCount> taken{};
    const int preferences[2][4] = { { VenueData::Guitar, VenueData::Bass, VenueData::Keys, VenueData::Drums }, { VenueData::Bass, VenueData::Guitar, VenueData::Keys, VenueData::Drums } };
    for( int part = 1; part < VenueData::kHarmonyParts; ++part )
    {
        const std::vector<VenueData::SpanData>& notes = inVenue.m_harmonyNotes[part];
        if( notes.empty() ) continue;
        int singer = -1;
        for( int member : preferences[part - 1] )
        {
            if( HasMember( member ) && !taken[member] )
            {
                singer = member;
                break;
            }
        }
        if( singer < 0 ) continue;
        taken[singer] = true;
        for( const VenueData::SpanData& note : notes )
        {
            if( !m_singalong.empty() && m_singalong.back().m_member == singer && note.m_start - m_singalong.back().m_end < 0.6f )
            {
                m_singalong.back().m_end = std::max( m_singalong.back().m_end, note.m_end );
            }
            else
            {
                m_singalong.push_back( { note.m_start, note.m_end, singer } );
            }
        }
    }
    std::sort( m_singalong.begin(), m_singalong.end(), []( const VenueData::SpanData& a, const VenueData::SpanData& b ) { return a.m_start < b.m_start; } );
}


const Band::PercussionSpan* Band::PercussionAt( double inSeconds ) const
{
    for( const PercussionSpan& span : m_percussion )
    {
        if( inSeconds < span.Start ) break;
        if( inSeconds <= span.End ) return &span;
    }
    return nullptr;
}


float Band::PercussionStrike( double inSeconds, double inBeat ) const
{
    // A sharp strike on each charted hit, fading over a tenth of a second; on the beat in a
    // section with no hits.
    auto it = std::upper_bound( m_percussionHits.begin(), m_percussionHits.end(), static_cast<float>( inSeconds ) );
    if( it == m_percussionHits.begin() || inSeconds - *( it - 1 ) > 1.5 )
    {
        return m_percussionHits.empty() || it == m_percussionHits.begin() ? Pulse( inBeat, 4.0 ) : 0.f;
    }
    return std::exp( -static_cast<float>( inSeconds - *( it - 1 ) ) * 14.f );
}


float Band::AwayFromMic( double inSeconds, uint32_t* outBreak ) const
{
    // The singer holds the mic through a whole line, breaths and short rests included; only a
    // real break between lines sends them off to work the stage, lingering a moment after the
    // line and back at the mic before the next one. From the clock alone, so it's the same at
    // any frame rate and after a seek.
    constexpr float kLinger = 0.8f;   // at the mic after a line ends
    constexpr float kReturn = 1.2f;   // back at the mic before the next line starts
    constexpr float kWalk = 1.2f;     // to walk off, or back
    constexpr float kShortest = kLinger + kReturn + 2.f * kWalk + 1.f;   // shorter gaps stay put
    // The chart's lines (its phrases, notes 105/106) when it has them, else the sung notes.
    const std::vector<VenueData::SpanData>& lines = m_vocalPhrases.empty() ? m_vocalNotes : m_vocalPhrases;
    const float t = static_cast<float>( inSeconds );
    auto next = std::upper_bound( lines.begin(), lines.end(), t, []( float time, const VenueData::SpanData& s ) { return time < s.m_start; } );
    float lastEnd = -1e6f;
    // Notes can overlap: the latest end of the last few closes the line so far.
    for( auto it = next - std::min<std::ptrdiff_t>( 8, next - lines.begin() ); it != next; ++it )
    {
        lastEnd = std::max( lastEnd, it->m_end );
    }
    const float nextStart = next != lines.end() ? next->m_start : 1e6f;
    if( outBreak ) *outBreak = static_cast<uint32_t>( next - lines.begin() );
    if( t <= lastEnd || nextStart - lastEnd < kShortest )
    {
        return 0.f;
    }
    const float leaving = VenueTiming::Smooth( ( t - lastEnd - kLinger ) / kWalk );
    const float returning = VenueTiming::Smooth( ( nextStart - kReturn - t ) / kWalk );
    return std::min( leaving, returning );
}


namespace
{
    void SingToCrowd( Performer::Pose& ioPose, Transform& ioStand, double inBeat, float inVoiced )
    {
        // Alternate every twelve beats, leaving space for the ordinary singing between gestures.
        // Start a beat ahead of the accent and take a little longer to settle back.
        const float beat = static_cast<float>( std::fmod( inBeat + 1.0, 24.0 ) );
        const float phase = std::fmod( beat, 12.f );
        const float weight = inVoiced * VenueTiming::Smooth( phase ) * VenueTiming::Smooth( ( 5.f - phase ) / 1.5f );
        if( weight <= 0.f ) return;

        Performer::Arm& freeArm = ioPose.Arms[0];
        Performer::Arm& micArm = ioPose.Arms[1];
        if( beat < 12.f )
        {
            // Sink into the note with the feet planted and the chin up. Tip the stand from
            // the floor and shorten the post with the dip, taking the gripping palm with it.
            const float belt = weight * ( 0.92f + 0.08f * SoftPulse( inBeat ) );
            ioPose.Crouch = 0.12f * belt;
            ioPose.Lean += 16.f * belt;
            ioPose.Nod -= 21.f * belt;
            ioPose.Side *= 1.f - belt;
            ioPose.Mouth = std::min( 1.f, ioPose.Mouth * ( 1.f + 0.45f * belt ) );
            freeArm.Raise = glm::mix( freeArm.Raise, -18.f, belt );
            freeArm.Spread = glm::mix( freeArm.Spread, 32.f, belt );
            freeArm.Elbow = glm::mix( freeArm.Elbow, 65.f, belt );
            freeArm.Grip = glm::mix( freeArm.Grip, 0.95f, belt );

            const glm::quat lean = Axis( 4.7f * belt, kX );
            const float height = 1.f - 0.10f * belt;
            ioStand.SetRotation( Quaternion( lean ) );
            ioStand.SetScale( Vector3( 1.f, height, 1.f ) );
            micArm.Target = kZ * kMicStandZ + lean * ( kY * ( kMicGrip.y * height ) );
            micArm.Fingers = lean * micArm.Fingers;
        }
        else
        {
            // Sweep the mic hand around the grille, opening the fingers before the arm
            // extends. Keep the reach active all the way back to the grip.
            ioPose.Lean -= 9.f * weight;
            ioPose.Nod -= 9.f * weight;
            freeArm.Raise = glm::mix( freeArm.Raise, 120.f, weight );
            freeArm.Spread = glm::mix( freeArm.Spread, 68.f, weight );
            freeArm.Elbow = glm::mix( freeArm.Elbow, 12.f, weight );
            freeArm.Grip *= 1.f - weight;
            micArm.Target = glm::mix( kMicGrip, glm::vec3( 0.78f, 1.51f, 0.24f ), weight );
            micArm.Target.z += 0.15f * std::sin( kPi * weight );
            micArm.Grip *= 1.f - VenueTiming::Smooth( weight * 4.f );
            micArm.Fingers = glm::mix( micArm.Fingers, glm::vec3( 1.f, 0.3f, 0.3f ), weight );
            micArm.Palm = glm::mix( micArm.Palm, glm::vec3( 0.f, 0.6f, 1.f ), weight );
        }
    }
}


void Band::UpdateVocals( Member& ioMember, double inSeconds, double inBeat, float inEnergy )
{
    Performer::Pose& pose = ioMember.Pose;
    pose = Performer::Pose();
    const std::string state = StateOf( VenueData::Vocals, inSeconds );
    const bool intense = VenueTiming::Contains( state, "intense" ) || inEnergy > 0.85f;
    const float t = static_cast<float>( inSeconds );
    const float pulse = Pulse( inBeat );
    float open = 0.f;
    const bool singing = Singing( VenueData::Vocals, inSeconds, &open );
    // At the mic through a line; out working the crowd between lines.
    uint32_t gap = 0;
    const bool seated = ioMember.SeatHeight > 0.f;
    // At a station (a desk, a console) they stay on their mark with their hands for the scene's
    // holds (ApplyHolds), and have no mic until they are in the air.
    const bool stationed = ioMember.Station && !seated;
    const float away = seated || stationed ? 0.f : AwayFromMic( inSeconds, &gap );
    const bool atMic = away < 0.2f;
    const bool out = away > 0.85f;
    pose.Offset = glm::vec3( away * 1.3f * std::sin( t * 0.27f + ioMember.Phase ), 0.f, -away * 0.5f );
    if( intense && out )
    {
        // Jumps on the downbeats.
        const double measure = inBeat / 2.0;
        const float hop = static_cast<float>( measure - std::floor( measure ) );
        pose.Offset.y = 0.35f * std::max( 0.f, std::sin( hop * kPi * 2.f ) ) * ( hop < 0.5f ? 1.f : 0.f );
    }
    // Nobody walks out front or jumps in mid air: aloft or falling, they keep to their place.
    pose.Offset *= 1.f - m_air;
    pose.Mouth = open;
    pose.Lean = atMic ? 8.f : 2.f + 6.f * pulse;
    pose.Nod = singing ? -6.f + 3.f * open : atMic ? 4.f * pulse - 3.f : 10.f * pulse - 4.f;
    pose.HeadTurn = away * 30.f * std::sin( t * 0.5f + ioMember.Phase );
    pose.Side = 4.f * std::sin( static_cast<float>( inBeat ) * kPi * 0.5f );
    pose.Legs[0].Spread = 6.f;
    pose.Legs[1].Spread = 6.f;

    Performer::Arm& micArm = pose.Arms[1];
    Performer::Arm& freeArm = pose.Arms[0];
    const PercussionSpan* percussion = singing || seated || stationed ? nullptr : PercussionAt( inSeconds );
    // What they do with their hands on this break, the same every time it plays.
    const float habit = VenueTiming::Noise( gap, 23u );
    if( stationed )
    {
        // Over the desk: the head down to it between lines and up to speak, the hands loose in
        // front of them until something takes them.
        pose.Lean = 5.f + 2.f * pulse;
        pose.Nod = singing ? -5.f + 3.f * open : 13.f + 4.f * pulse;
        pose.Side *= 0.5f;
        for( Performer::Arm* arm : { &micArm, &freeArm } )
        {
            arm->Raise = 26.f;
            arm->Spread = 7.f;
            arm->Elbow = 64.f;
            arm->Grip = 0.3f;
        }
    }
    else if( atMic )
    {
        // A hand on the mic; the other one rides the melody while singing, else hangs loose.
        micArm.Reach = true;
        micArm.Target = kMicGrip;
        micArm.Pole = glm::vec3( 1.f, -1.f, 0.f );
        // Round the stand from its right, under the mic.
        micArm.Fingers = glm::vec3( 0.f, 0.2f, 1.f );
        micArm.Palm = glm::vec3( -1.f, 0.f, 0.f );
        micArm.Grip = 0.9f;
        // It comes up as a line starts and stays up through the rests between its notes, and
        // drifts from one height to the next over a couple of seconds: an arm that followed
        // each note snapped up and down with every syllable.
        float rest = 1e6f;   // seconds to the nearest sung note, 0 inside one
        {
            auto next = std::upper_bound( m_vocalNotes.begin(), m_vocalNotes.end(), t, []( float time, const VenueData::SpanData& s ) { return time < s.m_start; } );
            if( next != m_vocalNotes.end() ) rest = next->m_start - t;
            for( auto it = next; it != m_vocalNotes.begin() && next - it < 8; )
            {
                --it;
                rest = std::min( rest, std::max( t - it->m_end, 0.f ) );
            }
        }
        const float voiced = 1.f - VenueTiming::Smooth( ( rest - 0.15f ) / 0.9f );
        const float step = t * 0.5f;
        const uint32_t stepIndex = static_cast<uint32_t>( step );
        const float phrase = glm::mix( VenueTiming::Noise( stepIndex, 3u ), VenueTiming::Noise( stepIndex + 1u, 3u ), VenueTiming::Smooth( step - static_cast<float>( stepIndex ) ) );
        freeArm.Raise = glm::mix( 15.f + 5.f * pulse, 30.f + 60.f * phrase, voiced );
        freeArm.Spread = glm::mix( 15.f, 25.f + 20.f * phrase, voiced );
        freeArm.Elbow = glm::mix( 25.f, 40.f, voiced );
        if( ioMember.MicStand && !percussion && m_air == 0.f && m_stripped < 0.f && !ioMember.Held[0].Shown && !ioMember.Held[1].Shown )
        {
            SingToCrowd( pose, ioMember.MicStand->GetComponent<Transform>(), inBeat, voiced );
        }
    }
    else if( out && intense )
    {
        // Fist pumps on the beat.
        micArm.Raise = 150.f + 25.f * pulse;
        micArm.Spread = 15.f;
        micArm.Elbow = 50.f * ( 1.f - pulse );
        freeArm.Raise = 20.f;
        freeArm.Spread = 20.f;
        freeArm.Elbow = 70.f;
    }
    else if( out && habit < 0.4f )
    {
        // Clapping along over their head.
        const float clap = Pulse( inBeat, 4.0 );
        micArm.Raise = freeArm.Raise = 145.f;
        micArm.Spread = freeArm.Spread = -14.f + 30.f * ( 1.f - clap );
        micArm.Elbow = freeArm.Elbow = 25.f;
        micArm.Palm = -kX;
        freeArm.Palm = kX;
    }
    else if( out && habit < 0.75f )
    {
        // An arm out to the crowd, swept slowly across them.
        micArm.Raise = 95.f + 10.f * pulse;
        micArm.Spread = 30.f + 25.f * std::sin( t * 0.6f + ioMember.Phase );
        micArm.Elbow = 10.f;
        freeArm.Raise = 15.f;
        freeArm.Spread = 15.f;
        freeArm.Elbow = 30.f;
    }
    else
    {
        // Walking: arms loose, swinging a little with the beat.
        const float swing = std::sin( static_cast<float>( inBeat ) * kPi );
        micArm.Raise = 12.f + 8.f * swing;
        micArm.Spread = 12.f;
        micArm.Elbow = 25.f;
        freeArm.Raise = 12.f - 8.f * swing;
        freeArm.Spread = 12.f;
        freeArm.Elbow = 25.f;
    }
    // Percussion sections (the vocal part's tambourine, cowbell or clap), struck on the chart's
    // hits. The free hand plays, and the mic hand helps when it isn't on the mic.
    const float strike = percussion ? PercussionStrike( inSeconds, inBeat ) : 0.f;
    if( percussion && percussion->Kind == Percussion::Clap )
    {
        micArm = freeArm = Performer::Arm();
        micArm.Raise = freeArm.Raise = 100.f;
        micArm.Spread = freeArm.Spread = -14.f + 30.f * ( 1.f - strike );
        micArm.Elbow = freeArm.Elbow = 45.f;
        micArm.Palm = -kX;
        freeArm.Palm = kX;
    }
    else if( percussion && percussion->Kind == Percussion::Tambourine )
    {
        freeArm = Performer::Arm();
        freeArm.Raise = 55.f + 45.f * strike;
        freeArm.Spread = 30.f;
        freeArm.Elbow = 75.f - 35.f * strike;
        freeArm.Grip = 0.8f;
    }
    else if( percussion && percussion->Kind == Percussion::Cowbell )
    {
        freeArm = Performer::Arm();
        freeArm.Raise = 50.f;
        freeArm.Spread = 15.f;
        freeArm.Elbow = 95.f;
        freeArm.Grip = 0.8f;
        if( !atMic )
        {
            micArm = Performer::Arm();
            micArm.Raise = 35.f + 35.f * strike;
            micArm.Spread = 8.f;
            micArm.Elbow = 85.f - 30.f * strike;
            micArm.Grip = 0.8f;
        }
    }
    // In the air there's no stand: the mic is in their hand, up at their mouth, and as a fall's
    // dive comes the other arm stretches out ahead of them.
    const bool handheld = seated || m_air > 0.5f;
    if( seated )
    {
        pose.Seated = true;
        pose.SeatHeight = ioMember.SeatHeight;
        freeArm = Performer::Arm();
        freeArm.Reach = true;
        freeArm.Target = glm::vec3( -0.16f, ioMember.SeatHeight + 0.36f, 0.44f );
        freeArm.Pole = glm::vec3( -1.f, -1.f, 0.f );
        freeArm.Grip = 0.85f;
        if( ioMember.WheelRadius > 0.f )
        {
            // At the wheel: the free (left) hand round the rim, between nine and ten o'clock,
            // the palm against its outer edge facing the hub and the fingers over it away from
            // them. The wheel stays with the cab while the body bounces on the seat's spring
            // (PlaceCarried), so it's held where the wheel is, in the thrown body's own space.
            glm::vec3 hub = ioMember.Wheel;
            glm::vec3 axis = glm::normalize( ioMember.WheelAxis );
            if( ioMember.Carried && !m_storied )
            {
                glm::vec3 jolt;
                glm::quat tip;
                SeatThrow( VenueData::Vocals, jolt, tip );
                const glm::quat facing = ioMember.CarryTurn * Axis( ioMember.Yaw, kY );
                const glm::quat into = glm::inverse( tip * facing );
                hub = into * ( facing * hub - jolt );
                axis = into * ( facing * axis );
            }
            constexpr float kClock = 70.f;          // degrees round from twelve toward their left
            constexpr float kPalmOff = 0.025f;      // the palm's centre outside the rim's middle
            const glm::vec3 up = glm::normalize( kY - axis * glm::dot( kY, axis ) );   // up its face
            const glm::vec3 left = glm::cross( up, axis );
            const glm::vec3 out = left * std::sin( kClock * kDeg ) + up * std::cos( kClock * kDeg );
            freeArm.Target = hub + out * ( ioMember.WheelRadius + kPalmOff );
            freeArm.Pole = glm::vec3( -1.f, -1.f, -0.3f );
            freeArm.Fingers = -axis;
            freeArm.Palm = -out;
            freeArm.Grip = 0.9f;
        }
    }
    // Free Bird's plea (the Reach and Shield poses): the head goes back to look up into the light
    // and they hang still under it (shielding, the chin comes down a little behind the hand).
    const float plea = std::max( m_reach, m_shield );
    if( plea > 0.f )
    {
        pose.Nod += ( -32.f + 12.f * m_shield - pose.Nod ) * plea;
        pose.Lean += ( -8.f - pose.Lean ) * plea;
        pose.HeadTurn *= 1.f - plea;
        pose.Side *= 1.f - plea;
        pose.Offset *= 1.f - plea;
    }
    CarryPose( ioMember, pose );
    DivePose( ioMember, pose, false );
    if( handheld )
    {
        ioMember.Body.Stand( pose );
        // The handle comes up at 40 degrees from below and in front of the chin, the grille a
        // couple of centimetres off the lips; the fist closes round it, the thumb toward the
        // grille, the palm turned in toward their throat.
        const glm::quat head = ioMember.Body.HeadRotation();
        micArm = Performer::Arm();
        micArm.Reach = true;
        micArm.Target = ioMember.Body.Mouth() - head * ( Axis( -50.f, kX ) * kY ) * ( kHandMicGrille + kHandMicLips );
        micArm.Pole = glm::vec3( 1.f, -1.f, 0.f );
        micArm.Fingers = head * glm::vec3( -0.79f, 0.47f, 0.4f );
        micArm.Palm = head * glm::vec3( -0.61f, -0.61f, -0.51f );
        micArm.Grip = 0.9f;
        if( !percussion )
        {
            freeArm.Raise += ( 165.f - freeArm.Raise ) * m_dive;
            freeArm.Spread += ( 14.f - freeArm.Spread ) * m_dive;
            freeArm.Elbow += ( 8.f - freeArm.Elbow ) * m_dive;
        }
    }
    if( plea > 0.f && !seated )
    {
        // The free (left) hand: from hanging at their side up to full stretch ahead and above them
        // (where they are looking, up into the light), open, its back to their eyes and straining
        // a little further; then pulled in a little and turned flat across the light, between it
        // and their eyes, the palm to their face, the fingers across toward the other side.
        ioMember.Body.Stand( pose );
        const glm::vec3 eyes = ioMember.Body.HeadCentre();
        const float strain = static_cast<float>( m_reachSeconds );
        const glm::vec3 tremble( 0.012f * std::sin( strain * 31.f ), 0.02f * std::sin( strain * 0.9f ) + 0.008f * std::sin( strain * 23.f ), 0.01f * std::sin( strain * 27.f ) );
        const glm::vec3 hanging = eyes + glm::vec3( -0.3f, -0.85f, 0.05f );
        const glm::vec3 overhead = eyes + glm::vec3( -0.05f, 0.45f, 0.45f ) + tremble * ( 1.f - m_shield );
        const glm::vec3 brow = eyes + glm::vec3( -0.07f, 0.3f, 0.33f );
        freeArm = Performer::Arm();
        freeArm.Reach = true;
        freeArm.Target = hanging + ( overhead - hanging ) * m_reach;
        freeArm.Target += ( brow - freeArm.Target ) * m_shield;
        freeArm.Pole = glm::normalize( glm::vec3( -1.f, -0.6f * m_shield, 0.3f ) );
        const glm::vec3 fingersUp( 0.f, 0.8f, 0.6f );
        const glm::vec3 palmUp( 0.1f, -0.6f, 0.8f );
        const glm::vec3 fingersAcross( 1.f, 0.27f, 0.f );
        const glm::vec3 palmAcross( 0.19f, -0.73f, -0.65f );
        freeArm.Fingers = glm::normalize( fingersUp + ( fingersAcross - fingersUp ) * m_shield );
        freeArm.Palm = glm::normalize( palmUp + ( palmAcross - palmUp ) * m_shield );
        freeArm.Grip = 0.05f + 0.1f * m_shield;
    }
    BirdHands( ioMember, VenueData::Vocals, pose, inSeconds );
    // Stripped (SetPull): the mic is torn out of their hand, and both hands are empty.
    const float micSnap = StripSnap( VenueData::Vocals );
    const bool micGone = m_stripped >= micSnap;
    if( micGone )
    {
        for( int side = 0; side < 2; ++side )
        {
            EmptyHand( ioMember, VenueData::Vocals, side, m_stripped - micSnap, pose.Arms[side] );
        }
        pose.Mouth = std::max( pose.Mouth, 0.7f * std::exp( -( m_stripped - micSnap ) / 1.5f ) );
    }
    ioMember.Body.Apply( pose );
    if( ioMember.HandMic )
    {
        // (Holding on to the bird with both hands, the mic is let go.)
        const bool micInHand = handheld && m_birdForm < 0.5f;
        float micSize = micInHand ? 1.f : 0.001f;
        if( micInHand )
        {
            // From wherever the hand got to, the grille toward their mouth.
            glm::vec3 hand = ioMember.Body.Hand( 1 );
            const glm::vec3 toMouth = ioMember.Body.Mouth() - hand;
            glm::quat turned = glm::dot( toMouth, toMouth ) > 1e-6f ? Puppet::FromTo( kY, glm::normalize( toMouth ) ) : ioMember.Body.HeadRotation() * Axis( -50.f, kX );
            if( ioMember.Group )
            {
                Torn( ioMember.Group->GetComponent<Transform>(), m_stripped, micSnap, ioMember.Phase + 0.9f, hand, turned, micSize );
            }
            Puppet::PlacePiece( ioMember.HandMic, hand, turned );
        }
        ioMember.HandMic->GetComponent<Transform>().SetScale( Vector3( micSize, micSize, micSize ) );
    }
    // The instrument in the playing hand; hidden (shrunk) the rest of the time.
    const glm::quat spine = ioMember.Body.SpineRotation();
    // inGrip: the point of the prop (its own space) that sits in the palm.
    const auto hold = [&]( const EntityHandle& inProp, bool inShown, const glm::quat& inTurn, const glm::vec3& inGrip ) {
        if( !inProp ) return;
        Transform& transform = inProp->GetComponent<Transform>();
        transform.SetScale( inShown ? Vector3( 1.f, 1.f, 1.f ) : Vector3( 0.001f, 0.001f, 0.001f ) );
        if( inShown ) Puppet::PlacePiece( inProp, ioMember.Body.Hand( 0 ) - spine * inTurn * inGrip, spine * inTurn );
    };
    // The tambourine by its rim, its head up and toward the crowd, shaken about the grip; the
    // cowbell by its handle.
    hold( ioMember.Tambourine, percussion && percussion->Kind == Percussion::Tambourine, Axis( 75.f, kX ) * Axis( 25.f * strike, kZ ), glm::vec3( 0.f, 0.f, 0.11f ) );
    hold( ioMember.Cowbell, percussion && percussion->Kind == Percussion::Cowbell, Axis( 20.f, kX ), glm::vec3( 0.f, 0.04f, 0.f ) );
}


void Band::ReleaseHolds()
{
    for( Member& member : m_members )
    {
        member.Held[0].Shown = false;
        member.Held[1].Shown = false;
    }
}


void Band::Hold( int inMember, int inSide, const Vector3& inWorldAt, const glm::quat& inWorldTurn, float inGrip, float inWatch )
{
    if( !HasMember( inMember ) || !m_members[inMember].Group )
    {
        return;
    }
    Member& member = m_members[inMember];
    Transform& group = member.Group->GetComponent<Transform>();
    const glm::quat toMember = glm::inverse( group.GetWorldRotation().InternalQuat );
    Member::HeldHand& hand = member.Held[std::clamp( inSide, 0, 1 )];
    hand.Shown = true;
    hand.Target = group.InverseTransformPoint( inWorldAt ).InternalVector;
    hand.Palm = toMember * ( inWorldTurn * glm::vec3( 0.f, -1.f, 0.f ) );
    hand.Fingers = toMember * ( inWorldTurn * glm::vec3( 0.f, 0.f, 1.f ) );
    hand.Grip = std::clamp( inGrip, 0.f, 1.f );
    hand.Watch = std::clamp( inWatch, 0.f, 1.f );
}


void Band::ApplyHolds( Member& ioMember, float inDeltaTime, bool inSnap )
{
    constexpr float kTake = 0.45f;      // seconds for a hand to go over to a hold, or come off one
    constexpr float kFollow = 14.f;     // how tightly it keeps to a hold that moves (and crosses to the next)
    const float step = std::clamp( inDeltaTime, 0.f, 0.1f );
    bool any = false;
    for( Member::HeldHand& hand : ioMember.Held )
    {
        // Torn away (SetPull) or in the air, a hand is on nothing.
        const bool held = hand.Shown && m_stripped < 0.f && m_air < 0.5f;
        if( held )
        {
            hand.At = inSnap || hand.Weight <= 0.f ? hand.Target : hand.At + ( hand.Target - hand.At ) * ( 1.f - std::exp( -step * kFollow ) );
        }
        const float goal = held ? 1.f : 0.f;
        hand.Weight = inSnap ? goal : goal > hand.Weight ? std::min( hand.Weight + step / kTake, goal ) : std::max( hand.Weight - step / kTake, goal );
        any = any || hand.Weight > 0.f;
    }
    if( !any )
    {
        return;
    }
    Performer::Pose& pose = ioMember.Pose;
    float watch = 0.f;
    glm::vec3 watched( 0.f );
    for( int side = 0; side < 2; ++side )
    {
        const Member::HeldHand& hand = ioMember.Held[side];
        if( hand.Weight <= 0.f )
        {
            continue;
        }
        // From where the hand was (the pose as applied) over to the hold.
        const float over = VenueTiming::Smooth( hand.Weight );
        const glm::vec3 loose = ioMember.Body.Hand( side );
        Performer::Arm& arm = pose.Arms[side];
        arm.Reach = true;
        arm.Target = loose + ( hand.At - loose ) * over;
        arm.Pole = glm::vec3( side == 0 ? -1.f : 1.f, -1.f, -0.5f );
        if( over > 0.5f )
        {
            arm.Palm = hand.Palm;
            arm.Fingers = hand.Fingers;
            arm.Grip = hand.Grip;
        }
        if( hand.Watch * over > watch )
        {
            watch = hand.Watch * over;
            watched = hand.At;
        }
    }
    if( watch > 0.f )
    {
        // The head turns to what the hand is on.
        const glm::vec3 to = watched - ioMember.Body.HeadCentre();
        const float turn = std::clamp( std::atan2( to.x, std::max( to.z, 0.05f ) ) / kDeg, -70.f, 70.f );
        const float down = std::clamp( std::atan2( -to.y, std::sqrt( to.x * to.x + to.z * to.z ) ) / kDeg, -40.f, 58.f );
        pose.HeadTurn += ( turn - pose.HeadTurn ) * watch;
        pose.Nod += ( down - pose.Lean - pose.Nod ) * watch;
    }
    ioMember.Body.Apply( pose );
}


void Band::CarryPose( const Member& inMember, Performer::Pose& ioPose ) const
{
    // (Under a story pose SetStoryState places the group with the whole throw instead.)
    if( m_storied || !inMember.Carried || !inMember.Planted || ioPose.Seated || ioPose.Kneeling )
    {
        return;
    }
    ioPose.Thrown += inMember.Thrown;
    ioPose.Lean += inMember.ThrownLean;
    ioPose.Side += inMember.ThrownSide;
}


void Band::SetPull( const Vector3& inWorldPoint, float inStrippedSeconds, float inKitSeconds, float inKitDecaySeconds )
{
    m_pullWorld = inWorldPoint;
    m_pull = m_stage ? m_stage->InverseTransformPoint( inWorldPoint ).InternalVector : inWorldPoint.InternalVector;
    m_stripped = inStrippedSeconds;
    m_kitTaken = inKitSeconds;
    m_kitDecay = inKitDecaySeconds;
}


Band::KitTimes Band::KitGone( double inSeconds ) const
{
    KitTimes gone;
    gone.fill( -1e6f );
    // Taken (band_kit_taken): everything on its own count from the flag.
    if( m_kitTaken >= 0.f )
    {
        for( int i = 0; i < 10; ++i )
        {
            gone[i] = m_kitTaken - kKitSnap[i];
        }
        gone[kKitHardware] = m_kitTaken - kHardwareSnap;
        gone[kKitUnseated] = m_kitTaken - kKitUnseat;
        gone[kKitSticks] = m_kitTaken - kStickSnap[0];
        gone[kKitSticks + 1] = m_kitTaken - kStickSnap[1];
    }
    if( m_kitDecay < 0.f )
    {
        return gone;
    }
    // Decaying (band_kit_decays): a piece is torn off as its last note of the song has been
    // played, so the drummer plays a kit with less and less of it there. What had nothing left
    // to play when the flag landed goes first, a piece at a time from a moment after it. The
    // stands and the throne go after the last piece, and the sticks after those. Whichever of
    // the two flags has a thing go sooner, it goes then.
    const float now = static_cast<float>( inSeconds );
    const float landed = now - m_kitDecay;
    float idle = landed + kDecayFirst;
    float lastLeft = landed + kTornStrain;
    std::array<float, 10> leaves;
    leaves.fill( 1e9f );
    for( int piece : kDecayOrder )
    {
        float at = m_kitLast[piece] + kDecayAfterNote;
        if( at <= idle )
        {
            // (Only pieces the kit has: one that is not there holds nobody up.)
            at = idle;
            if( m_kit[piece].Entity )
            {
                idle += kDecayApart;
            }
        }
        leaves[piece] = at;
        lastLeft = std::max( lastLeft, at );
    }
    leaves[static_cast<int>( Piece::HiHatPedal )] = leaves[static_cast<int>( Piece::HiHat )];
    for( int i = 0; i < 10; ++i )
    {
        gone[i] = std::max( gone[i], now - leaves[i] );
    }
    gone[kKitHardware] = std::max( gone[kKitHardware], now - ( lastLeft + kDecayHardware ) );
    gone[kKitUnseated] = std::max( gone[kKitUnseated], now - ( lastLeft + kDecayHardware ) );
    for( int side = 0; side < 2; ++side )
    {
        gone[kKitSticks + side] = std::max( gone[kKitSticks + side], now - ( lastLeft + kDecaySticks[side] ) );
    }
    return gone;
}


float Band::StripSnap( int inMember )
{
    // After the amps, wedges and stands (which go in the first second): the singer's mic, the
    // guitar, the keys, and the bass last.
    switch( inMember )
    {
    case VenueData::Vocals: return 1.6f;
    case VenueData::Guitar: return 2.f;
    case VenueData::Keys: return 2.3f;
    case VenueData::Bass: return 2.6f;
    default: return 1.8f;
    }
}


bool Band::Torn( Transform& inParent, float inSince, float inSnap, float inSeed, glm::vec3& ioPosition, glm::quat& ioRotation, float& outScale, float* outStrain, float inLinger ) const
{
    if( outStrain )
    {
        *outStrain = 0.f;
    }
    if( inSince < 0.f )
    {
        return false;
    }
    // It strains for most of a second before it goes.
    constexpr float kStrain = kTornStrain;
    constexpr float kGive = 0.24f;      // metres it is dragged before it lets go
    const float strain = std::clamp( ( inSince - ( inSnap - kStrain ) ) / kStrain, 0.f, 1.f );
    if( strain <= 0.f )
    {
        return false;
    }
    glm::vec3 to = inParent.InverseTransformPoint( m_pullWorld ).InternalVector - ioPosition;
    const float distance = glm::length( to );
    if( distance < 1e-3f || distance > 1e5f )
    {
        return false;
    }
    to /= distance;
    if( inSince < inSnap )
    {
        // Still held: dragged toward it, shaking harder until it goes.
        const float pull = strain * strain;
        const glm::vec3 shake( std::sin( inSince * 47.f + inSeed * 9.f ), std::sin( inSince * 53.f + inSeed * 5.f ), std::sin( inSince * 41.f + inSeed * 3.f ) );
        ioPosition += to * ( kGive * pull ) + shake * ( 0.025f * pull );
        ioRotation = glm::angleAxis( 0.12f * pull * std::sin( inSince * 31.f + inSeed ), glm::normalize( glm::vec3( 0.3f, 0.2f, 1.f ) ) ) * ioRotation;
        if( outStrain )
        {
            *outStrain = pull;
        }
        return false;
    }
    // Gone: slowly for an instant, then away down the line, tumbling, to nothing.
    const float wild = inSeed * 7.31f - std::floor( inSeed * 7.31f );
    const float flight = ( 1.3f + 0.7f * wild ) * inLinger;
    const float gone = inSince - inSnap;
    const float u = std::min( gone / flight, 1.f );
    const float reach = std::min( distance * 0.97f, 170.f );
    ioPosition += to * ( kGive + reach * ( 0.03f * u + 0.97f * std::pow( u, 2.6f ) ) );
    const glm::vec3 axis = glm::normalize( glm::vec3( std::sin( inSeed * 7.f ), std::cos( inSeed * 11.f ), std::sin( inSeed * 13.f + 1.f ) ) + glm::vec3( 0.f, 0.f, 0.01f ) );
    ioRotation = glm::angleAxis( ( 5.f + 7.f * wild ) * gone, axis ) * ioRotation;
    outScale = u >= 1.f ? 0.001f : std::max( 1.f - VenueTiming::Smooth( ( u - 0.55f ) / 0.45f ), 0.001f );
    return true;
}


void Band::EmptyHand( const Member& inMember, int inIndex, int inSide, float inSince, Performer::Arm& outArm ) const
{
    const float t = m_poseSeconds;
    const float phase = inMember.Phase + static_cast<float>( inSide ) * 2.1f;
    // Weightless: out from the body, drifting.
    float raise = 30.f + 14.f * std::sin( t * 0.5f + phase );
    float spread = 40.f + 12.f * std::sin( t * 0.37f + phase * 1.7f );
    float elbow = 36.f + 16.f * std::sin( t * 0.43f + phase * 0.6f );
    // The tumble: flailing at nothing.
    const float tumble = std::clamp( m_fall - m_dive, 0.f, 1.f );
    raise += ( 95.f + 70.f * std::sin( t * 5.1f + phase * 3.f ) - raise ) * tumble;
    spread += ( 45.f + 30.f * std::sin( t * 4.3f + phase ) - spread ) * tumble;
    elbow += ( 55.f + 40.f * std::sin( t * 6.2f + phase * 2.f ) - elbow ) * tumble;
    // The dive: swept back along the body and lifted off it, or stretched out ahead, each their
    // own way, fluttering in the rush.
    const float flutter = std::sin( t * 9.f + phase * 4.f );
    const bool ahead = inIndex == VenueData::Bass || ( inIndex == VenueData::Vocals && inSide == 0 );
    const float diveRaise = ahead ? 166.f + 4.f * flutter : -30.f + 6.f * flutter - ( inIndex == VenueData::Guitar ? 8.f : 0.f );
    const float diveSpread = ahead ? 9.f + 3.f * flutter : 22.f + 5.f * flutter;
    const float diveElbow = ahead ? 8.f : 10.f + 4.f * flutter;
    raise += ( diveRaise - raise ) * m_dive;
    spread += ( diveSpread - spread ) * m_dive;
    elbow += ( diveElbow - elbow ) * m_dive;
    // The instant after: the arm thrown out after what was torn from it, the fingers still open.
    const float after = std::exp( -std::max( inSince, 0.f ) / 0.3f );
    raise += ( 118.f - raise ) * after;
    spread += ( 20.f - spread ) * after;
    elbow += ( 6.f - elbow ) * after;
    outArm = Performer::Arm();
    outArm.Raise = raise;
    outArm.Spread = spread;
    outArm.Elbow = std::max( elbow, 0.f );
    outArm.Grip = 0.08f + 0.2f * tumble;
}


void Band::FloatPose( const Member& inMember, Performer::Pose& ioPose ) const
{
    const float aloft = m_aloft;
    if( aloft <= 0.f || ioPose.Seated || ioPose.Kneeling )
    {
        return;
    }
    // Nowhere to walk to and nothing to push off: no steps, and the knees don't dip on the beat.
    ioPose.Offset *= 1.f - aloft;
    ioPose.Crouch *= 1.f - 0.8f * aloft;
    const float t = m_poseSeconds;
    for( int side = 0; side < 2; ++side )
    {
        const float s = side == 0 ? -1.f : 1.f;
        Performer::Leg& leg = ioPose.Legs[side];
        // A lazy tread, each foot on its own slow loop and the two out of step: the legs hang
        // long, a knee coming up only as its foot swings forward, then back down straight,
        // drifting in and out a little.
        const float phase = inMember.Phase * 2.3f + static_cast<float>( side ) * 2.4f;
        const float tread = std::sin( t * 1.1f + phase );
        const float lift = std::max( std::sin( t * 1.1f + phase + 0.6f ), 0.f );
        const float drift = std::sin( t * 0.37f + phase * 1.7f );
        const glm::vec3 planted = glm::vec3( s * ( 0.1f + 0.78f * std::sin( leg.Spread * kDeg ) ), 0.f, 0.f ) + ioPose.Offset;
        const glm::vec3 hanging( s * ( 0.13f + 0.04f * drift ), 0.12f * lift * lift, 0.02f + 0.1f * tread );
        leg.Reach = true;
        leg.Target = planted + ( hanging - planted ) * aloft;
        leg.Pole = glm::vec3( s * 0.2f, 0.f, 1.f );
        // The feet hang pointed, as they do with no weight on them.
        leg.Toe += ( 32.f + 10.f * std::sin( t * 0.6f + phase ) - leg.Toe ) * aloft;
    }
    // With nothing left to play (SetPull's stripped), the rest of the body is loose too: the back
    // arching and curling, the chest turning, the head going slowly round to look at where they are.
    if( m_stripped >= 0.f )
    {
        const float phase = inMember.Phase * 1.9f;
        ioPose.Lean += ( 9.f * std::sin( t * 0.33f + phase ) - 4.f - ioPose.Lean ) * aloft;
        ioPose.Side += ( 8.f * std::sin( t * 0.27f + phase * 1.6f ) - ioPose.Side ) * aloft;
        ioPose.Turn += ( 16.f * std::sin( t * 0.21f + phase * 0.7f ) - ioPose.Turn ) * aloft;
        ioPose.HeadTurn += ( 48.f * std::sin( t * 0.29f + phase * 2.3f ) - ioPose.HeadTurn ) * aloft;
        ioPose.Nod += ( -14.f + 16.f * std::sin( t * 0.19f + phase * 1.2f ) - ioPose.Nod ) * aloft;
        ioPose.Mouth = std::max( ioPose.Mouth, 0.25f * aloft );
    }
}


void Band::DivePose( const Member& inMember, Performer::Pose& ioPose, bool inKeepLean ) const
{
    // Down tips them over about their spots: a step away from it (the singer off working the
    // stage, a soloist out front) would swing them down through the floor or up off it.
    ioPose.Offset *= 1.f - m_down;
    FloatPose( inMember, ioPose );
    if( m_fall <= 0.f )
    {
        return;
    }
    if( m_birdForm > 0.f )
    {
        // The bird's pose is laid over the dive's, from the pose as played.
        const Performer::Pose playing = ioPose;
        DiveOnly( inMember, ioPose, inKeepLean );
        BirdBody( static_cast<int>( &inMember - m_members.data() ), playing, ioPose );
        return;
    }
    DiveOnly( inMember, ioPose, inKeepLean );
}


void Band::DiveOnly( const Member& inMember, Performer::Pose& ioPose, bool inKeepLean ) const
{
    const float dive = m_dive;
    const float tumble = m_fall - dive;
    const float phase = m_poseSeconds * 4.2f + inMember.Phase;
    const float wobble = std::sin( phase );
    ioPose.Side += 24.f * wobble * tumble;
    ioPose.Turn -= 30.f * wobble * tumble;
    ioPose.HeadTilt -= 16.f * wobble * tumble;
    ioPose.Offset *= 1.f - m_fall;
    ioPose.Crouch *= 1.f - m_fall;
    if( !inKeepLean )
    {
        ioPose.Lean += ( -10.f - ioPose.Lean ) * dive;
    }
    ioPose.Nod += ( -28.f - ioPose.Nod ) * dive;
    if( m_pulled )
    {
        // A pull's dive is at something: once the tumble is over the head comes up, as far back
        // as a neck goes, to look along the line at where they are going, the back arching after
        // it. (Sooner than the body is head first, and the drummer too, over the kit still played.)
        const float look = std::clamp( m_fall, 0.f, 1.f ) * VenueTiming::Smooth( ( m_fallSeconds - 0.7f ) / 1.6f );
        const float sway = std::sin( m_poseSeconds * 0.7f + inMember.Phase * 1.7f );
        ioPose.Nod += ( -58.f + 5.f * sway - ioPose.Nod ) * look;
        ioPose.HeadTurn += ( 10.f * std::sin( m_poseSeconds * 0.43f + inMember.Phase * 2.3f ) - ioPose.HeadTurn ) * look;
        ioPose.HeadTilt *= 1.f - 0.7f * look;
        if( !inKeepLean )
        {
            ioPose.Lean += ( -22.f - ioPose.Lean ) * look * dive;
        }
    }
    for( int side = 0; side < 2; ++side )
    {
        const float s = side == 0 ? -1.f : 1.f;
        Performer::Leg& leg = ioPose.Legs[side];
        // First scissor and fold at the hip. As the body turns head down the boots
        // stream behind it, still buffeted independently in the slipstream.
        const float tuck = 0.5f + 0.5f * s * wobble;
        const float flutter = std::sin( phase * 1.6f + side * 2.4f );
        const glm::vec3 planted = leg.Reach ? leg.Target : glm::vec3( s * ( 0.1f + 0.78f * std::sin( leg.Spread * kDeg ) ), 0.f, 0.f ) + ioPose.Offset;
        const glm::vec3 flailing( s * ( 0.18f + 0.19f * tuck ), 0.06f + 0.47f * tuck, 0.24f - 0.64f * tuck );
        const glm::vec3 trailing( s * ( 0.15f + 0.04f * flutter ), 0.11f + 0.08f * flutter, -0.21f - 0.12f * flutter );
        leg.Reach = true;
        leg.Target = planted + ( flailing - planted ) * tumble + ( trailing - planted ) * dive;
        leg.Pole = glm::vec3( s * 0.35f, 0.f, 1.f );
        leg.Toe += ( 32.f + 15.f * flutter - leg.Toe ) * m_fall;
    }
}


void Band::SetBird( bool inBird, int inShape, float inSeconds )
{
    m_bird = inBird;
    m_birdSeconds = inSeconds;
    m_birdShape = std::clamp( inShape, 0, kBirdShapeCount - 1 );
}


int Band::BirdShapeNamed( const std::string& inName )
{
    for( int shape = 0; shape < kBirdShapeCount; ++shape )
    {
        if( inName == kBirdShapes[shape].Name )
        {
            return shape;
        }
    }
    return -1;
}


bool Band::BirdSeat( int inIndex, glm::vec3& outPosition, glm::quat& outRotation ) const
{
    outPosition = glm::vec3( 0.f );
    outRotation = glm::quat( 1.f, 0.f, 0.f, 0.f );
    const BirdShape& shape = kBirdShapes[m_birdShape];
    const float sweep = shape.Sweep * kDeg;
    // Along the body from the feet to the head: in toward what they hold, the wings lying back
    // from it by the shape's sweep, the tail straight back from the throne.
    const BirdHold* hold = nullptr;
    glm::vec3 along = kZ;
    switch( inIndex )
    {
    case VenueData::Drums:
        return true;
    case VenueData::Guitar:
        hold = &kRideHold;
        along = glm::vec3( -std::cos( sweep ), 0.f, std::sin( sweep ) );
        break;
    case VenueData::Bass:
        hold = &kHiHatHold;
        along = glm::vec3( std::cos( sweep ), 0.f, std::sin( sweep ) );
        break;
    case VenueData::Vocals:
        hold = &kThroneHold;
        break;
    default:
        return false;
    }
    // Lying along the kit's floor (the wings rising toward their tips), facing it or its top,
    // the shoulders a little short of an arm's length from the upright they hold.
    if( inIndex != VenueData::Vocals )
    {
        const float rise = shape.Dihedral * kDeg;
        along = glm::vec3( along.x * std::cos( rise ), -std::sin( rise ), along.z * std::cos( rise ) );
    }
    const glm::vec3 facing = shape.Prone ? -kY : kY;
    const glm::vec3 front = glm::normalize( facing - along * glm::dot( facing, along ) );
    outRotation = glm::quat_cast( glm::mat3( glm::cross( along, front ), along, front ) );
    const glm::vec3 grip( hold->Post.x, 0.5f * ( hold->Low + hold->High ), hold->Post.z );
    outPosition = grip - along * ( kBirdPalm + kHoldReach + kShoulderHeight );
    return true;
}


void Band::PlaceBird( int inIndex )
{
    Member& member = m_members[inIndex];
    const Member& drummer = m_members[VenueData::Drums];
    glm::vec3 seat;
    glm::quat turn;
    if( !member.Group || !drummer.Present || !BirdSeat( inIndex, seat, turn ) )
    {
        return;
    }
    // The nose comes down over the middle of the band's spots.
    glm::vec3 nose( 0.f );
    float floor = 1e9f;
    int count = 0;
    for( const Member& other : m_members )
    {
        if( other.Present )
        {
            nose += other.Spot.InternalVector;
            floor = std::min( floor, other.Spot.y );
            ++count;
        }
    }
    nose /= static_cast<float>( std::max( count, 1 ) );
    nose.y = floor + kNoseHeight;
    // The whole shape rides the air as one, rocking a little.
    const float t = m_fallSeconds;
    const BirdShape& shape = kBirdShapes[m_birdShape];
    const glm::quat frame = Axis( drummer.Yaw, kY ) * Axis( shape.Pitch + 3.5f * std::sin( t * 0.45f ), kX ) * Axis( 4.f * std::cos( t * 0.38f ), kZ );
    const glm::vec3 origin = nose + glm::vec3( 0.12f * std::sin( t * 0.31f ), 0.2f * std::sin( t * 0.7f ), 0.f ) - frame * kKickFront;
    const float form = m_birdForm;
    const auto toward = [form]( Transform& ioTransform, const glm::vec3& inPosition, const glm::quat& inRotation ) {
        const glm::vec3 from = ioTransform.GetPosition().InternalVector;
        const glm::quat fromTurn = ioTransform.GetRotation().InternalQuat;
        ioTransform.SetPosition( Vector3( glm::mix( from, inPosition, form ) ) );
        ioTransform.SetRotation( Quaternion( glm::slerp( fromTurn, inRotation, form ) ) );
    };
    toward( member.Group->GetComponent<Transform>(), origin + frame * seat, frame * turn );
    if( inIndex == VenueData::Drums && member.Backline )
    {
        toward( member.Backline->GetComponent<Transform>(), origin, frame );
    }
}


void Band::BirdBody( int inIndex, const Performer::Pose& inPlaying, Performer::Pose& ioPose ) const
{
    const float form = m_birdForm;
    const auto mixLeg = [form]( Performer::Leg& ioLeg, const Performer::Leg& inTo ) {
        const glm::vec3 from = ioLeg.Reach ? ioLeg.Target : inTo.Target;
        ioLeg.Reach = ioLeg.Reach || inTo.Reach;
        ioLeg.Target = glm::mix( from, inTo.Target, form );
        ioLeg.Pole = glm::mix( ioLeg.Pole, inTo.Pole, form );
        ioLeg.Toe += ( inTo.Toe - ioLeg.Toe ) * form;
    };
    if( inIndex == VenueData::Drums )
    {
        // Still playing it: the feet stay on the pedals that the dive would have them leave.
        for( int side = 0; side < 2; ++side )
        {
            mixLeg( ioPose.Legs[side], inPlaying.Legs[side] );
        }
        return;
    }
    if( inIndex != VenueData::Guitar && inIndex != VenueData::Bass && inIndex != VenueData::Vocals )
    {
        return;
    }
    // Stretched out straight from the hands, the back a little arched, braced, the head up to
    // see what's coming (or the chin tucked, on their backs); the legs spread in the plane of
    // the shape (the wing's tip, the tail's fork), the toes pointed and each foot shaking in the
    // wind on its own.
    const BirdShape& shape = kBirdShapes[m_birdShape];
    const float spread = inIndex == VenueData::Vocals ? shape.TailLegs : shape.WingLegs;
    const float t = m_poseSeconds;
    const float phase = m_members[inIndex].Phase;
    Performer::Pose bird = ioPose;
    bird.Offset = glm::vec3( 0.f );
    bird.Thrown = glm::vec3( 0.f );
    bird.Crouch = 0.f;
    bird.Bow = 0.f;
    bird.Lean = -6.f;
    bird.Side = 0.f;
    bird.Turn = 0.f;
    bird.Nod = shape.Nod;
    bird.HeadTurn = 0.f;
    bird.HeadTilt = 0.f;
    for( int side = 0; side < 2; ++side )
    {
        const float s = side == 0 ? -1.f : 1.f;
        const float flutter = std::sin( t * 7.3f + phase + static_cast<float>( side ) * 1.9f );
        const float angle = ( spread + 2.5f * flutter ) * kDeg;
        Performer::Leg& leg = bird.Legs[side];
        leg.Reach = true;
        leg.Target = glm::vec3( s * 0.1f, 0.95f, 0.f ) + glm::vec3( s * std::sin( angle ), -std::cos( angle ), 0.02f * flutter ) * 0.92f;
        leg.Pole = glm::vec3( s * 0.15f, 0.f, 1.f );
        leg.Toe = 48.f + 6.f * flutter;
    }
    const auto lerp = [form]( float& ioValue, float inTo ) { ioValue += ( inTo - ioValue ) * form; };
    ioPose.Offset = glm::mix( ioPose.Offset, bird.Offset, form );
    ioPose.Thrown = glm::mix( ioPose.Thrown, bird.Thrown, form );
    lerp( ioPose.Crouch, bird.Crouch );
    lerp( ioPose.Bow, bird.Bow );
    lerp( ioPose.Lean, bird.Lean );
    lerp( ioPose.Side, bird.Side );
    lerp( ioPose.Turn, bird.Turn );
    lerp( ioPose.Nod, bird.Nod );
    lerp( ioPose.HeadTurn, bird.HeadTurn );
    lerp( ioPose.HeadTilt, bird.HeadTilt );
    for( int side = 0; side < 2; ++side )
    {
        mixLeg( ioPose.Legs[side], bird.Legs[side] );
    }
}


void Band::BirdHands( Member& ioMember, int inIndex, Performer::Pose& ioPose, double inSeconds ) const
{
    const BirdHold* hold = inIndex == VenueData::Guitar ? &kRideHold : inIndex == VenueData::Bass ? &kHiHatHold : inIndex == VenueData::Vocals ? &kThroneHold : nullptr;
    const Member& drummer = m_members[VenueData::Drums];
    if( m_birdForm <= 0.f || !hold || !ioMember.Group || !drummer.Present || !drummer.Backline )
    {
        return;
    }
    // The hands go for it as they come in, and close on it.
    const float reach = VenueTiming::Smooth( ( m_birdForm - 0.3f ) / 0.6f );
    if( reach <= 0.f )
    {
        return;
    }
    // The upright, in the member's own space (as the kit and they were last placed).
    const Transform& group = ioMember.Group->GetComponent<Transform>();
    const Transform& kit = drummer.Backline->GetComponent<Transform>();
    const glm::quat into = glm::conjugate( group.GetRotation().InternalQuat );
    const glm::quat kitTurn = kit.GetRotation().InternalQuat;
    const glm::vec3 kitAt = kit.GetPosition().InternalVector;
    const glm::vec3 groupAt = group.GetPosition().InternalVector;
    const glm::vec3 axis = glm::normalize( into * ( kitTurn * kY ) );
    for( int side = 0; side < 2; ++side )
    {
        // The left hand higher up it, the right lower: round it from the side their shoulder is
        // on, the palm against it and the fingers wrapped round.
        const glm::vec3 post = into * ( kitAt + kitTurn * glm::vec3( hold->Post.x, side == 0 ? hold->High : hold->Low, hold->Post.z ) - groupAt );
        glm::vec3 out = ioMember.Body.Shoulder( side ) - post;
        out -= axis * glm::dot( out, axis );
        out = glm::dot( out, out ) > 1e-6f ? glm::normalize( out ) : -kY;
        Performer::Arm& arm = ioPose.Arms[side];
        const glm::vec3 from = arm.Reach ? arm.Target : ioMember.Body.Hand( side );
        const glm::vec3 fingers = ( side == 0 ? 1.f : -1.f ) * glm::cross( axis, out );
        arm.Reach = true;
        arm.ClearTorso = false;
        arm.Target = glm::mix( from, post + out * kBirdPalm, reach );
        arm.Pole = glm::mix( arm.Pole, glm::vec3( side == 0 ? -1.f : 1.f, 0.f, 0.35f ), reach );
        arm.Fingers = glm::dot( arm.Fingers, arm.Fingers ) > 1e-6f ? glm::normalize( glm::mix( arm.Fingers, fingers, reach ) ) : fingers;
        arm.Palm = glm::dot( arm.Palm, arm.Palm ) > 1e-6f ? glm::normalize( glm::mix( arm.Palm, -out, reach ) ) : -out;
        arm.Grip += ( 0.72f - arm.Grip ) * reach;
    }
    static const bool kDebug = CommandLine::Has( "--band-debug" );
    if( kDebug && int( inSeconds * 2.0 ) != int( m_lastSeconds * 2.0 ) )
    {
        // Where the hands got to last time, against where they were sent.
        BRUH_FMT( "Bird %s t=%.2f form %.2f: left hand %.3f m off, right %.3f m off its hold", VenueData::MemberName( inIndex ), inSeconds, m_birdForm,
            glm::distance( ioMember.Body.Hand( 0 ), ioPose.Arms[0].Target ), glm::distance( ioMember.Body.Hand( 1 ), ioPose.Arms[1].Target ) );
    }
}


void Band::BirdClearance( double inSeconds ) const
{
    // Each member as capsules in stage space: the head, the trunk, the upper arms and forearms
    // (and the drummer's sticks), each with a rough thickness.
    struct Capsule
    {
        int Member;
        const char* Part;
        glm::vec3 A;
        glm::vec3 B;
        float Radius;
    };
    std::vector<Capsule> parts;
    for( int index = 0; index < VenueData::MemberCount; ++index )
    {
        const Member& member = m_members[index];
        if( !member.Present || !member.Group )
        {
            continue;
        }
        const Transform& group = member.Group->GetComponent<Transform>();
        const glm::quat turn = group.GetRotation().InternalQuat;
        const glm::vec3 at = group.GetPosition().InternalVector;
        const auto stage = [&]( const glm::vec3& inPoint ) { return at + turn * inPoint; };
        const Performer& body = member.Body;
        parts.push_back( { index, "head", stage( body.HeadCentre() ), stage( body.HeadCentre() ), 0.12f } );
        parts.push_back( { index, "trunk", stage( body.SpineBase() ), stage( body.Chest() ), 0.15f } );
        for( int side = 0; side < 2; ++side )
        {
            parts.push_back( { index, side == 0 ? "left upper arm" : "right upper arm", stage( body.Shoulder( side ) ), stage( body.Elbow( side ) ), 0.05f } );
            parts.push_back( { index, side == 0 ? "left forearm" : "right forearm", stage( body.Elbow( side ) ), stage( body.Hand( side ) ), 0.045f } );
            if( index == VenueData::Drums && member.Sticks[side] )
            {
                const Transform& stick = member.Sticks[side]->GetComponent<Transform>();
                const glm::vec3 middle = stage( stick.GetPosition().InternalVector );
                const glm::vec3 along = turn * ( stick.GetRotation().InternalQuat * kY ) * ( 0.5f * kStickLength );
                parts.push_back( { index, side == 0 ? "left stick" : "right stick", middle - along, middle + along, 0.015f } );
            }
        }
    }
    float worst = 1e9f;
    const Capsule* worstA = nullptr;
    const Capsule* worstB = nullptr;
    for( size_t i = 0; i < parts.size(); ++i )
    {
        for( size_t j = i + 1; j < parts.size(); ++j )
        {
            if( parts[i].Member == parts[j].Member )
            {
                continue;
            }
            const float gap = Between( parts[i].A, parts[i].B, parts[j].A, parts[j].B ) - parts[i].Radius - parts[j].Radius;
            if( gap < worst )
            {
                worst = gap;
                worstA = &parts[i];
                worstB = &parts[j];
            }
        }
    }
    if( worstA && worstB )
    {
        BRUH_FMT( "Bird clearance t=%.1f: nearest %.3f m, %s's %s to %s's %s", inSeconds, worst, VenueData::MemberName( worstA->Member ), worstA->Part,
            VenueData::MemberName( worstB->Member ), worstB->Part );
    }
}


bool Band::KeyHandAt( const std::vector<VenueData::SpanData>& inKeys, double inSeconds, float& outKey, float& outPress )
{
    outKey = 0.f;
    outPress = 0.f;
    if( inKeys.empty() )
    {
        return false;
    }
    // A chord: the keys struck together (each within 10 ms of the one before), their middle and
    // last release.
    constexpr float kChord = 0.01f;
    const auto chordAt = [&inKeys]( size_t inFirst, float& outMiddle, float& outEnd ) {
        float sum = 0.f;
        int count = 0;
        outEnd = inKeys[inFirst].m_end;
        for( size_t i = inFirst; i < inKeys.size() && ( i == inFirst || inKeys[i].m_start - inKeys[i - 1].m_start < kChord ); ++i )
        {
            sum += static_cast<float>( inKeys[i].m_member );
            outEnd = std::max( outEnd, inKeys[i].m_end );
            ++count;
        }
        outMiddle = sum / static_cast<float>( std::max( 1, count ) );
    };
    const float t = static_cast<float>( inSeconds );
    const size_t after = static_cast<size_t>( std::upper_bound( inKeys.begin(), inKeys.end(), t, []( float time, const VenueData::SpanData& s ) { return time < s.m_start; } ) - inKeys.begin() );
    float end = 0.f;
    if( after == 0 )
    {
        // Before the first chord the hand waits over it.
        chordAt( 0, outKey, end );
        return true;
    }
    size_t first = after - 1;
    while( first > 0 && inKeys[first].m_start - inKeys[first - 1].m_start < kChord )
    {
        --first;
    }
    chordAt( first, outKey, end );
    const float start = inKeys[first].m_start;
    // Down fast on the strike, held while the chord is, up over a moment after.
    outPress = t < end ? VenueTiming::Smooth( ( t - start ) / 0.03f ) : 1.f - VenueTiming::Smooth( ( t - end ) / 0.06f );
    if( after < inKeys.size() )
    {
        // Glide to the next chord over the 0.15 s before it (less when it comes sooner).
        float next = 0.f;
        float nextEnd = 0.f;
        chordAt( after, next, nextEnd );
        const float arrive = inKeys[after].m_start;
        const float leave = std::max( start + 0.03f, arrive - 0.15f );
        if( t > leave && arrive > leave )
        {
            outKey += ( next - outKey ) * VenueTiming::Smooth( ( t - leave ) / ( arrive - leave ) );
        }
    }
    return true;
}


void Band::UpdateKeys( Member& ioMember, double inSeconds, double inBeat, float inEnergy )
{
    Performer::Pose& pose = ioMember.Pose;
    pose = Performer::Pose();
    const float pulse = Pulse( inBeat );
    const std::string state = StateOf( VenueData::Keys, inSeconds );
    const bool idle = state == "idle" || state == "idle_realtime";
    pose.Lean = 14.f;
    pose.Nod = ( idle ? 2.f : 12.f ) * pulse;
    pose.Crouch = 0.03f * pulse;
    int count = 0;
    const float press = idle ? 0.f : std::fabs( StrumPhase( ioMember, inSeconds, count ) );
    // The chart's keys when it has them (PART KEYS_ANIM_LH / _RH): C3 to C5 across the keybed,
    // the hands kept a hand's width apart.
    std::array<float, 2> handX{};
    std::array<float, 2> handPress{};
    bool charted = false;
    for( int side = 0; side < 2; ++side )
    {
        float key = 0.f;
        if( KeyHandAt( ioMember.KeyHands[side], inSeconds, key, handPress[side] ) )
        {
            handX[side] = -0.42f + 0.8f * key / static_cast<float>( VenueData::kKeysRange - 1 );
            charted = true;
        }
        else
        {
            handX[side] = ( side == 0 ? -0.28f : 0.24f ) + 0.15f * std::sin( static_cast<float>( count ) * 0.7f + side * 2.f );
            handPress[side] = press;
        }
    }
    if( charted && handX[1] - handX[0] < 0.12f )
    {
        const float middle = ( handX[0] + handX[1] ) * 0.5f;
        handX[0] = middle - 0.06f;
        handX[1] = middle + 0.06f;
    }
    for( int side = 0; side < 2; ++side )
    {
        Performer::Arm& arm = pose.Arms[side];
        arm.Reach = true;
        arm.Target = glm::vec3( handX[side], 1.0f - 0.025f * handPress[side], 0.36f );
        arm.Pole = glm::vec3( side == 0 ? -1.f : 1.f, -1.f, -0.4f );
        // Palms over the keys, the fingers hanging onto them.
        arm.Fingers = kZ;
        arm.Palm = -kY;
        arm.Grip = 0.3f;
    }
    CarryPose( ioMember, pose );
    DivePose( ioMember, pose, true );
    // Stripped (SetPull): the keyboard is torn off its stand and the hands are empty.
    if( ioMember.Keyboard && ioMember.Backline )
    {
        glm::vec3 at( 0.f );
        glm::quat turned( 1.f, 0.f, 0.f, 0.f );
        float size = 1.f;
        const float snap = StripSnap( VenueData::Keys );
        if( Torn( ioMember.Backline->GetComponent<Transform>(), m_stripped, snap, ioMember.Phase + 0.6f, at, turned, size ) )
        {
            for( int side = 0; side < 2; ++side )
            {
                EmptyHand( ioMember, VenueData::Keys, side, m_stripped - snap, pose.Arms[side] );
            }
        }
        Transform& keyboard = ioMember.Keyboard->GetComponent<Transform>();
        keyboard.SetPosition( Vector3( at ) );
        keyboard.SetRotation( Quaternion( turned ) );
        keyboard.SetScale( Vector3( size, size, size ) );
    }
    ioMember.Body.Apply( pose );
    (void)inEnergy;
}


void Band::Update( double inSeconds, float inDeltaTime, float inCrowdEnergy )
{
    if( !m_stage )
    {
        return;
    }
    double beat = 0.0;
    int measureBeat = 0;
    VenueTiming::BeatAt( m_beats, m_bpm, inSeconds, beat, measureBeat );
    m_poseSeconds = static_cast<float>( inSeconds );
    for( int index = 0; index < VenueData::MemberCount; ++index )
    {
        Member& member = m_members[index];
        if( !member.Present )
        {
            continue;
        }
        // Restore the floor stand after a belt, including seeks straight to a break or the finale.
        if( index == VenueData::Vocals && member.MicStand && m_air == 0.f && m_stripped < 0.f )
        {
            Transform& stand = member.MicStand->GetComponent<Transform>();
            stand.SetRotation( Vector3( 0.f, 0.f, 0.f ) );
            stand.SetScale( Vector3( 1.f, 1.f, 1.f ) );
        }
        if( inSeconds > m_endTime && index != VenueData::Drums && m_stripped < 0.f )
        {
            // The song's over: arms up to the crowd, a bounce on the spot.
            Performer::Pose& pose = member.Pose;
            pose = Performer::Pose();
            const float since = static_cast<float>( inSeconds ) - m_endTime;
            pose.Offset.y = 0.12f * std::fabs( std::sin( since * 4.f + member.Phase ) ) * std::exp( -since * 0.3f );
            pose.Arms[0].Raise = pose.Arms[1].Raise = 160.f;
            pose.Arms[0].Spread = pose.Arms[1].Spread = 25.f + 10.f * std::sin( since * 3.f );
            pose.Nod = -10.f;
            member.Body.Apply( pose );
            if( member.Instrument && index != VenueData::Vocals )
            {
                const glm::quat spine = member.Body.SpineRotation();
                glm::vec3 position = member.Body.SpineBase() + spine * ( index == VenueData::Bass ? kBassHang : kGuitarHang );
                glm::quat rotation = spine * Axis( -10.f, kZ );
                if( index == VenueData::Guitar || index == VenueData::Bass )
                {
                    SwingInstrument( member, pose.Offset, position, rotation, inDeltaTime );
                }
                Puppet::PlacePiece( member.Instrument, position, rotation );
            }
            continue;
        }
        // A soloist walks out front and back over a moment (snapped on a seek).
        const float solo = StateOf( index, inSeconds ) == "play_solo" ? 1.f : 0.f;
        const bool seeked = std::fabs( inSeconds - m_lastSeconds ) > 0.5;
        if( seeked )
        {
            member.GuitarHung = false;
        }
        member.Solo = seeked ? solo : member.Solo + ( solo - member.Solo ) * ( 1.f - std::exp( -std::clamp( inDeltaTime, 0.f, 0.1f ) * 3.f ) );
        switch( index )
        {
        case VenueData::Drums: UpdateDrums( member, inSeconds, beat, inCrowdEnergy, inDeltaTime ); break;
        case VenueData::Guitar:
        case VenueData::Bass: UpdateStringed( member, index, inSeconds, beat + ( index == VenueData::Bass ? 0.03 : 0.0 ), inCrowdEnergy, inDeltaTime ); break;
        case VenueData::Vocals: UpdateVocals( member, inSeconds, beat, inCrowdEnergy ); break;
        case VenueData::Keys: UpdateKeys( member, inSeconds, beat, inCrowdEnergy ); break;
        default: break;
        }
        ApplyHolds( member, inDeltaTime, seeked );
    }
    // A member can be posed multiple times for their instrument and the things they hold.
    for( Member& member : m_members )
    {
        if( member.Present ) member.Body.UpdateFur( inDeltaTime, std::fabs( inSeconds - m_lastSeconds ) > 0.5 );
    }
    // (Once a story pose has them, SetStoryState places everyone, carried or not.)
    for( int index = 0; index < VenueData::MemberCount && !m_storied; ++index )
    {
        if( m_members[index].Present && m_members[index].Carried )
        {
            PlaceCarried( index );
        }
    }
    static const bool kBirdDebug = CommandLine::Has( "--band-debug" );
    if( kBirdDebug && m_birdForm > 0.99f && int( inSeconds ) != int( m_lastSeconds ) )
    {
        BirdClearance( inSeconds );
    }
    m_lastSeconds = inSeconds;
}


void Band::Carry( int inMember, const Vector3& inFeet, const glm::quat& inTurn, float inDeltaTime )
{
    if( !HasMember( inMember ) )
    {
        return;
    }
    Member& member = m_members[inMember];
    const glm::vec3 feet = inFeet.InternalVector;
    const glm::vec3 moved = feet - member.Spot.InternalVector;
    const float dt = std::clamp( inDeltaTime, 0.f, 0.1f );
    if( !member.Carried || dt <= 0.f || glm::length( moved ) > 0.5f )
    {
        // The first carry, a pause, or a jump (a seek, the scene put back): at rest on the spot.
        member.Jolt = glm::vec3( 0.f );
        member.JoltVelocity = glm::vec3( 0.f );
    }
    else
    {
        // The body has weight and sits on the deck through a soft spring (legs, a seat): when
        // the deck moves, the body goes on as it was going (Jolt is where it is off the spot),
        // then the spring pulls it back after the deck, overshooting a little, and the damping
        // is against the deck's own motion. Stepped finely so any frame rate rides the same.
        constexpr float kStiffness = 210.f;     // about 2.3 Hz
        constexpr float kDamping = 9.f;         // a third of critical: a bounce and a half
        const glm::vec3 deck = moved / dt;
        const int steps = std::max( 1, static_cast<int>( std::ceil( dt * 240.f ) ) );
        const float step = dt / static_cast<float>( steps );
        for( int i = 0; i < steps; ++i )
        {
            member.Jolt += ( member.JoltVelocity - deck ) * step;
            member.JoltVelocity += ( -kStiffness * member.Jolt - kDamping * ( member.JoltVelocity - deck ) ) * step;
        }
        // Thrown up off the deck but never far through it; swayed but not off their feet.
        member.Jolt.y = std::clamp( member.Jolt.y, -0.03f, 0.18f );
        const glm::vec2 sway( member.Jolt.x, member.Jolt.z );
        const float most = 0.12f;
        if( glm::length( sway ) > most )
        {
            const glm::vec2 held = sway * ( most / glm::length( sway ) );
            member.Jolt.x = held.x;
            member.Jolt.z = held.y;
        }
    }
    member.Spot = inFeet;
    member.CarryTurn = inTurn;
    member.Carried = true;
}


float Band::SeatThrow( int inIndex, glm::vec3& outJolt, glm::quat& outTip ) const
{
    // A body bounces more than the deck under it (its knees and its seat are springs of their
    // own): the spring's throw, made more of. It sways with it too: tipped toward where it has
    // been thrown (its top lags the deck's lurch), about its feet. A drummer on a throne, holding
    // sticks over a kit that stays put, rides it half as hard.
    const float give = inIndex == VenueData::Drums ? 1.1f : 2.2f;
    outJolt = m_members[inIndex].Jolt * give;
    outJolt.y = std::clamp( outJolt.y, -0.04f, 0.2f );
    const glm::vec3 sideways( outJolt.x, 0.f, outJolt.z );
    const float lean = std::min( glm::length( sideways ) * 90.f, 8.f );
    outTip = glm::quat( 1.f, 0.f, 0.f, 0.f );
    if( lean > 0.01f )
    {
        outTip = glm::angleAxis( lean * kDeg, glm::normalize( glm::cross( glm::vec3( 0.f, 1.f, 0.f ), sideways ) ) );
    }
    return lean;
}


void Band::PlaceCarried( int inIndex )
{
    Member& member = m_members[inIndex];
    if( !member.Group )
    {
        return;
    }
    const glm::quat facing = member.CarryTurn * Axis( member.Yaw, kY );
    glm::vec3 jolt;
    glm::quat tip;
    const float lean = SeatThrow( inIndex, jolt, tip );
    Transform& group = member.Group->GetComponent<Transform>();
    member.Planted = member.SeatHeight <= 0.f && inIndex != VenueData::Drums;
    if( member.Planted )
    {
        // On their feet on the deck (the guitarist on a cab's roof): the feet stay put and the
        // legs take the throw (CarryPose), the body tipping over them.
        const glm::vec3 local = glm::inverse( facing ) * jolt;
        const float most = std::max( std::fabs( local.x ), std::fabs( local.z ) );
        const float scale = most > 1e-5f ? lean / ( most * 90.f ) : 0.f;
        member.Thrown = local;
        member.ThrownLean = local.z * 90.f * scale;
        member.ThrownSide = local.x * 90.f * scale;
        group.SetPosition( member.Spot );
        group.SetRotation( Quaternion( facing ) );
    }
    else
    {
        group.SetPosition( Vector3( member.Spot.InternalVector + jolt ) );
        group.SetRotation( Quaternion( tip * facing ) );
    }
    if( member.Backline )
    {
        Transform& backline = member.Backline->GetComponent<Transform>();
        backline.SetPosition( member.Spot );
        backline.SetRotation( Quaternion( facing ) );
    }
}


bool Band::LookOf( int inMember, Performer::Look& ioLook ) const
{
    if( !HasMember( inMember ) || m_members[inMember].Model < 0 || m_members[inMember].Model >= BandRoster::BodyCount() )
    {
        return false;
    }
    const Performer::Look& cast = m_members[inMember].Body.GetLook();
    ioLook.ModelPath = cast.ModelPath;
    ioLook.TexturePath = cast.TexturePath;
    ioLook.Colors = cast.Colors;
    ioLook.Attachments = cast.Attachments;
    return true;
}


namespace
{
    // A member-space point in venue space.
    Vector3 ToVenue( const Transform* inGroup, const glm::vec3& inLocal )
    {
        if( !inGroup )
        {
            return Vector3( inLocal );
        }
        const glm::quat rotation = inGroup->GetRotation().InternalQuat;
        return Vector3( inGroup->GetPosition().InternalVector + rotation * inLocal );
    }
}


void Band::SetOutline( int inMember, bool inOn, const Vector3& inColor, float inWidth )
{
    if( HasMember( inMember ) )
    {
        m_members[inMember].Body.SetOutline( inOn, inColor, inWidth );
    }
}


Vector3 Band::HeadOf( int inMember ) const
{
    if( !HasMember( inMember ) ) return m_members[std::clamp( inMember, 0, 4 )].Spot + Vector3( 0.f, 1.6f, 0.f );
    const Member& member = m_members[inMember];
    return ToVenue( member.Group ? &member.Group->GetComponent<Transform>() : nullptr, member.Body.HeadCentre() );
}


Vector3 Band::GazeOf( int inMember ) const
{
    if( !HasMember( inMember ) ) return Vector3( 0.f, 0.f, -1.f );
    const Member& member = m_members[inMember];
    const glm::quat group = member.Group ? member.Group->GetComponent<Transform>().GetRotation().InternalQuat : glm::quat( 1.f, 0.f, 0.f, 0.f );
    return Vector3( glm::normalize( group * member.Body.HeadRotation() * glm::vec3( 0.f, 0.f, 1.f ) ) );
}


Vector3 Band::ChestOf( int inMember ) const
{
    if( !HasMember( inMember ) ) return m_members[std::clamp( inMember, 0, 4 )].Spot + Vector3( 0.f, 1.3f, 0.f );
    const Member& member = m_members[inMember];
    return ToVenue( member.Group ? &member.Group->GetComponent<Transform>() : nullptr, member.Body.Chest() );
}


Vector3 Band::HandsOf( int inMember ) const
{
    if( !HasMember( inMember ) ) return m_members[std::clamp( inMember, 0, 4 )].Spot + Vector3( 0.f, 1.f, 0.f );
    const Member& member = m_members[inMember];
    return ToVenue( member.Group ? &member.Group->GetComponent<Transform>() : nullptr, ( member.Body.Hand( 0 ) + member.Body.Hand( 1 ) ) * 0.5f );
}


Vector3 Band::FeetOf( int inMember ) const
{
    return m_members[std::clamp( inMember, 0, 4 )].Spot + Vector3( 0.f, Lift(), 0.f );
}


float Band::Lift() const
{
    // How far a story pose has the band off the floor: the drummer's height over their spot,
    // else anyone's (the drummer doesn't dive, so theirs is the steadiest).
    for( int index : { static_cast<int>( VenueData::Drums ), 0, 1, 2, 3, 4 } )
    {
        const Member& member = m_members[index];
        if( member.Present && member.Group )
        {
            // (Not the spring's bounce on a carried spot: that is the deck's, not a pose's.)
            return std::max( member.Group->GetComponent<Transform>().GetPosition().y - member.Jolt.y - member.Spot.y, 0.f );
        }
    }
    return 0.f;
}


bool Band::NeckOf( int inMember, Vector3& outHeadstock, Vector3& outBody, Vector3& outFace, Vector3& outEdge ) const
{
    if( !HasMember( inMember ) || !m_members[inMember].Instrument || m_members[inMember].StringScale <= 0.f )
    {
        return false;
    }
    // In the guitar's own space (BuildStringed) the neck runs along -x from the body, the face
    // toward +z, the neck's upper edge toward +y; taken through its world matrix, so the camera
    // sits exactly on what's drawn.
    const Member& member = m_members[inMember];
    const Matrix4& world = member.Instrument->GetComponent<Transform>().GetLocalToWorldMatrix();
    const auto at = [&]( const glm::vec3& inLocal ) { return world.TransformPoint( Vector3( inLocal ) ) - VenueLayout::kVenueOrigin; };
    outHeadstock = at( glm::vec3( 0.17f - member.StringScale - 0.14f, 0.f, 0.02f ) );
    outBody = at( glm::vec3( 0.05f, 0.f, 0.02f ) );
    outFace = at( glm::vec3( 0.f, 0.f, 1.f ) ) - at( glm::vec3( 0.f ) );
    outEdge = at( glm::vec3( 0.f, 1.f, 0.f ) ) - at( glm::vec3( 0.f ) );
    return true;
}
