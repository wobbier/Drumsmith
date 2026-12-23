#include "Venue/Performer.h"
#include "Venue/ArmReach.h"
#include "Venue/Fursuit.h"
#include "Venue/People.generated.h"
#include "Venue/Puppet.h"
#include "Venue/VenueKit.h"
#include "Venue/WindMotion.h"
#include "Animation/IKSolver.h"
#include "Components/Graphics/Mesh.h"
#include "Components/Graphics/Model.h"
#include "Components/Graphics/Outline.h"
#include "Components/Transform.h"
#include "Graphics/ModelResource.h"
#include "Graphics/Texture.h"
#include "Materials/StandardMaterial.h"
#include "Resource/ResourceCache.h"
#include "Utils/BGFXUtils.h"
#include "CLog.h"
#include "Path.h"
#include <algorithm>
#include <bimg/bimg.h>
#include <cmath>
#include <glm/mat3x3.hpp>

namespace
{
    SharedPtr<Moonlight::Texture> SuitTexture( const Performer::Look& inLook )
    {
        // UVs are constant across each face, right at a swatch centre. One texel per
        // swatch suffices. Keep this copy local to the performer, even for two foxes
        // wearing the same preset on stage.
        for( const Fursuit::Skin& skin : Fursuit::kSkins )
        {
            if( inLook.TexturePath != skin.Path ) continue;
            const auto colors = Fursuit::Customize( skin, inLook.Colors, inLook.Attachments );
            auto* image = bimg::imageAlloc( Moonlight::getDefaultAllocator(), bimg::TextureFormat::RGBA8, 4, 4, 1, 1, false, false );
            if( !image ) return nullptr;
            auto* pixel = static_cast<uint8_t*>( image->m_data );
            for( uint32_t rgb : colors )
            {
                *pixel++ = static_cast<uint8_t>( rgb >> 16 );
                *pixel++ = static_cast<uint8_t>( rgb >> 8 );
                *pixel++ = static_cast<uint8_t>( rgb );
                *pixel++ = 255;
            }
            return Moonlight::Texture::CreateFromImage( inLook.TexturePath + "#custom", image, Moonlight::WrapMode::Clamp );
        }
        return nullptr;
    }

    constexpr float kDeg = 3.14159265f / 180.f;
    // How far the hand bends from the forearm's line, degrees.
    constexpr float kWristLimit = 70.f;
    // The palm's centre under the hand bone, metres: where a mic sits in the fist.
    constexpr float kPalmDepth = 0.045f;
    // Kneeling: how high the knee joint and the ankle sit off the floor, and how far the foot is
    // laid back from standing (its sole up, the toes trailing).
    constexpr float kKneeOnFloor = 0.06f;
    constexpr float kAnkleOnFloor = 0.065f;
    constexpr float kFootLaidBack = 150.f;
    // The breastbone: how far up from the breastbone's bone (spine.002) toward the ribs' it is,
    // and how far the skin is in front of that line. Measured on the Town characters.
    constexpr float kBreastboneUp = 0.42f;
    constexpr float kBreastboneFront = 0.14f;
    // A chest gives this far and no further, metres; the belly comes up by a share of it.
    constexpr float kMostPress = 0.07f;
    constexpr float kBellyRise = 0.3f;
    // What a full compression (5 cm) does to the rest of a body: the head rolled back, the
    // arms lifted and bent as the shoulders come round, degrees.
    constexpr float kFullPress = 0.05f;
    constexpr float kRockHead = 5.f;
    constexpr float kRockArmRaise = 2.f;
    constexpr float kRockArmElbow = 5.f;

    const glm::quat kIdentity( 1.f, 0.f, 0.f, 0.f );
    const glm::vec3 kX( 1.f, 0.f, 0.f );
    const glm::vec3 kY( 0.f, 1.f, 0.f );
    const glm::vec3 kZ( 0.f, 0.f, 1.f );

    // Rigify's human: the bones posed here, in Performer::Centre and Performer::Limb order. Limbs
    // take a ".L" or ".R".
    const char* const kCentreNames[] = { "spine", "spine.001", "spine.002", "spine.003", "spine.004", "spine.005", "spine.006" };
    const char* const kLimbNames[] = {
        "shoulder", "upper_arm", "forearm", "hand",
        "f_index.01", "f_index.02", "f_index.03", "f_middle.01", "f_middle.02", "f_middle.03", "thumb.01", "thumb.02", "thumb.03",
        "thigh", "shin", "foot", "toe",
    };
    const char* const kSides[] = { ".L", ".R" };
    // Each finger bone's bend at a full fist, degrees: index, the other fingers, thumb.
    constexpr float kCurl[9] = { 70.f, 85.f, 55.f, 70.f, 85.f, 55.f, 30.f, 30.f, 25.f };

    // The index hooks around the shaft with the thumb alongside it. The remaining
    // fingers share a chain on the Town rig and close further around the butt.
    constexpr float kStickCurl[9] = { 40.f, 80.f, 55.f, 63.f, 80.f, 52.f, 8.f, 12.f, 8.f };

    glm::quat Axis( float inDegrees, const glm::vec3& inAxis )
    {
        return glm::angleAxis( inDegrees * kDeg, inAxis );
    }

    // A fraction of a rotation.
    glm::quat Part( const glm::quat& inRotation, float inFraction )
    {
        return glm::slerp( kIdentity, inRotation, inFraction );
    }

