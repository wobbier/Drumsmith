#include "Venue/StageFx.h"
#include "Venue/VenueKit.h"
#include "Venue/VenuePlan.h"
#include "Venue/VenueTiming.h"
#include "Core/CommandLine.h"
#include "Components/Effects/ParticleSystem.h"
#include "Components/Lighting/Light.h"
#include "Components/Transform.h"
#include "Math/Quaternion.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace
{
    using Shape = Moonlight::MeshType;
    constexpr int kClub = 1;
    constexpr int kFestival = 2;
    // Confetti is square paper, not the particle shader's round dot.
    constexpr const char* kConfettiTexture = "Assets/Textures/Venue/Confetti.png";

    // Emission rates while an effect runs, particles a second per emitter.
    constexpr float kFlameRate = 240.f;
    constexpr float kJetRate = 140.f;
    constexpr float kSparkRate = 380.f;
    constexpr float kLowFogRate = 12.f;
    constexpr int kConfettiSalvo = 260;
    constexpr int kShellStars = 240;

    // Where things stand, in venue space. The flame pots and jets alternate along the stage's
    // front edge, clear of the floor cans (x 2.4 and 6.8) and the singer's wedges.
    constexpr float kPotX[] = { -7.5f, -3.f, 3.f, 7.5f };
    constexpr float kJetX[] = { -8.3f, -5.2f, -1.5f, 1.5f, 5.2f, 8.3f };
    constexpr float kSparkX[] = { -8.7f, -4.4f, 4.4f, 8.7f };

    ParticleSystem* SystemOf( const EntityHandle& inEmitter )
    {
        return inEmitter && inEmitter->HasComponent<ParticleSystem>() ? &inEmitter->GetComponent<ParticleSystem>() : nullptr;
    }


    // Where a system's particles are simulated. The additive ones (flames, embers, sparks,
    // firework stars) run on the GPU where the device has compute; elsewhere the engine silently
    // keeps them on the CPU. The alpha-blended ones (CO2, dry ice, dust, confetti) stay on the CPU:
    // the GPU sorts each alpha system for every camera, and with pools this small the sort's
    // dispatches cost more than the CPU simulation they save (Docs/Venue-and-Band.md).
    // --stagefx-cpu forces everything onto the CPU, --stagefx-gpu-alpha moves the alpha ones to
    // the GPU too (--stagefx-sort-every keeps the feeds sorting for themselves): A/B stills, timings.
    void ChooseSimulation( ParticleSystem& inSystem )
    {
        static const bool forceCpu = CommandLine::Has( "--stagefx-cpu" );
        static const bool gpuAlpha = CommandLine::Has( "--stagefx-gpu-alpha" );
        static const bool sortEvery = CommandLine::Has( "--stagefx-sort-every" );
        const bool additive = inSystem.Blend == Moonlight::ParticleBlend::Additive;
        inSystem.Simulation = !forceCpu && ( additive || gpuAlpha ) ? ParticleSimulation::GPU : ParticleSimulation::CPU;
        // The screen-feed cameras reuse the main camera's alpha order rather than sorting for themselves.
        inSystem.GpuSortCameras = sortEvery ? Moonlight::ParticleSortCameras::Every : Moonlight::ParticleSortCameras::MainCamera;
    }


    void SetRate( const EntityHandle& inEmitter, float inRate )
    {
        if( ParticleSystem* system = SystemOf( inEmitter ) )
        {
            system->EmissionRate = inRate;
        }
    }
}


EntityHandle StageFx::Emitter( VenueKit& inKit, Transform& inRoot, const char* inName, const Vector3& inPosition, const Vector3& inDirection )
{
    EntityHandle entity = inKit.Group( inName, &inRoot, inPosition );
    if( !entity )
    {
        return entity;
    }
    // A cone emits along its entity's up axis: turn that onto the direction.
    const Vector3 direction = inDirection.Normalized();
    const Vector3 axis = Vector3( 0.f, 1.f, 0.f ).Cross( direction );
    if( axis.Length() > 0.001f )
    {
        entity->GetComponent<Transform>().SetRotation( Quaternion::AngleAxis( std::acos( std::clamp( direction.y, -1.f, 1.f ) ), axis.Normalized() ) );
    }
    ParticleSystem& system = entity->AddComponent<ParticleSystem>();
    // Idle until fired.
    system.Looping = true;
    system.EmissionRate = 0.f;
    system.BurstCount = 0;
    system.SimulationSpace = ParticleSpace::World;
    return entity;
}


