#include "Venue/FinaleAlbum.h"
#include "Venue/Fursuit.h"
#include "Components/Camera.h"
#include "Components/Graphics/PostProcess.h"
#include "Components/Lighting/Light.h"
#include "Components/Transform.h"
#include "Graphics/Texture.h"
#include "Resource/ResourceCache.h"
#include "CLog.h"
#include <algorithm>
#include <cmath>

namespace
{
    // The live venues and their local lights are out of range of this little set.
    const Vector3 kStudio( 0.f, -2048.f, 0.f );
    const Vector3 kAmber( 1.f, 0.61f, 0.24f );
    const Vector3 kInk( 0.085f, 0.063f, 0.135f );
    using Shape = Moonlight::MeshType;
    enum Print { Lake, Summit, Booth, Camp, Van, Roof, Family };

    // Only the few metres inside the frame are dressed. Everything, including the
    // practical lights, leaves with the print. No extra venue or daylight rig.
    struct Set
    {
        VenueKit& Kit;
        Transform* Root;

        void Piece( Shape shape, Vector3 at, Vector3 size, Vector3 color, float roll = 0.f, float glow = 0.f )
        {
            auto piece = Kit.Piece( shape, at, size, color, Root, color * glow, false, "On tour" );
            if( piece && roll ) piece->GetComponent<Transform>().SetRotation( Vector3( 0.f, 0.f, roll ) );
        }

        void Box( Vector3 at, Vector3 size, Vector3 color, float roll = 0.f, float glow = 0.f )
        {
            Piece( Shape::Cube, at, size, color, roll, glow );
        }

        void Bulb( Vector3 at, float size, Vector3 color, float glow )
        {
            Piece( Shape::Sphere, at, Vector3( size ), color, 0.f, glow );
        }

        void LightAt( Vector3 at, Vector3 color, float power )
        {
            auto lamp = Kit.Group( "Photo light", Root, at );
            if( !lamp ) return;
            auto& light = lamp->AddComponent<Light>();
            light.Color = color;
            light.Range = 5.5f;
            light.Intensity = power;
            light.VolumetricMultiplier = 0.f;
        }

        void Festoon( float height, float tilt )
        {
            for( int i = -7; i <= 7; ++i )
            {
                const float y = height + 0.017f * i * i + tilt * i;
                Box( { 0.31f * i, y, -1.3f }, { 0.34f, 0.014f, 0.014f }, kInk, i * 6.f + tilt * 180.f );
                Bulb( { 0.31f * i, y - 0.045f, -1.3f }, 0.085f, i % 3 ? kAmber : Vector3( 1.f, 0.32f, 0.14f ), 4.f );
            }
        }

