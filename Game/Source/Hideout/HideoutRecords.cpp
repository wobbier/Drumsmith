#include "Hideout/Hideout.h"
#include <optick.h>
#include "Mathf.h"
#include "CLog.h"
#include "Components/Hideout/HideoutMarkers.h"
#include "Components/Lighting/Light.h"
#include "Components/Transform.h"
#include "CoreGame/TrackList.h"
#include "Engine/World.h"
#include "Global/TrackRadio.h"
#include "Config/PlayerProfile.h"
#include "Core/CommandLine.h"
#include "CoreGame/PracticeSession.h"
#include "CoreGame/Progression.h"
#include "Cores/UI/RmlUiCore.h"
#include "Graphics/Texture.h"
#include "Hideout/CollectionPanel.h"
#include "Materials/StandardMaterial.h"
#include "Path.h"
#include "UI/TrackRadioUtils.h"
#include "UI/UIModelUtils.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>

// The song library's shelf (Docs/Hideout-and-Progression.md → The library's shelf): the room's
// HideoutRecords run, holding a window of the library's list around the hovered song. And the
// room's own displays of the collection (→ The room's record displays): the other HideoutRecords
// markers, built once as the room loads.

namespace
{
    // The longest side of a shelf record's cover texture.
    constexpr uint32_t kArtSize = 256;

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
    // A song not owned is only a file on an MP3 player, metres: across, high, thick. Its screen
    // (the album art) is square in the top half, the click wheel under it.
    const Vector3 kPlayer( 0.062f, 0.104f, 0.012f );
    constexpr float kPlayerScreen = 0.044f;
    constexpr float kPlayerScreenY = 0.023f;
    // Where the run sits down the picture (0 top .. 1 bottom): under the record held up.
    constexpr float kRunScreenY = 0.86f;
    // The pointed-at record is held up to the camera: its sleeve this much of the picture's
    // width at most (the gap between the library's list and details is 0.31 of it), the sleeve
    // and the disc risen from it this much of its height, their middle this far down it.
    constexpr float kHoldWide = 0.2f;
    constexpr float kHoldHigh = 0.56f;
    constexpr float kHoldScreenY = 0.42f;
    // A tape or a player is held nearer, or it would be a third of a record's size.
    constexpr float kHoldTapeNear = 0.5f;
    constexpr float kHoldPlayerNear = 0.45f;
    // Held, it is turned this far off square to the camera: square on, it would read as a
    // picture, not a record off the shelf.
    constexpr float kHoldYaw = 14.f;
    // A record is clear of its neighbours by this part of its way out, and only then turns and
    // comes to the camera; its disc rises once it is nearly there.
    constexpr float kClearBy = 0.4f;
    constexpr float kDiscFrom = 0.75f;
    constexpr float kRadians = 0.01745329f;
    // A display's cover textures: a row's or a stack's (seen from across the room), a wall's
    // (seen nearer, and bigger), a turntable's label.
    constexpr uint32_t kWallArtSize = 512;
    // A record on a turntable turns at 33 1/3 rpm.
    constexpr float kTurntableDegrees = 200.f;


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