namespace
{
    // The stock confetti and firework colour pairs; an authored effect loaded with black takes
    // the next pair.
    const Vector3 kConfettiColors[][2] = {
        { Vector3( 1.f, 0.1f, 0.25f ), Vector3( 1.f, 0.85f, 0.1f ) },
        { Vector3( 0.1f, 0.6f, 1.f ), Vector3( 1.f, 1.f, 1.f ) },
        { Vector3( 1.f, 0.2f, 0.8f ), Vector3( 0.2f, 1.f, 0.5f ) },
        { Vector3( 1.f, 0.5f, 0.05f ), Vector3( 0.3f, 0.9f, 1.f ) },
        { Vector3( 1.f, 1.f, 1.f ), Vector3( 1.f, 0.8f, 0.2f ) },
        { Vector3( 1.f, 1.f, 1.f ), Vector3( 0.9f, 0.15f, 0.2f ) },
    };
    const Vector3 kShellColors[] = {
        Vector3( 1.f, 0.75f, 0.3f ), Vector3( 1.f, 0.95f, 0.7f ),
        Vector3( 1.f, 0.15f, 0.2f ), Vector3( 1.f, 0.5f, 0.3f ),
        Vector3( 0.2f, 0.6f, 1.f ), Vector3( 0.7f, 0.9f, 1.f ),
        Vector3( 0.3f, 1.f, 0.4f ), Vector3( 0.9f, 1.f, 0.6f ),
        Vector3( 1.f, 0.3f, 0.9f ), Vector3( 1.f, 0.8f, 1.f ),
        Vector3( 1.f, 1.f, 1.f ), Vector3( 1.f, 0.85f, 0.5f ),
    };
    constexpr size_t kShellPairs = sizeof( kShellColors ) / sizeof( kShellColors[0] ) / 2;
    // Shells in an authored launcher (the festival's stock one has six).
    constexpr int kLauncherShells = 3;

    bool Loaded( const Vector3& inColor )
    {
        return inColor.x > 0.f || inColor.y > 0.f || inColor.z > 0.f;
    }
}


float StageFx::Response( VenueFx::Effect inKind, VenueFx::When inCue, Moment inMoment )
{
    // The stock show: what each kind does on a lift, a peak and the chart's pyro.
    float lift = 0.f, peak = 0.f, pyro = 0.f, lesser = 0.f;
    switch( inKind )
    {
    case VenueFx::Effect::Flame: peak = 1.f; pyro = 1.f; lesser = 1.f; break;
    case VenueFx::Effect::CO2: lift = 0.8f; peak = 1.3f; lesser = 0.8f; break;
    case VenueFx::Effect::Sparks: peak = 3.5f; lesser = 2.f; break;
    case VenueFx::Effect::Confetti: peak = 1.f; lesser = 0.5f; break;
    case VenueFx::Effect::Fireworks: lift = 0.5f; peak = 1.f; lesser = 0.5f; break;
    }
    switch( inCue )
    {
    case VenueFx::When::Show: return inMoment == Moment::Lift ? lift : inMoment == Moment::Peak ? peak : pyro;
    case VenueFx::When::Peak: return inMoment == Moment::Peak ? peak : 0.f;
    case VenueFx::When::Lift: return inMoment == Moment::Peak ? peak : inMoment == Moment::Lift ? ( lift > 0.f ? lift : lesser ) : 0.f;
    case VenueFx::When::Pyro: return inMoment == Moment::Pyro ? ( pyro > 0.f ? pyro : lesser ) : 0.f;
    }
    return 0.f;
}


int StageFx::Shells( float inShare, int inPool )
{
    return std::clamp( static_cast<int>( std::lround( std::max( inShare, 0.f ) * static_cast<float>( inPool ) * 2.f / 3.f ) ), 0, std::max( inPool, 0 ) );
}


