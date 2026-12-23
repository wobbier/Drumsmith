#include "Cores/GuitarHighway.h"
#include "Components/Graphics/Mesh.h"
#include "Engine/World.h"
#include "Materials/StandardMaterial.h"
#include "Venue/VenueLayout.h"
#include <algorithm>
#include <cmath>

namespace
{
    constexpr const char* kBoxPrefab = "Assets/Prefabs/Highway/HighwayBox.prefab";
    // The round note model the drums use for cymbals: one unit wide, its base at y = 0.
    constexpr const char* kGemPrefab = "Assets/Prefabs/Notes/CymbalGem.prefab";
    // The board matches the drum highway's (NoteHighwayCore.cpp): this far ahead of the strike
    // line and behind it, in world units.
    constexpr float kLength = 120.f;
    constexpr float kBehind = 6.f;
    constexpr float kGemBase = 0.f;
    constexpr float kTailY = -0.035f;
    constexpr float kTailWidth = 0.2f;
    constexpr float kPadY = -0.03f;
    constexpr float kPadHeight = 0.05f;
    constexpr float kPadDepth = 0.45f;
    constexpr float kPadFlashSeconds = 0.15f;
    // A hammer-on's gem is smaller and brighter than a strummed note's.
    constexpr float kHopoSize = 0.7f;
    constexpr float kHopoGlow = 1.5f;
    constexpr float kNoteTrim = 0.85f;
    // Spawned this long before the far end and kept this long past the back end, so a gem has its
    // colour (which waits for its model to bind) before it shows.
    constexpr double kMarginMs = 500.0;

    // Green, red, yellow, blue, orange.
    const Vector3 kFretColors[GuitarFret::Count] = { Vector3( 0.1f, 0.95f, 0.2f ), Vector3( 1.f, 0.12f, 0.12f ), Vector3( 1.f, 0.88f, 0.1f ), Vector3( 0.15f, 0.42f, 1.f ), Vector3( 1.f, 0.5f, 0.05f ) };


    float LaneX( int inFret )
    {
        return ( static_cast<float>( inFret ) - 2.f ) * GuitarHighway::kLaneWidth;
    }


    // On the highway's layer, the only one its camera draws over a venue.
    void MarkHighway( const EntityHandle& inEntity )
    {
        if( !inEntity )
        {
            return;
        }
        inEntity->SetLayer( VenueLayout::kHighwayLayer );
        if( Transform* transform = inEntity->TryGetComponent<Transform>() )
        {
            for( Transform* child : transform->GetChildren() )
            {
                if( child )
                {
                    MarkHighway( child->Parent );
                }
            }
        }
    }
}


bool GuitarHighway::Setup( World& inWorld, Transform& inMover, const std::string& inSongFolder, GuitarDifficulty inDifficulty, float inCentreX )
{
    Clear();
    // The difficulty asked for, else the nearest one the chart has (many charts are Expert only).
    bool loaded = false;
    for( int step = 0; step < static_cast<int>( GuitarDifficulty::Count ) * 2 && !loaded; ++step )
    {
        const int candidate = static_cast<int>( inDifficulty ) + ( step % 2 == 0 ? step / 2 : -( step + 1 ) / 2 );
        if( candidate >= 0 && candidate < static_cast<int>( GuitarDifficulty::Count ) )
        {
            m_difficulty = static_cast<GuitarDifficulty>( candidate );
            loaded = GuitarCharts::Load( inSongFolder, m_difficulty, m_chart );
        }
    }
    if( !loaded )
    {
        m_chart = GuitarChart();
        return false;
    }
    m_world = &inWorld;
    m_centreX = inCentreX;
    m_endMs = m_chart.EndMs();
    m_longestSustainMs = 0.0;
    for( const GuitarNote& note : m_chart.Notes )
    {
        m_longestSustainMs = std::max( m_longestSustainMs, note.SustainMs );
    }
    m_judge.Begin( &m_chart );
    m_visuals.assign( m_chart.Notes.size(), NoteVisual() );
    m_liveBegin = m_liveEnd = 0;
    m_audible = true;
    m_held = 0;
    m_speed = 0.f;
    m_lastVisualMs = -1e12;

    m_songRoot = inWorld.CreateEntity( "GuitarNotes" );
    if( m_songRoot )
    {
        m_songRoot->AddComponent<Transform>( "GuitarNotes" ).SetPosition( Vector3( inCentreX, 0.f, 0.f ) );
        MarkHighway( m_songRoot );
    }
    BuildBoard( inMover );
    return true;
}


