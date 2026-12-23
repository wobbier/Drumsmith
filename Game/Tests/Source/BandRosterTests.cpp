#include <doctest/doctest.h>
#include "Config/PlayerProfile.h"
#include "CoreGame/BandRoster.h"
#include "CoreGame/Progression.h"
#include "CoreGame/TrackList.h"
#include "Venue/Fursuit.h"
#include "Venue/FursuitMotion.h"
#include "Venue/WindMotion.h"
#include "Venue/People.generated.h"
#include <filesystem>
#include <fstream>
#include <string>

namespace
{
    // Two seats' auditions: a bassist in a body and skin the cast has, and a singer whose own body
    // has gone from the cast (a removed asset).
    json Story()
    {
        return json::parse( R"({
            "Auditions": [
                { "Id": "aud-bass", "Seat": "bass", "After": "s1", "Candidates": [
                    { "Id": "jules", "Name": "Jules Park", "Body": "BodyType1_ShopKeeper_01", "Clothes": "PolygonTown_02_A" },
                    { "Id": "ness", "Name": "Ness Caron", "Body": "BodyType1_Mother_02", "Clothes": "PolygonTown_03_B" } ] },
                { "Id": "aud-vocals", "Seat": "vocals", "After": "s2", "Candidates": [
                    { "Id": "kit", "Name": "Kit Alvarez", "Body": "BodyType1_Gone_01", "Clothes": "PolygonTown_99_Z" } ] }
            ]
        })" );
    }
}


TEST_CASE( "BandRoster: the cast's bodies and skins by name" )
{
    REQUIRE( BandRoster::BodyCount() == People::kCount + 1 );
    REQUIRE( BandRoster::SkinCount() == People::kSkinCount + 12 );
    for( int body = 0; body < People::kCount; ++body )
    {
        CHECK( BandRoster::BodyIndex( BandRoster::BodyName( body ) ) == body );
        CHECK( BandRoster::BodyModel( body ) == People::kPeople[body].Model );
        CHECK( BandRoster::BodyModel( body ) == "Assets/Models/People/" + BandRoster::BodyName( body ) + ".fbx" );
        CHECK( BandRoster::SkinsFor( body ).First == 0 );
        CHECK( BandRoster::SkinsFor( body ).Count == People::kSkinCount );
        for( int skin = 0; skin < BandRoster::SkinCount(); ++skin )
        {
            CHECK( BandRoster::BodyWears( body, skin ) == ( skin < People::kSkinCount ) );
        }
    }
    for( int skin = 0; skin < People::kSkinCount; ++skin )
    {
        CHECK( BandRoster::SkinIndex( BandRoster::SkinName( skin ) ) == skin );
        CHECK( BandRoster::SkinTexture( skin ) == "Assets/Models/Venue/" + BandRoster::SkinName( skin ) + ".png" );
    }
    CHECK( BandRoster::BodyIndex( "BodyType1_Gone_01" ) == -1 );
    CHECK( BandRoster::BodyIndex( "" ) == -1 );
    CHECK( BandRoster::SkinIndex( "PolygonTown_99_Z" ) == -1 );
    CHECK( BandRoster::BodyName( -1 ).empty() );
    CHECK( BandRoster::BodyName( BandRoster::BodyCount() ).empty() );
    CHECK( BandRoster::SkinTexture( BandRoster::SkinCount() ).empty() );
    CHECK_FALSE( BandRoster::BodyWears( -1, 0 ) );
    CHECK_FALSE( BandRoster::BodyWears( 0, BandRoster::SkinCount() ) );
    CHECK( BandRoster::StageMember( "bass" ) == VenueData::Bass );
    CHECK( BandRoster::StageMember( "guitar" ) == VenueData::Guitar );
    CHECK( BandRoster::StageMember( "vocals" ) == VenueData::Vocals );
    CHECK( BandRoster::StageMember( "keys" ) == VenueData::Keys );
    CHECK( BandRoster::StageMember( BandRoster::kPlayerSeat ) == VenueData::Drums );
    CHECK( BandRoster::StageMember( "tuba" ) == -1 );
    for( const std::string& seat : BandRoster::Seats() )
    {
        CHECK( BandRoster::StageMember( seat ) >= 0 );
    }
}


