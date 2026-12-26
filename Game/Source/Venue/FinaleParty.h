#pragma once
#include "Venue/FinaleTapeMotion.h"
#include "Venue/VenueKit.h"
#include "Components/Transform.h"
#include "CoreGame/BandRoster.h"
#include "CoreGame/Progression.h"
#include <optional>

// Offstage, between songs. The room kit owns every mesh. Keep this cast under
// the same sleeping root as the yard so it can be streamed and cancelled with it.
namespace FinaleTape
{
    inline Performer::Pose PartyPose( Action bit, float t, std::optional<float> vocalMouth = {} )
    {
        Performer::Pose pose;
        if( bit == Action::PoolDare )
        {
            // Brace one hand on the coping and kick water at the operator.
            const float kick = Ramp( t, 0.31f, 0.45f ) - Ramp( t, 0.47f, 0.67f );
            const float laugh = Ramp( t, 0.44f, 0.58f );
            const float bounce = laugh * std::sin( 37.f * t );
            pose.Seated = true;
            pose.SeatHeight = 0.54f;
            pose.Lean = 8.f - 24.f * kick + 7.f * laugh + 4.f * bounce;
            pose.Nod = 22.f - 15.f * Ramp( t, 0.12f, 0.28f ) + 24.f * kick - 9.f * bounce;
            pose.HeadTilt = -10.f * laugh;
            pose.HeadTurn = -19.f * ( 1.f - Ramp( t, 0.10f, 0.28f ) );
            pose.Mouth = vocalMouth.value_or( 0.11f + 0.50f * laugh + 0.16f * bounce );
            for( int side : { 0, 1 } )
            {
                const float outward = side ? 1.f : -1.f;
                auto& leg = pose.Legs[side];
                leg.Reach = true;
                leg.Target = { outward * 0.15f, 0.06f + ( side ? 0.05f : 0.52f ) * kick, 0.44f + ( side ? 0.f : 0.34f ) * kick };
                leg.Pole = { 0.f, 1.f, 1.f };
                leg.Toe = side ? 4.f : -44.f * kick;
                auto& arm = pose.Arms[side];
                arm.Reach = true;
                arm.Target = { outward * 0.32f, 0.51f, -0.15f };
                arm.Pole = { outward, 0.f, -1.f };
                arm.Palm = { 0.f, -1.f, 0.f };
                arm.Fingers = { 0.f, 0.f, 1.f };
            }
        }
        else if( bit == Action::LastCup )
        {
            // Looking down the pong table, notices the camera. Clink the red
            // cup against the lens and give the filmer a very serious nod.
            const float look = Ramp( t, 0.10f, 0.30f );
            const float toast = Ramp( t, 0.36f, 0.62f ) - Ramp( t, 0.69f, 0.89f );
            const float nod = Ramp( t, 0.76f, 0.86f ) - Ramp( t, 0.87f, 0.98f );
            pose.Turn = -24.f * ( 1.f - look );
            pose.HeadTurn = -36.f + 42.f * look;
            pose.HeadTilt = 7.f * look;
            pose.Nod = 21.f - 19.f * look - 20.f * toast + 17.f * nod;
            pose.Lean = 14.f - 12.f * look + 16.f * toast;
            pose.Mouth = 0.36f * ( 1.f - look ) + 0.18f * toast;
            pose.Arms[0] = { 28.f, 24.f, 37.f };
            auto& hand = pose.Arms[1];
            hand.Reach = hand.FollowReach = true;
            hand.Grip = 0.68f;
            hand.Pole = { 0.9f, -1.f, 0.f };
            hand.Target = { 0.25f - 0.14f * toast, 1.01f + 0.17f * look + 0.28f * toast, 0.33f + 0.48f * toast };
            hand.Palm = { -1.f, 0.f, 0.f };
            hand.Fingers = { 0.f, 0.f, 1.f };
        }
        else if( bit == Action::CrashIn )
        {
            // A 0.92 s flight at earth gravity. Load into the mat, land with
            // bent knees, then get right up to the camera to check the take.
            const float u = std::clamp( ( t - 0.24f ) / 0.40f, 0.f, 1.f );
            const float air = 4.f * u * ( 1.f - u );
            const float load = Ramp( t, 0.03f, 0.16f ) - Ramp( t, 0.16f, 0.24f )
                + Ramp( t, 0.64f, 0.72f ) - Ramp( t, 0.72f, 0.86f );
            const float close = Ramp( t, 0.76f, 0.95f );
            pose.Offset.y = 1.04f * air;
            pose.Crouch = 0.32f * load + 0.12f * close;
            pose.Lean = 24.f * load + 24.f * close;
            pose.Nod = 14.f + 13.f * air - 31.f * close - 8.f * load;
            pose.HeadTilt = 15.f * close;
            pose.Mouth = 0.13f + 0.62f * air + 0.41f * close;
            for( int i : { 0, 1 } )
            {
                pose.Arms[i] = { 9.f - 31.f * load + 128.f * air, 19.f + 38.f * air + 16.f * load, 17.f };
                pose.Legs[i].Spread = 12.f + 17.f * air;
                pose.Legs[i].Toe = 19.f * air;
            }
        }
        return pose;
    }