void GuitarHighway::Clear()
{
    if( !m_world )
    {
        return;
    }
    HideLive();
    for( EntityHandle& part : m_board )
    {
        Remove( part );
    }
    m_board.clear();
    for( TargetPad& pad : m_pads )
    {
        pad = TargetPad();
    }
    Remove( m_songRoot );
    m_beats.clear();
    m_pendingTints.clear();
    m_visuals.clear();
    m_events.clear();
    m_judge.Begin( nullptr );
    m_chart = GuitarChart();
    m_world = nullptr;
}


void GuitarHighway::SetBeats( const std::vector<std::pair<double, bool>>& inBeats )
{
    for( size_t i = m_beatBegin; i < m_beatEnd && i < m_beats.size(); ++i )
    {
        Remove( m_beats[i].Line );
    }
    m_beatBegin = m_beatEnd = 0;
    m_beats.clear();
    m_beats.reserve( inBeats.size() );
    for( const auto& [timeMs, measure] : inBeats )
    {
        BeatLine line;
        line.TimeMs = timeMs;
        line.Measure = measure;
        m_beats.push_back( line );
    }
    std::sort( m_beats.begin(), m_beats.end(), []( const BeatLine& a, const BeatLine& b ) { return a.TimeMs < b.TimeMs; } );
}


void GuitarHighway::Remove( EntityHandle& ioEntity )
{
    // World::Simulate drains deletions before render prep. A seek spawns fresh visuals.
    if( ioEntity )
    {
        ioEntity->MarkForDelete();
    }
    ioEntity = EntityHandle();
}


void GuitarHighway::NotesAround( double inTimeMs, double& ioPreviousMs, double& ioNextMs ) const
{
    const std::vector<GuitarNote>& notes = m_chart.Notes;
    const auto after = std::upper_bound( notes.begin(), notes.end(), inTimeMs, []( double t, const GuitarNote& n ) { return t < n.TimeMs; } );
    if( after != notes.end() )
    {
        ioNextMs = std::min( ioNextMs, after->TimeMs );
    }
    if( after != notes.begin() )
    {
        // A sustain still ringing counts as a note right now.
        const GuitarNote& before = *std::prev( after );
        ioPreviousMs = std::max( ioPreviousMs, std::min( inTimeMs, before.TimeMs + before.SustainMs ) );
    }
}


void GuitarHighway::Tint( const EntityHandle& inTarget, const Vector3& inColor, const Vector3& inEmissive )
{
    // A colour takes once the mesh's model has bound: binding rebuilds the material from the
    // prefab's, which would undo one set at spawn (as NoteHighwayCore::Tint).
    if( !inTarget )
    {
        return;
    }
    Mesh& mesh = inTarget->GetComponent<Mesh>();
    if( mesh.MeshReferece && mesh.MeshMaterial )
    {
        mesh.MeshMaterial->SetDiffuseColor( inColor );
        if( auto* standard = dynamic_cast<StandardMaterial*>( mesh.MeshMaterial.get() ) )
        {
            standard->SetEmissiveColor( inEmissive );
        }
        m_pendingTints.erase( std::remove_if( m_pendingTints.begin(), m_pendingTints.end(), [&inTarget]( const PendingTint& t ) { return t.Target == inTarget; } ), m_pendingTints.end() );
        return;
    }
    for( PendingTint& pending : m_pendingTints )
    {
        if( pending.Target == inTarget )
        {
            pending.Color = inColor;
            pending.Emissive = inEmissive;
            return;
        }
    }
    m_pendingTints.push_back( PendingTint{ inTarget, inColor, inEmissive } );
}


