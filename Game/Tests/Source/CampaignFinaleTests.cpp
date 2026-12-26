#include <doctest/doctest.h>
#include "Config/PlayerProfile.h"
#include "CoreGame/CreditsPlayback.h"
#include "CoreGame/Progression.h"
#include "CoreGame/TrackList.h"
#include "Venue/CampaignFinale.h"
#include "Venue/FinaleAlbum.h"
#include "Venue/FinaleParty.h"
#include "Venue/FinaleTapeMotion.h"
#include "Venue/Fursuit.h"
#include <algorithm>
#include <fstream>
#include <set>

namespace
{
    json CutList()
    {
        return json::parse( R"({
            "Duration": 30,
            "Credits": { "one": { "Label": "THANKS", "Name": "The crew" } },
            "Stops": [
                { "Set": "a", "Shots": [ { "At": 0, "Seat": "drums" }, { "At": 5, "Land": "door" } ] },
                { "Set": "b", "Shots": [ { "At": 10, "Seat": "keys", "Tag": "hill" },
                    { "At": 15, "Credit": "one" }, { "At": 20, "End": true, "Delay": 4, "Band": true } ] }
            ]
        })" );
    }


    json Bookings()
    {
        return json::parse( R"({
            "Sets": [
                { "Id": "a", "Venue": "Basement", "Songs": [ { "Flags": ["light","door"] } ] },
                { "Id": "b", "Venue": "Hall", "Songs": [ { "Flags": ["ring"], "Moments": [
                    { "Cue": "outro", "Flags": ["tv_off"] } ] }, { "Flags": ["campaign_finale"] } ] }
            ]
        })" );
    }
}


TEST_CASE( "Campaign credits wait for the edit, chart tail and recording, then hold until dismissed" )
{
    CreditsPlayback credits;
    CHECK_FALSE( credits.Finish( 30000., 10000., 20000., 30000., false ) );
    credits.Active = true;
    credits.Hold( 5. );
    CHECK_FALSE( credits.Finish( 29999., 30000., 10000., 20000., false ) );
    CHECK_FALSE( credits.Finish( 29999., 10000., 30000., 20000., false ) );
    CHECK_FALSE( credits.Finish( 29999., 10000., 20000., 30000., false ) );
    CHECK_FALSE( credits.Finish( 30000., 10000., 20000., 30000., true ) );
    REQUIRE( credits.Finish( 30100., 10000., 20000., 30000., false ) );
    CHECK_FALSE( credits.Finish( 30200., 10000., 20000., 30000., false ) );
    CHECK( credits.Holding );
    credits.Hold( 1.99 );
    CHECK_FALSE( credits.CanContinue() );
    credits.Hold( 0.02 );
    CHECK( credits.CanContinue() );
    credits.Hold( 600. );
    CHECK( credits.CanContinue() );
    credits = {};
    CHECK_FALSE( credits.CanContinue() );
}


TEST_CASE( "Campaign finale: song clock, reverse seeks, late credits and empty seats" )
{
    const Progression campaign( Bookings() );
    PlayerProfile profile( "" );
    profile.PlayerLook.Name = "Jo";
    profile.BandName = "After Hours";
    CampaignFinale edit;
    std::string problem;
    REQUIRE( edit.Parse( CutList(), 60., campaign, profile, problem ) );
    CHECK( edit.LeadInSeconds() == 0. );
    CHECK( edit.StopAt( -5.0 ) == 0 );
    CHECK( edit.At( -1. ).Opacity == 0.f );
    CHECK( edit.At( 5. ).Picture->Name == "Jo" );
    CHECK( edit.At( 5. ).Progress == doctest::Approx( 0.5 ) );
    CHECK( edit.At( 5. ).Opacity == 1.f );
    CHECK( edit.At( 9.99 ).Opacity == 0.f );
    CHECK( edit.StopAt( 20. ) == 1 );
    CHECK( edit.At( 25. ).Picture->Member == -1 );
    CHECK( edit.At( 25. ).Picture->Tag == "hill" );
    CHECK( edit.At( 25. ).Opacity == 0.f );
    CHECK( edit.At( 35. ).Picture->Name == "The crew" );
    CHECK( edit.At( 35. ).Picture->Independent );
    CHECK( edit.At( 47. ).Opacity == 0.f );
    CHECK( edit.At( 53. ).Opacity == 1.f );
    CHECK( edit.At( 53. ).Picture->Name == profile.BandName );
    CHECK( edit.At( 60. ).Opacity == 1.f );
    CHECK( edit.StopAt( 19.99 ) == 0 );
    CHECK( edit.At( 10. ).Picture->Tag == "story/door" );
    CHECK( edit.Text().find( "After Hours" ) != std::string::npos );
    REQUIRE( edit.Stops().size() == 2 );
    const auto& stage = edit.Stops()[0].Stage;
    CHECK( stage.Flags.count( "light" ) == 1 );
    CHECK( stage.Flags.count( "door" ) == 0 );
    REQUIRE( stage.Moments.size() == 1 );
    CHECK( stage.Moments[0].Cue == "time:10.000000" );
    CHECK( edit.Stops()[1].Stage.Has( "ring" ) );
    CHECK_FALSE( edit.Stops()[1].Stage.Has( "door" ) );
    CHECK_FALSE( edit.Stops()[1].Stage.Has( "tv_off" ) );
    CHECK_FALSE( edit.Stops()[1].Stage.Has( "campaign_finale" ) );
}