StageFx::Pot StageFx::MakePot( VenueKit& inKit, Transform& inParent, const Vector3& inBase, float inSize, bool inHousing, bool inGlow, const Vector3& inLightOffset )
{
    // A flame pot: a column of fire, the embers it throws off and the light it casts.
    const Vector3 up( 0.f, 1.f, 0.f );
    Pot pot;
    pot.Base = inBase;
    pot.Size = inSize;
    if( inHousing )
    {
        inKit.Box( pot.Base + Vector3( 0.f, 0.1f, 0.f ), Vector3( 0.4f, 0.2f, 0.4f ) * inSize, Vector3( 0.03f, 0.03f, 0.03f ), &inParent );
    }
    // (Hidden by scale until it burns: Update.)
    pot.Flame = inKit.Piece( Shape::Capsule, pot.Base, Vector3( 0.3f, 3.f, 0.3f ) * inSize, Vector3( 0.f, 0.f, 0.f ), &inParent, Vector3( 40.f, 16.f, 3.f ), false );
    if( pot.Flame ) pot.Flame->GetComponent<Transform>().SetScale( Vector3( 0.0001f, 0.0001f, 0.0001f ) );
    pot.Fire = Emitter( inKit, inParent, "Flame", pot.Base + Vector3( 0.f, 0.25f, 0.f ), up );
    if( ParticleSystem* fire = SystemOf( pot.Fire ) )
    {
        fire->MaxParticles = 300;
        fire->Shape = ParticleShape::Cone;
        fire->ShapeRadius = 0.12f * inSize;
        fire->ConeAngle = 5.f;
        fire->Lifetime = Vector2( 0.22f, 0.5f );
        fire->Speed = Vector2( 8.f, 14.f ) * inSize;
        fire->Size = Vector2( 0.5f, 0.9f ) * inSize;
        fire->EndSize = 0.3f;
        fire->StartColor = Vector3( 1.f, 0.5f, 0.1f );
        fire->StartColor2 = Vector3( 1.f, 0.78f, 0.28f );
        fire->EndColor = Vector3( 0.85f, 0.1f, 0.02f );
        fire->StartAlpha = 0.9f;
        fire->EndAlpha = 0.f;
        fire->FadeIn = 0.05f;
        fire->Intensity = 5.f;
        fire->Gravity = -0.3f;
        fire->Drag = 1.2f;
        fire->NoiseStrength = 2.f;
        fire->NoiseFrequency = 1.5f;
        fire->Blend = Moonlight::ParticleBlend::Additive;
        fire->SoftParticleDistance = 0.3f;
        ChooseSimulation( *fire );
    }
    pot.Embers = Emitter( inKit, inParent, "Embers", pot.Base + Vector3( 0.f, 1.2f * inSize, 0.f ), up );
    if( ParticleSystem* embers = SystemOf( pot.Embers ) )
    {
        embers->MaxParticles = 200;
        embers->Shape = ParticleShape::Cone;
        embers->ShapeRadius = 0.2f * inSize;
        embers->ConeAngle = 28.f;
        embers->Lifetime = Vector2( 1.2f, 2.8f );
        embers->Speed = Vector2( 2.f, 7.f ) * inSize;
        embers->Size = Vector2( 0.03f, 0.06f );
        embers->EndSize = 0.4f;
        embers->StartColor = Vector3( 1.f, 0.55f, 0.15f );
        embers->StartColor2 = Vector3( 1.f, 0.8f, 0.4f );
        embers->EndColor = Vector3( 0.9f, 0.15f, 0.02f );
        embers->EndAlpha = 0.f;
        embers->Intensity = 7.f;
        embers->Gravity = -0.04f;
        embers->Drag = 0.9f;
        embers->NoiseStrength = 2.5f;
        embers->NoiseFrequency = 0.8f;
        embers->Blend = Moonlight::ParticleBlend::Additive;
        embers->SoftParticleDistance = 0.05f;
        ChooseSimulation( *embers );
    }
    if( inGlow )
    {
        pot.Light = inKit.Group( "PyroLight", &inParent, pot.Base + inLightOffset );
        if( pot.Light )
        {
            Light& light = pot.Light->AddComponent<Light>();
            light.LightType = Moonlight::LightType::Point;
            light.Color = Vector3( 1.f, 0.55f, 0.2f );
            light.Intensity = 0.f;
            light.Range = 14.f * inSize;
            light.CastShadows = false;
        }
    }
    return pot;
}


EntityHandle StageFx::MakeJet( VenueKit& inKit, Transform& inParent, const Vector3& inBase, const Vector3& inDirection, float inSize, bool inHousing )
{
    // A CO2 jet: a white plume that shoots up, billows and takes the colour of whatever lights it.
    if( inHousing )
    {
        inKit.Box( inBase + Vector3( 0.f, 0.07f, 0.f ), Vector3( 0.22f, 0.14f, 0.22f ) * inSize, Vector3( 0.05f, 0.05f, 0.055f ), &inParent );
    }
    EntityHandle jet = Emitter( inKit, inParent, "CO2 Jet", inBase + Vector3( 0.f, 0.2f, 0.f ), inDirection );
    if( ParticleSystem* plume = SystemOf( jet ) )
    {
        plume->MaxParticles = 260;
        plume->Shape = ParticleShape::Cone;
        plume->ShapeRadius = 0.06f * inSize;
        plume->ConeAngle = 4.f;
        plume->Lifetime = Vector2( 0.7f, 1.3f );
        plume->Speed = Vector2( 15.f, 23.f ) * inSize;
        plume->Size = Vector2( 0.3f, 0.55f ) * inSize;
        plume->EndSize = 5.f;
        plume->StartColor = Vector3( 0.42f, 0.45f, 0.5f );
        plume->StartColor2 = Vector3( 0.55f, 0.55f, 0.55f );
        plume->EndColor = Vector3( 0.45f, 0.46f, 0.5f );
        plume->StartAlpha = 0.34f;
        plume->EndAlpha = 0.f;
        plume->FadeIn = 0.04f;
        plume->Intensity = 1.f;
        plume->Gravity = -0.02f;
        plume->Drag = 2.4f;
        plume->NoiseStrength = 1.2f;
        plume->NoiseFrequency = 0.7f;
        plume->AngularVelocity = Vector2( -30.f, 30.f );
        plume->Blend = Moonlight::ParticleBlend::Alpha;
        plume->Lit = true;
        plume->SoftParticleDistance = 0.6f;
        ChooseSimulation( *plume );
    }
    return jet;
}