void GuitarHighway::ApplyPendingTints()
{
    if( m_pendingTints.empty() )
    {
        return;
    }
    std::vector<PendingTint> pending;
    pending.swap( m_pendingTints );
    for( const PendingTint& tint : pending )
    {
        Tint( tint.Target, tint.Color, tint.Emissive );
    }
}


EntityHandle GuitarHighway::SpawnBox( const Vector3& inPosition, const Vector3& inScale, const Vector3& inColor, const Vector3& inEmissive, Transform* inParent )
{
    EntityHandle box = m_world->CreateFromPrefab( kBoxPrefab );
    if( !box )
    {
        return box;
    }
    MarkHighway( box );
    Transform& transform = box->GetComponent<Transform>();
    if( inParent )
    {
        transform.SetParent( *inParent );
    }
    transform.SetPosition( inPosition );
    transform.SetScale( inScale );
    Tint( box, inColor, inEmissive );
    return box;
}


void GuitarHighway::BuildBoard( Transform& inMover )
{
    // As the drum highway's: a dark surface, rails and lane dividers, a strike line and a pad per
    // fret in its colour, all riding with the camera.
    const float length = kLength + kBehind;
    const float centreZ = kLength * 0.5f - kBehind * 0.5f;
    const float x = m_centreX;
    m_board.push_back( SpawnBox( Vector3( x, -0.08f, centreZ ), Vector3( kWidth + 0.3f, 0.04f, length ), Vector3( 0.02f, 0.02f, 0.03f ), Vector3( 0.03f, 0.03f, 0.045f ), &inMover ) );
    for( int edge = 0; edge <= GuitarFret::Count; ++edge )
    {
        const bool rail = edge == 0 || edge == GuitarFret::Count;
        const float brightness = rail ? 0.35f : 0.14f;
        const float edgeX = x + ( static_cast<float>( edge ) - GuitarFret::Count * 0.5f ) * kLaneWidth;
        m_board.push_back( SpawnBox( Vector3( edgeX, -0.05f, centreZ ), Vector3( rail ? 0.08f : 0.035f, 0.02f, length ), Vector3( brightness, brightness, brightness ), Vector3( brightness, brightness, brightness ), &inMover ) );
    }
    m_board.push_back( SpawnBox( Vector3( x, -0.05f, 0.f ), Vector3( kWidth, 0.016f, 0.12f ), Vector3( 0.7f, 0.7f, 0.7f ), Vector3( 0.25f, 0.25f, 0.25f ), &inMover ) );
    for( int fret = 0; fret < GuitarFret::Count; ++fret )
    {
        const Vector3& color = kFretColors[fret];
        m_pads[fret].Pad = SpawnBox( Vector3( x + LaneX( fret ), kPadY, 0.f ), Vector3( kLaneWidth * 0.86f, kPadHeight, kPadDepth ), color * 0.5f, color * 0.35f, &inMover );
        m_pads[fret].Dirty = true;
        m_board.push_back( m_pads[fret].Pad );
    }
}


