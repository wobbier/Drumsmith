#include "Hideout/Hideout.h"
#include <optick.h>
#include "Mathf.h"
#include "Components/Hideout/HideoutMarkers.h"
#include "Components/Lighting/Light.h"
#include "Components/Transform.h"
#include "CoreGame/TrackList.h"
#include "Engine/World.h"
#include "Graphics/Texture.h"
#include "Materials/StandardMaterial.h"
#include "Path.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

// The song library's shelf (Docs/Hideout-and-Progression.md → The library's shelf): the room's
// HideoutRecords run, holding a window of the library's list around the hovered song.

namespace
{
    // The longest side of a shelf record's cover texture.
    constexpr uint32_t kArtSize = 256;

    const Vector3 kKraft( 0.7f, 0.6f, 0.44f );          // a plain sleeve: a song not owned yet
    const Vector3 kVinyl( 0.03f, 0.03f, 0.035f );
    const Vector3 kGold( 1.f, 0.78f, 0.3f );
    const Vector3 kTapeCase( 0.16f, 0.16f, 0.18f );
    const Vector3 kTapeSpine( 0.86f, 0.84f, 0.78f );
    const Vector3 kWhite( 1.f, 1.f, 1.f );
    const Vector3 kUp( 0.f, 1.f, 0.f );
    // The disc in a printed sleeve, as a part of the sleeve's width from its middle: a quarter of
    // it shows at the open edge. Pointed at, any record's disc comes up out of the top (the one
    // way the library's page leaves clear), as a part of the sleeve's height: enough to show its label.
    constexpr float kDiscIn = 0.24f;
    constexpr float kDiscOut = 0.72f;
    // A label is 100 mm across a 302 mm record; this one is a little bigger than life, so the
    // art reads from the library's camera.
    constexpr float kLabelAcross = 0.42f;
    // A plain sleeve's die-cut centre, as a part of the sleeve's height.
    constexpr float kHoleAcross = 0.32f;
    // A cassette case, metres: across, high, thick.
    const Vector3 kTape( 0.109f, 0.069f, 0.017f );
    // Where the run sits down the picture (0 top .. 1 bottom): under the record held up.
    constexpr float kRunScreenY = 0.86f;
    // The pointed-at record is held up to the camera: its sleeve this much of the picture's
    // width at most (the gap between the library's list and details is 0.31 of it), the sleeve
    // and the disc risen from it this much of its height, their middle this far down it.
    constexpr float kHoldWide = 0.2f;
    constexpr float kHoldHigh = 0.56f;
    constexpr float kHoldScreenY = 0.42f;
    // A tape is held nearer, or it would be a third of a record's size.
    constexpr float kHoldTapeNear = 0.5f;
    // Held, it is turned this far off square to the camera: square on, it would read as a
    // picture, not a record off the shelf.
    constexpr float kHoldYaw = 14.f;
    // A record is clear of its neighbours by this part of its way out, and only then turns and
    // comes to the camera; its disc rises once it is nearly there.
    constexpr float kClearBy = 0.4f;
    constexpr float kDiscFrom = 0.75f;
    constexpr float kRadians = 0.01745329f;


    Vector3 Normalized( const Vector3& inVector, const Vector3& inFallback )
    {
        const float length = inVector.Length();
        return length > 1e-4f ? inVector * ( 1.f / length ) : inFallback;
    }


    // What a camera looking along inForward has on its right (y up; the engine is left-handed).
    Vector3 RightOf( const Vector3& inForward )
    {
        return Normalized( Vector3( inForward.z, 0.f, -inForward.x ), Vector3( 1.f, 0.f, 0.f ) );
    }


    // And above it: up, square to the way it looks.
    Vector3 AboveOf( const Vector3& inForward )
    {
        const Vector3 forward = Normalized( inForward, Vector3( 0.f, 0.f, 1.f ) );
        return Normalized( kUp - forward * kUp.Dot( forward ), kUp );
    }


