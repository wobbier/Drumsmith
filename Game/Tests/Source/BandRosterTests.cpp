#include <doctest/doctest.h>
#include "Config/PlayerProfile.h"
#include "CoreGame/BandRoster.h"
#include "CoreGame/Progression.h"
#include "CoreGame/TrackList.h"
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
    REQUIRE( BandRoster::BodyCount() == People::kCount );
    REQUIRE( BandRoster::SkinCount() == People::kSkinCount );
    for( int body = 0; body < BandRoster::BodyCount(); ++body )
    {
        CHECK( BandRoster::BodyIndex( BandRoster::BodyName( body ) ) == body );
        CHECK( BandRoster::BodyModel( body ) == People::kPeople[body].Model );
        CHECK( BandRoster::BodyModel( body ) == "Assets/Models/People/" + BandRoster::BodyName( body ) + ".fbx" );
        for( int skin = 0; skin < BandRoster::SkinCount(); ++skin )
        {
            CHECK( BandRoster::BodyWears( body, skin ) );
        }
    }
    for( int skin = 0; skin < BandRoster::SkinCount(); ++skin )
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