TEST_CASE( "BandRoster: the fox has twelve private palettes for the player and hired members" )
{
    const std::string name = "BodyType1_Fursuit_01";
    const std::string path = "Assets/Models/People/Fursuits/" + name;
    const int fox = BandRoster::BodyIndex( name );
    REQUIRE( fox == People::kCount );
    CHECK( BandRoster::BodyName( fox ) == name );
    CHECK( BandRoster::BodyModel( fox ) == path + ".fbx" );
    const auto skins = BandRoster::SkinsFor( fox );
    REQUIRE( skins.First == People::kSkinCount );
    REQUIRE( skins.Count == 12 );
    CHECK_FALSE( BandRoster::BodyWears( fox, skins.First - 1 ) );
    CHECK_FALSE( BandRoster::BodyWears( fox, skins.First + skins.Count ) );
    CHECK_FALSE( BandRoster::BodyWears( fox + 1, skins.First ) );

    const Progression progression( Story() );
    for( int i = 0; i < skins.Count; ++i )
    {
        const int skin = skins.First + i;
        const std::string suffix = std::string( "_" ) + static_cast<char>( 'A' + i );
        REQUIRE( BandRoster::BodyWears( fox, skin ) );
        CHECK( BandRoster::SkinIndex( name + suffix ) == skin );
        CHECK( BandRoster::SkinTexture( skin ) == path + suffix + ".png" );
        PlayerProfile profile( "" );
        profile.BandMembers["bass"] = "ness";
        for( BandRoster::Member member : BandRoster::Members( progression, profile ) )
        {
            member.Body = fox;
            member.Skin = skin;
            REQUIRE( BandRoster::Keep( member, profile ) );
        }
        CHECK( profile.PlayerLook.Skin == name + suffix );
        PlayerProfile read( "" );
        read.FromJson( profile.ToJson() );
        const auto members = BandRoster::Members( progression, read );
        REQUIRE( members.size() == 2 );
        for( const auto& member : members )
        {
            CHECK( member.Body == fox );
            CHECK( member.Skin == skin );
            REQUIRE( BandRoster::Keep( BandRoster::Default( member ), read ) );
        }
        CHECK( read.PlayerLook.Empty() );
        CHECK( read.MemberLooks.empty() );
    }
}


TEST_CASE( "BandRoster: two foxes can customize the same skin independently and reset to defaults" )
{
    const Progression progression( Story() );
    PlayerProfile profile( "" );
    profile.BandMembers["bass"] = "ness";
    const SkinColors player{ "Rose", "Mint", "Ink" };
    const SkinColors bass{ "", "Amber", "" };
    for( auto member : BandRoster::Members( progression, profile ) )
    {
        member.Body = Fursuit::kBody;
        member.Skin = BandRoster::SkinIndex( "BodyType1_Fursuit_01_L" );
        member.Colors = member.Candidate ? bass : player;
        REQUIRE( BandRoster::Keep( member, profile ) );
    }
    const auto json = profile.ToJson();
    CHECK_FALSE( json["MemberLooks"]["ness"].contains( "Hair" ) );
    PlayerProfile read( "" );
    read.FromJson( json );
    auto members = BandRoster::Members( progression, read );
    REQUIRE( members.size() == 2 );
    CHECK( members[0].Colors == player );
    CHECK( members[1].Colors == bass );
    auto& drummer = members[0];
    drummer.Body = BandRoster::PlayerAsTheyCame().Body;
    drummer.Skin = BandRoster::PlayerAsTheyCame().Skin;
    CHECK_FALSE( BandRoster::Changed( drummer ) );
    REQUIRE( BandRoster::Keep( drummer, read ) );
    CHECK( read.PlayerLook.Empty() );
    REQUIRE( BandRoster::Keep( BandRoster::Default( members[1] ), read ) );
    CHECK( read.MemberLooks.empty() );
}


