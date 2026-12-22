#include "BandRoster.h"
#include "CoreGame/Progression.h"
#include "CoreGame/TrackList.h"
#include "Venue/Fursuit.h"
#include "Venue/People.generated.h"
#include <algorithm>
#include <iterator>
#include <map>

namespace
{
    // "Assets/Models/People/BodyType1_Mother_02.fbx" -> "BodyType1_Mother_02".
    std::string Stem( const std::string& path )
    {
        const size_t slash = path.find_last_of( "/\\" );
        const size_t start = slash == std::string::npos ? 0 : slash + 1;
        const size_t dot = path.find_last_of( '.' );
        return path.substr( start, dot == std::string::npos || dot < start ? std::string::npos : dot - start );
    }


    // A missing skin can use the candidate's original clothes only on a compatible body.
    int ResolveSkin( int inBody, int inSkin, int inOriginal = -1 )
    {
        if( BandRoster::BodyWears( inBody, inSkin ) ) return inSkin;
        if( BandRoster::BodyWears( inBody, inOriginal ) ) return inOriginal;
        return BandRoster::SkinsFor( inBody ).First;
    }


    // The cast's plain body: a candidate whose own body has gone wears this.
    int PlainBody()
    {
        const int plain = BandRoster::BodyIndex( "BodyType1_Rigged" );
        return plain >= 0 ? plain : 0;
    }


    const ProgressionCandidate* Hired( const std::string& inSeat, const Progression& inProgression, const PlayerProfile& inProfile )
    {
        const auto hired = inProfile.BandMembers.find( inSeat );
        if( hired == inProfile.BandMembers.end() )
        {
            return nullptr;
        }
        for( const ProgressionAudition& audition : inProgression.Auditions() )
        {
            if( audition.Seat != inSeat )
            {
                continue;
            }
            for( const ProgressionCandidate& candidate : audition.Candidates )
            {
                if( candidate.Id == hired->second )
                {
                    return &candidate;
                }
            }
        }
        return nullptr;
    }
}


const std::vector<std::string>& BandRoster::Seats()
{
    static const std::vector<std::string> kSeats = { "vocals", "guitar", "bass", "keys" };
    return kSeats;
}


int BandRoster::StageMember( const std::string& inSeat )
{
    if( inSeat == kPlayerSeat ) return VenueData::Drums;
    if( inSeat == "vocals" ) return VenueData::Vocals;
    if( inSeat == "guitar" ) return VenueData::Guitar;
    if( inSeat == "bass" ) return VenueData::Bass;
    if( inSeat == "keys" ) return VenueData::Keys;
    return -1;
}


std::string BandRoster::SeatPlayer( const std::string& inSeat )
{
    static const std::map<std::string, std::string> kPlayers = { { "drums", "drummer" }, { "bass", "bassist" }, { "guitar", "guitarist" }, { "vocals", "singer" }, { "keys", "keys player" } };
    const auto it = kPlayers.find( inSeat );
    return it == kPlayers.end() ? inSeat + " player" : it->second;
}


int BandRoster::BodyCount()
{
    return People::kCount + 1;
}


int BandRoster::SkinCount()
{
    return People::kSkinCount + static_cast<int>( std::size( Fursuit::kSkins ) );
}


BandRoster::SkinRange BandRoster::SkinsFor( int inBody )
{
    if( inBody == Fursuit::kBody ) return { People::kSkinCount, static_cast<int>( std::size( Fursuit::kSkins ) ) };
    if( inBody >= 0 && inBody < People::kCount ) return { 0, People::kSkinCount };
    return { 0, 0 };
}


std::string BandRoster::BodyName( int inBody )
{
    return Stem( BodyModel( inBody ) );
}


int BandRoster::BodyIndex( const std::string& inName )
{
    for( int body = 0; !inName.empty() && body < BodyCount(); ++body )
    {
        if( BodyName( body ) == inName ) return body;
    }
    return -1;
}


std::string BandRoster::SkinName( int inSkin )
{
    return Stem( SkinTexture( inSkin ) );
}


int BandRoster::SkinIndex( const std::string& inName )
{
    for( int skin = 0; !inName.empty() && skin < SkinCount(); ++skin )
    {
        if( SkinName( skin ) == inName ) return skin;
    }
    return -1;
}


std::string BandRoster::BodyModel( int inBody )
{
    if( inBody == Fursuit::kBody ) return Fursuit::kModel;
    return inBody >= 0 && inBody < People::kCount ? std::string( People::kPeople[inBody].Model ) : std::string();
}


std::string BandRoster::SkinTexture( int inSkin )
{
    if( inSkin < 0 || inSkin >= SkinCount() ) return {};
    return inSkin < People::kSkinCount ? People::kSkins[inSkin] : Fursuit::kSkins[inSkin - People::kSkinCount].Path;
}


bool BandRoster::BodyWears( int inBody, int inSkin )
{
    const SkinRange range = SkinsFor( inBody );
    return inSkin >= range.First && inSkin < range.First + range.Count;
}


BandRoster::Member BandRoster::AsTheyCame( const std::string& inSeat, const ProgressionCandidate& inCandidate )
{
    Member member;
    member.Seat = inSeat;
    member.Candidate = &inCandidate;
    member.Name = inCandidate.Name;
    const int body = BodyIndex( inCandidate.Body );
    member.Body = body >= 0 ? body : PlainBody();
    member.Skin = ResolveSkin( member.Body, SkinIndex( inCandidate.Clothes ) );
    return member;
}


BandRoster::Member BandRoster::PlayerAsTheyCame()
{
    Member member;
    member.Seat = kPlayerSeat;
    member.Name = kPlayerName;
    const int body = BodyIndex( "BodyType1_Son_01" );
    member.Body = body >= 0 ? body : PlainBody();
    member.Skin = ResolveSkin( member.Body, SkinIndex( "PolygonTown_01_A" ) );
    return member;
}