void GuitarHighway::SpawnNote( size_t inNote )
{
    NoteVisual& visual = m_visuals[inNote];
    const GuitarJudge::NoteState state = m_judge.StateOf( inNote );
    // A note that was hit is gone, unless its sustain is the one being held.
    const bool sustaining = m_judge.Sustaining() == static_cast<int>( inNote );
    if( visual.Spawned || ( state == GuitarJudge::NoteState::Hit && !sustaining ) )
    {
        return;
    }
    visual.Spawned = true;
    const GuitarNote& note = m_chart.Notes[inNote];
    Transform* root = m_songRoot ? &m_songRoot->GetComponent<Transform>() : nullptr;
    const float z = static_cast<float>( note.TimeMs / 1000.0 ) * m_speed;
    const float tail = static_cast<float>( note.SustainMs / 1000.0 ) * m_speed;
    const bool grey = state == GuitarJudge::NoteState::Missed || state == GuitarJudge::NoteState::Skipped;
    for( int fret = 0; fret < GuitarFret::Count; ++fret )
    {
        if( !( note.Frets & ( 1 << fret ) ) )
        {
            continue;
        }
        const Vector3& color = kFretColors[fret];
        if( state != GuitarJudge::NoteState::Hit )
        {
            EntityHandle gem = m_world->CreateFromPrefab( kGemPrefab );
            if( gem )
            {
                MarkHighway( gem );
                Transform& transform = gem->GetComponent<Transform>();
                if( root )
                {
                    transform.SetParent( *root );
                }
                const float size = note.Hopo ? kHopoSize : 1.f;
                transform.SetPosition( Vector3( LaneX( fret ), kGemBase, z ) );
                transform.SetScale( Vector3( kLaneWidth * 0.9f * size, 1.f, size ) );
                if( grey )
                {
                    Tint( gem, Vector3( 0.2f, 0.2f, 0.2f ), Vector3( 0.25f, 0.25f, 0.25f ) );
                }
                else
                {
                    const float trim = note.Hopo ? 1.f : kNoteTrim;
                    Tint( gem, Vector3( trim, trim, trim ), color * ( note.Hopo ? kHopoGlow : 1.f ) );
                }
                visual.Gems[fret] = gem;
            }
        }
        if( tail > 0.f )
        {
            const Vector3 tailColor = grey ? Vector3( 0.2f, 0.2f, 0.2f ) : color * ( sustaining ? 1.f : 0.55f );
            visual.Tails[fret] = SpawnBox( Vector3( LaneX( fret ), kTailY, z + tail * 0.5f ), Vector3( kTailWidth, 0.03f, tail ), tailColor, tailColor * ( sustaining ? 0.9f : 0.8f ), root );
        }
    }
}


void GuitarHighway::HideNote( size_t inNote, bool inGems, bool inTails )
{
    NoteVisual& visual = m_visuals[inNote];
    for( int fret = 0; fret < GuitarFret::Count; ++fret )
    {
        if( inGems )
        {
            Remove( visual.Gems[fret] );
        }
        if( inTails )
        {
            Remove( visual.Tails[fret] );
        }
    }
    if( inGems && inTails )
    {
        visual.Spawned = false;
    }
}


void GuitarHighway::GreyNote( size_t inNote )
{
    NoteVisual& visual = m_visuals[inNote];
    for( int fret = 0; fret < GuitarFret::Count; ++fret )
    {
        Tint( visual.Gems[fret], Vector3( 0.2f, 0.2f, 0.2f ), Vector3( 0.25f, 0.25f, 0.25f ) );
        Tint( visual.Tails[fret], Vector3( 0.2f, 0.2f, 0.2f ), Vector3( 0.16f, 0.16f, 0.16f ) );
    }
}


void GuitarHighway::HideLive()
{
    for( size_t i = m_liveBegin; i < m_liveEnd && i < m_visuals.size(); ++i )
    {
        HideNote( i, true, true );
    }
    m_liveBegin = m_liveEnd = 0;
    for( size_t i = m_beatBegin; i < m_beatEnd && i < m_beats.size(); ++i )
    {
        Remove( m_beats[i].Line );
    }
    m_beatBegin = m_beatEnd = 0;
}