TEST_CASE( "BandRoster: matching the skin and invalid colors fall back per detail" )
{
    PlayerProfile profile( "" );
    profile.FromJson( json::parse( R"({ "Version": 5, "PlayerLook": {
        "Body": "BodyType1_Fursuit_01", "Skin": "BodyType1_Fursuit_01_A",
        "Hair": "gone", "Eyes": 23, "Scarf": "Mint" } })" ) );
    const auto colors = BandRoster::Player( profile ).Colors;
    CHECK( colors.Hair.empty() );
    CHECK( colors.Eyes.empty() );
    CHECK( colors.Scarf == "Mint" );
    for( const auto& skin : Fursuit::kSkins )
    {
        CHECK( Fursuit::Customize( skin, {} ) == skin.Colors );
        auto expected = skin.Colors;
        expected[Fursuit::kScarf] = 0x46edc2;
        expected[Fursuit::kFold] = 0x159296;
        CHECK( Fursuit::Customize( skin, colors ) == expected );
        expected[Fursuit::kHair] = 0xff4a9c;
        expected[Fursuit::kIris] = 0x39c6ff;
        CHECK( Fursuit::Customize( skin, { "Rose", "Sky", "Mint" } ) == expected );
    }
}


TEST_CASE( "BandRoster: fox accessories belong to one member and leave other attachments alone" )
{
    const Progression progression( Story() );
    PlayerProfile profile( "" );
    profile.BandMembers["bass"] = "ness";
    auto members = BandRoster::Members( progression, profile );
    REQUIRE( members.size() == 2 );
    for( auto& member : members )
    {
        member.Body = Fursuit::kBody;
        member.Skin = BandRoster::SkinIndex( "BodyType1_Fursuit_01_A" );
        if( member.Candidate )
        {
            member.Attachments = { "chain" };
            Fursuit::Select( Fursuit::kNeckwear, 1, member.Attachments );
            Fursuit::Select( Fursuit::kCuffs, 1, member.Attachments );
            Fursuit::Select( Fursuit::kGlasses, 2, member.Attachments );
            Fursuit::Select( Fursuit::kCuffs, 2, member.Attachments );
        }
        REQUIRE( BandRoster::Keep( member, profile ) );
    }
    PlayerProfile read( "" );
    read.FromJson( profile.ToJson() );
    members = BandRoster::Members( progression, read );
    REQUIRE( members.size() == 2 );
    CHECK( members[0].Attachments.empty() );
    auto& bass = members[1];
    CHECK( bass.Attachments.size() == 4 );
    CHECK( Fursuit::Selected( Fursuit::kNeckwear, bass.Attachments ) == 1 );
    CHECK( Fursuit::Selected( Fursuit::kCuffs, bass.Attachments ) == 2 );
    CHECK( Fursuit::Selected( Fursuit::kGlasses, bass.Attachments ) == 2 );
    for( const auto& skin : Fursuit::kSkins )
    {
        auto silver = skin.Colors;
        silver[Fursuit::kGold] = 0xc6d9f2;
        CHECK( Fursuit::Customize( skin, {}, bass.Attachments ) == silver );
    }
    const auto original = BandRoster::Default( bass );
    bass.Body = original.Body;
    bass.Skin = original.Skin;
    REQUIRE( BandRoster::Keep( bass, read ) );
    CHECK( read.MemberLooks.at( "ness" ).Attachments == std::vector<std::string>{ "chain" } );
}