EntityHandle StageFx::MakeFountain( VenueKit& inKit, Transform& inParent, const Vector3& inBase, float inSize, bool inHousing )
{
    // A spark fountain: a spray of gold streaks that arcs over and dies before it lands.
    if( inHousing )
    {
        inKit.Piece( Shape::Cylinder, inBase + Vector3( 0.f, 0.1f, 0.f ), Vector3( 0.16f, 0.2f, 0.16f ) * inSize, Vector3( 0.05f, 0.05f, 0.055f ), &inParent );
    }
    EntityHandle fountain = Emitter( inKit, inParent, "Spark Fountain", inBase + Vector3( 0.f, 0.22f, 0.f ), Vector3( 0.f, 1.f, 0.f ) );
    if( ParticleSystem* sparks = SystemOf( fountain ) )
    {
        sparks->MaxParticles = 500;
        sparks->Shape = ParticleShape::Cone;
        sparks->ShapeRadius = 0.03f * inSize;
        sparks->ConeAngle = 9.f;
        sparks->Lifetime = Vector2( 0.5f, 1.05f );
        sparks->Speed = Vector2( 7.f, 12.f ) * inSize;
        sparks->Size = Vector2( 0.03f, 0.06f );
        sparks->EndSize = 0.4f;
        sparks->StartColor = Vector3( 1.f, 0.72f, 0.32f );
        sparks->StartColor2 = Vector3( 1.f, 0.92f, 0.65f );
        sparks->EndColor = Vector3( 1.f, 0.35f, 0.08f );
        sparks->EndAlpha = 0.f;
        sparks->FadeIn = 0.f;
        sparks->Intensity = 9.f;
        sparks->Gravity = 1.f;
        sparks->Drag = 0.5f;
        sparks->NoiseStrength = 0.6f;
        sparks->Blend = Moonlight::ParticleBlend::Additive;
        sparks->Alignment = Moonlight::ParticleAlignment::Stretched;
        sparks->StretchFactor = 0.05f;
        sparks->SoftParticleDistance = 0.05f;
        ChooseSimulation( *sparks );
    }
    return fountain;
}


EntityHandle StageFx::MakeCannon( VenueKit& inKit, Transform& inParent, const Vector3& inPosition, const Vector3& inAim, const Vector3& inColorA, const Vector3& inColorB, float inSize )
{
    // A confetti cannon, loaded with two colours that mix in the air.
    EntityHandle emitter = Emitter( inKit, inParent, "Confetti Cannon", inPosition, inAim );
    if( ParticleSystem* paper = SystemOf( emitter ) )
    {
        paper->MaxParticles = 1200;
        paper->Shape = ParticleShape::Cone;
        paper->ShapeRadius = 0.15f * inSize;
        paper->ConeAngle = 32.f;
        paper->Lifetime = Vector2( 5.f, 9.f );
        paper->Speed = Vector2( 7.f, 17.f ) * inSize;
        paper->Size = Vector2( 0.07f, 0.12f );
        paper->EndSize = 1.f;
        paper->StartColor = inColorA;
        paper->StartColor2 = inColorB;
        // The colour over life runs toward EndColor: hold the pair's middle so the paper keeps its colour.
        paper->EndColor = ( inColorA + inColorB ) * 0.5f;
        paper->StartAlpha = 1.f;
        paper->EndAlpha = 0.5f;
        paper->FadeIn = 0.f;
        paper->Intensity = 1.5f;
        paper->Gravity = 0.09f;
        paper->Drag = 1.7f;
        paper->NoiseStrength = 2.4f;
        paper->NoiseFrequency = 0.5f;
        paper->AngularVelocity = Vector2( -540.f, 540.f );
        paper->Texture = Path( kConfettiTexture );
        paper->Blend = Moonlight::ParticleBlend::Alpha;
        paper->SoftParticleDistance = 0.f;
        ChooseSimulation( *paper );
    }
    return emitter;
}