    // Whether two poses put everything but the arms (and the mouth) in the same place.
    bool SameStance( const Performer::Pose& inA, const Performer::Pose& inB )
    {
        bool same = inA.Offset == inB.Offset && inA.Thrown == inB.Thrown && inA.Crouch == inB.Crouch && inA.Bow == inB.Bow && inA.Kneeling == inB.Kneeling && inA.Lean == inB.Lean && inA.Side == inB.Side && inA.Turn == inB.Turn
            && inA.Heading == inB.Heading && inA.Nod == inB.Nod && inA.HeadTurn == inB.HeadTurn && inA.HeadTilt == inB.HeadTilt && inA.Seated == inB.Seated && inA.SeatHeight == inB.SeatHeight
            && inA.Press == inB.Press && inA.Rock == inB.Rock;
        for( int side = 0; side < 2 && same; ++side )
        {
            const Performer::Leg& a = inA.Legs[side];
            const Performer::Leg& b = inB.Legs[side];
            same = a.Spread == b.Spread && a.Toe == b.Toe && a.Yaw == b.Yaw && a.Reach == b.Reach && a.Target == b.Target && a.Pole == b.Pole;
        }
        return same;
    }
}


Transform* Performer::Root() const
{
    return m_root ? &m_root->GetComponent<Transform>() : nullptr;
}


void Performer::Show( bool inShown )
{
    if( m_root && m_root->IsActiveSelf() != inShown )
    {
        m_root->SetActive( inShown );
    }
}


void Performer::SetOutline( bool inOn, const Vector3& inColor, float inWidth )
{
    if( !m_body )
    {
        return;
    }
    Outline* outline = m_body->TryGetComponent<Outline>();
    if( !outline )
    {
        if( !inOn )
        {
            return;
        }
        outline = &m_body->AddComponent<Outline>();
    }
    outline->Color = inColor;
    outline->Width = inWidth;
    if( outline->IsEnabled() != inOn )
    {
        outline->SetEnabled( inOn );
    }
}


void Performer::Build( VenueKit& inKit, Transform* inParent, const Vector3& inFeet, float inYawDegrees, const Look& inLook )
{
    m_look = inLook;
    m_fur.reset();
    const bool customized = !inLook.Colors.Empty() || !inLook.Attachments.empty();
    m_skin = inLook.ModelPath == Fursuit::kModel && customized ? SuitTexture( inLook ) : nullptr;
    if( !m_skin ) m_skin = inKit.SkinTexture( inLook.TexturePath );
    m_root = inKit.Group( "Performer", inParent, inFeet );
    if( !m_root )
    {
        return;
    }
    Transform& root = m_root->GetComponent<Transform>();
    root.SetRotation( Vector3( 0.f, inYawDegrees, 0.f ) );
    root.SetScale( Vector3( inLook.Height, inLook.Height, inLook.Height ) );
    // The fox uses a hinged jaw. Keep the microphone target on the upper muzzle.
    m_glasses = {};
    m_mouth = {};
    m_mouthShaped = false;
    m_mouthTilt = kIdentity;
    for( const People::Person& person : People::kPeople )
    {
        if( inLook.ModelPath == person.Model )
        {
            m_look.Mouth = Vector3( person.Mouth );
            m_mouth = inKit.Part( person.MouthModel, &root, "Mouth" );
            m_mouthShaped = m_mouth && m_mouth->HasComponent<Mesh>();
            m_mouthTilt = Axis( person.MouthTilt, kX );
            VenueKit::SetColor( m_mouth, Vector3( 0.09f, 0.02f, 0.02f ), Vector3( 0.f, 0.f, 0.f ) );
            break;
        }
    }
    if( inLook.ModelPath == Fursuit::kModel )
    {
        m_look.Mouth = Vector3( 0.f, -0.018f, 0.275f );
        const auto& glasses = Fursuit::kGlasses[Fursuit::Selected( Fursuit::kGlasses, inLook.Attachments )];
        if( glasses.Model )
        {
            m_glasses = inKit.Part( glasses.Model, &root, "Glasses" );
        }
    }
    else if( !m_mouthShaped )
    {
        m_mouthTilt = kIdentity;
        m_mouth = inKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, 0.f ), Vector3( 0.05f, 0.006f, 0.012f ), Vector3( 0.09f, 0.02f, 0.02f ), &root );
    }
    if( m_mouth )
    {
        m_mouth->GetComponent<Transform>().SetScale( Vector3( 0.001f, 0.001f, 0.001f ) );
    }
    m_body = inKit.Group( "Body", &root );
    if( !m_body )
    {
        return;
    }
    // Loaded here rather than in the background, so the skeleton is there to pose from the first
    // frame (the venue is built while the song loads).
    SharedPtr<ModelResource> resource = ResourceCache::GetInstance().Get<ModelResource>( Path( inLook.ModelPath ) );
    if( !resource || resource->HasLoadFailed() )
    {
        YIKES_FMT( "Performer: no model at %s", inLook.ModelPath.c_str() );
        m_bindFailed = true;
        return;
    }
    Model& model = m_body->AddComponent<Model>( inLook.ModelPath );
    if( model.IsReady() )
    {
        Bind( model );
    }
}