TEST_CASE( "Campaign finale: the camera settles at song start even on a longer recording" )
{
    const Progression campaign( Bookings() );
    PlayerProfile profile( "" );
    CampaignFinale edit;
    std::string problem;
    auto data = CutList();
    data["LeadIn"] = 8.;
    REQUIRE( edit.Parse( data, 60., campaign, profile, problem ) );
    CHECK( edit.LeadInSeconds() == 8. );
    CHECK( edit.At( -10. ).Progress == 0.f );
    CHECK( edit.At( -8. ).Progress == 0.f );
    CHECK( edit.At( -1. ).Opacity == 0.f );
    CHECK( edit.At( 0. ).Progress == 1.f );
    CHECK( edit.At( 9.99 ).Progress == 1.f );
    CHECK( edit.At( 10. ).Progress == 0.f );
    CHECK( edit.At( 10. ).Picture->Tag == "story/door" );
    CHECK( edit.At( 15. ).Progress == doctest::Approx( 0.5 ) );
    CHECK( edit.At( -2. ).Progress == doctest::Approx( 0.75 ) );
}


TEST_CASE( "Campaign finale: broken edits fail before a room changes" )
{
    const Progression campaign( Bookings() );
    PlayerProfile profile( "" );
    CampaignFinale edit;
    std::string problem;
    auto data = CutList();
    REQUIRE( edit.Parse( data, 0., campaign, profile, problem ) );
    SUBCASE( "out of order" ) { data["Stops"][1]["Shots"][0]["At"] = 5; }
    SUBCASE( "negative lead-in" ) { data["LeadIn"] = -1; }
    SUBCASE( "focus without a camera" ) { data["Stops"][0]["Shots"][0]["Focus"] = 1.; }
    SUBCASE( "inside the lens" ) { data["Stops"][1]["Shots"][1].update( { { "Tag", "close" }, { "Focus", 0.1 } } ); }
    SUBCASE( "invalid lead-in" ) { data["LeadIn"] = "long"; }
    SUBCASE( "empty stop" ) { data["Stops"][0]["Shots"].clear(); }
    SUBCASE( "unknown credit" ) { data["Credits"].clear(); }
    SUBCASE( "invalid type" ) { data["Stops"][0]["Shots"][0]["At"] = "later"; }
    SUBCASE( "tape in another room" ) { data["Stops"][1]["Shots"][1] = { { "At", 15 }, { "Tag", "kit-and-pads" }, { "Tape", "stick-check" } }; }
    SUBCASE( "unknown booking" ) { data["Stops"][0]["Set"] = "gone"; }
    SUBCASE( "both booking and tier" ) { data["Stops"][0]["Hideout"] = "garage"; }
    SUBCASE( "unknown tier" )
    {
        data["Stops"][1].erase( "Set" );
        data["Stops"][1]["Hideout"] = "missing";
    }
    SUBCASE( "missing song" ) { data["Stops"][0]["Song"] = 2; }
    SUBCASE( "zero song" ) { data["Stops"][1]["Song"] = 0; }
    SUBCASE( "fractional song" ) { data["Stops"][1]["Song"] = 1.5; }
    CHECK_FALSE( edit.Parse( data, 30., campaign, profile, problem ) );
    CHECK_FALSE( problem.empty() );
    CHECK( edit.StopAt( 0. ) == -1 );
    CHECK( edit.At( 1. ).Picture == nullptr );
}