    float Smooth( float inValue )
    {
        const float t = std::clamp( inValue, 0.f, 1.f );
        return t * t * ( 3.f - 2.f * t );
    }


    // A cover still loading, or a song with no art: a colour from its title, so a row of them
    // isn't one stripe.
    Vector3 TintOf( const std::string& inText )
    {
        uint32_t hash = 2166136261u;
        for( const unsigned char c : inText )
        {
            hash = ( hash ^ c ) * 16777619u;
        }
        const float hue = static_cast<float>( hash % 360u ) / 60.f;
        const float s = 0.45f, v = 0.5f;
        const float c = v * s;
        const float x = c * ( 1.f - std::abs( std::fmod( hue, 2.f ) - 1.f ) );
        const float m = v - c;
        const int sector = static_cast<int>( hue ) % 6;
        const float r[] = { c, x, 0.f, 0.f, x, c };
        const float g[] = { x, c, c, x, 0.f, 0.f };
        const float b[] = { 0.f, 0.f, x, c, c, x };
        return Vector3( r[sector] + m, g[sector] + m, b[sector] + m );
    }


    void Show( const EntityHandle& inPiece, bool inShown )
    {
        if( inPiece && inPiece->IsActiveSelf() != inShown )
        {
            inPiece->SetActive( inShown );
        }
    }


    // A cover: the art upright (as Tools/Hideout/hideoutgen.py textured() puts a picture on a
    // primitive), or the tint while there is none.
    void Cover( const EntityHandle& inPiece, const SharedPtr<Moonlight::Texture>& inArt, const Vector3& inTint )
    {
        StandardMaterial* material = VenueKit::MaterialOf( inPiece );
        if( !material )
        {
            return;
        }
        material->SetTexture( Moonlight::TextureType::Diffuse, inArt );
        material->SetDiffuseColor( inArt ? kWhite : inTint );
        material->SetTiling( Vector2( 1.f, -1.f ) );
        material->SetOffset( Vector2( 0.f, 1.f ) );
    }


    // A disc's label: the art across the cylinder's caps (which map a picture over the whole
    // cap), or a paler tint while there is none.
    void Label( const EntityHandle& inPiece, const SharedPtr<Moonlight::Texture>& inArt, const Vector3& inTint )
    {
        StandardMaterial* material = VenueKit::MaterialOf( inPiece );
        if( !material )
        {
            return;
        }
        material->SetTexture( Moonlight::TextureType::Diffuse, inArt );
        // Paper, not the cover's gloss: under the hover light a white label burns out.
        material->SetDiffuseColor( inArt ? kWhite * 0.8f : inTint * 0.6f + kWhite * 0.3f );
        // Upright and the right way round on the face the library's camera sees (the cap's
        // picture runs along the record's +x, which is that camera's left).
        material->SetTiling( Vector2( -1.f, -1.f ) );
        material->SetOffset( Vector2( 1.f, 1.f ) );
    }


    void Finish( const EntityHandle& inPiece, float inMetallic, float inRoughness )
    {
        if( StandardMaterial* material = VenueKit::MaterialOf( inPiece ) )
        {
            material->SetMetallic( inMetallic );
            material->SetRoughness( inRoughness );
        }
    }
}


void Hideout::ClearShelf()
{
    m_sleeves.clear();
    m_recordKit.Clear();
    m_recordGroup = EntityHandle();
    m_shelf = ShelfRun();
    m_shelfSnap = true;
}