        void Outdoors( int print )
        {
            const bool snow = print == Summit;
            const bool night = print == Camp || print == Roof;
            const bool sunset = print == Lake || print == Family;
            const float horizon = print == Camp ? 0.7f : 1.2f;
            const Vector3 sky = night ? Vector3( 0.038f, 0.055f, 0.21f ) : sunset ? Vector3( 0.52f, 0.16f, 0.36f ) : Vector3( 0.08f, 0.46f, 0.88f );
            const Vector3 haze = night ? Vector3( 0.29f, 0.13f, 0.39f ) : sunset ? Vector3( 1.f, 0.51f, 0.14f ) : Vector3( 0.83f, 0.97f, 1.f );
            for( int i = 0; i < 21; ++i )
            {
                const float t = i / 20.f;
                Box( { 0.f, horizon + i * 0.18f, -6.f }, { 14.f, 0.184f, 0.03f }, haze * ( 1.f - t ) + sky * t, 0.f, night ? 0.38f : 1.1f );
            }
            if( night )
            {
                for( int i = 0; i < 52; ++i )
                    Bulb( { 4.f * std::sin( i * 4.38f ), 1.5f + ( i * 17 % 29 ) * 0.085f, -5.8f }, 0.02f + 0.008f * ( i % 3 ), { 1.f, 0.85f, 0.6f }, 2.f );
            }
            if( sunset || print == Camp )
                Bulb( { print == Lake ? 1.43f : -2.83f, print == Camp ? 2.43f : 2.42f, -5.4f }, night ? 0.38f : 0.88f, { 1.f, 0.74f, 0.37f }, 3.f );
            if( print == Roof )
            {
                for( int i = -8; i <= 8; ++i )
                {
                    const float h = 1.3f + ( ( i + 10 ) * 7 % 11 ) * 0.114f;
                    Box( { 0.4f * i, 0.f, -4.f }, { 0.39f, h * 2.f, 0.6f }, kInk );
                    for( int k = 0; k < 7; ++k )
                        Box( { 0.4f * i + 0.09f * ( k % 3 - 1 ), h - 0.08f - k * 0.105f, -3.69f }, { 0.062f, 0.051f, 0.02f }, k % 2 ? kAmber : haze, 0.f, 1.45f );
                }
                Festoon( 2.21f, 0.048f );
                return;
            }
            Box( { 0.f, horizon - 2.1f, -5.3f }, { 14.f, 4.2f, 0.05f }, snow ? haze : Vector3( 0.07f, 0.19f, 0.26f ), 0.f, 0.75f );
            for( int i = -4; i <= 4; ++i )
            {
                const float y = horizon + std::abs( i ) * 0.16f + 0.15f * std::cos( i * 2.f );
                const Vector3 ridge = snow ? Vector3( 0.27f, 0.48f, 0.64f ) : Vector3( 0.14f, 0.09f, 0.19f );
                Box( { 1.13f * i, y - 1.12f, -4.6f }, { 1.95f, 1.95f, 0.15f }, ridge, 45.f, 0.48f );
                if( snow ) Box( { 1.13f * i, y + 0.18f, -4.5f }, { 0.44f, 0.44f, 0.08f }, haze, 45.f, 1.3f );
            }
            if( sunset )
            {
                Box( { 0.f, 0.48f, -3.7f }, { 11.f, 1.28f, 0.08f }, { 0.095f, 0.28f, 0.36f }, 0.f, 0.68f );
                for( int i = 0; i < 24; ++i )
                    Box( { std::sin( i * 11.f ) * 2.8f, 0.42f + i * 0.029f, -3.63f }, { 0.14f + 0.08f * ( i % 5 ), 0.018f, 0.01f }, kAmber, 0.f, 1.f );
                if( print == Family ) Festoon( 2.24f, 0.f );
            }
            if( print == Family || print == Van ) return;
            for( int side : { -1, 1 } )
                for( int i = 0; i < 4; ++i )
                {
                    const float x = side * ( 1.05f + i * 0.32f );
                    const float h = ( print == Camp ? 1.f : 1.54f ) + ( i * 5 % 3 ) * 0.31f;
                    Box( { x, h - 0.72f, -2.55f }, { 0.08f, 1.47f, 0.11f }, kInk );
                    for( int j = 0; j < 3; ++j )
                        Box( { x, h + j * 0.23f, -2.5f }, { 0.51f - j * 0.09f, 0.51f - j * 0.09f, 0.23f }, { 0.055f, 0.195f, 0.17f }, 45.f, 0.28f );
                }
        }