TEST_CASE( "BandRoster: glasses replace one another and None restores the original fox" )
{
    PlayerProfile profile( "" );
    auto drummer = BandRoster::Player( profile );
    drummer.Body = Fursuit::kBody;
    drummer.Skin = BandRoster::SkinsFor( drummer.Body ).First;
    const auto& frames = Fursuit::kGlasses;
    CHECK( Fursuit::Selected( frames, drummer.Attachments ) == 0 );
    CHECK( frames[0].Model == nullptr );
    for( int i = 1; i < static_cast<int>( std::size( frames ) ); ++i )
    {
        REQUIRE( frames[i].Model != nullptr );
        Fursuit::Select( frames, i, drummer.Attachments );
        REQUIRE( BandRoster::Keep( drummer, profile ) );
        PlayerProfile read( "" );
        read.FromJson( profile.ToJson() );
        drummer = BandRoster::Player( read );
        CHECK( drummer.Attachments == std::vector<std::string>{ frames[i].Id } );
        CHECK( Fursuit::Selected( frames, drummer.Attachments ) == i );
    }
    Fursuit::Select( frames, 0, drummer.Attachments );
    REQUIRE( BandRoster::Keep( drummer, profile ) );
    CHECK_FALSE( profile.ToJson()["PlayerLook"].contains( "Attachments" ) );
}


TEST_CASE( "Fursuit: removing neckwear and cuffs and restoring the preset" )
{
    std::vector<std::string> ids;
    Fursuit::Select( Fursuit::kNeckwear, 2, ids );
    Fursuit::Select( Fursuit::kCuffs, 5, ids );
    CHECK_FALSE( Fursuit::kNeckwear[Fursuit::Selected( Fursuit::kNeckwear, ids )].Visible );
    CHECK_FALSE( Fursuit::kCuffs[Fursuit::Selected( Fursuit::kCuffs, ids )].Visible );
    Fursuit::Select( Fursuit::kNeckwear, 0, ids );
    Fursuit::Select( Fursuit::kCuffs, 0, ids );
    CHECK( ids.empty() );
}


TEST_CASE( "Fursuit: the jaw follows vocal attacks and closes between notes" )
{
    Fursuit::JawMotion jaw;
    constexpr float frame = 1.f / 60.f;
    CHECK( jaw.Pitch( frame, false ) == 0.f );
    jaw.Target = 1.f;
    const float first = jaw.Pitch( frame, false );
    CHECK( first > 0.f );
    CHECK( first < 22.f );
    CHECK( jaw.Pitch( 0.f, false ) == first );
    const float second = jaw.Pitch( frame, false );
    CHECK( second > first );
    Fursuit::JawMotion slower;
    slower.Pitch( 0.f, false );
    slower.Target = 1.f;
    CHECK( slower.Pitch( 2.f * frame, false ) == doctest::Approx( second ) );

    jaw.Target = 0.5f;
    CHECK( jaw.Pitch( frame, true ) == 11.f );
    jaw.Target = 0.f;
    const float closing = jaw.Pitch( frame, false );
    CHECK( closing < 11.f );
    CHECK( closing > 0.f );
    for( int i = 0; i < 15; ++i ) jaw.Pitch( frame, false );
    CHECK( jaw.Pitch( frame, false ) == 0.f );
    jaw.Target = 1.2f;
    CHECK( jaw.Pitch( 0.5f, false ) == 22.f );
    jaw.Target = -1.f;
    CHECK( jaw.Pitch( frame, true ) == 0.f );
}


TEST_CASE( "Fursuit: wind follows the wearer, with less movement behind glass" )
{
    const glm::vec3 road( 0.f, 0.f, -48.f );
    const auto roof = WindMotion::Load( road );
    const auto window = WindMotion::Load( road * 0.4f );
    const auto cab = WindMotion::Load( road * 0.1f );
    CHECK( glm::length( cab ) < glm::length( window ) );
    CHECK( glm::length( window ) < glm::length( roof ) );
    CHECK( glm::length( WindMotion::Load( road * 10.f ) ) < 1.f );
    const float flutter = WindMotion::Flutter( 13.f, 2.f );
    CHECK( WindMotion::Ear( roof, flutter, -1.f ).x < WindMotion::Ear( cab, flutter, -1.f ).x );
    CHECK( WindMotion::Ear( -roof, flutter, -1.f ).x > 0.f );
    CHECK( WindMotion::Ear( roof, flutter, -1.f ).z == -WindMotion::Ear( roof, flutter, 1.f ).z );
    CHECK( WindMotion::Tail( glm::vec3( 0.f, 1.f, 0.f ), flutter ).x > 0.f );
    CHECK( WindMotion::Tail( glm::vec3( 1.f, 0.f, 0.f ), flutter ).y < 0.f );
    CHECK( glm::length( WindMotion::Ear( glm::vec3( 0.f ), flutter, 1.f ) ) == 0.f );
    CHECK( glm::length( WindMotion::Tail( glm::vec3( 0.f ), flutter ) ) == 0.f );
}