void Hideout::LoadShelf( World& inWorld, const std::vector<Entity*>& inMarkers )
{
    ClearShelf();
    for( Entity* entity : inMarkers )
    {
        const HideoutRecords* marker = entity ? entity->TryGetComponent<HideoutRecords>() : nullptr;
        if( !marker || !marker->Library || ( marker->Mode != HideoutRecords::Kind::Shelf && marker->Mode != HideoutRecords::Kind::Crate ) )
        {
            continue;
        }
        m_shelf.Has = true;
        m_shelf.Mode = static_cast<int>( marker->Mode );
        m_shelf.Base = entity->GetComponent<Transform>().GetWorldPosition();
        m_shelf.Along = Normalized( marker->Along, Vector3( 0.f, 0.f, 1.f ) );
        m_shelf.Out = Normalized( marker->Out, Vector3( -1.f, 0.f, 0.f ) );
        m_shelf.Spacing = std::max( marker->Spacing, 0.005f );
        m_shelf.Slots = std::clamp( marker->Slots | 1, 3, 61 );
        m_shelf.Sleeve = Vector3( std::max( marker->Sleeve.x, 0.05f ), std::max( marker->Sleeve.y, 0.05f ), std::max( marker->Sleeve.z, 0.002f ) );
        m_shelf.SlideOut = std::max( marker->SlideOut, 0.f );
        m_shelf.Lift = std::max( marker->Lift, 0.f );
        m_shelf.Lean = marker->Lean;
        m_shelf.ViewOffset = marker->ViewOffset;
        m_shelf.FieldOfView = marker->FieldOfView;
        m_shelf.ScreenX = std::clamp( marker->ScreenX, 0.f, 1.f );
        break;
    }
    if( !m_shelf.Has )
    {
        return;
    }

    m_recordKit.Begin( inWorld );
    m_recordGroup = m_recordKit.Group( "Hideout Records", nullptr );
    Transform* group = m_recordGroup ? &m_recordGroup->GetComponent<Transform>() : nullptr;
    const float w = m_shelf.Sleeve.x, h = m_shelf.Sleeve.y, t = m_shelf.Sleeve.z;
    const Vector3 none( 0.f, 0.f, 0.f );
    const auto flat = []( const EntityHandle& inPiece ) {
        // A cylinder's axis is its y: stood on its edge, facing the sleeve's +z.
        if( inPiece ) inPiece->GetComponent<Transform>().SetRotation( Vector3( 90.f, 0.f, 0.f ) );
        return inPiece;
    };
    // Each record is built in its own frame: +z its cover's face, +y up, +x the edge that faces
    // the room (where the disc shows and a tape's spine is).
    m_sleeves.resize( static_cast<size_t>( m_shelf.Slots + 2 ) );
    for( Sleeve& sleeve : m_sleeves )
    {
        sleeve.Root = m_recordKit.Group( "Record", group );
        if( !sleeve.Root )
        {
            continue;
        }
        Transform* root = &sleeve.Root->GetComponent<Transform>();
        sleeve.Body = m_recordKit.Piece( Moonlight::MeshType::Cube, none, Vector3( w, h, t ), kKraft, root, none, true, "Sleeve" );
        Finish( sleeve.Body, 0.f, 0.75f );
        const Vector3 face( w * 0.985f, h * 0.985f, 0.001f );
        sleeve.Front = m_recordKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, t * 0.5f + 0.0006f ), face, kWhite, root, none, false, "Cover" );
        sleeve.Back = m_recordKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, -( t * 0.5f + 0.0006f ) ), face, kWhite, root, none, false, "Cover Back" );
        Finish( sleeve.Front, 0.f, 0.6f );
        Finish( sleeve.Back, 0.f, 0.6f );
        sleeve.Hole = flat( m_recordKit.Piece( Moonlight::MeshType::Cylinder, Vector3( 0.f, 0.f, t * 0.5f + 0.0008f ), Vector3( h * kHoleAcross, 0.001f, h * kHoleAcross ), kVinyl, root, none, false, "Centre Hole" ) );
        sleeve.Peek = flat( m_recordKit.Piece( Moonlight::MeshType::Cylinder, Vector3( 0.f, 0.f, t * 0.5f + 0.0012f ), Vector3( h * 0.3f, 0.001f, h * 0.3f ), kWhite, root, none, false, "Label In The Hole" ) );
        Finish( sleeve.Peek, 0.f, 0.7f );
        // The disc sits in the sleeve, a quarter of it showing at the open edge.
        sleeve.Disc = flat( m_recordKit.Piece( Moonlight::MeshType::Cylinder, Vector3( w * kDiscIn, 0.f, 0.f ), Vector3( h * 0.96f, std::min( 0.002f, t * 0.5f ), h * 0.96f ), kVinyl, root, none, true, "Disc" ) );
        // Its label, a hair proud of both faces.
        sleeve.Label = flat( m_recordKit.Piece( Moonlight::MeshType::Cylinder, Vector3( w * kDiscIn, 0.f, 0.f ), Vector3( h * 0.96f * kLabelAcross, std::min( 0.002f, t * 0.5f ) + 0.0006f, h * 0.96f * kLabelAcross ),
            kWhite, root, none, false, "Disc Label" ) );
        Finish( sleeve.Label, 0.f, 0.7f );
        sleeve.Sticker = flat( m_recordKit.Piece( Moonlight::MeshType::Cylinder, Vector3( w * 0.33f, h * 0.33f, t * 0.5f + 0.0016f ), Vector3( h * 0.15f, 0.001f, h * 0.15f ), kGold, root,
            kGold * 0.25f, false, "Gold Sticker" ) );
        Finish( sleeve.Sticker, 1.f, 0.2f );
        sleeve.Case = m_recordKit.Piece( Moonlight::MeshType::Cube, none, kTape, kTapeCase, root, none, true, "Tape Case" );
        Finish( sleeve.Case, 0.f, 0.25f );
        sleeve.Card = m_recordKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, kTape.z * 0.5f + 0.0006f ), Vector3( kTape.x * 0.93f, kTape.y * 0.92f, 0.001f ), kWhite, root, none, false, "J-Card" );
        sleeve.Spine = m_recordKit.Piece( Moonlight::MeshType::Cube, Vector3( kTape.x * 0.5f + 0.0006f, 0.f, 0.f ), Vector3( 0.001f, kTape.y * 0.85f, kTape.z * 0.8f ), kTapeSpine, root, none, false, "Tape Spine" );
        sleeve.Root->SetActive( false );
    }
    INFO_FMT( "[Hideout]", "library shelf: %s, %d records on show", m_shelf.Mode == static_cast<int>( HideoutRecords::Kind::Crate ) ? "a crate" : "a shelf", m_shelf.Slots );
}