    // A player's screen: the art as a cover, lit from inside; the tint, dimmer, while there is none.
    void Screen( const EntityHandle& inPiece, const SharedPtr<Moonlight::Texture>& inArt, const Vector3& inTint )
    {
        Cover( inPiece, inArt, inTint );
        if( StandardMaterial* material = VenueKit::MaterialOf( inPiece ) )
        {
            material->SetTexture( Moonlight::TextureType::Emissive, inArt );
            material->SetEmissiveColor( inArt ? kWhite * 0.55f : inTint * 0.3f );
        }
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
    // The authored meshes use millimetres. Keep each slot's finish and cover independent.
    const auto prop = [this]( const char* path, const char* name, Transform* parent, const Vector3& scale ) {
        EntityHandle piece = m_recordKit.Part( path, parent, name );
        if( piece ) piece->GetComponent<Transform>().SetScale( scale );
        return piece;
    };
    const float discAcross = h * 0.96f;
    const Vector3 pressingScale( discAcross / 300.f, discAcross / 300.f, std::min( 0.002f, t * 0.5f ) / 2.f );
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
        sleeve.Body = prop( "Assets/Hideout/Models/RecordJacket.obj", "Folded jacket", root, Vector3( w / 300.f, h / 300.f, t / 5.f ) );
        // The exposed cut edge is unprinted paperboard on every jacket.
        VenueKit::SetColor( sleeve.Body, Vector3( 0.40f, 0.37f, 0.32f ), none );
        Finish( sleeve.Body, 0.f, 0.78f );
        const Vector3 face( w * 0.985f, h * 0.985f, 0.001f );
        sleeve.Front = m_recordKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, t * 0.5f + 0.0006f ), face, kWhite, root, none, false, "Cover" );
        sleeve.Back = m_recordKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, -( t * 0.5f + 0.0006f ) ), face, kWhite, root, none, false, "Cover Back" );
        Finish( sleeve.Front, 0.f, 0.29f );
        Finish( sleeve.Back, 0.f, 0.29f );
        // The disc sits in the sleeve, a quarter of it showing at the open edge.
        sleeve.Disc = prop( "Assets/Hideout/Models/VinylPressing.obj", "Grooved pressing", root, pressingScale );
        sleeve.Label = prop( "Assets/Hideout/Models/VinylLabel.obj", "Paper label", root, pressingScale );
        Finish( sleeve.Label, 0.f, 0.7f );
        sleeve.Sticker = flat( m_recordKit.Piece( Moonlight::MeshType::Cylinder, Vector3( w * 0.33f, h * 0.33f, t * 0.5f + 0.0016f ), Vector3( h * 0.15f, 0.001f, h * 0.15f ), kGold, root,
            kGold * 0.25f, false, "Gold Sticker" ) );
        Finish( sleeve.Sticker, 1.f, 0.2f );
        sleeve.Case = m_recordKit.Piece( Moonlight::MeshType::Cube, none, kTape, kTapeCase, root, none, true, "Tape Case" );
        Finish( sleeve.Case, 0.f, 0.25f );
        sleeve.Card = m_recordKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, kTape.z * 0.5f + 0.0006f ), Vector3( kTape.x * 0.93f, kTape.y * 0.92f, 0.001f ), kWhite, root, none, false, "J-Card" );
        sleeve.Spine = m_recordKit.Piece( Moonlight::MeshType::Cube, Vector3( kTape.x * 0.5f + 0.0006f, 0.f, 0.f ), Vector3( 0.001f, kTape.y * 0.85f, kTape.z * 0.8f ), kTapeSpine, root, none, false, "Tape Spine" );
        Finish( sleeve.Card, 0.f, 0.32f );
        sleeve.Player = prop( "Assets/Hideout/Models/PocketPlayer.obj", "MP3 player", root, Vector3( 0.001f, 0.001f, 0.001f ) );
        Finish( sleeve.Player, 0.f, 0.31f );
        sleeve.Screen = m_recordKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, kPlayerScreenY, 0.0072f ), Vector3( kPlayerScreen, kPlayerScreen, 0.0004f ), kWhite, root, none, false, "Player Screen" );
        Finish( sleeve.Screen, 0.f, 0.14f );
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
    const bool player = record.Format == RecordFormat::None;
    const bool vinyl = !tape && !player;
    const bool gold = record.Format == RecordFormat::Gold;
    for( const EntityHandle& piece : { ioSleeve.Body, ioSleeve.Front, ioSleeve.Back, ioSleeve.Disc, ioSleeve.Label } )
    {
        Show( piece, vinyl );
    }
    ioSleeve.DiscOut = -1.f;
    Show( ioSleeve.Sticker, gold );
    for( const EntityHandle& piece : { ioSleeve.Case, ioSleeve.Card, ioSleeve.Spine } )
    {
        Show( piece, tape );
    }
    for( const EntityHandle& piece : { ioSleeve.Player, ioSleeve.Screen } )
    {
        Show( piece, player );
    }

    // Gold is a gold pressing's disc; a black one in a dark room stays a little shiny, not metal
    // (a full-metal record renders black there).
    VenueKit::SetColor( ioSleeve.Disc, gold ? kGold : kVinyl, gold ? kGold * 0.08f : Vector3( 0.f, 0.f, 0.f ) );
    Finish( ioSleeve.Disc, gold ? 1.f : 0.3f, gold ? 0.15f : 0.35f );

    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    const std::string title = record.Track >= 0 && record.Track < static_cast<int>( tracks.size() ) ? tracks[static_cast<size_t>( record.Track )].m_trackName : std::string();
    ioSleeve.Tint = TintOf( title );
    VenueKit::SetColor( ioSleeve.Player, kWhite * 0.52f + ioSleeve.Tint * 0.48f, Vector3( 0.f, 0.f, 0.f ) );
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
    Screen( ioSleeve.Screen, nullptr, ioSleeve.Tint );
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
    m_shelfFocus = -1.f;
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
            Screen( sleeve.Screen, sleeve.Art, sleeve.Tint );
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
            // A quarter of the disc shows at the sleeve's open edge; going out, it is tucked in
            // before it rises.
            const float tuck = m_shelf.Sleeve.x * kDiscIn * ( 1.f - std::min( discOut * 3.f, 1.f ) );
            const float rise = m_shelf.Sleeve.y * kDiscOut * discOut;
            for( const EntityHandle& piece : { sleeve.Disc, sleeve.Label } )
            {
                if( piece )
                {
                    piece->GetComponent<Transform>().SetPosition( Vector3( tuck, rise, 0.f ) );
                }
            }
        }
        const bool tape = sleeve.Format == RecordFormat::Tape;
        const bool player = sleeve.Format == RecordFormat::None;
        const bool small = tape || player;
        const Vector3 size = tape ? kTape : player ? kPlayer : m_shelf.Sleeve;
        const float clearance = std::max( m_shelf.SlideOut, ( rises ? size.y : size.x ) + 0.02f );
        const Vector3 cleared = m_shelf.Base + m_shelf.Along * ( d * m_shelf.Spacing + part ) + kUp * ( size.y * 0.5f * edge + m_shelf.Lift * out )
            + m_shelf.Out * ( clearance * out );
        Vector3 position = cleared;
        Vector3 facing = rest;
        if( held > 0.f )
        {
            // The middle of what is held (a record's disc stands out of its top) at kHoldScreenY.
            const float near = holdAt * ( tape ? kHoldTapeNear : player ? kHoldPlayerNear : 1.f );
            const float drop = small ? 0.f : size.y * ( kDiscOut + 0.48f - 0.5f ) * 0.5f;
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
            // The depth of field follows it from the camera's aim to however near it is held (a
            // tape or a player is held nearer than the aim, which is a record's distance).
            const float aim = Vector3::Distance( eye, m_current.Target );
            m_shelfFocus = aim + ( ( position - eye ).Dot( look ) - aim ) * held;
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


SharedPtr<Moonlight::Texture> Hideout::DisplayArt( const std::string& inPath, uint32_t inSize )
{
    if( inPath.empty() )
    {
        return nullptr;
    }
    const std::string key = inPath + "#" + std::to_string( inSize );
    const auto found = m_displayArt.find( key );
    if( found != m_displayArt.end() )
    {
        return found->second;
    }
    // Asked once a room: a missing file is no texture (and never a load retried every frame).
    SharedPtr<Moonlight::Texture> art;
    const Path path( inPath );
    if( path.Exists && path.IsFile )
    {
        Moonlight::RuntimeImageOptions options;
        options.MaxSize = inSize;
        options.Wrap = Moonlight::WrapMode::Clamp;
        art = Moonlight::Texture::LoadRuntimeImage( path, options );
    }
    m_displayArt[key] = art;
    return art;
}


void Hideout::ClearRecords()
{
    m_displays.clear();
    m_pendingArt.clear();
    m_turntables.clear();
    m_displayKit.Clear();
    m_displayGroup = EntityHandle();
    // m_displayArt stays until the next build has asked for its covers, so coming back to the room
    // finds them still loaded.
}


void Hideout::BuildDisplayRecord( Transform* inParent, const RecordEntry& inEntry, const Vector3& inPosition, const Vector3& inFacing, float inRoll, const Vector3& inSleeve,
    bool inPrinted, bool inWall, uint32_t inArtSize )
{
    const Vector3 none( 0.f, 0.f, 0.f );
    EntityHandle root = m_displayKit.Group( "Record", inParent, inPosition );
    if( !root )
    {
        return;
    }
    root->GetComponent<Transform>().SetRotation( Mathf::LookEulerDegrees( inFacing ) );
    // Built in its own frame, as the library's records are: +z the cover's face, +y up. A roll is
    // a group of its own, so it turns about the cover's face whatever the facing.
    Transform* frame = &root->GetComponent<Transform>();
    if( std::abs( inRoll ) > 0.01f )
    {
        if( EntityHandle tilt = m_displayKit.Group( "Tilt", frame ) )
        {
            tilt->GetComponent<Transform>().SetRotation( Vector3( 0.f, 0.f, inRoll ) );
            frame = &tilt->GetComponent<Transform>();
        }
    }
    const Vector3 tint = TintOf( inEntry.Title );
    const SharedPtr<Moonlight::Texture> art = inPrinted ? DisplayArt( inEntry.ArtPath, inArtSize ) : nullptr;
    const auto cover = [&]( const EntityHandle& inPiece, bool inLabel ) {
        if( inLabel ) Label( inPiece, nullptr, tint );
        else Cover( inPiece, nullptr, tint );
        if( art && inPiece )
        {
            m_pendingArt.push_back( { inPiece, art, tint, inLabel } );
        }
    };
    const auto flat = []( const EntityHandle& inPiece ) {
        if( inPiece ) inPiece->GetComponent<Transform>().SetRotation( Vector3( 90.f, 0.f, 0.f ) );
        return inPiece;
    };

    if( inEntry.Format == RecordFormat::Tape && !inWall )
    {
        EntityHandle body = m_displayKit.Piece( Moonlight::MeshType::Cube, none, kTape, kTapeCase, frame, none, true, "Tape Case" );
        Finish( body, 0.f, 0.25f );
        EntityHandle spine = m_displayKit.Piece( Moonlight::MeshType::Cube, Vector3( kTape.x * 0.5f + 0.0006f, 0.f, 0.f ), Vector3( 0.001f, kTape.y * 0.85f, kTape.z * 0.8f ), kTapeSpine,
            frame, none, false, "Tape Spine" );
        Finish( spine, 0.f, 0.7f );
        if( inPrinted )
        {
            cover( m_displayKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, kTape.z * 0.5f + 0.0006f ), Vector3( kTape.x * 0.93f, kTape.y * 0.92f, 0.001f ), kWhite, frame, none,
                false, "J-Card" ), false );
        }
        return;
    }

    const float w = inSleeve.x, h = inSleeve.y, t = inSleeve.z;
    const bool gold = inEntry.Format == RecordFormat::Gold;
    // The sleeve's card: its spine and edges in a colour of its own, as on the library's shelf.
    EntityHandle body = m_displayKit.Piece( Moonlight::MeshType::Cube, none, Vector3( w, h, t ), tint * 0.75f, frame, none, true, "Sleeve" );
    Finish( body, 0.f, 0.75f );
    if( inPrinted )
    {
        EntityHandle front = m_displayKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, t * 0.5f + 0.0006f ), Vector3( w * 0.985f, h * 0.985f, 0.001f ), kWhite, frame, none, false,
            "Cover" );
        Finish( front, 0.f, 0.6f );
        cover( front, false );
        if( !art )
        {
            // No art file: a drawn sleeve, its colour from the title with a die-cut centre and
            // the disc's label (in a paler one) showing through it.
            flat( m_displayKit.Piece( Moonlight::MeshType::Cylinder, Vector3( 0.f, 0.f, t * 0.5f + 0.0008f ), Vector3( h * kHoleAcross, 0.001f, h * kHoleAcross ), kVinyl, frame, none, false,
                "Centre Hole" ) );
            EntityHandle peek = flat( m_displayKit.Piece( Moonlight::MeshType::Cylinder, Vector3( 0.f, 0.f, t * 0.5f + 0.0012f ), Vector3( h * 0.13f, 0.001f, h * 0.13f ), kWhite, frame, none,
                false, "Label In The Hole" ) );
            Finish( peek, 0.f, 0.7f );
            Label( peek, nullptr, tint );
        }
        if( gold )
        {
            EntityHandle sticker = flat( m_displayKit.Piece( Moonlight::MeshType::Cylinder, Vector3( w * 0.33f, h * 0.33f, t * 0.5f + 0.0016f ), Vector3( h * 0.15f, 0.001f, h * 0.15f ), kGold,
                frame, kGold * 0.25f, false, "Gold Sticker" ) );
            // Not full metal either (see the disc below).
            Finish( sticker, 0.3f, 0.3f );
        }
    }
    if( gold && !inWall )
    {
        // A gold pressing's disc stands a little out of the top of its sleeve (on a wall the
        // sticker is enough: a disc over the frame reads as a mistake). Barely metal, with a
        // little glow: metal gold goes olive, then black, in a dim room.
        EntityHandle disc = flat( m_displayKit.Piece( Moonlight::MeshType::Cylinder, Vector3( 0.f, h * 0.12f, 0.f ), Vector3( h * 0.96f, std::min( 0.002f, t * 0.5f ), h * 0.96f ), kGold, frame,
            kGold * 0.18f, false, "Gold Disc" ) );
        Finish( disc, 0.3f, 0.3f );
    }
}