TEST_CASE( "Fursuit: spring trails, overshoots and settles, and resets on seeks or teleports" )
{
    Fursuit::Spring spring;
    auto follow = [&]( float x, float time = 1.f / 60.f, bool reset = false ) {
        return spring.Follow( glm::vec3( x, 0.f, 0.f ), time, 4.8f, reset ).x;
    };
    CHECK( follow( 1.f ) == 0.f );
    const float lag = follow( 1.1f );
    CHECK( lag < 0.f );
    CHECK( follow( 1.1f, 0.f ) == lag );
    float peak = 0.f;
    for( int i = 0; i < 60; ++i ) peak = std::max( peak, follow( 1.1f ) );
    CHECK( peak > 0.f );
    CHECK( std::abs( follow( 1.1f ) ) < 0.0001f );
    CHECK( follow( 1.f, 0.01f, true ) == 0.f );
    CHECK( follow( 2.f ) == 0.f );
    CHECK( follow( 2.1f, 0.5f ) == 0.f );

    Fursuit::Spring slow, fast;
    slow.Follow( glm::vec3( 0.f ), 0.f, 3.7f, false );
    fast = slow;
    for( int i = 1; i <= 8; ++i )
    {
        const auto a = slow.Follow( glm::vec3( i * 0.01f ), 1.f / 30.f, 3.7f, false );
        for( int j = 1; j <= 4; ++j )
            fast.Follow( glm::vec3( ( i - 1 + j * 0.25f ) * 0.01f ), 1.f / 120.f, 3.7f, false );
        CHECK( glm::distance( a, fast.Position - fast.Last ) < 0.00001f );
    }
}


TEST_CASE( "BandRoster: incompatible or missing palettes fall back within the chosen body" )
{
    PlayerProfile profile( "" );
    profile.PlayerLook.Body = "BodyType1_Fursuit_01";
    const int orange = BandRoster::SkinIndex( "BodyType1_Fursuit_01_A" );
    REQUIRE( orange >= 0 );
    CHECK( BandRoster::Player( profile ).Skin == orange );
    profile.PlayerLook.Skin = "PolygonTown_01_A";
    CHECK( BandRoster::Player( profile ).Skin == orange );
    auto player = BandRoster::Player( profile );
    player.Skin = -1;
    REQUIRE( BandRoster::Keep( player, profile ) );
    CHECK( profile.PlayerLook.Skin == "BodyType1_Fursuit_01_A" );

    const Progression progression( Story() );
    profile.BandMembers["bass"] = "ness";
    profile.MemberLooks["ness"].Skin = "BodyType1_Fursuit_01_C";
    BandRoster::Member member;
    REQUIRE( BandRoster::Find( "bass", progression, profile, member ) );
    CHECK( member.Skin == BandRoster::SkinIndex( "PolygonTown_03_B" ) );
}