void Hideout::SetShelf( std::vector<ShelfRecord> inRecords, int inSelectedTrack )
{
    OPTICK_EVENT( "Hideout::SetShelf" );
    m_shelfList = std::move( inRecords );
    // Every record on show is bound again: the list may hold anything at any place now.
    for( Sleeve& sleeve : m_sleeves )
    {
        sleeve.Bound = -1;
    }
    m_shelfPos = 0;
    SelectRecord( inSelectedTrack );
    m_shelfSnap = true;
}


void Hideout::SelectRecord( int inTrack )
{
    for( size_t i = 0; i < m_shelfList.size(); ++i )
    {
        if( m_shelfList[i].Track == inTrack )
        {
            m_shelfPos = static_cast<int>( i );
            return;
        }
    }
}


const std::string& Hideout::ArtOf( int inTrack )
{
    static const std::string kNone;
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    if( inTrack < 0 || inTrack >= static_cast<int>( tracks.size() ) )
    {
        return kNone;
    }
    if( m_artByTrack.size() != tracks.size() )
    {
        m_artByTrack.assign( tracks.size(), std::string() );
        m_artKnown.assign( tracks.size(), false );
    }
    const size_t index = static_cast<size_t>( inTrack );
    if( !m_artKnown[index] )
    {
        m_artKnown[index] = true;
        // With no art file the path is the song's folder, and a folder is no image.
        const TrackData& track = tracks[index];
        if( !track.m_albumArtFilename.empty() && !track.m_albumArtPath.empty() )
        {
            const Path art( track.m_albumArtPath );
            if( art.Exists && art.IsFile )
            {
                m_artByTrack[index] = track.m_albumArtPath;
            }
        }
    }
    return m_artByTrack[index];
}