StageFx::Launcher StageFx::MakeLauncher( VenueKit& inKit, Transform& inParent, int inShells, size_t inFirstColor, const Vector3* inColors, const Vector3& inCentre, const Vector3& inSpread, float inSize )
{
    // Fireworks: shells that burst somewhere around the centre, each its own colour pair (from
    // inColors when given, else the stock pairs in turn from inFirstColor).
    Launcher launcher;
    launcher.Centre = inCentre;
    launcher.Spread = inSpread;
    for( int i = 0; i < inShells; ++i )
    {
        const size_t pair = ( inFirstColor + static_cast<size_t>( i ) ) % kShellPairs;
        const Vector3& a = inColors ? inColors[0] : kShellColors[pair * 2];
        const Vector3& b = inColors ? inColors[1] : kShellColors[pair * 2 + 1];
        Shell shell;
        shell.Burst = Emitter( inKit, inParent, "Firework", inCentre, Vector3( 0.f, 1.f, 0.f ) );
        if( ParticleSystem* stars = SystemOf( shell.Burst ) )
        {
            stars->MaxParticles = 600;
            stars->Shape = ParticleShape::Sphere;
            stars->ShapeRadius = 0.4f * inSize;
            stars->EmitFromShell = true;
            stars->Lifetime = Vector2( 1.3f, 2.3f );
            stars->Speed = Vector2( 9.f, 16.f ) * inSize;
            stars->Size = Vector2( 0.14f, 0.26f ) * inSize;
            stars->EndSize = 0.3f;
            stars->StartColor = a;
            stars->StartColor2 = b;
            stars->EndColor = a * 0.6f;
            stars->EndAlpha = 0.f;
            stars->FadeIn = 0.f;
            stars->Intensity = 14.f;
            stars->Gravity = 0.22f;
            stars->Drag = 1.3f;
            stars->NoiseStrength = 0.f;
            stars->Blend = Moonlight::ParticleBlend::Additive;
            stars->Alignment = Moonlight::ParticleAlignment::Stretched;
            stars->StretchFactor = 0.045f;
            stars->SoftParticleDistance = 0.f;
            ChooseSimulation( *stars );
        }
        launcher.Shells.push_back( shell );
    }
    return launcher;
}


void StageFx::Build( VenueKit& inKit, Transform& inRoot, const VenuePlan& inPlan, const VenueData& inVenue )
{
    Clear();
    m_style = inPlan.Style;
    m_bonusFx = inVenue.m_bonusFx;
    const float deck = inPlan.Stage.Height;
    const Vector3 up( 0.f, 1.f, 0.f );

    // Flame pots along the stage's front edge.
    for( float x : kPotX )
    {
        m_pots.push_back( MakePot( inKit, inRoot, Vector3( x, deck, 0.35f ), 1.f, true, true, Vector3( 0.f, 1.5f, -0.4f ) ) );
    }
    // CO2 jets, leaning a touch out over the crowd.
    for( float x : kJetX )
    {
        Runner jet;
        jet.Emitter = MakeJet( inKit, inRoot, Vector3( x, deck, 0.16f ), Vector3( 0.f, 1.f, -0.06f ), 1.f, true );
        jet.Kind = VenueFx::Effect::CO2;
        m_runners.push_back( jet );
    }
    for( float x : kSparkX )
    {
        Runner fountain;
        fountain.Emitter = MakeFountain( inKit, inRoot, Vector3( x, deck, 0.5f ), 1.f, true );
        fountain.Kind = VenueFx::Effect::Sparks;
        m_runners.push_back( fountain );
    }

    // Confetti cannons: on the front truss blowing out over the crowd, and at the stage's front
    // corners blowing up and across. Each loads its own two colours; they mix in the air.
    const float truss = m_style == kClub ? 8.2f : inPlan.Stage.TrussHeight - 0.5f;
    const std::pair<Vector3, Vector3> cannons[] = {
        { Vector3( -7.2f, truss, -0.3f ), Vector3( -0.15f, 0.45f, -1.f ) },
        { Vector3( -2.6f, truss, -0.3f ), Vector3( -0.05f, 0.5f, -1.f ) },
        { Vector3( 2.6f, truss, -0.3f ), Vector3( 0.05f, 0.5f, -1.f ) },
        { Vector3( 7.2f, truss, -0.3f ), Vector3( 0.15f, 0.45f, -1.f ) },
        { Vector3( -8.7f, deck + 0.3f, 0.9f ), Vector3( 0.35f, 1.f, -0.45f ) },
        { Vector3( 8.7f, deck + 0.3f, 0.9f ), Vector3( -0.35f, 1.f, -0.45f ) },
    };
    for( size_t i = 0; i < std::size( cannons ); ++i )
    {
        Cannon cannon;
        cannon.Emitter = MakeCannon( inKit, inRoot, cannons[i].first, cannons[i].second, kConfettiColors[i][0], kConfettiColors[i][1], 1.f );
        // A club's low ceiling gets a lighter load.
        cannon.Load = m_style == kClub ? 0.5f : 1.f;
        m_cannons.push_back( cannon );
    }

    // Dry ice: a low bank over the whole deck, lit by the rig.
    m_lowFog = Emitter( inKit, inRoot, "Low Fog", Vector3( 0.f, deck + 0.3f, 5.f ), up );
    if( ParticleSystem* fog = SystemOf( m_lowFog ) )
    {
        fog->MaxParticles = 140;
        fog->Shape = ParticleShape::Box;
        fog->BoxSize = Vector3( 17.f, 0.2f, 9.4f );
        fog->Lifetime = Vector2( 5.f, 9.f );
        fog->Speed = Vector2( 0.f, 0.06f );
        fog->Size = Vector2( 1.5f, 2.6f );
        fog->EndSize = 1.7f;
        fog->StartColor = Vector3( 0.75f, 0.8f, 0.88f );
        fog->StartColor2 = Vector3( 0.9f, 0.92f, 0.96f );
        fog->EndColor = Vector3( 0.8f, 0.84f, 0.9f );
        fog->StartAlpha = 0.13f;
        fog->EndAlpha = 0.f;
        fog->FadeIn = 0.3f;
        fog->Intensity = 1.f;
        fog->Gravity = 0.f;
        fog->Drag = 0.2f;
        fog->NoiseStrength = 0.25f;
        fog->NoiseFrequency = 0.25f;
        fog->AngularVelocity = Vector2( -8.f, 8.f );
        fog->Blend = Moonlight::ParticleBlend::Alpha;
        fog->Lit = true;
        fog->SoftParticleDistance = 0.9f;
        ChooseSimulation( *fog );
    }

    // Dust: specks hanging in the air over the stage, dark until a beam finds them.
    m_dust = Emitter( inKit, inRoot, "Dust", Vector3( 0.f, deck + 3.6f, 3.6f ), up );
    if( ParticleSystem* dust = SystemOf( m_dust ) )
    {
        dust->MaxParticles = 700;
        dust->Shape = ParticleShape::Box;
        dust->BoxSize = Vector3( 20.f, 6.5f, 12.f );
        dust->Lifetime = Vector2( 6.f, 10.f );
        dust->Speed = Vector2( 0.f, 0.05f );
        dust->Size = Vector2( 0.014f, 0.035f );
        dust->EndSize = 1.f;
        dust->StartColor = Vector3( 1.f, 1.f, 1.f );
        dust->StartColor2 = Vector3( 0.9f, 0.92f, 1.f );
        dust->EndColor = Vector3( 1.f, 1.f, 1.f );
        dust->StartAlpha = 0.8f;
        dust->EndAlpha = 0.f;
        dust->FadeIn = 0.2f;
        dust->Intensity = 1.f;
        dust->Gravity = 0.002f;
        dust->Drag = 0.4f;
        dust->NoiseStrength = 0.18f;
        dust->NoiseFrequency = 0.4f;
        dust->Blend = Moonlight::ParticleBlend::Alpha;
        dust->Lit = true;
        dust->SoftParticleDistance = 0.1f;
        ChooseSimulation( *dust );
        dust->EmissionRate = 70.f;
    }

    // Fireworks, out of doors: six shells that burst high behind the stage.
    if( m_style == kFestival )
    {
        m_launchers.push_back( MakeLauncher( inKit, inRoot, static_cast<int>( kShellPairs ), 0, nullptr, Vector3( 0.f, 33.f, 34.f ), Vector3( 30.f, 7.f, 12.f ), 1.f ) );
    }
}