void Hideout::BuildRecords( World& inWorld, const std::vector<Entity*>& inMarkers, const std::vector<RecordDisplayPlan>& inPlans )
{
    OPTICK_EVENT( "Hideout::BuildRecords" );
    ClearRecords();
    // The last build's covers, held until this one has asked for the ones it still needs.
    std::map<std::string, SharedPtr<Moonlight::Texture>> previousArt;
    previousArt.swap( m_displayArt );
    if( inMarkers.empty() )
    {
        return;
    }
    m_displayKit.Begin( inWorld );
    m_displayGroup = m_displayKit.Group( "Hideout Record Displays", nullptr );
    Transform* group = m_displayGroup ? m_displayGroup->TryGetComponent<Transform>() : nullptr;
    if( !group )
    {
        return;
    }
    const Vector3 none( 0.f, 0.f, 0.f );
    int built = 0;
    for( size_t i = 0; i < inMarkers.size() && i < inPlans.size(); ++i )
    {
        Entity* entity = inMarkers[i];
        const HideoutRecords* marker = entity ? entity->TryGetComponent<HideoutRecords>() : nullptr;
        const RecordDisplayPlan& plan = inPlans[i];
        if( !marker || !plan.Shown )
        {
            continue;
        }
        if( plan.UnknownUnit )
        {
            YIKES_FMT( "Hideout: the record display \"%s\" names a storage unit there is none of: \"%s\"", entity->GetName().c_str(), marker->Unit.c_str() );
        }
        const Vector3 base = entity->GetComponent<Transform>().GetWorldPosition();
        const Vector3 along = Normalized( marker->Along, Vector3( 0.f, 0.f, 1.f ) );
        const Vector3 out = Normalized( marker->Out, Vector3( -1.f, 0.f, 0.f ) );
        const Vector3 sleeve( std::max( marker->Sleeve.x, 0.03f ), std::max( marker->Sleeve.y, 0.03f ), std::max( marker->Sleeve.z, 0.002f ) );
        const float spacing = std::max( marker->Spacing, 0.002f );
        const int count = static_cast<int>( plan.Records.size() );
        RecordDisplay display;
        display.Name = entity->GetName();
        display.Mode = static_cast<int>( marker->Mode );
        display.Unit = marker->Unit;
        display.UnknownUnit = plan.UnknownUnit;
        display.Capacity = marker->Capacity;
        display.Centre = base;
        display.Along = along;
        display.Out = out;
        display.Records = plan.Records;
        // A roll for each record of a crooked wall or a pile, the same every time the room loads.
        const auto wobble = [&]( int inIndex, float inDegrees ) {
            uint32_t hash = 2166136261u ^ static_cast<uint32_t>( i * 7919u );
            hash = ( hash ^ static_cast<uint32_t>( inIndex ) ) * 16777619u;
            hash ^= hash >> 13;
            hash *= 0x5bd1e995u;
            hash ^= hash >> 15;
            return ( static_cast<float>( hash % 2001u ) / 1000.f - 1.f ) * inDegrees;
        };

        switch( marker->Mode )
        {
        case HideoutRecords::Kind::Turntable:
        {
            // The record on the platter, its label the radio's song (UpdateRecords).
            Turntable table;
            table.Spin = m_displayKit.Group( "Turntable Record", group, base );
            Transform* spin = table.Spin ? &table.Spin->GetComponent<Transform>() : nullptr;
            const float across = sleeve.x * 0.96f;
            EntityHandle disc = m_displayKit.Piece( Moonlight::MeshType::Cylinder, Vector3( 0.f, 0.001f, 0.f ), Vector3( across, 0.002f, across ), kVinyl, spin, none, true, "Disc" );
            // Satin, not a mirror: under a ceiling light a shiny black disc reads grey.
            Finish( disc, 0.05f, 0.55f );
            table.Label = m_displayKit.Piece( Moonlight::MeshType::Cylinder, Vector3( 0.f, 0.0016f, 0.f ), Vector3( across * kLabelAcross * 0.8f, 0.0024f, across * kLabelAcross * 0.8f ), kWhite,
                spin, none, false, "Disc Label" );
            Finish( table.Label, 0.f, 0.7f );
            m_turntables.push_back( table );
            break;
        }
        case HideoutRecords::Kind::Wall:
        {
            const int columns = marker->Columns > 0 ? marker->Columns : std::max( count, 1 );
            const int full = std::max( marker->Capacity, count );
            const int rows = std::max( 1, ( full + columns - 1 ) / columns );
            const bool framed = marker->Frame.x > 0.f || marker->Frame.y > 0.f || marker->Frame.z > 0.f;
            const float rowStep = sleeve.y + std::max( spacing - sleeve.x, 0.02f ) + ( framed ? sleeve.y * 0.14f : 0.f );
            const float frameDepth = framed ? 0.02f : 0.f;
            for( int k = 0; k < count; ++k )
            {
                const int column = k % columns, row = k / columns;
                const float across = ( static_cast<float>( column ) - static_cast<float>( std::min( columns, full ) - 1 ) * 0.5f ) * spacing;
                const float up = ( static_cast<float>( rows - 1 ) * 0.5f - static_cast<float>( row ) ) * rowStep;
                const Vector3 at = base + along * across + kUp * up;
                // Framed, they hang straight; bare, Crooked lets them hang as they were taped up.
                const float roll = marker->Crooked > 0.f && !framed ? wobble( k, marker->Crooked ) : 0.f;
                if( framed )
                {
                    if( EntityHandle back = m_displayKit.Group( "Frame", group, at + out * ( frameDepth * 0.5f ) ) )
                    {
                        back->GetComponent<Transform>().SetRotation( Mathf::LookEulerDegrees( out ) );
                        Transform* backFrame = &back->GetComponent<Transform>();
                        EntityHandle board = m_displayKit.Piece( Moonlight::MeshType::Cube, none, Vector3( sleeve.x * 1.14f, sleeve.y * 1.14f, frameDepth ), marker->Frame, backFrame, none,
                            true, "Frame Board" );
                        Finish( board, 0.1f, 0.45f );
                    }
                }
                BuildDisplayRecord( group, plan.Records[static_cast<size_t>( k )], at + out * ( frameDepth + sleeve.z * 0.5f + 0.001f ), out, roll, sleeve, true, true, kWallArtSize );
                ++built;
            }
            break;
        }
        case HideoutRecords::Kind::Shelf:
        case HideoutRecords::Kind::Crate:
        case HideoutRecords::Kind::Tapes:
        {
            const int full = std::max( marker->Capacity, count );
            const Vector3 front = along * -1.f;
            for( int k = 0; k < count; ++k )
            {
                const RecordEntry& entry = plan.Records[static_cast<size_t>( k )];
                const bool tape = entry.Format == RecordFormat::Tape;
                const Vector3 size = tape ? kTape : sleeve;
                if( marker->Stack )
                {
                    // A pile: covers up, the top of each cover to the back, each a little askew;
                    // the top few printed.
                    const bool printed = marker->Covers <= 0 || k >= count - marker->Covers;
                    const Vector3 at = base + kUp * ( static_cast<float>( k ) * spacing + size.z * 0.5f );
                    BuildDisplayRecord( group, entry, at, kUp + front * 0.001f, wobble( k, 8.f ), sleeve, printed, false, kArtSize );
                }
                else
                {
                    // Standing in a row, the front one first, each leaning back against the next.
                    const bool printed = marker->Covers <= 0 || k < marker->Covers;
                    const float lean = marker->Lean * kRadians;
                    const Vector3 facing = Normalized( front * std::cos( lean ) + kUp * std::sin( lean ), front );
                    const float place = ( static_cast<float>( k ) - static_cast<float>( full - 1 ) * 0.5f ) * spacing;
                    const Vector3 at = base + along * place + kUp * ( size.y * 0.5f * std::cos( lean ) );
                    BuildDisplayRecord( group, entry, at, facing, 0.f, sleeve, printed, false, kArtSize );
                }
                ++built;
            }
            break;
        }
        }
        m_displays.push_back( std::move( display ) );
    }
    INFO_FMT( "[Hideout]", "record displays: %d built, %d records, %d covers loading", static_cast<int>( m_displays.size() ), built, static_cast<int>( m_pendingArt.size() ) );
    for( const RecordDisplay& display : m_displays )
    {
        static const char* kModes[] = { "Shelf", "Crate", "Wall", "Tapes", "Turntable" };
        INFO_FMT( "[Hideout]", "  %s %s: %d records", kModes[std::clamp( display.Mode, 0, 4 )], display.Unit.empty() ? "(no unit)" : display.Unit.c_str(),
            static_cast<int>( display.Records.size() ) );
    }
}