        void Dress( int print )
        {
            if( print != Booth ) Outdoors( print );
            const Vector3 milk( 1.f, 0.89f, 0.7f ), red( 0.74f, 0.07f, 0.1f ), mint( 0.09f, 0.64f, 0.66f );
            if( print == Booth )
            {
                Box( { 0.f, 1.3f, -1.7f }, { 6.f, 4.f, 0.2f }, { 0.07f, 0.17f, 0.19f } );
                for( int i : { -1, 1 } )
                {
                    Box( { i * 0.9f, 1.4f, -1.54f }, { 0.055f, 2.4f, 0.03f }, mint, 0.f, 3.f );
                    Box( { 0.f, 1.8f + i * 0.046f, -1.51f }, { 4.f, 0.025f, 0.04f }, red, 0.f, 3.f );
                }
                for( int i = -10; i <= 10; ++i )
                    Box( { i * 0.135f, 0.72f, -0.36f }, { 0.129f, 1.06f, 0.16f }, red, 0.f, 0.13f );
                Box( { 0.f, 1.26f, -0.36f }, { 3.f, 0.03f, 0.15f }, milk );
                Box( { 0.f, 0.72f, 0.65f }, { 2.f, 0.09f, 0.6f }, milk );
                for( int i : { -1, 1 } )
                {
                    Piece( Shape::Cylinder, { i * 0.32f, 0.87f, 0.59f }, { 0.13f, 0.21f, 0.13f }, i > 0 ? mint : red );
                    Bulb( { i * 0.32f, 0.977f, 0.59f }, 0.119f, milk, 0.22f );
                    Box( { i * 0.34f, 1.047f, 0.59f }, { 0.014f, 0.21f, 0.014f }, milk, -i * 14.f );
                }
            }
            if( print == Van )
            {
                Box( { 0.f, 0.94f, -1.45f }, { 4.6f, 1.52f, 1.f }, mint );
                Box( { 0.f, 1.89f, -1.45f }, { 4.6f, 0.87f, 1.1f }, milk );
                for( int i = -2; i <= 2; ++i )
                    Box( { i * 0.9f, 1.91f, -0.88f }, { 0.8f, 0.59f, 0.05f }, { 0.04f, 0.18f, 0.27f }, 0.f, 0.45f );
                for( int i : { -1, 1 } )
                {
                    Box( { i * 0.94f, 2.47f, -1.3f }, { 0.88f, 0.26f, 0.86f }, i > 0 ? red : kAmber );
                    Piece( Shape::Sphere, { i * 1.39f, 0.39f, -0.92f }, { 0.78f, 0.78f, 0.28f }, kInk );
                    Piece( Shape::Sphere, { i * 1.39f, 0.39f, -0.80f }, { 0.42f, 0.42f, 0.14f }, milk );
                }
            }
            if( print == Camp )
            {
                Box( { 1.f, 0.36f, -1.32f }, { 1.5f, 1.5f, 0.6f }, kAmber, 45.f, 0.49f );
                Box( { 1.f, 0.31f, -0.99f }, { 1.13f, 1.13f, 0.09f }, red, 45.f, 0.25f );
                for( int i = -2; i <= 2; ++i )
                    Box( { 0.075f * i, 0.38f, 0.71f }, { 0.1f, 0.51f - std::abs( i ) * 0.065f, 0.11f }, kAmber, i * 13.f, 4.f );
                LightAt( { 0.f, 0.58f, 0.85f }, { 1.f, 0.44f, 0.13f }, 3.4f );
            }
            Box( { 0.f, -0.09f, 0.f }, { 10.f, 0.17f, 5.f }, print == Summit ? milk : kInk );
            LightAt( { 1.25f, 2.44f, 1.9f }, { 1.f, 0.87f, 0.72f }, print == Camp ? 2.6f : 9.f );
            LightAt( { -1.4f, 1.85f, 1.22f }, { 0.72f, 0.82f, 1.f }, print == Camp ? 1.8f : 5.2f );
            LightAt( { -0.52f, 2.4f, -0.82f }, print == Summit ? mint : kAmber, 7.2f );
        }
    };

    // People are built once in roster order. A smaller band still gets all seven
    // compositions, with no invented friends and no one appearing twice in a print.
    int FirstInFrame( int print, int available )
    {
        // Rotate the group so the player stands in the middle of the last print.
        return print == Family ? available - available / 2 : print == Roof ? 3 : print * 2;
    }

    int GroupSize( int print, int available )
    {
        return std::min( available, print == Family ? available : print == Summit || print == Camp || print == Van ? 3 : 2 );
    }