void StageFx::Add( VenueKit& inKit, Transform& inMarker, const VenueFx& inFx, const VenueData& inVenue )
{
    // An effect where a scene's VenueFx marker stands, built under it (so it moves and hides with
    // it): along its +y, at its origin. The chart's pyro, for flames cued by it.
    if( m_bonusFx.empty() ) m_bonusFx = inVenue.m_bonusFx;
    const float size = std::clamp( std::isfinite( inFx.Size ) ? inFx.Size : 1.f, 0.25f, 4.f );
    const Vector3 origin( 0.f, 0.f, 0.f );
    const Vector3 up( 0.f, 1.f, 0.f );
    const uint32_t index = m_authored++;
    switch( inFx.Kind )
    {
    case VenueFx::Effect::Flame:
    {
        Pot pot = MakePot( inKit, inMarker, origin, size, inFx.Housing, inFx.Glow, Vector3( 0.f, 1.5f * size, 0.f ) );
        pot.Cue = inFx.Cue;
        m_pots.push_back( std::move( pot ) );
        break;
    }
    case VenueFx::Effect::CO2:
    case VenueFx::Effect::Sparks:
    {
        Runner runner;
        runner.Kind = inFx.Kind;
        runner.Cue = inFx.Cue;
        runner.Emitter = inFx.Kind == VenueFx::Effect::CO2 ? MakeJet( inKit, inMarker, origin, up, size, inFx.Housing ) : MakeFountain( inKit, inMarker, origin, size, inFx.Housing );
        m_runners.push_back( runner );
        break;
    }
    case VenueFx::Effect::Confetti:
    {
        const size_t pair = index % std::size( kConfettiColors );
        const bool loaded = Loaded( inFx.ColorA ) || Loaded( inFx.ColorB );
        Cannon cannon;
        cannon.Cue = inFx.Cue;
        cannon.Emitter = MakeCannon( inKit, inMarker, origin, up, loaded ? inFx.ColorA : kConfettiColors[pair][0], loaded ? inFx.ColorB : kConfettiColors[pair][1], size );
        m_cannons.push_back( cannon );
        break;
    }
    case VenueFx::Effect::Fireworks:
    {
        const bool loaded = Loaded( inFx.ColorA ) || Loaded( inFx.ColorB );
        const Vector3 colors[2] = { inFx.ColorA, inFx.ColorB };
        const float spread = std::clamp( std::isfinite( inFx.Spread ) ? inFx.Spread : 0.f, 0.f, 60.f );
        Launcher launcher = MakeLauncher( inKit, inMarker, kLauncherShells, index, loaded ? colors : nullptr, origin, Vector3( spread, spread * 0.5f, spread ), size );
        launcher.Cue = inFx.Cue;
        m_launchers.push_back( std::move( launcher ) );
        break;
    }
    }
}