void Hideout::UpdateRecords( float inDeltaTime )
{
    OPTICK_EVENT( "Hideout::UpdateRecords" );
    // Covers that have arrived go on; one that failed keeps its colour.
    for( size_t i = 0; i < m_pendingArt.size(); )
    {
        PendingArt& pending = m_pendingArt[i];
        const bool failed = !pending.Art || pending.Art->HasLoadFailed();
        if( !failed && pending.Art->IsPlaceholder() )
        {
            ++i;
            continue;
        }
        if( !failed )
        {
            if( pending.Label ) Label( pending.Piece, pending.Art, pending.Tint );
            else Cover( pending.Piece, pending.Art, pending.Tint );
        }
        m_pendingArt[i] = std::move( m_pendingArt.back() );
        m_pendingArt.pop_back();
    }
    if( m_turntables.empty() )
    {
        return;
    }
    static const std::string kNoSong;
    TrackRadio& radio = TrackRadio::GetInstance();
    const TrackData* track = radio.GetCurrentTrack();
    const bool playing = radio.IsPlaying() && track;
    for( Turntable& table : m_turntables )
    {
        // The song by its file (a pointer can come back for another song after the library reloads).
        const std::string& song = track ? track->m_trackSourcePath : kNoSong;
        if( table.Song != song )
        {
            table.Song = song;
            // The radio's song on the label: its art, or a colour from its title; plain with none.
            // The label holds its own art (not m_displayArt), so a long radio session keeps one.
            table.Art = nullptr;
            if( track && !track->m_albumArtFilename.empty() )
            {
                const Path path( track->m_albumArtPath );
                if( path.Exists && path.IsFile )
                {
                    Moonlight::RuntimeImageOptions options;
                    options.MaxSize = kArtSize;
                    options.Wrap = Moonlight::WrapMode::Clamp;
                    table.Art = Moonlight::Texture::LoadRuntimeImage( path, options );
                }
            }
            const Vector3 tint = track ? TintOf( track->m_trackName ) : kWhite * 0.6f;
            Label( table.Label, nullptr, tint );
            // Whatever label was waiting for the song before is forgotten.
            m_pendingArt.erase( std::remove_if( m_pendingArt.begin(), m_pendingArt.end(), [&table]( const PendingArt& inPending ) { return inPending.Piece == table.Label; } ),
                m_pendingArt.end() );
            if( table.Art )
            {
                m_pendingArt.push_back( { table.Label, table.Art, tint, true } );
            }
        }
        if( playing )
        {
            table.Angle = std::fmod( table.Angle + kTurntableDegrees * inDeltaTime, 360.f );
            if( table.Spin )
            {
                table.Spin->GetComponent<Transform>().SetRotation( Vector3( 0.f, table.Angle, 0.f ) );
            }
        }
    }
}