bool Performer::Bind( Model& inModel )
{
    // Each limb bone hangs from another limb bone, or from the spine (-1 - Centre).
    constexpr int kLimbAnchors[] = {
        -1 - Ribs, Clavicle, UpperArm, Forearm,
        Wrist, Index1, Index2, Wrist, Middle1, Middle2, Wrist, Thumb1, Thumb2,
        -1 - Hips, Thigh, Shin, Foot,
    };
    static_assert( std::size( kLimbNames ) == kLimbCount && std::size( kLimbAnchors ) == kLimbCount );
    const auto find = [&inModel]( const std::string& inName, Bone& outBone ) {
        outBone.Index = inModel.FindNode( inName );
        outBone.Node = inModel.GetNodeTransform( outBone.Index );
        if( !outBone.Node )
        {
            YIKES_FMT( "Performer: %s has no bone '%s'", inModel.GetModelPath().GetLocalPathString().c_str(), inName.c_str() );
        }
        return outBone.Node != nullptr;
    };
    bool complete = inModel.IsCompact();
    for( int i = 0; i < kCentreCount; ++i )
    {
        m_bones[i].Anchor = i - 1;
        complete = find( kCentreNames[i], m_bones[i] ) && complete;
    }
    for( int side = 0; side < 2; ++side )
    {
        for( int i = 0; i < kLimbCount; ++i )
        {
            Bone& bone = Of( side, static_cast<Limb>( i ) );
            bone.Anchor = kLimbAnchors[i] >= 0 ? kCentreCount + side * kLimbCount + kLimbAnchors[i] : -1 - kLimbAnchors[i];
            complete = find( std::string( kLimbNames[i] ) + kSides[side], bone ) && complete;
        }
    }
    if( !complete )
    {
        m_bindFailed = true;
        return false;
    }

    // Which way the model faces, from its feet; the body is turned so that's the performer's +z.
    glm::vec3 forward( 0.f );
    for( int side = 0; side < 2; ++side )
    {
        forward += Of( side, Toe ).Node->GetWorldPosition().InternalVector - Of( side, Foot ).Node->GetWorldPosition().InternalVector;
    }
    forward.y = 0.f;
    m_facing = glm::dot( forward, forward ) > 1e-10f ? glm::angleAxis( -std::atan2( forward.x, forward.z ), kY ) : kIdentity;
    m_body->GetComponent<Transform>().SetRotation( Quaternion( m_facing ) );

    // The bind pose, in performer space; then each bone as it sits on its anchor.
    for( Bone& bone : m_bones )
    {
        bone.BindLocal = bone.Node->GetRotation().InternalQuat;
        bone.BindWorld = glm::normalize( m_facing * bone.Node->GetWorldRotation().InternalQuat );
        bone.BindPosition = m_facing * bone.Node->GetWorldPosition().InternalVector;
        bone.World = bone.BindWorld;
        bone.Position = bone.BindPosition;
    }
    for( Bone& bone : m_bones )
    {
        Transform* parent = bone.Node->GetParentTransform();
        const glm::quat parentWorld = parent ? glm::normalize( m_facing * parent->GetWorldRotation().InternalQuat ) : m_facing;
        if( bone.Anchor < 0 )
        {
            m_hipsParent = parentWorld;
            continue;
        }
        const Bone& anchor = m_bones[bone.Anchor];
        const glm::quat toAnchor = glm::conjugate( anchor.BindWorld );
        bone.Rest = toAnchor * bone.BindWorld;
        bone.ParentRest = toAnchor * parentWorld;
        bone.Offset = toAnchor * ( bone.BindPosition - anchor.BindPosition );
    }

    for( int side = 0; side < 2; ++side )
    {
        // The hand: T-posed, so its palm faces the floor and its fingers carry on along the arm.
        const glm::vec3 wrist = Of( side, Wrist ).BindPosition;
        const glm::vec3 knuckles = ( Of( side, Index1 ).BindPosition + Of( side, Middle1 ).BindPosition ) * 0.5f;
        m_fingers[side] = glm::normalize( knuckles - wrist );
        m_palm[side] = glm::normalize( -kY + m_fingers[side] * m_fingers[side].y );
        const float palmLength = glm::length( knuckles - wrist );
        m_grip[side] = m_fingers[side] * ( palmLength * 0.7f ) + m_palm[side] * kPalmDepth;
        m_stickGrip[side] = palmLength * ( 0.90f * m_fingers[side] + 0.28f * m_palm[side] );
        m_curlAxis[side] = glm::normalize( glm::cross( m_fingers[side], m_palm[side] ) );
        m_thumbAxis[side] = glm::normalize( glm::cross( Of( side, Thumb2 ).BindPosition - Of( side, Thumb1 ).BindPosition, m_palm[side] ) );
    }
    // The bones under the two that give with a pressed chest, as they sit on them.
    const int gives[2] = { Spine1, Spine2 };
    for( int i = 0; i < 2; ++i )
    {
        const Bone& bone = m_bones[gives[i]];
        m_giveKids[i].clear();
        for( Transform* kid : bone.Node->GetChildren() )
        {
            m_giveKids[i].push_back( glm::conjugate( bone.BindWorld ) * ( m_facing * kid->GetWorldPosition().InternalVector - bone.BindPosition ) );
        }
    }
    m_gave = false;
    m_upperArm = glm::length( Of( 0, Forearm ).Offset );
    m_forearm = glm::length( Of( 0, Wrist ).Offset );
    m_leg = glm::length( Of( 0, Shin ).Offset ) + glm::length( Of( 0, Foot ).Offset );

    // The FBX names no texture and imports grey: its UVs index the atlas.
    const SharedPtr<Moonlight::Texture>& texture = m_skin;
    for( Model::RenderPart& part : inModel.GetRenderParts() )
    {
        Mesh& mesh = *part.Renderer;
        // Animated performers cast into the same shadow maps as the stage and props.
        mesh.CastShadows = true;
        if( !mesh.MeshMaterial )
        {
            continue;
        }
        mesh.MeshMaterial->SetDiffuseColor( Vector3( 1.f, 1.f, 1.f ) );
        if( texture )
        {
            mesh.MeshMaterial->SetTexture( Moonlight::TextureType::Diffuse, texture );
        }
        if( StandardMaterial* material = dynamic_cast<StandardMaterial*>( mesh.MeshMaterial.get() ) )
        {
            material->SetRoughness( 0.8f );
        }
    }
    if( m_look.ModelPath == Fursuit::kModel )
    {
        FurRig& fur = m_fur.emplace();
        const auto joint = [&]( FurJoint& bone, const char* name ) {
            bone.Index = inModel.FindNode( name );
            if( Transform* node = inModel.GetNodeTransform( bone.Index ) )
            {
                bone.Rest = node->GetRotation().InternalQuat;
                bone.BindWorld = glm::normalize( m_facing * node->GetWorldRotation().InternalQuat );
            }
        };
        joint( fur.Tail, "FoxTail" );
        joint( fur.Tip, "FoxTip" );
        joint( fur.LeftEar, "FoxEar.L" );
        joint( fur.RightEar, "FoxEar.R" );
        joint( fur.Crest, "FoxCrest" );
        joint( fur.Jaw, "FoxJaw" );
        // These rigid pieces have their own pivots buried inside the chest and ear.
        const auto hide = [&]( const char* name ) {
            if( Transform* node = inModel.GetNodeTransform( inModel.FindNode( name ) ) ) node->SetScale( 0.0001f );
        };
        const int neck = Fursuit::Selected( Fursuit::kNeckwear, m_look.Attachments );
        const int cuffs = Fursuit::Selected( Fursuit::kCuffs, m_look.Attachments );
        if( !Fursuit::kNeckwear[neck].Visible ) hide( "FoxScarf" );
        else if( neck != 0 ) hide( "FoxBolt" );
        if( !Fursuit::kCuffs[cuffs].Visible ) hide( "FoxCuffs" );
        if( m_look.TuckTail ) hide( "FoxTail" );
        Puppet::PlacePiece( m_glasses, m_bones[Head].BindPosition, kIdentity );
    }
    m_bound = true;
    m_stood = false;
    return true;
}