void Hideout::BindSleeve( Sleeve& ioSleeve, int inPosition )
{
    OPTICK_EVENT( "Hideout::BindSleeve" );
    const ShelfRecord& record = m_shelfList[static_cast<size_t>( inPosition )];
    ioSleeve.Bound = inPosition;
    ioSleeve.Out = 0.f;
    ioSleeve.Format = record.Format;
    const bool tape = record.Format == RecordFormat::Tape;
    const bool owned = record.Format != RecordFormat::None;
    const bool gold = record.Format == RecordFormat::Gold;
    Show( ioSleeve.Body, !tape );
    Show( ioSleeve.Front, !tape && owned );
    Show( ioSleeve.Back, !tape && owned );
    Show( ioSleeve.Hole, !owned );
    // Every record has its disc, in a plain sleeve too: its label is what shows in the hole.
    Show( ioSleeve.Disc, !tape );
    Show( ioSleeve.Label, !tape );
    Show( ioSleeve.Peek, !owned );
    ioSleeve.DiscOut = -1.f;
    Show( ioSleeve.Sticker, gold );
    Show( ioSleeve.Case, tape );
    Show( ioSleeve.Card, tape );
    Show( ioSleeve.Spine, tape );

    // Gold is a gold pressing's disc; a black one in a dark room stays a little shiny, not metal
    // (a full-metal record renders black there).
    VenueKit::SetColor( ioSleeve.Disc, gold ? kGold : kVinyl, gold ? kGold * 0.08f : Vector3( 0.f, 0.f, 0.f ) );
    Finish( ioSleeve.Disc, gold ? 1.f : 0.3f, gold ? 0.15f : 0.35f );

    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    const std::string title = record.Track >= 0 && record.Track < static_cast<int>( tracks.size() ) ? tracks[static_cast<size_t>( record.Track )].m_trackName : std::string();
    ioSleeve.Tint = TintOf( title );
    // The spines along the shelf: each owned record's card in a colour of its own, a plain sleeve kraft.
    VenueKit::SetColor( ioSleeve.Body, owned ? ioSleeve.Tint * 0.75f : kKraft, Vector3( 0.f, 0.f, 0.f ) );
    // A song not owned has no cover, but its label is printed all the same.
    const std::string& art = ArtOf( record.Track );
    ioSleeve.Art = nullptr;
    if( !art.empty() )
    {
        Moonlight::RuntimeImageOptions options;
        options.MaxSize = kArtSize;
        options.Wrap = Moonlight::WrapMode::Clamp;
        ioSleeve.Art = Moonlight::Texture::LoadRuntimeImage( Path( art ), options );
    }
    ioSleeve.ArtShown = false;
    for( const EntityHandle& face : { ioSleeve.Front, ioSleeve.Back, ioSleeve.Card } )
    {
        Cover( face, nullptr, ioSleeve.Tint );
    }
    Label( ioSleeve.Label, nullptr, ioSleeve.Tint );
    Label( ioSleeve.Peek, nullptr, ioSleeve.Tint );
}


Hideout::Pose Hideout::PoseOfShelf() const
{
    // Back from the run, the room around it: the run low in the picture at ScreenX across it
    // (the gap between the library's list and details), the pointed-at record held up over it.
    Pose pose;
    pose.Eye = m_shelf.Base + m_shelf.ViewOffset;
    pose.FieldOfView = FitToWindow( m_shelf.FieldOfView );
    const Vector3 run = m_shelf.Base + kUp * ( m_shelf.Sleeve.y * 0.5f );
    const Vector3 forward = run - pose.Eye;
    const float distance = forward.Length();
    pose.Target = run;
    if( distance > 0.01f )
    {
        const float high = distance * std::tan( pose.FieldOfView * 0.5f * kRadians );
        const Vector3 middle = run - RightOf( forward ) * ( high * WindowAspect() * ( 2.f * m_shelf.ScreenX - 1.f ) ) + AboveOf( forward ) * ( high * ( 2.f * kRunScreenY - 1.f ) );
        // The target is as far off as the held record, so the depth of field holds on it.
        pose.Target = pose.Eye + Normalized( middle - pose.Eye, forward ) * HoldDistance( pose.FieldOfView );
    }
    return pose;
}