void StageFx::Clear()
{
    m_pots.clear();
    m_runners.clear();
    m_cannons.clear();
    m_launchers.clear();
    m_lowFog = {};
    m_dust = {};
    m_bonusFx.clear();
    m_pending.clear();
    m_lastSeconds = -1000.0;
    m_burn = 0.f;
    m_lastBurn = 0.f;
    m_ignited = false;
    m_style = 0;
    m_authored = 0;
}


int StageFx::Count( VenueFx::Effect inKind ) const
{
    switch( inKind )
    {
    case VenueFx::Effect::Flame: return static_cast<int>( m_pots.size() );
    case VenueFx::Effect::CO2:
    case VenueFx::Effect::Sparks:
        return static_cast<int>( std::count_if( m_runners.begin(), m_runners.end(), [inKind]( const Runner& inRunner ) { return inRunner.Kind == inKind; } ) );
    case VenueFx::Effect::Confetti: return static_cast<int>( m_cannons.size() );
    case VenueFx::Effect::Fireworks: return static_cast<int>( m_launchers.size() );
    }
    return 0;
}


void StageFx::Fire( Moment inMoment )
{
    m_pending.push_back( inMoment );
}


void StageFx::Launch( Launcher& ioLauncher, int inShells )
{
    // Staggered over a couple of seconds, each somewhere new around the launcher.
    int launched = 0;
    for( size_t i = 0; i < ioLauncher.Shells.size() && launched < inShells; ++i )
    {
        Shell& shell = ioLauncher.Shells[( i + ioLauncher.Volley ) % ioLauncher.Shells.size()];
        if( shell.At >= 0.f || !shell.Burst )
        {
            continue;
        }
        const uint32_t seed = ioLauncher.Volley * 31u + static_cast<uint32_t>( i );
        shell.At = 0.05f + 0.35f * static_cast<float>( launched ) + 0.2f * VenueTiming::Noise( seed, 5u );
        const Vector3 at = ioLauncher.Centre + Vector3( ioLauncher.Spread.x * ( 2.f * VenueTiming::Noise( seed, 1u ) - 1.f ), ioLauncher.Spread.y * ( 2.f * VenueTiming::Noise( seed, 2u ) - 1.f ),
            ioLauncher.Spread.z * ( 2.f * VenueTiming::Noise( seed, 3u ) - 1.f ) );
        shell.Burst->GetComponent<Transform>().SetPosition( at );
        ++launched;
    }
    ++ioLauncher.Volley;
}