bool Performer::Ready()
{
    Model* model = m_body ? m_body->TryGetComponent<Model>() : nullptr;
    if( !model || !model->IsReady() || m_bindFailed || !( m_bound || Bind( *model ) ) )
    {
        return false;
    }
    // The model's nodes, found again: a reloaded model rebuilds them, back in its bind pose.
    bool ready = true;
    for( Bone& bone : m_bones )
    {
        Transform* node = model->GetNodeTransform( bone.Index );
        m_stood = m_stood && node == bone.Node;
        bone.Node = node;
        ready = ready && node;
    }
    return ready;
}


void Performer::SetWind( const glm::vec3& inVelocity, float inSeconds, float inPhase )
{
    const bool calm = inVelocity == glm::vec3( 0.f );
    if( calm && m_wind == glm::vec3( 0.f ) ) return;
    m_wind = WindMotion::Load( inVelocity );
    m_flutter = calm ? 0.f : WindMotion::Flutter( inSeconds, inPhase );
    m_stood = false;
}


void Performer::UpdateFur( float inDeltaTime, bool inReset )
{
    if( !m_fur || !m_body ) return;
    Model& model = m_body->GetComponent<Model>();
    if( !model.IsReady() ) return;
    FurRig& fur = *m_fur;
    const auto bend = [&]( const FurJoint& bone, float pitch, float yaw, float roll ) {
        if( Transform* node = model.GetNodeTransform( bone.Index ) )
        {
            const glm::quat turn = Axis( pitch, kX ) * Axis( yaw, kY ) * Axis( roll, kZ );
            node->SetRotation( Quaternion( glm::normalize( bone.Rest * glm::conjugate( bone.BindWorld ) * turn * bone.BindWorld ) ) );
        }
    };

    bend( fur.Jaw, fur.Voice.Pitch( inDeltaTime, inReset ), 0.f, 0.f );

    // Lag behind the moving crown. The ears splay on a downbeat and the front
    // lock follows a little later. The face and the head's IK stay untouched.
    const glm::vec3 crown = m_bones[Head].Position + m_headRotation * glm::vec3( 0.f, 0.36f, 0.08f );
    const glm::vec3 ears = glm::conjugate( m_headRotation ) * fur.Head.Follow( crown, inDeltaTime, 4.8f, inReset );
    const glm::vec3 tuft = glm::conjugate( m_headRotation ) * fur.Tuft.Follow( crown, inDeltaTime, 3.7f, inReset );
    const auto angle = []( float value ) { return std::clamp( value * 220.f, -15.f, 15.f ); };
    const glm::vec3 air = glm::conjugate( m_headRotation ) * m_wind;
    const auto ear = [&]( const FurJoint& joint, float side ) {
        const glm::vec3 turn = WindMotion::Ear( air, m_flutter, side );
        bend( joint, std::clamp( angle( ears.z ) + turn.x, -42.f, 37.f ), turn.y,
            std::clamp( angle( -ears.x + side * ears.y ) + turn.z, -32.f, 32.f ) );
    };
    ear( fur.LeftEar, -1.f );
    ear( fur.RightEar, 1.f );
    bend( fur.Crest, std::clamp( angle( tuft.z - tuft.y ) + ( 30.f - 11.f * m_flutter ) * air.z, -45.f, 36.f ),
        0.f, angle( tuft.y - tuft.x ) - 26.f * air.x + 12.f * air.y );

    if( m_look.TuckTail ) return;
    // A little idle wag keeps the brush alive even on the drum throne. The tip
    // trails the root, with separate limits to keep it out of the kit.
    fur.Phase = inReset ? 0.f : std::fmod( fur.Phase + std::clamp( inDeltaTime, 0.f, 0.2f ) * 3.6f, 6.2831853f );
    const glm::vec3 base = m_bones[Hips].Position + m_spine * glm::vec3( 0.f, 0.3f, -0.12f );
    const glm::vec3 lag = fur.Hips.Follow( base, inDeltaTime, 2.2f, inReset );
    const glm::quat hips = m_bones[Hips].World * glm::conjugate( m_bones[Hips].BindWorld );
    const glm::vec3 flow = glm::conjugate( hips ) * m_wind;
    const glm::vec3 tail = WindMotion::Tail( flow, m_flutter );
    const float lift = 3.f * std::sin( 2.f * fur.Phase ) + angle( lag.y + lag.z * 0.5f ) * 0.5f + tail.x;
    const float wag = 6.f * std::sin( fur.Phase ) - angle( lag.x ) * 0.5f + tail.y;
    bend( fur.Tail, lift, wag, 0.f );
    const glm::vec3 tip = fur.Brush.Follow( glm::vec3( lift, wag, 0.f ) * 0.01f, inDeltaTime, 1.65f, inReset );
    bend( fur.Tip, angle( tip.x ) + 16.f * flow.z, angle( tip.y ) + 0.4f * tail.y, -angle( tip.x ) * 0.5f - 12.f * flow.y );
}