    void PoseFor( Performer& person, int print, int slot, int count )
    {
        const float place = slot - ( count - 1 ) * 0.5f;
        const float inward = place < 0.f ? 1.f : -1.f;
        const int near = inward > 0.f ? 1 : 0;
        const int far = 1 - near;
        const bool embrace = ( print == Roof || print == Lake ) && count == 2;
        const bool seated = print == Camp || print == Booth;
        const bool outer = place != 0.f;
        const float spacing = embrace ? 0.415f : print == Family ? 0.49f : seated ? 0.61f : 0.68f;
        const float yaw = !outer ? 0.f : inward * ( embrace ? 38.f : seated ? 28.f : print == Family ? 8.f : 15.f );
        const float depth = print == Family ? -0.065f * std::abs( place ) : print == Van ? slot * 0.1f : 0.f;
        person.Root()->SetPosition( kStudio + Vector3( place * spacing, 0.f, depth ) );
        person.Root()->SetRotation( Vector3( 0.f, yaw, 0.f ) );
        Performer::Pose pose;
        pose.Seated = seated;
        pose.SeatHeight = print == Camp ? 0.31f : 0.54f;
        pose.Lean = seated ? 12.f : slot % 2 ? -4.f : 4.f;
        pose.Side = outer ? inward * ( embrace ? 4.f : print == Family ? 2.9f : 7.f ) : 0.f;
        pose.HeadTurn = -yaw * ( print == Booth || print == Roof ? 0.12f : 0.82f );
        pose.HeadTilt = ( slot % 2 ? -1.f : 1.f ) * ( 5.f + print );
        pose.Nod = print == Camp ? 14.f : -3.f + ( slot % 3 ) * 3.f;
        pose.Mouth = ( slot + print ) % 3 == 1 ? 0.31f : 0.f;
        const auto reach = [&pose]( int side, glm::vec3 hand, glm::vec3 elbow ) {
            auto& arm = pose.Arms[side];
            arm.Reach = true;
            arm.Target = hand;
            arm.Pole = elbow;
            arm.FollowReach = true;
            arm.Grip = 0.1f;
        };
        if( embrace )
        {
            // One arm around the back, the other across the near shoulder. The
            // targets are in the wearer's turned frame, not in the camera plane.
            const float high = slot == 0 ? 1.43f : 1.19f;
            reach( near, { inward * 0.59f, high, 0.26f }, { inward, 0.2f, -1.f } );
            reach( far, { inward * 0.15f, 2.54f - high, 0.47f }, { -inward, -0.45f, 1.f } );
            pose.HeadTilt = inward * 7.f;
        }
        else if( print == Family && count > 1 )
        {
            // A line of linked shoulders. Stagger the elbows and wrap palms
            // forward around the neighbouring upper arms.
            for( int side : { 0, 1 } )
            {
                const float sign = side ? 1.f : -1.f;
                if( ( side && slot + 1 < count ) || ( !side && slot ) )
                {
                    const bool high = slot % 2 == 0;
                    reach( side, { sign * 0.61f, high ? 1.42f : 1.16f, high ? 0.02f : -0.15f },
                        { sign * 0.29f, high ? 0.39f : -0.54f, -1.f } );
                }
                else if( slot == 0 )
                {
                    pose.Arms[side] = { 144.f, 34.f, 22.f };
                }
                else
                {
                    pose.Arms[side] = { 54.f, 30.f, 86.f };
                }
            }
        }
        else if( seated )
        {
            for( int side : { 0, 1 } )
                reach( side, { side ? 0.19f : -0.19f, pose.SeatHeight + 0.28f, 0.43f }, { side ? 1.f : -1.f, -1.f, 0.f } );
            if( print == Booth && slot == 0 ) pose.Arms[far] = { 102.f, 56.f, 73.f };
        }
        else if( print == Summit )
        {
            pose.Offset.y = slot % 2 ? 0.f : 0.19f;
            pose.Legs[far].Spread = outer ? 28.f : 6.f;
            pose.Arms[near] = { 148.f, 18.f, 13.f };
            pose.Arms[far] = { 153.f, 39.f, 21.f };
            pose.Nod = -13.f;
        }
        else
        {
            pose.Crouch = outer ? 0.f : 0.22f;
            pose.Lean = outer ? -3.f : 18.f;
            pose.Arms[far] = { 85.f + 29.f * slot, 42.f, 63.f };
            pose.Arms[near] = { 31.f, 14.f, 49.f };
            pose.Arms[far].Grip = slot ? 0.f : 0.95f;
        }
        person.Apply( pose );
        person.UpdateFur( 0.f, true );
    }
}


std::string FinaleAlbum::PrintPath( int inIndex )
{
    return "Assets/Textures/Finale/Print" + std::to_string( inIndex ) + ".rendertexture";
}


std::vector<FinaleAlbum::Signature> FinaleAlbum::Signatures( const std::vector<BandRoster::Member>& inBand )
{
    std::vector<Signature> result;
    const int count = static_cast<int>( inBand.size() );
    // The camera looks back down -Z. World +X is the left edge of the print.
    for( int i = count - 1; i >= 0; --i )
    {
        const auto& member = inBand[( FirstInFrame( Family, count ) + i ) % count];
        result.push_back( { member.Name, member.Body == Fursuit::kBody } );
    }
    return result;
}


void FinaleAlbum::Begin( World& inWorld, std::vector<BandRoster::Member> inBand )
{
    Clear();
    if( inBand.empty() ) return;
    m_autographs = Signatures( inBand );
    m_cast.Begin( inWorld );
    m_band = std::move( inBand );
    m_people.reserve( m_band.size() );
    m_print = 0;
}


void FinaleAlbum::Strike()
{
    m_scenery.Clear();
    m_cast.Clear();
    m_camera = {};
    m_people.clear();
    m_band.clear();
    m_wait = 0;
}


void FinaleAlbum::Clear()
{
    Strike();
    m_autographs.clear();
    m_prints = {};
    m_print = -1;
}