void GuitarHighway::JudgeFrame( double inJudgeTimeMs, double inWindowMs, uint8_t inHeld, bool inStrummed, bool inAutoplay )
{
    if( !IsActive() )
    {
        return;
    }
    if( inAutoplay )
    {
        m_judge.Autoplay( inJudgeTimeMs, inHeld, inStrummed );
    }
    m_held = inHeld;
    m_events.clear();
    m_judge.Update( inJudgeTimeMs, inWindowMs, inHeld, inStrummed, m_events );
    for( const GuitarJudge::Event& event : m_events )
    {
        switch( event.What )
        {
        case GuitarJudge::Event::Kind::Hit:
        {
            m_audible = true;
            const GuitarNote& note = m_chart.Notes[event.Note];
            const bool held = note.SustainMs > 0.0;
            HideNote( event.Note, true, false );
            for( int fret = 0; fret < GuitarFret::Count; ++fret )
            {
                if( note.Frets & ( 1 << fret ) )
                {
                    m_pads[fret].Flash = 1.f;
                    if( held )
                    {
                        Tint( m_visuals[event.Note].Tails[fret], kFretColors[fret], kFretColors[fret] * 0.9f );
                    }
                }
            }
            break;
        }
        case GuitarJudge::Event::Kind::Miss:
            m_audible = false;
            GreyNote( event.Note );
            break;
        case GuitarJudge::Event::Kind::Overstrum:
            // The streak is gone (the judge's doing); the guitar plays on.
            break;
        case GuitarJudge::Event::Kind::SustainEnded:
            if( event.Dropped )
            {
                GreyNote( event.Note );
            }
            else
            {
                HideNote( event.Note, true, true );
            }
            break;
        }
    }
}


void GuitarHighway::Rearm( double inJudgeTimeMs, double inWindowMs )
{
    if( !IsActive() )
    {
        return;
    }
    m_judge.Rearm( inJudgeTimeMs, inWindowMs );
    // Everything on the highway is spawned afresh from the new states.
    HideLive();
    m_audible = true;
}


void GuitarHighway::UpdateWindow( double inTimeMs )
{
    const std::vector<GuitarNote>& notes = m_chart.Notes;
    const double msPerUnit = 1000.0 / static_cast<double>( std::max( m_speed, 0.01f ) );
    // (A sustain is on the highway until its end has gone: the range starts that much earlier.)
    const double fromMs = inTimeMs - static_cast<double>( kBehind ) * msPerUnit - kMarginMs - m_longestSustainMs;
    const double toMs = inTimeMs + static_cast<double>( kLength ) * msPerUnit + kMarginMs;
    const size_t begin = static_cast<size_t>( std::lower_bound( notes.begin(), notes.end(), fromMs, []( const GuitarNote& n, double t ) { return n.TimeMs < t; } ) - notes.begin() );
    const size_t end = std::max( begin, static_cast<size_t>( std::upper_bound( notes.begin(), notes.end(), toMs, []( double t, const GuitarNote& n ) { return t < n.TimeMs; } ) - notes.begin() ) );
    for( size_t i = m_liveBegin; i < std::min( m_liveEnd, begin ); ++i )
    {
        HideNote( i, true, true );
    }
    for( size_t i = std::max( m_liveBegin, end ); i < m_liveEnd; ++i )
    {
        HideNote( i, true, true );
    }
    for( size_t i = begin; i < end; ++i )
    {
        SpawnNote( i );
    }
    m_liveBegin = begin;
    m_liveEnd = end;

    // Beat lines, over the same stretch.
    const double beatFromMs = inTimeMs - static_cast<double>( kBehind ) * msPerUnit - kMarginMs;
    const size_t beatBegin = static_cast<size_t>( std::lower_bound( m_beats.begin(), m_beats.end(), beatFromMs, []( const BeatLine& b, double t ) { return b.TimeMs < t; } ) - m_beats.begin() );
    const size_t beatEnd = std::max( beatBegin, static_cast<size_t>( std::upper_bound( m_beats.begin(), m_beats.end(), toMs, []( double t, const BeatLine& b ) { return t < b.TimeMs; } ) - m_beats.begin() ) );
    for( size_t i = m_beatBegin; i < m_beatEnd; ++i )
    {
        if( i < beatBegin || i >= beatEnd )
        {
            Remove( m_beats[i].Line );
        }
    }
    Transform* root = m_songRoot ? &m_songRoot->GetComponent<Transform>() : nullptr;
    for( size_t i = beatBegin; i < beatEnd; ++i )
    {
        BeatLine& beat = m_beats[i];
        if( !beat.Line )
        {
            const float brightness = beat.Measure ? 0.5f : 0.2f;
            const Vector3 grey( brightness, brightness, brightness );
            beat.Line = SpawnBox( Vector3( 0.f, -0.045f, static_cast<float>( beat.TimeMs / 1000.0 ) * m_speed ), Vector3( kWidth, 0.015f, beat.Measure ? 0.09f : 0.045f ), grey, grey, root );
        }
    }
    m_beatBegin = beatBegin;
    m_beatEnd = beatEnd;
}