void Performer::Turn( Bone& ioBone, const glm::quat& inWorld )
{
    ioBone.World = inWorld;
    if( ioBone.Anchor < 0 )
    {
        ioBone.Node->SetRotation( Quaternion( glm::normalize( glm::conjugate( m_hipsParent ) * inWorld ) ) );
        return;
    }
    const Bone& anchor = m_bones[ioBone.Anchor];
    ioBone.Position = anchor.Position + anchor.World * ioBone.Offset;
    ioBone.Node->SetRotation( Quaternion( glm::normalize( glm::conjugate( anchor.World * ioBone.ParentRest ) * inWorld ) ) );
}


void Performer::Rest( Bone& ioBone )
{
    const Bone& anchor = m_bones[ioBone.Anchor];
    ioBone.World = anchor.World * ioBone.Rest;
    ioBone.Position = anchor.Position + anchor.World * ioBone.Offset;
    ioBone.Node->SetRotation( Quaternion( ioBone.BindLocal ) );
}


void Performer::Give( int inCentre, const glm::vec3& inShift )
{
    Bone& bone = m_bones[inCentre];
    const std::vector<glm::vec3>& kids = m_giveKids[inCentre == Spine1 ? 0 : 1];
    const std::vector<Transform*>& children = bone.Node->GetChildren();
    if( children.size() != kids.size() )
    {
        return;
    }
    const glm::quat toModel = glm::conjugate( m_facing );
    bone.Node->SetWorldPosition( Vector3( toModel * ( bone.Position + inShift ) ) );
    for( size_t i = 0; i < kids.size(); ++i )
    {
        children[i]->SetWorldPosition( Vector3( toModel * ( bone.Position + bone.World * kids[i] ) ) );
    }
}


void Performer::Solve( Bone& ioRoot, Bone& ioMid, Bone& ioTip, const glm::vec3& inTarget, const glm::vec3& inPole )
{
    const IK::TwoBoneSolution solution = IK::SolveTwoBone( Vector3( ioRoot.Position ), Vector3( ioMid.Position ), Vector3( ioTip.Position ), Vector3( inTarget ), Vector3( inPole ), true );
    Turn( ioRoot, solution.RootDelta.InternalQuat * ioRoot.World );
    Turn( ioMid, solution.MidDelta.InternalQuat * ( ioRoot.World * ioMid.Rest ) );
    Rest( ioTip );
}


glm::quat Performer::TurnHand( int inSide, const glm::quat& inFollow, const Arm& inArm, const glm::vec3& inForearm ) const
{
    // inFollow: the hand's turn from its bind pose when it just follows the forearm.
    const bool aimed = glm::dot( inArm.Fingers, inArm.Fingers ) > 1e-8f;
    const bool faced = glm::dot( inArm.Palm, inArm.Palm ) > 1e-8f;
    if( !aimed && !faced )
    {
        return inFollow;
    }
    // The wrist only bends so far from the forearm's line.
    glm::vec3 fingers = aimed ? glm::normalize( inArm.Fingers ) : inFollow * m_fingers[inSide];
    fingers = IK::LimitDirection( Vector3( inForearm ), Vector3( fingers ), kWristLimit ).InternalVector;
    glm::vec3 palm = faced ? inArm.Palm : inFollow * m_palm[inSide];
    palm -= fingers * glm::dot( palm, fingers );
    if( glm::dot( palm, palm ) < 1e-8f )
    {
        // Asked to face along the fingers: keep what the arm gave it.
        palm = inFollow * m_palm[inSide];
        palm -= fingers * glm::dot( palm, fingers );
        if( glm::dot( palm, palm ) < 1e-8f )
        {
            return inFollow;
        }
    }
    palm = glm::normalize( palm );
    // The rotation taking the bind pose's fingers and palm to these.
    const glm::mat3 from( m_fingers[inSide], m_palm[inSide], glm::cross( m_fingers[inSide], m_palm[inSide] ) );
    const glm::mat3 to( fingers, palm, glm::cross( fingers, palm ) );
    return glm::normalize( glm::quat_cast( to * glm::transpose( from ) ) );
}


void Performer::CurlFingers( int inSide, const Arm& inArm )
{
    const float grip = std::clamp( inArm.Grip, 0.f, 1.f );
    const auto& curl = inArm.StickGrip ? kStickCurl : kCurl;
    for( int i = 0; i < 9; ++i )
    {
        const Bone& bone = Of( inSide, static_cast<Limb>( Index1 + i ) );
        const glm::vec3& axis = i < 6 ? m_curlAxis[inSide] : m_thumbAxis[inSide];
        // The axis in the bone's own space, so the curl follows wherever the hand has turned.
        bone.Node->SetRotation( Quaternion( bone.BindLocal * glm::angleAxis( curl[i] * grip * kDeg, glm::conjugate( bone.BindWorld ) * axis ) ) );
    }
}