BandRoster::Member BandRoster::Default( const Member& inMember )
{
    if( inMember.Seat == kPlayerSeat )
    {
        return PlayerAsTheyCame();
    }
    return inMember.Candidate ? AsTheyCame( inMember.Seat, *inMember.Candidate ) : Member();
}


namespace
{
    // A saved look over how a member came.
    void Wear( const PlayerProfile::MemberLook& inLook, BandRoster::Member& ioMember )
    {
        const std::string name = BandRoster::CleanName( inLook.Name );
        if( !name.empty() )
        {
            ioMember.Name = name;
        }
        const int body = BandRoster::BodyIndex( inLook.Body );
        if( body >= 0 )
        {
            ioMember.Body = body;
        }
        ioMember.Skin = ResolveSkin( ioMember.Body, BandRoster::SkinIndex( inLook.Skin ), ioMember.Skin );
        if( ioMember.Body == Fursuit::kBody ) ioMember.Colors = Fursuit::ValidColors( inLook.Colors );
        ioMember.Attachments = inLook.Attachments;
        if( ioMember.Body != Fursuit::kBody ) std::erase_if( ioMember.Attachments, Fursuit::IsAccessory );
    }
}


BandRoster::Member BandRoster::Player( const PlayerProfile& inProfile )
{
    Member member = PlayerAsTheyCame();
    Wear( inProfile.PlayerLook, member );
    return member;
}


bool BandRoster::Find( const std::string& inSeat, const Progression& inProgression, const PlayerProfile& inProfile, Member& outMember )
{
    if( inSeat == kPlayerSeat )
    {
        outMember = Player( inProfile );
        return true;
    }
    const ProgressionCandidate* candidate = Hired( inSeat, inProgression, inProfile );
    if( !candidate )
    {
        return false;
    }
    outMember = AsTheyCame( inSeat, *candidate );
    const auto saved = inProfile.MemberLooks.find( candidate->Id );
    if( saved != inProfile.MemberLooks.end() )
    {
        Wear( saved->second, outMember );
    }
    return true;
}


std::vector<BandRoster::Member> BandRoster::Members( const Progression& inProgression, const PlayerProfile& inProfile )
{
    std::vector<Member> members{ Player( inProfile ) };
    for( const std::string& seat : Seats() )
    {
        Member member;
        if( Find( seat, inProgression, inProfile, member ) )
        {
            members.push_back( std::move( member ) );
        }
    }
    return members;
}


bool BandRoster::Changed( const Member& inMember )
{
    if( !inMember.Candidate && inMember.Seat != kPlayerSeat )
    {
        return false;
    }
    const Member came = Default( inMember );
    return CleanName( inMember.Name ) != came.Name || inMember.Body != came.Body || inMember.Skin != came.Skin
        || ( inMember.Body == Fursuit::kBody && !inMember.Colors.Empty() )
        || std::any_of( inMember.Attachments.begin(), inMember.Attachments.end(), [&]( const auto& id ) {
            return inMember.Body == Fursuit::kBody || !Fursuit::IsAccessory( id );
        } );
}


std::string BandRoster::CleanName( const std::string& inName )
{
    std::string name;
    for( const char c : inName )
    {
        const unsigned char u = static_cast<unsigned char>( c );
        if( c == '\t' )
        {
            name.push_back( ' ' );
        }
        else if( u >= 0x20 && u != 0x7f )
        {
            name.push_back( c );
        }
    }
    const size_t first = name.find_first_not_of( ' ' );
    if( first == std::string::npos )
    {
        return std::string();
    }
    name = name.substr( first, name.find_last_not_of( ' ' ) - first + 1 );
    if( name.size() > kMaxName )
    {
        // Back to the start of the character the cut lands in (a UTF-8 continuation byte is 10xxxxxx).
        size_t cut = kMaxName;
        while( cut > 0 && ( static_cast<unsigned char>( name[cut] ) & 0xC0 ) == 0x80 )
        {
            --cut;
        }
        name.resize( cut );
        const size_t last = name.find_last_not_of( ' ' );
        name.resize( last == std::string::npos ? 0 : last + 1 );
    }
    return name;
}


bool BandRoster::Keep( const Member& inMember, PlayerProfile& ioProfile )
{
    const bool player = inMember.Seat == kPlayerSeat;
    if( !inMember.Candidate && !player )
    {
        return false;
    }
    const Member came = Default( inMember );
    PlayerProfile::MemberLook look;
    const std::string name = CleanName( inMember.Name );
    if( !name.empty() && name != came.Name )
    {
        look.Name = name;
    }
    const int body = inMember.Body >= 0 && inMember.Body < BodyCount() ? inMember.Body : came.Body;
    if( body != came.Body )
    {
        look.Body = BodyName( body );
    }
    const int skin = ResolveSkin( body, inMember.Skin, came.Skin );
    if( skin != came.Skin )
    {
        look.Skin = SkinName( skin );
    }
    if( body == Fursuit::kBody ) look.Colors = Fursuit::ValidColors( inMember.Colors );
    for( const std::string& attachment : inMember.Attachments )
    {
        if( !attachment.empty() && ( body == Fursuit::kBody || !Fursuit::IsAccessory( attachment ) ) )
        {
            look.Attachments.push_back( attachment );
        }
    }
    if( player )
    {
        ioProfile.PlayerLook = look;
    }
    else if( look.Empty() )
    {
        ioProfile.MemberLooks.erase( inMember.Candidate->Id );
    }
    else
    {
        ioProfile.MemberLooks[inMember.Candidate->Id] = look;
    }
    return true;
}