TEST_CASE( "BandRoster: a hired member is the candidate as they came until the player changes them" )
{
    const Progression progression( Story() );
    PlayerProfile profile( "" );
    BandRoster::Member member;
    CHECK_FALSE( BandRoster::Find( "bass", progression, profile, member ) );
    // Nobody hired: the player alone.
    REQUIRE( BandRoster::Members( progression, profile ).size() == 1 );
    CHECK( BandRoster::Members( progression, profile )[0].Seat == BandRoster::kPlayerSeat );
    // A candidate the story no longer has: nobody in the seat.
    profile.BandMembers["bass"] = "somebody-else";
    CHECK_FALSE( BandRoster::Find( "bass", progression, profile, member ) );

    profile.BandMembers["bass"] = "ness";
    REQUIRE( BandRoster::Find( "bass", progression, profile, member ) );
    CHECK( member.Seat == "bass" );
    REQUIRE( member.Candidate );
    CHECK( member.Candidate->Id == "ness" );
    CHECK( member.Name == "Ness Caron" );
    CHECK( member.Body == BandRoster::BodyIndex( "BodyType1_Mother_02" ) );
    CHECK( member.Skin == BandRoster::SkinIndex( "PolygonTown_03_B" ) );
    CHECK( member.Attachments.empty() );
    CHECK_FALSE( BandRoster::Changed( member ) );

    // Made over and renamed: only what changed is kept.
    member.Name = "  Nessie  ";
    member.Skin = BandRoster::SkinIndex( "PolygonTown_04_C" );
    REQUIRE( BandRoster::Keep( member, profile ) );
    REQUIRE( profile.MemberLooks.count( "ness" ) == 1 );
    CHECK( profile.MemberLooks["ness"].Name == "Nessie" );
    CHECK( profile.MemberLooks["ness"].Body.empty() );
    CHECK( profile.MemberLooks["ness"].Skin == "PolygonTown_04_C" );
    BandRoster::Member again;
    REQUIRE( BandRoster::Find( "bass", progression, profile, again ) );
    CHECK( again.Name == "Nessie" );
    CHECK( again.Body == BandRoster::BodyIndex( "BodyType1_Mother_02" ) );
    CHECK( again.Skin == BandRoster::SkinIndex( "PolygonTown_04_C" ) );
    CHECK( BandRoster::Changed( again ) );

    // A new body, attachments carried, then back as they came: the entry goes.
    again.Body = BandRoster::BodyIndex( "BodyType1_Son_01" );
    again.Attachments = { "chain-gold" };
    BandRoster::Keep( again, profile );
    CHECK( profile.MemberLooks["ness"].Body == "BodyType1_Son_01" );
    CHECK( profile.MemberLooks["ness"].Attachments == std::vector<std::string>{ "chain-gold" } );
    BandRoster::Member came = BandRoster::AsTheyCame( "bass", *again.Candidate );
    CHECK_FALSE( BandRoster::Changed( came ) );
    BandRoster::Keep( came, profile );
    CHECK( profile.MemberLooks.count( "ness" ) == 0 );

    // A name of nothing but spaces is the candidate's own.
    came.Name = "   ";
    BandRoster::Keep( came, profile );
    CHECK( profile.MemberLooks.count( "ness" ) == 0 );
    CHECK_FALSE( BandRoster::Keep( BandRoster::Member(), profile ) );
}


TEST_CASE( "BandRoster: a body or skin that is no longer there falls back" )
{
    const Progression progression( Story() );
    PlayerProfile profile( "" );
    profile.BandMembers["bass"] = "jules";
    profile.BandMembers["vocals"] = "kit";
    // A saved look naming what the cast no longer has: the candidate's own.
    profile.MemberLooks["jules"] = { "Jay", "BodyType1_Removed", "PolygonTown_77_Q", {} };
    BandRoster::Member bass;
    REQUIRE( BandRoster::Find( "bass", progression, profile, bass ) );
    CHECK( bass.Name == "Jay" );
    CHECK( bass.Body == BandRoster::BodyIndex( "BodyType1_ShopKeeper_01" ) );
    CHECK( bass.Skin == BandRoster::SkinIndex( "PolygonTown_02_A" ) );
    // A candidate whose own body and skin have gone: the plain body and the first skin.
    BandRoster::Member vocals;
    REQUIRE( BandRoster::Find( "vocals", progression, profile, vocals ) );
    CHECK( vocals.Body == BandRoster::BodyIndex( "BodyType1_Rigged" ) );
    CHECK( vocals.Skin == 0 );
    // ... and a saved look still applies over that.
    profile.MemberLooks["kit"] = { "", "BodyType1_Daughter_01", "PolygonTown_01_C", {} };
    REQUIRE( BandRoster::Find( "vocals", progression, profile, vocals ) );
    CHECK( vocals.Name == "Kit Alvarez" );
    CHECK( vocals.Body == BandRoster::BodyIndex( "BodyType1_Daughter_01" ) );
    CHECK( vocals.Skin == BandRoster::SkinIndex( "PolygonTown_01_C" ) );
    // Members lists the filled seats in Seats order (vocals before bass).
    const std::vector<BandRoster::Member> members = BandRoster::Members( progression, profile );
    REQUIRE( members.size() == 3 );
    CHECK( members[0].Seat == BandRoster::kPlayerSeat );
    CHECK( members[1].Seat == "vocals" );
    CHECK( members[2].Seat == "bass" );
    // Out of range on Keep: the candidate's own.
    bass.Body = 999;
    bass.Skin = -4;
    BandRoster::Keep( bass, profile );
    CHECK( profile.MemberLooks["jules"].Body.empty() );
    CHECK( profile.MemberLooks["jules"].Skin.empty() );
    CHECK( profile.MemberLooks["jules"].Name == "Jay" );
}