void FinaleAlbum::Develop()
{
    if( m_print < 0 || Ready() ) return;
    if( ++m_wait > 180 )
    {
        // No camera support, missing costume or failed target. Keep the live
        // wide and dedication instead of holding up the music or showing black.
        YIKES_FMT( "[Venues] Could not expose finale print %d", m_print );
        Clear();
        return;
    }
    if( m_people.size() < m_band.size() )
    {
        const auto& member = m_band[m_people.size()];
        Performer::Look look;
        look.ModelPath = BandRoster::BodyModel( member.Body );
        look.TexturePath = BandRoster::SkinTexture( member.Skin );
        look.Colors = member.Colors;
        look.Attachments = member.Attachments;
        m_people.emplace_back().Build( m_cast, nullptr, kStudio, 0.f, look );
        return;
    }
    if( !m_prints[m_print] )
    {
        for( auto& person : m_people )
            if( !person.IsReady() ) return;
        Arrange();
        return;
    }
    // Allow a world sync for the new geometry and the posed skin matrices.
    // Count actual renders, including when a cached print is reused on retry.
    if( m_prints[m_print]->GetRenderCount() - m_exposure < 3 ) return;
    m_scenery.Clear();
    m_wait = 0;
    if( ++m_print == Count )
    {
        INFO_FMT( "[Venues]", "Finale: %d tour photos ready with %d band members", Count, static_cast<int>( m_people.size() ) );
        Strike();
    }
    else
    {
        // Change target in the same update as the change of scenery. Even
        // one more exposure of the bare set would overwrite the last print.
        Arrange();
    }
}


void FinaleAlbum::Arrange()
{
    const int available = static_cast<int>( m_people.size() );
    const int count = GroupSize( m_print, available );
    const int first = FirstInFrame( m_print, available );
    for( int i = 0; i < available; ++i )
    {
        auto& person = m_people[( first + i ) % available];
        person.Show( i < count );
        if( i < count ) PoseFor( person, m_print, i, count );
    }

    m_scenery.Begin( *m_cast.GetWorld() );
    auto root = m_scenery.Group( "Tour photo", nullptr, kStudio );
    if( !root ) return;
    Set{ m_scenery, &root->GetComponent<Transform>() }.Dress( m_print );
    if( !m_camera )
    {
        m_camera = m_cast.Group( "Instant camera", nullptr );
        if( !m_camera ) return;
        auto& lens = m_camera->AddComponent<Camera>();
        lens.RenderWhenUnseen = true;
        lens.SunShadows = lens.AmbientOcclusion = lens.VolumetricFog = false;
        lens.Near = 0.08f;
        lens.Far = 16.f;
        lens.SetFOV( 33.f );
        auto& post = m_camera->AddComponent<PostProcess>();
        post.AmbientOcclusion = post.Fog = post.AutoExposure = false;
        post.FXAA = post.Bloom = true;
        post.BloomIntensity = 0.12f;
        post.VignetteIntensity = 0.32f;
        post.Saturation = 1.18f;
        post.Contrast = 1.05f;
    }
    auto& lens = m_camera->GetComponent<Camera>();
    lens.TargetTexture = Path( PrintPath( m_print ) );
    auto& print = m_prints[m_print];
    print = ResourceCache::GetInstance().Get<Moonlight::Texture>( lens.TargetTexture );
    if( !print || !print->IsRenderTarget() )
    {
        Clear();
        return;
    }
    m_exposure = print->GetRenderCount();
    const float width = m_print == Family ? 1.0f + count * 0.505f : m_print == Summit || m_print == Van ? 1.58f + 0.63f * count :
        m_print == Camp ? 1.25f + count * 0.52f : m_print == Booth ? 1.76f : 1.51f;
    const float height = m_print == Camp ? 0.94f : m_print == Booth ? 1.09f : m_print == Family ? 1.31f :
        m_print == Van ? 1.25f : m_print == Summit ? 1.32f : 1.47f;
    const float rise = m_print == Summit ? -0.35f : m_print == Van ? 0.41f : 0.08f;
    auto& eye = m_camera->GetComponent<Transform>();
    eye.SetPosition( kStudio + Vector3( 0.f, height + rise, width / ( 2.f * std::tan( glm::radians( 16.5f ) ) * 4.f / 3.f ) ) );
    eye.LookAt( kStudio + Vector3( 0.f, height, 0.f ) );
}