TEST_CASE( "Campaign finale: tapes keep the original mark and cannot carry a card" )
{
    auto bookings = Bookings();
    bookings["Sets"][1]["Id"] = "s09-drive-in";
    const Progression campaign( bookings );
    PlayerProfile profile( "" );
    CampaignFinale edit;
    std::string problem;
    auto data = CutList();
    data["Stops"][1]["Set"] = "s09-drive-in";
    auto& shot = data["Stops"][1]["Shots"][1];
    shot = { { "At", 15 }, { "Tag", "kit-and-pads" }, { "Tape", "stick-check" } };
    REQUIRE( edit.Parse( data, 60., campaign, profile, problem ) );
    CHECK( edit.At( 40. ).Picture->Tape == nullptr );
    const auto frame = edit.At( 35. );
    REQUIRE( frame.Picture->Tape );
    CHECK( frame.Picture->Tape->Bit == FinaleTape::Action::StickCheck );
    CHECK( frame.Picture->Tag == "kit-and-pads" );
    CHECK( frame.Progress == doctest::Approx( 0.5f ) );
    CHECK( frame.Opacity == 0.f );
    SUBCASE( "credit" ) { shot["Credit"] = "one"; }
    SUBCASE( "unrecognised action" ) { shot["Tape"] = "unknown"; }
    SUBCASE( "wrong fallback" ) { shot["Tag"] = "hill"; }
    CHECK_FALSE( edit.Parse( data, 60., campaign, profile, problem ) );
    CHECK( problem.find( "Tape" ) != std::string::npos );
}


TEST_CASE( "Campaign finale: a side gig supplies only its venue, even on an empty save" )
{
    auto bookings = Bookings();
    bookings["Gigs"] = json::parse( R"([{"Id":"backyard-party","Venue":"Yard"},{"Id":"no-room"}])" );
    const Progression campaign( bookings );
    PlayerProfile profile( "" );
    CampaignFinale edit;
    std::string problem;
    auto data = CutList();
    auto& stop = data["Stops"][1];
    stop = json::parse( R"({
        "Gig": "backyard-party", "Shots": [
            { "At": 10, "Tag": "pool-lip", "Tape": "pool-dare" },
            { "At": 15, "Tag": "drum-stool", "Tape": "crash-in" }
        ]
    })" );
    REQUIRE( edit.Parse( data, 60., campaign, profile, problem ) );
    const auto& yard = edit.Stops().back();
    CHECK( yard.Venue == "Yard" );
    CHECK( yard.Booking.empty() );
    CHECK( yard.Stage.Set == "Gig/backyard-party" );
    CHECK( yard.Stage.Flags.empty() );
    CHECK( yard.Stage.Moments.empty() );
    REQUIRE( edit.At( 30. ).Picture->Tape );
    CHECK( edit.At( 30. ).Picture->Tape->Bit == FinaleTape::Action::CrashIn );
    // Seek back into a singer's take without a singer. Keep its fallback angle.
    CHECK( edit.At( 20. ).Picture->Tape == nullptr );
    CHECK( edit.At( 20. ).Picture->Tag == "pool-lip" );
    SUBCASE( "missing gig" ) { stop["Gig"] = "gone"; }
    SUBCASE( "missing venue" ) { stop["Gig"] = "no-room"; }
    SUBCASE( "ambiguous room" ) { stop["Set"] = "b"; }
    SUBCASE( "song selection" ) { stop["Song"] = 1; }
    SUBCASE( "story flags" ) { stop["Flags"] = { "door" }; }
    SUBCASE( "story cue" ) { stop["Shots"][0] = { { "At", 10 }, { "Land", "door" } }; }
    CHECK_FALSE( edit.Parse( data, 60., campaign, profile, problem ) );
    CHECK_FALSE( problem.empty() );
}