void GuitarHighway::UpdateSustain( double inTimeMs )
{
    // The sustain in hand burns down to the strike line: its tail is what is left to hold.
    const int sustaining = m_judge.Sustaining();
    if( sustaining < 0 )
    {
        return;
    }
    const GuitarNote& note = m_chart.Notes[static_cast<size_t>( sustaining )];
    const double from = std::max( inTimeMs, note.TimeMs );
    const double to = note.TimeMs + note.SustainMs;
    const float length = static_cast<float>( std::max( 0.0, to - from ) / 1000.0 ) * m_speed;
    const float centre = static_cast<float>( ( from + to ) * 0.5 / 1000.0 ) * m_speed;
    for( int fret = 0; fret < GuitarFret::Count; ++fret )
    {
        const EntityHandle& tail = m_visuals[static_cast<size_t>( sustaining )].Tails[fret];
        if( tail )
        {
            // The visual clock can reach the end before the judge, then move back.
            const bool shown = length > 0.f;
            if( tail->IsActiveSelf() != shown ) tail->SetActive( shown );
            if( shown )
            {
                Transform& transform = tail->GetComponent<Transform>();
                transform.SetPosition( Vector3( LaneX( fret ), kTailY, centre ) );
                transform.SetScale( Vector3( kTailWidth * 1.25f, 0.03f, length ) );
            }
            m_pads[fret].Flash = std::max( m_pads[fret].Flash, 0.6f );
        }
    }
}


void GuitarHighway::UpdateVisuals( double inVisualTimeMs, float inUnitsPerSecond, float inDeltaTime )
{
    if( !IsActive() )
    {
        return;
    }
    ApplyPendingTints();
    // A new highway speed, or the clock pulled back (a resume's run-up): every note is placed again.
    if( std::fabs( inUnitsPerSecond - m_speed ) > 1e-4f || inVisualTimeMs < m_lastVisualMs - 50.0 )
    {
        HideLive();
        m_speed = inUnitsPerSecond;
    }
    m_lastVisualMs = inVisualTimeMs;
    UpdateWindow( inVisualTimeMs );
    UpdateSustain( inVisualTimeMs );

    // A pad is dim, brighter while its fret is down, and flashes when its note is hit.
    const float step = inDeltaTime / kPadFlashSeconds;
    for( int fret = 0; fret < GuitarFret::Count; ++fret )
    {
        TargetPad& pad = m_pads[fret];
        const bool held = ( m_held & ( 1 << fret ) ) != 0;
        if( pad.Flash > 0.f || held != pad.Held || pad.Dirty )
        {
            pad.Flash = std::max( 0.f, pad.Flash - step );
            pad.Held = held;
            pad.Dirty = false;
            const Vector3& color = kFretColors[fret];
            const float lift = held ? 0.35f : 0.f;
            Tint( pad.Pad, color * ( 0.5f + lift + pad.Flash * 0.5f ), color * ( 0.35f + lift + pad.Flash * 1.5f ) );
        }
    }
}