void StageFx::Update( double inSeconds, float inDeltaTime, bool inGentle, float inLowFog )
{
    // The chart's pyro as it passes (not on a seek): a moment for whatever is cued by it. The
    // flames read the chart's times themselves (below), so a seek finds them burning or not.
    if( inSeconds >= m_lastSeconds && inSeconds - m_lastSeconds < 1.0 )
    {
        for( float time : m_bonusFx )
        {
            if( time > m_lastSeconds && time <= inSeconds ) m_pending.push_back( Moment::Pyro );
        }
    }
    else if( inSeconds < m_lastSeconds )
    {
        // Back in the song (a scrub, a retry, a practice loop): bursts fired after it are undone,
        // and the times stay in order for the burn below.
        for( Pot& pot : m_pots )
        {
            pot.Fired.erase( std::remove_if( pot.Fired.begin(), pot.Fired.end(), [inSeconds]( float inTime ) { return inTime > inSeconds; } ), pot.Fired.end() );
        }
    }
    m_lastSeconds = inSeconds;

    // The moments since the last update, each emitter as its cue has it.
    for( Moment moment : m_pending )
    {
        for( Pot& pot : m_pots )
        {
            // (Pyro bursts come from the chart's own times.)
            if( moment != Moment::Pyro && Response( VenueFx::Effect::Flame, pot.Cue, moment ) > 0.f ) pot.Fired.push_back( static_cast<float>( inSeconds ) );
        }
        for( Runner& runner : m_runners )
        {
            runner.Left = std::max( runner.Left, Response( runner.Kind, runner.Cue, moment ) );
        }
        for( Cannon& cannon : m_cannons )
        {
            const float amount = Response( VenueFx::Effect::Confetti, cannon.Cue, moment );
            ParticleSystem* paper = amount > 0.f ? SystemOf( cannon.Emitter ) : nullptr;
            if( paper )
            {
                paper->Burst( static_cast<int>( static_cast<float>( kConfettiSalvo ) * std::clamp( amount, 0.f, 2.f ) * cannon.Load ) );
            }
        }
        for( Launcher& launcher : m_launchers )
        {
            const int shells = Shells( Response( VenueFx::Effect::Fireworks, launcher.Cue, moment ), static_cast<int>( launcher.Shells.size() ) );
            if( shells > 0 ) Launch( launcher, shells );
        }
    }
    m_pending.clear();

    // Flame bursts, the chart's and the moments': up fast and dying away over a second and a
    // half, on the song clock.
    const auto burning = [inSeconds]( const std::vector<float>& inTimes, float& ioBurn ) {
        for( float time : inTimes )
        {
            if( time > inSeconds ) break;
            const float since = static_cast<float>( inSeconds ) - time;
            if( since < 1.6f ) ioBurn = std::max( ioBurn, std::exp( -since / 0.45f ) );
        }
    };
    float hottest = 0.f;
    for( size_t i = 0; i < m_pots.size(); ++i )
    {
        Pot& pot = m_pots[i];
        float burn = 0.f;
        if( Response( VenueFx::Effect::Flame, pot.Cue, Moment::Pyro ) > 0.f ) burning( m_bonusFx, burn );
        burning( pot.Fired, burn );
        if( inGentle )
        {
            burn *= 0.4f;
        }
        // A pot a hidden story group has stopped (VenueShow::BuildStory) doesn't burn or glow.
        if( const ParticleSystem* fire = SystemOf( pot.Fire ); fire && !fire->IsEmitting() )
        {
            burn = 0.f;
        }
        const bool ignited = burn > 0.5f && pot.LastBurn <= 0.5f;
        pot.LastBurn = burn;
        hottest = std::max( hottest, burn );
        const float flicker = 0.85f + 0.15f * std::sin( static_cast<float>( inSeconds ) * 31.f + static_cast<float>( i ) * 2.f );
        const float height = 3.4f * burn * flicker * pot.Size;
        if( pot.Flame )
        {
            Transform& flame = pot.Flame->GetComponent<Transform>();
            if( height > 0.05f )
            {
                const float width = ( 0.16f + 0.16f * burn ) * pot.Size;
                flame.SetPosition( pot.Base + Vector3( 0.f, 0.2f + height * 0.5f, 0.f ) );
                flame.SetScale( VenueKit::ScaleFor( Shape::Capsule, Vector3( width, height, width ) ) );
            }
            else
            {
                // Out of sight inside its base, wherever the pot stands (a raised one would
                // show a column parked under it).
                flame.SetPosition( pot.Base );
                flame.SetScale( Vector3( 0.0001f, 0.0001f, 0.0001f ) );
            }
        }
        SetRate( pot.Fire, burn > 0.04f ? kFlameRate * std::min( 1.f, burn * 1.6f ) : 0.f );
        if( ParticleSystem* fire = SystemOf( pot.Fire ) )
        {
            // The flames reach as high as the burst is strong.
            fire->Speed = Vector2( 5.f + 5.f * burn, 8.f + 9.f * burn ) * pot.Size;
        }
        if( ignited )
        {
            if( ParticleSystem* embers = SystemOf( pot.Embers ) )
            {
                embers->Burst( inGentle ? 20 : 60 );
            }
        }
        if( pot.Light )
        {
            pot.Light->GetComponent<Light>().Intensity = 2400.f * burn * flicker * pot.Size;
        }
    }
    m_ignited = hottest > 0.5f && m_lastBurn <= 0.5f;
    m_lastBurn = hottest;
    m_burn = hottest;

    for( Runner& runner : m_runners )
    {
        runner.Left = std::max( 0.f, runner.Left - inDeltaTime );
        const bool sparks = runner.Kind == VenueFx::Effect::Sparks;
        const float rate = sparks ? kSparkRate * ( inGentle ? 0.5f : 1.f ) : kJetRate;
        SetRate( runner.Emitter, runner.Left > 0.f ? rate : 0.f );
    }
    SetRate( m_lowFog, kLowFogRate * std::clamp( inLowFog, 0.f, 1.f ) );

    for( Launcher& launcher : m_launchers )
    {
        for( Shell& shell : launcher.Shells )
        {
            if( shell.At < 0.f )
            {
                continue;
            }
            shell.At -= inDeltaTime;
            if( shell.At < 0.f )
            {
                if( ParticleSystem* stars = SystemOf( shell.Burst ) )
                {
                    stars->Burst( kShellStars );
                }
            }
        }
    }
}