TEST_CASE( "Campaign finale: the camera and singer's grip stay together through a seek" )
{
    for( const auto& cue : FinaleTape::Takes )
    {
        for( float t : { 0.f, 0.35f, 0.73f, 1.f, 0.13f } )
        {
            const auto view = FinaleTape::Sample( cue, t );
            CHECK( ( view.Target - view.Eye ).Length() > 0.3f );
            CHECK( std::abs( view.Roll ) < 12.f );
            CHECK( view.Fov >= 50.f );
            CHECK( view.Fov <= 80.f );
            if( cue.Bit != FinaleTape::Action::PileIn ) continue;
            Performer::Pose singer;
            singer.Seated = true;
            singer.SeatHeight = 0.505f;
            singer.Arms[0].Reach = true;
            FinaleTape::Pose( cue.Bit, VenueData::Vocals, t, singer );
            const auto grip = singer.Arms[0].Target;
            CHECK( grip.x == doctest::Approx( view.Eye.x ) );
            CHECK( grip.y < view.Eye.y );
            CHECK( grip.z == doctest::Approx( view.Eye.z ) );
            CHECK( singer.SeatHeight == 0.505f );
        }
    }
}


TEST_CASE( "Backyard party: the splash, toast and jump land on their camera cues even when scrubbed" )
{
    using namespace FinaleTape;
    const auto kick = PartyPose( Action::PoolDare, 0.46f );
    CHECK( kick.Seated );
    CHECK( kick.Legs[0].Target.y > kick.Legs[1].Target.y + 0.4f );
    CHECK( PartyPose( Action::PoolDare, 0.80f ).Mouth > kick.Mouth );
    const auto toast = PartyPose( Action::LastCup, 0.66f );
    CHECK( toast.Arms[1].Reach );
    CHECK( toast.Arms[1].Target.z > PartyPose( Action::LastCup, 0.10f ).Arms[1].Target.z + 0.4f );
    CHECK( PartyPose( Action::CrashIn, 0.72f ).Crouch > 0.3f );
    CHECK( PartyPose( Action::CrashIn, 0.44f ).Offset.y == doctest::Approx( 1.04f ) );
    CHECK( PartyPose( Action::CrashIn, 0.10f ).Offset.y == 0.f );
}


TEST_CASE( "Campaign finale: autograph order follows the photograph and the paw follows the costume" )
{
    std::vector<BandRoster::Member> band( 5 );
    CHECK( FinaleAlbum::Signatures( {} ).empty() );
    for( int i = 0; i < 5; ++i ) band[i].Name = std::to_string( i );
    band[4].Body = Fursuit::kBody;
    auto names = FinaleAlbum::Signatures( band );
    REQUIRE( names.size() == 5 );
    CHECK( names[0].Name == "2" );
    CHECK( names[1].Name == "1" );
    CHECK( names[2].Name == "0" );
    CHECK( names[3].Name == "4" );
    CHECK( names[4].Name == "3" );
    for( int i = 0; i < 5; ++i ) CHECK( names[i].Paw == ( i == 3 ) );
    band.resize( 4 );
    band[0].Body = Fursuit::kBody;
    names = FinaleAlbum::Signatures( band );
    REQUIRE( names.size() == 4 );
    CHECK( names[1].Name == "0" );
    CHECK( names[1].Paw );
    band.resize( 1 );
    CHECK( FinaleAlbum::Signatures( band ).front().Name == "0" );
}


TEST_CASE( "Campaign finale: each photograph has a distinct four by three render target" )
{
    if( !std::ifstream( "Mods/Campaign/Assets/Progression/StoryFinale.json" ) ) return;
    std::set<std::string> ids;
    int pixels = 0;
    for( int i = 0; i < FinaleAlbum::Count; ++i )
    {
        const auto path = FinaleAlbum::PrintPath( i );
        DOCTEST_INFO( path );
        std::ifstream file( path ), meta( path + ".meta" );
        REQUIRE( file.good() );
        REQUIRE( meta.good() );
        const auto texture = json::parse( file );
        const auto id = json::parse( meta ).at( "GUID" ).get<std::string>();
        CHECK_FALSE( id.empty() );
        CHECK( ids.insert( id ).second );
        const int width = texture.at( "Width" ), height = texture.at( "Height" );
        CHECK( width * 3 == height * 4 );
        CHECK( width >= ( i == FinaleAlbum::Count - 1 ? 960 : 512 ) );
        pixels += width * height;
    }
    CHECK( pixels < 2 * 1024 * 1024 );
}