TEST_CASE( "BandRoster: the player is the drummer, from the start, as they make themselves" )
{
    const Progression progression( Story() );
    PlayerProfile profile( "" );
    BandRoster::Member you;
    REQUIRE( BandRoster::Find( BandRoster::kPlayerSeat, progression, profile, you ) );
    CHECK( you.Candidate == nullptr );
    CHECK( you.Name == BandRoster::kPlayerName );
    // As the hideout always showed the drummer.
    CHECK( you.Body == BandRoster::BodyIndex( "BodyType1_Son_01" ) );
    CHECK( you.Skin == BandRoster::SkinIndex( "PolygonTown_01_A" ) );
    CHECK_FALSE( BandRoster::Changed( you ) );

    you.Name = "Mitch";
    you.Body = BandRoster::BodyIndex( "BodyType1_Mother_01" );
    REQUIRE( BandRoster::Keep( you, profile ) );
    CHECK( profile.PlayerLook.Name == "Mitch" );
    CHECK( profile.PlayerLook.Body == "BodyType1_Mother_01" );
    CHECK( profile.PlayerLook.Skin.empty() );
    CHECK( profile.MemberLooks.empty() );
    const BandRoster::Member again = BandRoster::Player( profile );
    CHECK( again.Name == "Mitch" );
    CHECK( again.Body == BandRoster::BodyIndex( "BodyType1_Mother_01" ) );
    CHECK( BandRoster::Changed( again ) );

    // A body that has gone: back to the start's.
    profile.PlayerLook.Body = "BodyType1_Removed";
    CHECK( BandRoster::Player( profile ).Body == BandRoster::BodyIndex( "BodyType1_Son_01" ) );
    // As they started: nothing kept.
    BandRoster::Keep( BandRoster::Default( again ), profile );
    CHECK( profile.PlayerLook.Empty() );
}


TEST_CASE( "BandRoster: names are cleaned and cut on a character" )
{
    CHECK( BandRoster::CleanName( "  Rory  " ) == "Rory" );
    CHECK( BandRoster::CleanName( "Ro\try\n" ) == "Ro ry" );
    CHECK( BandRoster::CleanName( "\t \n" ).empty() );
    CHECK( BandRoster::CleanName( std::string( 40, 'a' ) ) == std::string( BandRoster::kMaxName, 'a' ) );
    // 23 letters then a two-byte "é": cutting at 24 bytes would split it, so it goes whole.
    const std::string accented = std::string( 23, 'b' ) + "\xC3\xA9" + "cc";
    CHECK( BandRoster::CleanName( accented ) == std::string( 23, 'b' ) );
    // A space left at the cut is trimmed too.
    CHECK( BandRoster::CleanName( std::string( 23, 'd' ) + " eeee" ) == std::string( 23, 'd' ) );
}