float Hideout::HoldDistance( float inFieldOfView ) const
{
    // Near enough that the sleeve is kHoldWide of the picture across, or the sleeve and its
    // risen disc kHoldHigh of it high, whichever is further; never past the run itself.
    const float high = std::tan( inFieldOfView * 0.5f * kRadians );
    const float stack = m_shelf.Sleeve.y * ( 0.5f + kDiscOut + 0.48f );
    const float fit = std::max( m_shelf.Sleeve.x / ( 2.f * high * WindowAspect() * kHoldWide ), stack / ( 2.f * high * kHoldHigh ) );
    const float reach = m_shelf.ViewOffset.Length();
    return std::max( 0.2f, std::min( fit, reach * 0.85f ) );
}


void Hideout::UpdateLibrary( float inDeltaTime )
{
    OPTICK_EVENT( "Hideout::UpdateLibrary" );
    if( !m_ready )
    {
        return;
    }
    // The room as the menu has it, but the radio plays clean: it's the hovered song's preview.
    UpdateRoom( inDeltaTime, false );
    UpdateShelf( inDeltaTime );
}


void Hideout::UpdateShelf( float inDeltaTime )
{
    OPTICK_EVENT( "Hideout::UpdateShelf" );
    const int count = static_cast<int>( m_shelfList.size() );
    if( !m_shelf.Has || m_sleeves.empty() )
    {
        return;
    }
    const int pool = static_cast<int>( m_sleeves.size() );
    const int half = m_shelf.Slots / 2;
    // In the library the pointed-at record is in the middle and out; in the hideout none is, and
    // the run stops where it is still full either side.
    const int at = count > 0 ? std::clamp( m_shelfPos, 0, count - 1 ) : 0;
    const int middle = m_library ? at : std::clamp( at, std::min( half, std::max( count - 1, 0 ) ), std::max( { count - 1 - half, std::min( half, count - 1 ), 0 } ) );
    const int hovered = m_library && count > 0 ? at : -1;
    // The run slides under a still camera, the hovered record into the middle. A jump of more
    // than a shelf (a new search, the other end of the list) is a cut, not hundreds going by.
    if( m_shelfSnap || std::abs( static_cast<float>( middle ) - m_shelfScroll ) > static_cast<float>( m_shelf.Slots ) )
    {
        m_shelfScroll = static_cast<float>( middle );
        m_shelfSnap = false;
    }
    else
    {
        m_shelfScroll += ( static_cast<float>( middle ) - m_shelfScroll ) * ( 1.f - std::exp( -inDeltaTime * 10.f ) );
    }
    const float scroll = m_shelfScroll;
    const int first = std::max( 0, static_cast<int>( std::ceil( scroll - static_cast<float>( half ) - 1.f ) ) );
    const int last = std::min( count - 1, static_cast<int>( std::floor( scroll + static_cast<float>( half ) + 1.f ) ) );
    // List position k is always on m_sleeves[k mod pool]: moving one place rebinds one record.
    std::vector<bool> used( static_cast<size_t>( pool ), false );
    for( int k = first; k <= last; ++k )
    {
        Sleeve& sleeve = m_sleeves[static_cast<size_t>( k % pool )];
        if( sleeve.Bound != k )
        {
            BindSleeve( sleeve, k );
        }
        used[static_cast<size_t>( k % pool )] = true;
    }
    float hoverOut = 0.f;
    for( int i = 0; i < pool; ++i )
    {
        Sleeve& sleeve = m_sleeves[static_cast<size_t>( i )];
        const float goal = used[static_cast<size_t>( i )] && sleeve.Bound == hovered ? 1.f : 0.f;
        sleeve.Out += ( goal - sleeve.Out ) * ( 1.f - std::exp( -inDeltaTime * 8.f ) );
        if( sleeve.Bound == hovered && used[static_cast<size_t>( i )] )
        {
            hoverOut = sleeve.Out;
        }
    }

    // Resting, a record faces along the run, the way that puts its open edge to the room.
    const Vector3 along = RightOf( m_shelf.Along ).Dot( m_shelf.Out ) >= 0.f ? m_shelf.Along : m_shelf.Along * -1.f;
    const Vector3 rest = Normalized( along * std::cos( m_shelf.Lean * kRadians ) + kUp * std::sin( m_shelf.Lean * kRadians ), along );
    // Where the pointed-at record is held: in front of the camera as it is now (so it stays in
    // the gap through a flight), at ScreenX across the picture.
    const Vector3 eye = m_current.Eye;
    const Vector3 look = Normalized( m_current.Target - eye, Vector3( 0.f, 0.f, 1.f ) );
    const Vector3 lookRight = RightOf( look );
    const Vector3 lookUp = AboveOf( look );
    const float viewHigh = std::tan( m_current.FieldOfView * 0.5f * kRadians );
    const float holdAt = HoldDistance( m_current.FieldOfView );
    // Out of the run far enough to be clear of its neighbours whichever way it comes: up out of
    // a crate by its height, off a shelf by its width.
    const bool rises = std::abs( m_shelf.Out.y ) > 0.5f;
    Vector3 lit;
    for( int i = 0; i < pool; ++i )
    {
        Sleeve& sleeve = m_sleeves[static_cast<size_t>( i )];
        if( !sleeve.Root )
        {
            continue;
        }
        const float d = static_cast<float>( sleeve.Bound ) - scroll;
        // In the last place at either end a record shrinks away, as if behind the bookend.
        const float edge = used[static_cast<size_t>( i )] ? std::clamp( static_cast<float>( half ) + 1.f - std::abs( d ), 0.f, 1.f ) : 0.f;
        const bool shown = edge > 0.02f;
        if( shown != sleeve.Shown )
        {
            sleeve.Shown = shown;
            sleeve.Root->SetActive( shown );
        }
        if( !shown )
        {
            continue;
        }
        // A cover that has arrived goes on.
        if( sleeve.Art && !sleeve.ArtShown && !sleeve.Art->IsPlaceholder() && !sleeve.Art->HasLoadFailed() )
        {
            sleeve.ArtShown = true;
            for( const EntityHandle& face : { sleeve.Front, sleeve.Back, sleeve.Card } )
            {
                Cover( face, sleeve.Art, sleeve.Tint );
            }
            Label( sleeve.Label, sleeve.Art, sleeve.Tint );
            Label( sleeve.Peek, sleeve.Art, sleeve.Tint );
        }
        const bool isHovered = sleeve.Bound == hovered;
        // The hovered record's neighbours make room for it.
        const float part = isHovered ? 0.f : ( sleeve.Bound < hovered ? -1.f : 1.f ) * m_shelf.Spacing * 1.1f * hoverOut;
        // Straight out of the run first, then up to the camera, turning as it comes.
        const float out = Smooth( sleeve.Out / kClearBy );
        const float held = Smooth( ( sleeve.Out - kClearBy ) / ( 1.f - kClearBy ) );
        // The disc comes out of its sleeve once the record is held up.
        const float discOut = Smooth( ( sleeve.Out - kDiscFrom ) / ( 1.f - kDiscFrom ) );
        if( std::abs( discOut - sleeve.DiscOut ) > 0.0005f )
        {
            sleeve.DiscOut = discOut;
            // A plain sleeve holds all of its disc, the label behind the hole; a printed one
            // leaves a quarter of it showing. Going out, that one is tucked in before it rises.
            const bool plain = sleeve.Format == RecordFormat::None;
            const float tuck = plain ? 0.f : m_shelf.Sleeve.x * kDiscIn * ( 1.f - std::min( discOut * 3.f, 1.f ) );
            const float rise = m_shelf.Sleeve.y * kDiscOut * discOut;
            for( const EntityHandle& piece : { sleeve.Disc, sleeve.Label } )
            {
                if( piece )
                {
                    piece->GetComponent<Transform>().SetPosition( Vector3( tuck, rise, 0.f ) );
                }
            }
            if( plain && sleeve.Peek )
            {
                // What is left of the label in the hole as the disc goes: the two circles'
                // overlap, drawn as a circle that shrinks toward the hole's edge.
                const float hole = m_shelf.Sleeve.y * kHoleAcross * 0.5f;
                const float label = m_shelf.Sleeve.y * 0.96f * kLabelAcross * 0.5f;
                const float across = std::clamp( hole + label - rise, 0.f, m_shelf.Sleeve.y * 0.3f );
                Show( sleeve.Peek, across > 0.002f );
                Transform& peek = sleeve.Peek->GetComponent<Transform>();
                peek.SetPosition( Vector3( 0.f, std::max( ( rise - label + hole ) * 0.5f, 0.f ), m_shelf.Sleeve.z * 0.5f + 0.0012f ) );
                peek.SetScale( Vector3( across * 0.5f, 0.0005f, across * 0.5f ) );
            }
        }
        const bool tape = sleeve.Format == RecordFormat::Tape;
        const Vector3 size = tape ? kTape : m_shelf.Sleeve;
        const float clearance = std::max( m_shelf.SlideOut, ( rises ? size.y : size.x ) + 0.02f );
        const Vector3 cleared = m_shelf.Base + m_shelf.Along * ( d * m_shelf.Spacing + part ) + kUp * ( size.y * 0.5f * edge + m_shelf.Lift * out )
            + m_shelf.Out * ( clearance * out );
        Vector3 position = cleared;
        Vector3 facing = rest;
        if( held > 0.f )
        {
            // The middle of what is held (a record's disc stands out of its top) at kHoldScreenY.
            const float near = holdAt * ( tape ? kHoldTapeNear : 1.f );
            const float drop = tape ? 0.f : size.y * ( kDiscOut + 0.48f - 0.5f ) * 0.5f;
            const Vector3 hold = eye + look * near + lookRight * ( near * viewHigh * WindowAspect() * ( 2.f * m_shelf.ScreenX - 1.f ) )
                + lookUp * ( near * viewHigh * ( 1.f - 2.f * kHoldScreenY ) - drop );
            position = cleared + ( hold - cleared ) * held;
            // Its front to the camera (the die-cut centre and a gold sticker are on that face), a
            // little off square. Turning from facing away, it comes round by the camera's right.
            Vector3 toCamera = Normalized( eye - hold, rest );
            toCamera = Normalized( toCamera + RightOf( toCamera ) * std::tan( kHoldYaw * kRadians ), toCamera );
            facing = Normalized( rest * ( 1.f - held ) + toCamera * held + lookRight * ( held * ( 1.f - held ) ), toCamera );
        }
        Transform& transform = sleeve.Root->GetComponent<Transform>();
        transform.SetPosition( position );
        transform.SetRotation( Mathf::LookEulerDegrees( facing ) );
        transform.SetScale( edge );
        if( isHovered )
        {
            lit = position + Normalized( eye - position, rest ) * 0.45f + kUp * 0.2f;
        }
    }
    // The hover light over the record coming out (in the hideout it's the stations').
    if( m_highlight && m_library )
    {
        m_highlightLevel = hoverOut;
        if( hoverOut > 0.01f )
        {
            m_highlight->GetComponent<Transform>().SetPosition( lit );
        }
        m_highlight->GetComponent<Light>().Intensity = 0.8f * m_highlightLevel;
    }
}