    class Party
    {
    public:
        void Build( VenueKit& kit, Transform& root )
        {
            for( const auto& mark : seats )
            {
                BandRoster::Member member;
                if( !BandRoster::Find( VenueData::MemberName( mark.Role ), Progression::GetInstance(), PlayerProfile::GetInstance(), member ) ) continue;
                Performer::Look look;
                look.ModelPath = BandRoster::BodyModel( member.Body );
                look.TexturePath = BandRoster::SkinTexture( member.Skin );
                look.Colors = member.Colors;
                look.Attachments = member.Attachments;
                auto& person = m_people[mark.Role].emplace();
                person.Build( kit, &root, mark.Feet, 0.f, look );
                person.Show( false );
                if( mark.Role == VenueData::Bass && person.Root() )
                    m_cup = kit.Prop( "Assets/Venues/Backyard/Models/PaperCup.obj", {}, 1.25f, 0.f, person.Root() );
            }
            for( auto& drop : m_drops )
            {
                drop = kit.Piece( Moonlight::MeshType::Sphere, {}, { 0.038f, 0.053f, 0.038f }, { 0.23f, 0.85f, 1.f },
                    &root, { 0.12f, 0.55f, 0.78f }, false, "Splash" );
                if( drop ) drop->SetActive( false );
            }
        }

        bool Act( const Cue* cue, float t, std::optional<float> vocalMouth = {} )
        {
            for( const auto& mark : seats )
            {
                auto& person = m_people[mark.Role];
                if( person ) person->Show( cue && cue->Lead == mark.Role );
            }
            const auto role = cue ? cue->Lead : VenueData::MemberCount;
            auto* actor = role < VenueData::MemberCount && m_people[role] ? &*m_people[role] : nullptr;
            if( actor && !actor->IsReady() )
            {
                actor->Show( false );
                actor = nullptr;
            }
            // Drops leave the same arc of the shoe, crossing the lens in a
            // staggered fan. Randomness or a particle timer would break seeks.
            for( size_t i = 0; i < m_drops.size(); ++i )
            {
                auto& drop = m_drops[i];
                if( !drop ) continue;
                const float age = ( t - 0.343f ) * 2.9f - 0.026f * ( i % 5 );
                const float y = -0.065f + ( 3.2f + 0.14f * ( i % 7 ) - 4.905f * age ) * age;
                const bool shown = actor && cue->Bit == Action::PoolDare && age > 0.f && y > -0.075f;
                if( shown != drop->IsActiveSelf() ) drop->SetActive( shown );
                if( shown ) drop->GetComponent<Transform>().SetPosition( { 6.20f + 1.2f * std::sin( 4.f * i ) * age, y,
                    -9.18f + ( 0.42f + 0.12f * ( i % 6 ) ) * age } );
            }
            if( !actor ) return false;
            actor->Apply( PartyPose( cue->Bit, t, vocalMouth ) );
            actor->UpdateFur( 0.f, true );
            if( role == VenueData::Bass && m_cup )
                m_cup->GetComponent<Transform>().SetPosition( Vector3( actor->Hand( 1 ) ) + Vector3( -0.037f, -0.06f, 0.038f ) );
            return true;
        }

    private:
        struct Mark { VenueData::Member Role; Vector3 Feet; };
        const Mark seats[3] = {
            { VenueData::Vocals, { 6.32f, -0.41f, -9.59f } },
            { VenueData::Bass, { -9.52f, 0.f, -12.93f } },
            { VenueData::Drums, { 9.66f, 0.77f, -16.82f } }
        };
        std::array<std::optional<Performer>, VenueData::MemberCount> m_people;
        std::array<EntityHandle, 19> m_drops;
        EntityHandle m_cup;
    };
}