TEST_CASE( "Profile: member looks are saved, read back, and a version 2 profile has none" )
{
    PlayerProfile profile( "" );
    profile.BandMembers["bass"] = "ness";
    profile.MemberLooks["ness"] = { "Nessie", "BodyType1_Son_01", "", { "hat-beanie", "chain-gold" } };
    profile.MemberLooks["blank"] = {};
    const json written = profile.ToJson();
    CHECK( written["Version"] == PlayerProfile::kVersion );
    REQUIRE( written["MemberLooks"].is_object() );
    CHECK( written["MemberLooks"].size() == 1 );     // nothing changed: not written
    CHECK( written["MemberLooks"]["ness"]["Name"] == "Nessie" );
    CHECK_FALSE( written["MemberLooks"]["ness"].contains( "Skin" ) );

    CHECK( written["PlayerLook"].is_object() );
    CHECK( written["PlayerLook"].empty() );

    profile.PlayerLook = { "Mitch", "", "PolygonTown_02_B", {} };
    PlayerProfile read( "" );
    read.FromJson( profile.ToJson() );
    CHECK( read.PlayerLook == profile.PlayerLook );
    CHECK( read.LoadedVersion() == PlayerProfile::kVersion );
    REQUIRE( read.MemberLooks.count( "ness" ) == 1 );
    CHECK( read.MemberLooks["ness"] == profile.MemberLooks["ness"] );
    CHECK( read.MemberLooks.count( "blank" ) == 0 );

    // Version 2: no looks, every member as they came.
    PlayerProfile old( "" );
    old.FromJson( json::parse( R"({ "Version": 2, "BandMembers": { "bass": "ness" } })" ) );
    CHECK( old.LoadedVersion() == 2 );
    CHECK( old.BandMembers["bass"] == "ness" );
    CHECK( old.MemberLooks.empty() );
    CHECK( old.PlayerLook.Empty() );
    CHECK( old.ToJson()["MemberLooks"].is_object() );

    // Odd entries are skipped, odd fields read as unchanged.
    PlayerProfile odd( "" );
    odd.FromJson( json::parse( R"({ "Version": 3, "MemberLooks": { "a": 4, "b": { "Name": 7, "Skin": "PolygonTown_01_A", "Attachments": [ 1, "", "ring" ] }, "c": { "Name": "" } } })" ) );
    CHECK( odd.MemberLooks.size() == 1 );
    REQUIRE( odd.MemberLooks.count( "b" ) == 1 );
    CHECK( odd.MemberLooks["b"].Name.empty() );
    CHECK( odd.MemberLooks["b"].Skin == "PolygonTown_01_A" );
    CHECK( odd.MemberLooks["b"].Attachments == std::vector<std::string>{ "ring" } );
}


TEST_CASE( "Profile: a renamed, re-dressed member keeps their look through a restart" )
{
    const std::string file = ( std::filesystem::temp_directory_path() / "drumsmith_roster_profile.json" ).string();
    std::error_code error;
    std::filesystem::remove( file, error );
    const Progression progression( Story() );
    {
        PlayerProfile profile( file );
        profile.BandMembers["bass"] = "jules";
        BandRoster::Member member;
        REQUIRE( BandRoster::Find( "bass", progression, profile, member ) );
        member.Name = "Julesy";
        member.Body = BandRoster::BodyIndex( "BodyType1_Mother_01" );
        member.Skin = BandRoster::SkinIndex( "PolygonTown_04_B" );
        BandRoster::Keep( member, profile );
        profile.Save();
    }
    {
        PlayerProfile profile( file );
        BandRoster::Member member;
        REQUIRE( BandRoster::Find( "bass", progression, profile, member ) );
        CHECK( member.Name == "Julesy" );
        CHECK( member.Body == BandRoster::BodyIndex( "BodyType1_Mother_01" ) );
        CHECK( member.Skin == BandRoster::SkinIndex( "PolygonTown_04_B" ) );
    }
    std::filesystem::remove( file, error );
    std::filesystem::remove( file + ".tmp", error );
}