void Performer::PoseArm( int inSide, const Arm& inArm, float inInvScale )
{
    const float s = inSide == 0 ? -1.f : 1.f;
    Bone& collar = Of( inSide, Clavicle );
    Bone& upper = Of( inSide, UpperArm );
    Bone& fore = Of( inSide, Forearm );
    Bone& hand = Of( inSide, Wrist );
    const bool followReach = inArm.Reach && inArm.FollowReach;
    if( followReach )
    {
        // Measure from the neutral socket every frame, including after a seek or
        // when only the hands have moved and PoseBody reused the previous stance.
        const Bone& ribs = m_bones[Ribs];
        const glm::vec3 local = glm::conjugate( m_spine ) * ( inArm.Target * inInvScale - ribs.Position );
        const glm::vec3 reach = local - ( upper.BindPosition - ribs.BindPosition );
        Turn( collar, m_spine * ArmReach::Collar( s, reach ) * collar.BindWorld );
    }
    else
    {
        Rest( collar );
    }
    Rest( upper );
    Rest( fore );
    Rest( hand );
    const glm::vec3 shoulder = upper.Position;
    m_shoulders[inSide] = shoulder * m_look.Height;
    const glm::quat fromBind = glm::conjugate( hand.BindWorld );

    // Use the same point for wrist IK and the resulting attachment.
    const glm::vec3& grip = inArm.StickGrip ? m_stickGrip[inSide] : m_grip[inSide];

    if( !inArm.Reach )
    {
        // By angles: the elbow and wrist they put the arm at, reached with the elbow as the pole.
        // Spread first, then the raise about the shoulders' line: an arm that's out to the side
        // stays out as it goes up (the other order swung raised arms in across each other).
        const glm::quat swing = m_spine * Axis( -inArm.Raise, kX ) * Axis( s * inArm.Spread, kZ );
        const glm::vec3 elbow = shoulder + swing * glm::vec3( 0.f, -m_upperArm, 0.f );
        const glm::vec3 wrist = elbow + swing * Axis( -inArm.Elbow, kX ) * glm::vec3( 0.f, -m_forearm, 0.f );
        Solve( upper, fore, hand, wrist, elbow );
    }
    else
    {
        // The palm's centre is ahead of the wrist and under it, so where the wrist goes depends
        // on how the hand turns: solve for a straight wrist, see how the hand turns, then solve
        // again for the wrist that puts the palm on its mark.
        glm::vec3 target = inArm.Target * inInvScale;
        // Instrument reaches can cross the chest (especially crossed hi-hat strokes). Keep
        // the wrist in front of the torso rather than pulling the forearm through the ribs.
        if( inArm.ClearTorso )
        {
            const glm::vec3 local = glm::conjugate( m_spine ) * ( target - shoulder );
            if( s * local.x < 0.08f )
            {
                const float forward = std::max( local.z, 0.15f * inInvScale );
                target = shoulder + m_spine * glm::vec3( local.x, local.y, forward );
            }
        }
        glm::vec3 pole = shoulder + ( glm::dot( inArm.Pole, inArm.Pole ) > 1e-8f ? glm::normalize( inArm.Pole ) : -kY );
        const glm::vec3 reach = target - shoulder;
        const float distance = glm::length( reach );
        glm::vec3 wrist = distance > 1e-4f ? target - reach * ( glm::length( grip ) / distance ) : target;
        for( int pass = 0; pass < ( inArm.StickGrip || followReach ? 4 : 2 ); ++pass )
        {
            if( pass > 0 )
            {
                Rest( upper );
                Rest( fore );
                Rest( hand );
            }
            if( followReach )
            {
                const glm::vec3 local = glm::conjugate( m_spine ) * ( wrist - shoulder );
                pole = shoulder + m_spine * ArmReach::Bend( s, local, inArm.Pole );
            }
            Solve( upper, fore, hand, wrist, pole );
            wrist = target - TurnHand( inSide, hand.World * fromBind, inArm, glm::normalize( hand.Position - fore.Position ) ) * grip;
        }
    }

    const glm::vec3 along = glm::normalize( hand.Position - fore.Position );
    const glm::quat follow = hand.World * fromBind;
    const glm::quat turn = TurnHand( inSide, follow, inArm, along );
    // Half of the hand's twist about the forearm goes into the forearm, as a real one's does.
    const glm::quat extra = turn * glm::conjugate( follow );
    glm::quat twist( extra.w, along * glm::dot( glm::vec3( extra.x, extra.y, extra.z ), along ) );
    const float size = glm::length( twist );
    if( size > 1e-5f )
    {
        twist = twist / size;
        Turn( fore, Part( twist.w < 0.f ? -twist : twist, 0.5f ) * fore.World );
    }
    Turn( hand, turn * hand.BindWorld );
    CurlFingers( inSide, inArm );
    m_hands[inSide] = ( hand.Position + turn * grip ) * m_look.Height;
    m_elbows[inSide] = fore.Position * m_look.Height;
}


