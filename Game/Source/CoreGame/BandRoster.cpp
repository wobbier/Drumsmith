#include "BandRoster.h"
#include "CoreGame/Progression.h"
#include "CoreGame/TrackList.h"
#include "Venue/People.generated.h"
#include <algorithm>
#include <map>

namespace
{
    // "Assets/Models/People/BodyType1_Mother_02.fbx" -> "BodyType1_Mother_02".
    std::string Stem( const char* inPath )
    {
        const std::string path( inPath );
        const size_t slash = path.find_last_of( "/\\" );
        const size_t start = slash == std::string::npos ? 0 : slash + 1;
        const size_t dot = path.find_last_of( '.' );
        return path.substr( start, dot == std::string::npos || dot < start ? std::string::npos : dot - start );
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
    return People::kCount;
}


int BandRoster::SkinCount()
{
    return People::kSkinCount;
}


std::string BandRoster::BodyName( int inBody )
{
    return inBody >= 0 && inBody < People::kCount ? Stem( People::kPeople[inBody].Model ) : std::string();
}


int BandRoster::BodyIndex( const std::string& inName )
{
    for( int body = 0; !inName.empty() && body < People::kCount; ++body )
    {
        if( Stem( People::kPeople[body].Model ) == inName ) return body;
    }
    return -1;
}


std::string BandRoster::SkinName( int inSkin )
{
    return inSkin >= 0 && inSkin < People::kSkinCount ? Stem( People::kSkins[inSkin] ) : std::string();
}


int BandRoster::SkinIndex( const std::string& inName )
{
    for( int skin = 0; !inName.empty() && skin < People::kSkinCount; ++skin )
    {
        if( Stem( People::kSkins[skin] ) == inName ) return skin;
    }
    return -1;
}


std::string BandRoster::BodyModel( int inBody )
{
    return inBody >= 0 && inBody < People::kCount ? std::string( People::kPeople[inBody].Model ) : std::string();
}


std::string BandRoster::SkinTexture( int inSkin )
{
    return inSkin >= 0 && inSkin < People::kSkinCount ? std::string( People::kSkins[inSkin] ) : std::string();
}


bool BandRoster::BodyWears( int inBody, int inSkin )
{
    return inBody >= 0 && inBody < People::kCount && inSkin >= 0 && inSkin < People::kSkinCount;
}


BandRoster::Member BandRoster::AsTheyCame( const std::string& inSeat, const ProgressionCandidate& inCandidate )
{
    Member member;
    member.Seat = inSeat;
    member.Candidate = &inCandidate;
    member.Name = inCandidate.Name;
    const int body = BodyIndex( inCandidate.Body );
    member.Body = body >= 0 ? body : PlainBody();
    const int skin = SkinIndex( inCandidate.Clothes );
    member.Skin = skin >= 0 && BodyWears( member.Body, skin ) ? skin : 0;
    return member;
}


BandRoster::Member BandRoster::PlayerAsTheyCame()
{
    Member member;
    member.Seat = kPlayerSeat;
    member.Name = kPlayerName;
    const int body = BodyIndex( "BodyType1_Son_01" );
    member.Body = body >= 0 ? body : PlainBody();
    const int skin = SkinIndex( "PolygonTown_01_A" );
    member.Skin = skin >= 0 && BodyWears( member.Body, skin ) ? skin : 0;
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
        const int skin = BandRoster::SkinIndex( inLook.Skin );
        if( skin >= 0 && BandRoster::BodyWears( ioMember.Body, skin ) )
        {
            ioMember.Skin = skin;
        }
        ioMember.Attachments = inLook.Attachments;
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
    return CleanName( inMember.Name ) != came.Name || inMember.Body != came.Body || inMember.Skin != came.Skin || !inMember.Attachments.empty();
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
    const int skin = BodyWears( body, inMember.Skin ) ? inMember.Skin : came.Skin;
    if( skin != came.Skin )
    {
        look.Skin = SkinName( skin );
    }
    for( const std::string& attachment : inMember.Attachments )
    {
        if( !attachment.empty() ) look.Attachments.push_back( attachment );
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