void Hideout::RegisterCollection( RmlUiCore& inUi, const char* inModel )
{
    for( const char* key : { "coll_counts", "coll_next_tape", "coll_next_vinyl", "coll_title", "coll_artist", "coll_art", "coll_mark", "coll_class", "coll_plays",
             "coll_upgrade", "coll_status" } )
    {
        inUi.ModelSetString( inModel, key, "" );
    }
    inUi.ModelSetNumber( inModel, "coll_count", 0 );
    inUi.ModelSetNumber( inModel, "coll_pick", -1 );
    // For four pads: the picked record's actions are the active list, and the cover the covers'
    // list lands on (its place across the strip, then the grid).
    inUi.ModelSetNumber( inModel, "coll_actions", 0 );
    inUi.ModelSetNumber( inModel, "coll_at", 0 );
    inUi.ModelSetListCount( inModel, "coll_records", 0 );
    inUi.ModelSetListCount( inModel, "coll_strip", 0 );
}


void Hideout::FillCollection( RmlUiCore& inUi, const char* inModel )
{
    OPTICK_EVENT( "Hideout::FillCollection" );
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    const std::vector<TrackData>& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    const RecordRules& rules = progression.CollectionRules();
    // Only what the player owns: a campaign song not beaten yet isn't (RecordCollection::FormatOf).
    m_collection = progression.Collection( profile, tracks );
    // Each record's track: the first with its key, as the collection takes it.
    std::map<std::string, int> trackOf;
    for( int i = 0; i < static_cast<int>( tracks.size() ); ++i )
    {
        const TrackData& track = tracks[static_cast<size_t>( i )];
        if( !track.m_practice && !track.m_calibration && !track.m_supersededStandIn )
        {
            trackOf.emplace( TrackDatabase::FavoriteKey( track ), i );
        }
    }
    m_collectionTracks.assign( m_collection.size(), -1 );
    for( size_t i = 0; i < m_collection.size(); ++i )
    {
        const auto found = trackOf.find( m_collection[i].Key );
        m_collectionTracks[i] = found == trackOf.end() ? -1 : found->second;
    }
    // The most played, all of them: unowned songs are among them, and the strip takes the owned.
    const std::vector<RecordEntry> mostPlayed = progression.MostPlayed( profile, tracks, static_cast<int>( tracks.size() ) );
    m_collectionStrip = CollectionPanel::Strip( m_collection, mostPlayed );

    const RecordCounts counts = RecordCollection::Count( m_collection );
    const RecordStorage storage = RecordCollection::Store( rules, counts, profile.HideoutTier );
    std::vector<std::string> rooms;
    for( const ProgressionTier& tier : progression.Tiers() )
    {
        rooms.push_back( tier.Name );
    }
    inUi.ModelSetString( inModel, "coll_counts", CollectionPanel::CountsLine( rules, counts ) );
    inUi.ModelSetString( inModel, "coll_next_tape",
        CollectionPanel::NextLine( rules, CollectionPanel::Next( rules, counts, storage, RecordFormat::Tape, profile.HideoutTier ), RecordFormat::Tape, rooms ) );
    inUi.ModelSetString( inModel, "coll_next_vinyl",
        CollectionPanel::NextLine( rules, CollectionPanel::Next( rules, counts, storage, RecordFormat::Vinyl, profile.HideoutTier ), RecordFormat::Vinyl, rooms ) );
    inUi.ModelSetNumber( inModel, "coll_count", static_cast<double>( m_collection.size() ) );
    inUi.ModelSetString( inModel, "coll_status", "" );

    // A cover's src: the track's art file as a small runtime image (the library's size, so the
    // two share the decode), or the stock picture. Never a folder (TrackRadioUtils::ArtSource).
    const auto art = [this, &tracks]( size_t inRecord ) {
        const int track = m_collectionTracks[inRecord];
        return track >= 0 ? TrackRadioUtils::ArtSource( tracks[static_cast<size_t>( track )], 256 ) : std::string( "img/track-bg.png" );
    };
    const auto plays = []( int inPlays ) { return std::to_string( inPlays ) + ( inPlays == 1 ? " play" : " plays" ); };
    inUi.ModelSetListCount( inModel, "coll_records", static_cast<int>( m_collection.size() ) );
    for( int i = 0; i < static_cast<int>( m_collection.size() ); ++i )
    {
        const RecordEntry& entry = m_collection[static_cast<size_t>( i )];
        inUi.ModelSetItemNumber( inModel, "coll_records", i, "index", i );
        // Its place in the covers' list: after the strip's.
        inUi.ModelSetItemNumber( inModel, "coll_records", i, "at", static_cast<double>( m_collectionStrip.size() ) + i );
        inUi.ModelSetItemString( inModel, "coll_records", i, "art", art( static_cast<size_t>( i ) ) );
        inUi.ModelSetItemString( inModel, "coll_records", i, "title", entry.Title );
        inUi.ModelSetItemString( inModel, "coll_records", i, "mark", CollectionPanel::Mark( entry.Format ) );
        inUi.ModelSetItemString( inModel, "coll_records", i, "cls", CollectionPanel::MarkClass( entry.Format ) );
        inUi.ModelSetItemString( inModel, "coll_records", i, "line", entry.Plays > 0 ? plays( entry.Plays ) + ", " + CollectionPanel::Percent( entry.BestAccuracy ) : std::string( "not played yet" ) );
        inUi.ModelSetItemNumber( inModel, "coll_records", i, "on", 0 );
    }
    inUi.ModelSetListCount( inModel, "coll_strip", static_cast<int>( m_collectionStrip.size() ) );
    for( int i = 0; i < static_cast<int>( m_collectionStrip.size() ); ++i )
    {
        const int record = m_collectionStrip[static_cast<size_t>( i )];
        const RecordEntry& entry = m_collection[static_cast<size_t>( record )];
        inUi.ModelSetItemNumber( inModel, "coll_strip", i, "index", record );
        inUi.ModelSetItemNumber( inModel, "coll_strip", i, "at", i );
        inUi.ModelSetItemNumber( inModel, "coll_strip", i, "rank", i + 1 );
        inUi.ModelSetItemString( inModel, "coll_strip", i, "art", art( static_cast<size_t>( record ) ) );
        inUi.ModelSetItemString( inModel, "coll_strip", i, "title", entry.Title );
        inUi.ModelSetItemString( inModel, "coll_strip", i, "mark", CollectionPanel::Mark( entry.Format ) );
        inUi.ModelSetItemString( inModel, "coll_strip", i, "cls", CollectionPanel::MarkClass( entry.Format ) );
        inUi.ModelSetItemString( inModel, "coll_strip", i, "plays", plays( entry.Plays ) );
        inUi.ModelSetItemNumber( inModel, "coll_strip", i, "on", 0 );
    }
    // The most played is picked first, or the first on the shelf. --hideout-pick N picks the Nth
    // record of the shelf instead (captures).
    if( m_collectionPick < 0 || m_collectionPick >= static_cast<int>( m_collection.size() ) )
    {
        m_collectionPick = m_collection.empty() ? -1 : ( m_collectionStrip.empty() ? 0 : m_collectionStrip.front() );
        if( CommandLine::Has( "--hideout-pick" ) && !m_collection.empty() )
        {
            m_collectionPick = std::clamp( CommandLine::GetInt( "--hideout-pick" ), 0, static_cast<int>( m_collection.size() ) - 1 );
        }
    }
    // The covers' list lands on the picked record: its tile on the strip, else in the grid.
    const auto onStrip = std::find( m_collectionStrip.begin(), m_collectionStrip.end(), m_collectionPick );
    m_collectionAt = onStrip != m_collectionStrip.end() ? static_cast<int>( onStrip - m_collectionStrip.begin() )
                                                         : static_cast<int>( m_collectionStrip.size() ) + std::max( 0, m_collectionPick );
    FillCollectionPick( inUi, inModel );
    INFO_FMT( "[Hideout]", "Records panel: %d records (%d tapes, %d vinyl, %d gold), %d on the most-played strip", static_cast<int>( m_collection.size() ), counts.Tapes,
        counts.Vinyls, counts.Golds, static_cast<int>( m_collectionStrip.size() ) );
}