void Performer::PoseBody( const Pose& inPose )
{
    if( m_stood && SameStance( inPose, m_stance ) )
    {
        return;
    }
    m_stance = inPose;
    m_stood = true;

    // Everything is in the root's (scaled) space: the figure is posed at a scale of 1.
    const float invScale = 1.f / std::max( 0.01f, m_look.Height );
    const glm::vec3 offset = inPose.Offset * invScale;
    const glm::quat hipsTurn = Axis( inPose.Heading + inPose.Turn * 0.3f, kY ) * Axis( inPose.Bow, kX );
    const float thighLength = glm::length( Of( 0, Shin ).Offset );
    const float shinLength = glm::length( Of( 0, Foot ).Offset );
    // Brace into the air before solving reaches. This keeps both passes of a
    // pose in agreement about the shoulders, instrument sockets and mouth.
    const glm::quat twist = Axis( inPose.Turn * 0.7f, kY );
    const glm::vec3 air = glm::conjugate( hipsTurn * twist ) * m_wind;
    const float brace = inPose.Seated ? 2.5f : 5.f;
    const glm::quat spineTurn = twist * Axis( inPose.Lean - brace * air.z, kX ) * Axis( -inPose.Side + brace * air.x, kZ );
    // A push on the chest rolls the head back.
    const float rock = std::clamp( inPose.Rock, 0.f, kMostPress ) / kFullPress;
    const float tuck = ( 4.f + m_flutter ) * std::max( -air.z, 0.f );
    const glm::quat headTurn = Axis( inPose.HeadTurn, kY ) * Axis( inPose.Nod - kRockHead * rock + tuck, kX ) * Axis( -inPose.HeadTilt + 2.f * air.x, kZ );

    // Where the feet go, before the hips: the hips sit no higher than the legs reach.
    std::array<glm::vec3, 2> ankles;
    std::array<glm::vec3, 2> knees;
    std::array<glm::quat, 2> feet;
    std::array<glm::quat, 2> toes;
    for( int side = 0; side < 2; ++side )
    {
        const float s = side == 0 ? -1.f : 1.f;
        const Leg& leg = inPose.Legs[side];
        const glm::vec3 hip = Of( side, Thigh ).BindPosition;
        const glm::vec3 ankle = Of( side, Foot ).BindPosition;
        glm::quat yaw = kIdentity;
        if( leg.Reach )
        {
            yaw = Axis( leg.Yaw, kY );
            ankles[side] = leg.Target * invScale + glm::vec3( 0.f, ankle.y, 0.f );
            knees[side] = glm::dot( leg.Pole, leg.Pole ) > 1e-8f ? glm::normalize( leg.Pole ) : kZ;
        }
        else if( inPose.Kneeling )
        {
            // The knee comes down under the hip (out by the spread), the shin back from it.
            const float out = hip.x + s * thighLength * std::sin( leg.Spread * kDeg );
            ankles[side] = glm::vec3( out, kAnkleOnFloor, hip.z - shinLength ) + offset;
            knees[side] = glm::normalize( glm::vec3( 0.f, -0.5f, 1.f ) );
        }
        else if( inPose.Seated )
        {
            // Feet flat on the floor ahead of the seat.
            ankles[side] = glm::vec3( hip.x * 1.5f, ankle.y, 0.42f ) + offset;
            knees[side] = glm::normalize( glm::vec3( s * 0.2f, 1.f, 1.f ) );
        }
        else
        {
            // Planted: out to the side by the spread, and turned out a little with it (a wide
            // stance's knees out over the feet).
            ankles[side] = glm::vec3( hip.x + s * m_leg * std::sin( leg.Spread * kDeg ), ankle.y, ankle.z ) + offset;
            knees[side] = glm::normalize( glm::vec3( s * ( 0.25f + 0.04f * std::max( leg.Spread - 14.f, 0.f ) ), 0.f, 1.f ) );
            yaw = Axis( s * leg.Spread * 0.5f, kY );
        }
        const bool laidBack = inPose.Kneeling && !leg.Reach;
        feet[side] = yaw * Axis( laidBack ? kFootLaidBack + leg.Toe : leg.Toe, kX );
        toes[side] = feet[side];
        if( leg.Toe > 0.f && !laidBack )
        {
            // A pedal stroke: the heel lifts about the ball of the foot, which stays down with
            // the toes.
            const glm::vec3 ball = Of( side, Toe ).BindPosition - ankle;
            ankles[side] += yaw * ball - feet[side] * ball;
            toes[side] = yaw;
        }
    }

    Bone& hips = m_bones[Hips];
    hips.Position = hips.BindPosition + offset;
    if( inPose.Seated )
    {
        hips.Position.y = inPose.SeatHeight * invScale + ( hips.BindPosition.y - Of( 0, Thigh ).BindPosition.y ) + offset.y;
    }
    else if( inPose.Kneeling )
    {
        // The thighs upright over the knees; a crouch sits back toward the heels.
        hips.Position.y = kKneeOnFloor + thighLength * 0.99f + ( hips.BindPosition.y - Of( 0, Thigh ).BindPosition.y ) + offset.y - inPose.Crouch;
    }
    else
    {
        // (Thrown: the feet were placed without it, so the legs take it up.)
        hips.Position += inPose.Thrown * invScale;
        hips.Position.y -= inPose.Crouch;
        float sink = 0.f;
        for( int side = 0; side < 2; ++side )
        {
            const glm::vec3 joint = hips.Position + hipsTurn * ( Of( side, Thigh ).BindPosition - hips.BindPosition );
            const glm::vec3 toFoot = ankles[side] - joint;
            const float reach = m_leg * 0.995f;
            const float drop = std::sqrt( std::max( 0.f, reach * reach - toFoot.x * toFoot.x - toFoot.z * toFoot.z ) );
            sink = std::max( sink, -toFoot.y - drop );
        }
        hips.Position.y -= sink;
    }
    hips.Node->SetWorldPosition( Vector3( glm::conjugate( m_facing ) * hips.Position ) );
    Turn( hips, hipsTurn * hips.BindWorld );

    // The spine's turn shared over its three bones, the head's over the neck's two and the head.
    m_spine = hipsTurn * spineTurn;
    Turn( m_bones[Spine1], hipsTurn * Part( spineTurn, 1.f / 3.f ) * m_bones[Spine1].BindWorld );
    Turn( m_bones[Spine2], hipsTurn * Part( spineTurn, 2.f / 3.f ) * m_bones[Spine2].BindWorld );
    Turn( m_bones[Ribs], m_spine * m_bones[Ribs].BindWorld );
    m_headRotation = m_spine * headTurn;
    Turn( m_bones[Neck1], m_spine * Part( headTurn, 0.2f ) * m_bones[Neck1].BindWorld );
    Turn( m_bones[Neck2], m_spine * Part( headTurn, 0.5f ) * m_bones[Neck2].BindWorld );
    Turn( m_bones[Head], m_headRotation * m_bones[Head].BindWorld );
    // The frames pivot at the head joint, independent of the jaw, ears and crest.
    Puppet::PlacePiece( m_glasses, m_bones[Head].Position, m_headRotation );

    // The breastbone, and the chest giving under a press on it: its bone goes back into the body
    // and the belly's comes up, the ribs, shoulders and neck staying where they are.
    const Bone& breast = m_bones[Spine2];
    const glm::quat chestTurn = breast.World * glm::conjugate( breast.BindWorld );
    m_chestFacing = chestTurn * kZ;
    m_breastbone = ( glm::mix( breast.Position, m_bones[Ribs].Position, kBreastboneUp ) + m_chestFacing * kBreastboneFront ) * m_look.Height;
    const float press = std::clamp( inPose.Press * invScale, 0.f, kMostPress );
    if( press > 0.f || m_gave )
    {
        Give( Spine1, m_bones[Spine1].World * glm::conjugate( m_bones[Spine1].BindWorld ) * kZ * ( press * kBellyRise ) );
        Give( Spine2, m_chestFacing * -press );
        m_gave = press > 0.f;
    }

    for( int side = 0; side < 2; ++side )
    {
        Bone& thigh = Of( side, Thigh );
        Bone& shin = Of( side, Shin );
        Bone& foot = Of( side, Foot );
        Rest( thigh );
        Rest( shin );
        Rest( foot );
        Solve( thigh, shin, foot, ankles[side], thigh.Position + knees[side] );
        Turn( foot, feet[side] * foot.BindWorld );
        Turn( Of( side, Toe ), toes[side] * Of( side, Toe ).BindWorld );
        // Stand exposes neutral sockets for planning reaches. Apply updates
        // each one as its collarbone turns, leaving the chest centre alone.
        const Bone& upper = Of( side, UpperArm );
        const Bone& ribs = m_bones[Ribs];
        m_shoulders[side] = ( ribs.Position + m_spine * ( upper.BindPosition - ribs.BindPosition ) ) * m_look.Height;
    }
    m_chest = ( m_shoulders[0] + m_shoulders[1] ) * 0.5f + m_spine * glm::vec3( 0.f, 0.f, 0.1f ) * m_look.Height;
    m_headPos = ( m_bones[Head].Position + m_headRotation * glm::vec3( 0.f, 0.105f, 0.03f ) ) * m_look.Height;
    m_mouthPos = ( m_bones[Head].Position + m_headRotation * m_look.Mouth.InternalVector ) * m_look.Height;
    m_spineBase = ( hips.Position + glm::vec3( 0.f, 0.07f, 0.f ) ) * m_look.Height;
}