TEST_CASE( "Campaign finale: every booked venue in order, saved cast and a quiet hall" )
{
    std::ifstream story( "Mods/Campaign/Assets/Progression/Story.json" );
    if( !story ) return;
    std::ifstream file( "Mods/Campaign/Assets/Progression/StoryFinale.json" );
    REQUIRE( file.good() );
    std::ifstream rooms( "Assets/Progression/Progression.json" );
    REQUIRE( rooms.good() );
    Progression campaign( json::parse( rooms ) );
    campaign.LoadStory( json::parse( story ) );
    PlayerProfile profile( "" );
    profile.BandMembers["bass"] = "jules";
    profile.MemberLooks["jules"].Name = "Mina";
    profile.BandMembers["keys"] = "dee";
    profile.BandMembers["vocals"] = "kit";
    profile.MemberLooks["kit"].Name = "Vera";
    CampaignFinale edit;
    std::string problem;
    REQUIRE( edit.Parse( json::parse( file ), 0., campaign, profile, problem ) );
    size_t i = 0;
    size_t tier = 0;
    for( const auto& booking : campaign.StorySets() )
    {
        std::string last;
        for( const auto& song : booking.Songs )
        {
            if( std::find( song.Flags.begin(), song.Flags.end(), "campaign_finale" ) != song.Flags.end() ) continue;
            const auto& venue = song.Venue.empty() ? booking.Venue : song.Venue;
            if( venue == last ) continue;
            REQUIRE( i < edit.Stops().size() );
            if( !edit.Stops()[i].HideoutScene.empty() )
            {
                REQUIRE( tier < campaign.Tiers().size() );
                CHECK( edit.Stops()[i].HideoutScene == campaign.Tiers()[tier].Scene );
                CHECK( edit.Stops()[i].Venue == "Hideout/" + campaign.Tiers()[tier].Id );
                CHECK( edit.StopAt( edit.Stops()[i].At() ) == static_cast<int>( i ) );
                ++tier;
                ++i;
                REQUIRE( i < edit.Stops().size() );
            }
            if( booking.Id == "s08-food-court" )
            {
                const auto& party = edit.Stops()[i];
                CHECK( party.Stage.Set == "Gig/backyard-party" );
                CHECK( party.Venue == "Backyard" );
                CHECK( edit.StopAt( party.At() ) == static_cast<int>( i ) );
                ++i;
                REQUIRE( i < edit.Stops().size() );
            }
            CHECK( edit.Stops()[i].Booking == booking.Id );
            CHECK( edit.Stops()[i].Venue == venue );
            CHECK( edit.StopAt( edit.Stops()[i].At() ) == static_cast<int>( i ) );
            last = venue;
            ++i;
        }
    }
    CHECK( i == edit.Stops().size() );
    CHECK( tier == campaign.Tiers().size() );
    const auto& road = edit.Stops()[edit.StopAt( 165. )];
    CHECK( road.Venue == "StoryHighway" );
    CHECK( road.Stage.Flags.count( "cop_radio" ) == 1 );
    CHECK( road.Stage.Flags.count( "pedal_jammed" ) == 1 );
    CHECK( edit.At( 160. ).Picture->Tag == "story/hood_surf" );
    CHECK( edit.At( 160. ).Picture->Name == "Vera" );
    CHECK( edit.At( 160. ).Picture->Member == VenueData::Vocals );
    CHECK_FALSE( road.Stage.Has( "wreck" ) );
    const auto& hell = edit.Stops()[edit.StopAt( 177. )];
    CHECK( hell.Venue == "StoryHell" );
    CHECK( hell.Stage.Has( "landed" ) );
    CHECK_FALSE( hell.Stage.Has( "wreck" ) );
    const auto& heaven = edit.Stops()[edit.StopAt( 183. )];
    CHECK( heaven.Venue == "StoryHeaven" );
    CHECK( heaven.Stage.Has( "choir" ) );
    CHECK_FALSE( heaven.Stage.Has( "fell" ) );
    const auto& basement = edit.Stops().front().Stage;
    CHECK_FALSE( basement.Has( "tv_off" ) );
    CHECK( edit.At( -2. ).Picture->Tag == "story/campaign_finale" );
    CHECK( edit.LeadInSeconds() == 8. );
    CHECK( edit.At( -8. ).Progress == 0.f );
    CHECK( edit.At( -4. ).Progress == doctest::Approx( 0.5 ) );
    CHECK( edit.At( 0. ).Progress == 1.f );
    CHECK( edit.At( 3.62 ).Picture->Tag == "finale/tally" );
    CHECK( edit.At( 3.62 ).Picture->Focus > 0.f );
    CHECK( edit.At( 6.06 ).Opacity == 1.f );
    REQUIRE( basement.Moments.size() >= 2 );
    CHECK( basement.Moments[0].Flags.count( "campaign_finale" ) == 1 );
    CHECK( basement.Moments[1].Flags.count( "tape_rolling" ) == 1 );
    CHECK( edit.At( 55. ).Picture->Name == "Mina" );
    CHECK( edit.At( 55. ).Picture->Member == VenueData::Bass );
    REQUIRE( edit.At( 60. ).Picture->Tape );
    CHECK( edit.At( 60. ).Picture->Tape->Lead == VenueData::Bass );
    REQUIRE( edit.At( 96. ).Picture->Tape );
    CHECK( edit.At( 96. ).Picture->Tape->Bit == FinaleTape::Action::PileIn );
    REQUIRE( edit.At( 98.64 ).Picture->Tape );
    CHECK( edit.At( 98.64 ).Picture->Tape->Bit == FinaleTape::Action::PoolDare );
    REQUIRE( edit.At( 101.54 ).Picture->Tape );
    CHECK( edit.At( 101.54 ).Picture->Tape->Bit == FinaleTape::Action::LastCup );
    REQUIRE( edit.At( 104.44 ).Picture->Tape );
    CHECK( edit.At( 104.44 ).Picture->Tape->Bit == FinaleTape::Action::CrashIn );
    CHECK( edit.At( 106.74 ).Picture->Tag == "food-court-wide" );
    // No guitarist in this save. The food court still gets its original shot.
    CHECK( edit.At( 116. ).Picture->Tape == nullptr );
    CHECK( edit.At( 116. ).Picture->Tag == "over-the-kit" );
    CHECK( edit.At( 139. ).Picture->Member == VenueData::Keys );
    CHECK_FALSE( edit.At( 139. ).Picture->Name.empty() );
    // The credits stay at full strength through the faster stadium cuts.
    for( double t : { 207., 209.27, 210.85, 210.86, 210.87, 212.47, 214.06, 214.9 } )
    {
        CHECK( edit.At( t ).Picture->Name == "Mitch Andrews" );
        CHECK( edit.At( t ).Opacity == 1.f );
    }
    for( double t : { 216.5, 217.27, 218.87, 220.43, 220.44, 220.45, 223.64, 224.5 } )
    {
        CHECK( edit.At( t ).Picture->Label == "SPECIAL THANKS" );
        CHECK( edit.At( t ).Picture->Role == "Ideas Guys" );
        CHECK( edit.At( t ).Picture->Name == "Scott Heron\nAllen Adams" );
        CHECK( edit.At( t ).Picture->Also == "Our first playtesters" );
        CHECK( edit.At( t ).Opacity == 1.f );
    }
    CHECK( edit.At( 253. ).Picture->Wide );
    CHECK( edit.At( 253. ).Picture->End );
    CHECK( edit.At( 253. ).Opacity == 1.f );
    CHECK( edit.At( 257.904 ).Picture->Name == "thanks for playing! <3" );
    CHECK( edit.At( 257.904 ).Opacity == 1.f );
    const auto& stage = edit.Stops().back().Stage;
    CHECK_FALSE( stage.Has( "tv_off" ) );
    CHECK_FALSE( stage.Has( "hud_decays" ) );
    CHECK_FALSE( stage.Has( "wormhole" ) );
    CHECK( stage.Has( "fifth_ring_armed" ) );
}