void Hideout::FillCollectionPick( RmlUiCore& inUi, const char* inModel )
{
    const bool picked = m_collectionPick >= 0 && m_collectionPick < static_cast<int>( m_collection.size() );
    inUi.ModelSetNumber( inModel, "coll_pick", picked ? m_collectionPick : -1 );
    for( int i = 0; i < static_cast<int>( m_collection.size() ); ++i )
    {
        inUi.ModelSetItemNumber( inModel, "coll_records", i, "on", i == m_collectionPick ? 1 : 0 );
    }
    for( int i = 0; i < static_cast<int>( m_collectionStrip.size() ); ++i )
    {
        inUi.ModelSetItemNumber( inModel, "coll_strip", i, "on", m_collectionStrip[static_cast<size_t>( i )] == m_collectionPick ? 1 : 0 );
    }
    if( !picked )
    {
        for( const char* key : { "coll_title", "coll_artist", "coll_art", "coll_mark", "coll_class", "coll_plays", "coll_upgrade" } )
        {
            inUi.ModelSetString( inModel, key, "" );
        }
        return;
    }
    const RecordEntry& entry = m_collection[static_cast<size_t>( m_collectionPick )];
    const int track = m_collectionTracks[static_cast<size_t>( m_collectionPick )];
    const std::vector<TrackData>& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    const bool hasTrack = track >= 0 && track < static_cast<int>( tracks.size() );
    inUi.ModelSetString( inModel, "coll_title", entry.Title );
    inUi.ModelSetString( inModel, "coll_artist", entry.Artist );
    inUi.ModelSetString( inModel, "coll_art", hasTrack ? TrackRadioUtils::ArtSource( tracks[static_cast<size_t>( track )], 256 ) : std::string( "img/track-bg.png" ) );
    inUi.ModelSetString( inModel, "coll_mark", entry.Format == RecordFormat::Gold ? "GOLD PRESSING" : CollectionPanel::Mark( entry.Format ) );
    inUi.ModelSetString( inModel, "coll_class", CollectionPanel::MarkClass( entry.Format ) );
    // A beaten campaign song can be owned with no play on its record (RecordCollection::FormatOf).
    std::string plays = "Not played yet.";
    if( entry.Plays > 0 )
    {
        plays = "Played " + ( entry.Plays == 1 ? std::string( "once" ) : std::to_string( entry.Plays ) + " times" ) + ". Best " + CollectionPanel::Percent( entry.BestAccuracy );
        plays += entry.FullCombo ? ", full combo." : ".";
    }
    inUi.ModelSetString( inModel, "coll_plays", plays );
    inUi.ModelSetString( inModel, "coll_upgrade", entry.Plays > 0 ? CollectionPanel::UpgradeLine( Progression::GetInstance().CollectionRules(), entry ) : std::string() );
}