void Performer::PoseUnbound( const Pose& inPose )
{
    // Nothing to pose (the model is missing, or isn't this rig): the points the cameras and
    // lights ask for, as if standing straight.
    const glm::vec3 base = glm::vec3( 0.f, inPose.Seated ? inPose.SeatHeight + 0.1f : 0.95f * m_look.Height, 0.f ) + inPose.Offset;
    m_spine = kIdentity;
    m_headRotation = kIdentity;
    m_spineBase = base;
    m_chest = base + glm::vec3( 0.f, 0.45f, 0.1f ) * m_look.Height;
    m_headPos = base + glm::vec3( 0.f, 0.73f, 0.03f ) * m_look.Height;
    m_breastbone = base + glm::vec3( 0.f, 0.32f, 0.12f ) * m_look.Height;
    m_chestFacing = kZ;
    m_mouthPos = m_headPos + glm::vec3( 0.f, -0.11f, 0.1f ) * m_look.Height;
    for( int side = 0; side < 2; ++side )
    {
        const float s = side == 0 ? -1.f : 1.f;
        m_shoulders[side] = base + glm::vec3( s * 0.19f, 0.44f, 0.f ) * m_look.Height;
        m_hands[side] = m_shoulders[side] + glm::vec3( s * 0.05f, -0.55f, 0.1f ) * m_look.Height;
    }
}


void Performer::Stand( const Pose& inPose )
{
    if( !m_root )
    {
        return;
    }
    if( !Ready() )
    {
        PoseUnbound( inPose );
        return;
    }
    PoseBody( inPose );
}


void Performer::Apply( const Pose& inPose )
{
    if( !m_root )
    {
        return;
    }
    if( !Ready() )
    {
        PoseUnbound( inPose );
        return;
    }
    PoseBody( inPose );
    const float invScale = 1.f / std::max( 0.01f, m_look.Height );
    const float rock = std::clamp( inPose.Rock, 0.f, kMostPress ) / kFullPress;
    for( int side = 0; side < 2; ++side )
    {
        Arm arm = inPose.Arms[side];
        if( rock > 0.f && !arm.Reach )
        {
            // The shoulders come round under a push on the chest: an arm lying loose shifts.
            arm.Raise += kRockArmRaise * rock;
            arm.Elbow += kRockArmElbow * rock;
        }
        PoseArm( side, arm, invScale );
    }
    // Mouth can change on a held stance. Take the final pose's value and
    // advance the jaw just once in UpdateFur, after all the instrument passes.
    if( m_fur ) m_fur->Voice.Target = inPose.Mouth;
    if( m_mouth )
    {
        // Hidden (shrunk) while shut: the face has its own closed mouth.
        const float open = std::clamp( inPose.Mouth, 0.f, 1.f );
        // The shaped mouth is its full width and depth already, a unit tall, leaning with the face.
        const float height = 0.006f + 0.028f * open;
        Puppet::PlacePiece( m_mouth, m_bones[Head].Position + m_headRotation * m_look.Mouth.InternalVector, m_headRotation * m_mouthTilt );
        m_mouth->GetComponent<Transform>().SetScale( open <= 0.02f ? Vector3( 0.001f, 0.001f, 0.001f )
            : m_mouthShaped ? Vector3( 1.f, height, 1.f )
            : VenueKit::ScaleFor( Moonlight::MeshType::Cube, Vector3( 0.05f, height, 0.012f ) ) );
    }
}