bool Hideout::CollectionEvent( const std::string& inEvent, const json& inArgs, RmlUiCore& inUi, const char* inModel )
{
    if( inEvent == "coll_pick" || inEvent == "coll_open" )
    {
        // A cover focused (coll_pick: picked, as the arrows, a pad or the kit walk them) or
        // pressed (coll_open: Accept or a click, the actions become the list). The second
        // argument is the tile's place across the strip and the grid, where the list lands again.
        const int pick = static_cast<int>( UIModel::ArgNumber( inArgs, 0, -1.0 ) );
        const int at = static_cast<int>( UIModel::ArgNumber( inArgs, 1, -1.0 ) );
        if( pick < 0 || pick >= static_cast<int>( m_collection.size() ) )
        {
            return true;
        }
        if( at >= 0 )
        {
            m_collectionAt = at;
        }
        if( pick != m_collectionPick )
        {
            m_collectionPick = pick;
            inUi.ModelSetString( inModel, "coll_status", "" );
            FillCollectionPick( inUi, inModel );
        }
        if( inEvent == "coll_open" )
        {
            m_collectionActions = true;
        }
        return true;
    }
    const bool picked = m_collectionPick >= 0 && m_collectionPick < static_cast<int>( m_collection.size() );
    const int track = picked ? m_collectionTracks[static_cast<size_t>( m_collectionPick )] : -1;
    std::vector<TrackData>& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    // The library can change while the panel is open (a download, a removal): the index must
    // still be the record's song.
    if( track < 0 || track >= static_cast<int>( tracks.size() ) || TrackDatabase::FavoriteKey( tracks[static_cast<size_t>( track )] ) != m_collection[static_cast<size_t>( m_collectionPick )].Key )
    {
        inUi.ModelSetString( inModel, "coll_status", picked ? "That song isn't in the library any more." : "Pick a record first." );
        return true;
    }
    const RecordEntry& entry = m_collection[static_cast<size_t>( m_collectionPick )];
    if( inEvent == "coll_radio" )
    {
        // The song from its start, as the radio plays its own picks; the radio goes on to random
        // records of the room after it.
        TrackRadio& radio = TrackRadio::GetInstance();
        m_collectionRadioShown = true;
        // TrackRadio::Play ignores the song it is on already.
        if( radio.GetCurrentTrackIndex() == track && !radio.IsGuest() )
        {
            inUi.ModelSetString( inModel, "coll_status", "It's on the radio already." );
            return true;
        }
        // Play fades the song before out (TrackRadio::Start).
        RadioArgs args;
        args.CurrentTrack = &tracks[static_cast<size_t>( track )];
        args.CurrentTrackIndex = track;
        args.UsePreviewMarker = false;
        radio.Play( args );
        inUi.ModelSetString( inModel, "coll_status", "On the radio: " + entry.Title + "." );
        INFO_FMT( "[Hideout]", "Records: on the radio, track %d (%s)", track, entry.Key.c_str() );
        return true;
    }
    if( inEvent == "coll_play" )
    {
        INFO_FMT( "[Hideout]", "Records: play track %d (%s)", track, entry.Key.c_str() );
        if( !TrackRadioUtils::LaunchTrack( track, TrackLaunch::Library ) )
        {
            inUi.ModelSetString( inModel, "coll_status", "Couldn't start that song." );
        }
        return true;
    }
    if( inEvent == "coll_practise" )
    {
        // The whole song, with the practice panel up before the first pass (speed and loop:
        // LaunchPractice sets Setup), and the way out back to the hideout. Refused during a gig.
        PracticeRequest request;
        request.TrackIndex = track;
        request.ReturnToHideout = true;
        INFO_FMT( "[Hideout]", "Records: practise track %d (%s)", track, entry.Key.c_str() );
        if( !TrackRadioUtils::LaunchPractice( request ) )
        {
            inUi.ModelSetString( inModel, "coll_status", "Can't practise that now." );
        }
        return true;
    }
    return false;
}
