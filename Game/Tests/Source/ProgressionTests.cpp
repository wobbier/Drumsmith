#include <doctest/doctest.h>
#include "Components/Hideout/HideoutMarkers.h"
#include "Config/PlayerProfile.h"
#include "CoreGame/AudioPack.h"
#include "CoreGame/BandRoster.h"
#include "CoreGame/CrowdMeter.h"
#include "CoreGame/GigSession.h"
#include "CoreGame/Practice.h"
#include "CoreGame/Progression.h"
#include "CoreGame/TrackList.h"
#include "Hideout/ZoneFraming.h"
#include "UI/FrontEndMenu.h"
#include "UI/TrackRadioUtils.h"
#include "Venue/VenueRegistry.h"
#include "Venue/VenueShow.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>

namespace
{
    // A small journey: two rooms, a gig between them, a two-step ladder, a milestone and a venue gate.
    json Journey()
    {
        return json::parse( R"({
            "Tiers": [
                { "Id": "basement", "Name": "the Basement", "Rewards": [ "radio" ] },
                { "Id": "garage", "Name": "the Garage", "Requires": { "Gigs": [ "backyard" ] }, "Rewards": [ "rug" ] }
            ],
            "Gigs": [
                { "Id": "backyard", "Name": "Backyard", "Venue": "Backyard", "Songs": 2, "MaxNotesPerSecond": 4, "Rewards": [ "flyer" ] },
                { "Id": "club", "Name": "Club Night", "Venue": "Club", "Requires": { "Tier": 1, "LessonSteps": [ "r1" ] } }
            ],
            "LessonSteps": [
                { "Id": "r1", "Name": "Rudiments I", "Lessons": [ "singles", "doubles" ], "Rewards": [ "pad" ] },
                { "Id": "g1", "Name": "Grooves I", "Lessons": [ "rock" ], "Requires": { "LessonSteps": [ "r1" ] } }
            ],
            "Milestones": [ { "Id": "fc", "Name": "First full combo", "Requires": { "FullCombos": 1 }, "Rewards": [ "plaque" ] } ],
            "Items": [ { "Id": "radio", "Name": "Radio" }, { "Id": "rug", "Name": "Rug" }, { "Id": "pad", "Name": "Practice pad" } ],
            "Venues": [ { "Id": "Club", "Name": "the Club", "Requires": { "Gigs": [ "club" ] } } ]
        })" );
    }


    PracticeLesson Lesson( const std::string& inId )
    {
        PracticeLesson lesson;
        lesson.Id = inId;
        lesson.Bpm = 60;
        return lesson;
    }


    bool Has( const std::vector<ProgressionUnlock>& inUnlocks, const std::string& inKind, const std::string& inId )
    {
        for( const ProgressionUnlock& unlock : inUnlocks )
        {
            if( unlock.Kind == inKind && unlock.Id == inId )
            {
                return true;
            }
        }
        return false;
    }


    TrackData Song( const std::string& inFolder, int inNotes, float inSeconds )
    {
        TrackData track;
        track.m_trackName = inFolder;
        track.m_trackSourcePath = "/songs/" + inFolder + "/song.ogg";
        track.m_noteCount = inNotes;
        track.m_duration = inSeconds;
        return track;
    }
}


// The shipped story is the campaign mod's (Docs/Hideout-and-Progression.md -> The campaign mod).
static const char* const kShippedStory = "Mods/Campaign/Assets/Progression/Story.json";


TEST_CASE( "Progression: the lesson ladder opens a step when the one before it has passed" )
{
    const Progression progression( Journey() );
    PlayerProfile profile( "" );
    CHECK( progression.LessonOpen( "singles", profile ) );
    CHECK_FALSE( progression.LessonOpen( "rock", profile ) );
    CHECK( progression.LessonOpen( "not-in-any-step", profile ) );

    // The first room's rewards come with the first look.
    std::vector<ProgressionUnlock> unlocks = progression.Evaluate( profile );
    CHECK( Has( unlocks, "item", "radio" ) );
    CHECK_FALSE( Has( unlocks, "step", "r1" ) );  // open from the start: nothing to announce

    profile.RecordLesson( Lesson( "singles" ), 60, 95.0 );
    CHECK( progression.Evaluate( profile ).empty() );
    profile.RecordLesson( Lesson( "doubles" ), 60, 95.0 );
    unlocks = progression.Evaluate( profile );
    CHECK( Has( unlocks, "lessons", "r1" ) );
    CHECK( Has( unlocks, "item", "pad" ) );
    CHECK( Has( unlocks, "step", "g1" ) );
    CHECK( progression.LessonOpen( "rock", profile ) );
    // Announced once.
    CHECK( progression.Evaluate( profile ).empty() );
    CHECK( profile.Notices.size() == unlocks.size() + 1 );
}


TEST_CASE( "Progression: a gig moves the hideout up, and that chains into the next gig and its venue" )
{
    const Progression progression( Journey() );
    PlayerProfile profile( "" );
    progression.Evaluate( profile );
    const ProgressionGig* club = progression.FindGig( "club" );
    REQUIRE( club );
    CHECK_FALSE( progression.GigOpen( *club, profile ) );
    CHECK_FALSE( progression.VenueOpen( "club", profile ) );
    CHECK( progression.VenueOpen( "Backyard", profile ) );  // no gate

    profile.RecordLesson( Lesson( "singles" ), 60, 95.0 );
    profile.RecordLesson( Lesson( "doubles" ), 60, 95.0 );
    profile.CompletedGigs.insert( "backyard" );
    std::vector<ProgressionUnlock> unlocks = progression.Evaluate( profile );
    CHECK( profile.HideoutTier == 1 );
    CHECK( Has( unlocks, "tier", "garage" ) );
    CHECK( Has( unlocks, "item", "rug" ) );
    CHECK( Has( unlocks, "item", "flyer" ) );
    CHECK( Has( unlocks, "gig", "club" ) );
    CHECK( progression.GigOpen( *club, profile ) );

    profile.CompletedGigs.insert( "club" );
    unlocks = progression.Evaluate( profile );
    CHECK( Has( unlocks, "venue", "Club" ) );
    CHECK( progression.VenueOpen( "CLUB", profile ) );

    // Never moves back down.
    profile.CompletedGigs.clear();
    progression.Evaluate( profile );
    CHECK( profile.HideoutTier == 1 );
}


TEST_CASE( "Progression: milestones read the songs, and --unlock-all opens everything" )
{
    Progression progression( Journey() );
    PlayerProfile profile( "" );
    PlayerProfile::SongResult result;
    result.Score = 100;
    result.Accuracy = 100.0;
    result.MaxCombo = 10;
    result.TotalNotes = 10;
    profile.RecordSong( "Song", result );
    CHECK( Has( progression.Evaluate( profile ), "item", "plaque" ) );

    PlayerProfile fresh( "" );
    progression.UnlockAll = true;
    CHECK( progression.LessonOpen( "rock", fresh ) );
    CHECK( progression.VenueOpen( "Club", fresh ) );
    CHECK( progression.GigOpen( *progression.FindGig( "club" ), fresh ) );
}


TEST_CASE( "Progression: an item says how it's got, with what's still missing" )
{
    Progression progression( Journey() );
    PlayerProfile profile( "" );
    CHECK( progression.HowToUnlock( "radio", profile ) == "Comes with the Basement" );
    CHECK( progression.HowToUnlock( "rug", profile ) == "Move into the Garage: play Backyard" );
    CHECK( progression.HowToUnlock( "pad", profile ) == "Pass Rudiments I on the practice pad (0 of 2 lessons)" );
    profile.SetLessonPassed( "singles", true );
    CHECK( progression.HowToUnlock( "pad", profile ) == "Pass Rudiments I on the practice pad (1 of 2 lessons)" );
    CHECK( progression.HowToUnlock( "flyer", profile ) == "Play Backyard (the gig board)" );
    CHECK( progression.HowToUnlock( "plaque", profile ) == "1 full combo (0 so far)" );
    CHECK( progression.HowToUnlock( "nothing", profile ).empty() );

    // A requirement in words: only what's still missing, joined up.
    ProgressionRequirement need;
    need.Tier = 1;
    need.Gigs = { "backyard" };
    need.LessonSteps = { "r1" };
    need.SongsPlayed = 3;
    CHECK( progression.Describe( need, profile ) == "move into the Garage, play Backyard, pass Rudiments I (1 of 2 lessons) and 3 songs played (0 so far)" );
    profile.HideoutTier = 1;
    profile.CompletedGigs.insert( "backyard" );
    profile.SetLessonPassed( "doubles", true );
    CHECK( progression.Describe( need, profile ) == "3 songs played (0 so far)" );
    need.SongsPlayed = 0;
    CHECK( progression.Describe( need, profile ).empty() );
}


TEST_CASE( "Progression: a setlist takes the named songs, then the range, the same every time" )
{
    const Progression progression( Journey() );
    std::vector<TrackData> tracks;
    tracks.push_back( Song( "Fast", 1000, 100.f ) );    // 10 nps
    tracks.push_back( Song( "Slow A", 200, 100.f ) );   // 2 nps
    tracks.push_back( Song( "Slow B", 300, 100.f ) );   // 3 nps
    tracks.push_back( Song( "Medium", 500, 100.f ) );   // 5 nps
    tracks.push_back( Song( "Empty", 0, 100.f ) );

    ProgressionGig gig = *progression.FindGig( "backyard" );
    std::vector<int> setlist = progression.Setlist( gig, tracks );
    REQUIRE( setlist.size() == 2 );
    CHECK( std::set<int>( setlist.begin(), setlist.end() ) == std::set<int>{ 1, 2 } );
    CHECK( progression.Setlist( gig, tracks ) == setlist );

    // Named songs first; the range widens to the nearest when it runs out.
    gig.SongKeys = { "Fast" };
    gig.Songs = 4;
    setlist = progression.Setlist( gig, tracks );
    REQUIRE( setlist.size() == 4 );
    CHECK( setlist[0] == 0 );
    CHECK( setlist[3] == 3 );  // Medium: 1 nps out of range, the last in
}


TEST_CASE( "Progression: the shipped journey names only lessons, items and gigs that exist" )
{
    // The tests run from the build's folder or the project's; look up from there for the game's Assets.
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / "Assets/Progression/Progression.json" ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream file( root / "Assets/Progression/Progression.json" );
    std::ifstream lessonsFile( root / "Assets/Practice/Lessons.json" );
    if( !file || !lessonsFile )
    {
        MESSAGE( "Progression.json or Lessons.json not reachable from the test's working folder; skipped" );
        return;
    }
    std::stringstream text;
    text << file.rdbuf();
    const Progression progression( json::parse( text.str() ) );
    std::stringstream lessonsText;
    lessonsText << lessonsFile.rdbuf();
    std::set<std::string> lessonIds;
    const json lessons = json::parse( lessonsText.str() );
    for( const json& lesson : lessons["Lessons"] )
    {
        lessonIds.insert( lesson["Id"].get<std::string>() );
    }

    CHECK( progression.Tiers().size() >= 2 );
    std::set<std::string> laddered;
    for( const ProgressionLessonStep& step : progression.LessonSteps() )
    {
        for( const std::string& lesson : step.Lessons )
        {
            CHECK_MESSAGE( lessonIds.count( lesson ) == 1, "step ", step.Id, " names an unknown lesson ", lesson );
            CHECK_MESSAGE( laddered.insert( lesson ).second, "lesson ", lesson, " is in two steps" );
        }
    }
    CHECK( laddered == lessonIds );
    const auto checkRewards = [&progression]( const std::vector<std::string>& inRewards ) {
        for( const std::string& id : inRewards )
        {
            CHECK_MESSAGE( progression.FindItem( id ), "unknown item ", id );
        }
    };
    for( const ProgressionTier& tier : progression.Tiers() )
    {
        checkRewards( tier.Rewards );
        for( const std::string& gig : tier.Requires.Gigs )
        {
            CHECK_MESSAGE( progression.FindGig( gig ), "unknown gig ", gig );
        }
    }
    for( const ProgressionGig& gig : progression.Gigs() )
    {
        checkRewards( gig.Rewards );
        CHECK( ( VenueStyleFromName( gig.Venue ) >= 0 || gig.Venue == "Backyard" ) );
    }
    for( const ProgressionLessonStep& step : progression.LessonSteps() )
    {
        checkRewards( step.Rewards );
    }
    for( const ProgressionMilestone& milestone : progression.Milestones() )
    {
        checkRewards( milestone.Rewards );
    }

    // Played straight through, every room, gig and step is reachable.
    PlayerProfile profile( "" );
    for( const std::string& lesson : lessonIds )
    {
        PracticeLesson passed;
        passed.Id = lesson;
        profile.RecordLesson( passed, 300, 100.0 );
    }
    for( const ProgressionGig& gig : progression.Gigs() )
    {
        progression.Evaluate( profile );
        CHECK_MESSAGE( progression.GigOpen( gig, profile ), "gig ", gig.Id, " never opens" );
        profile.CompletedGigs.insert( gig.Id );
    }
    progression.Evaluate( profile );
    CHECK( profile.HideoutTier == static_cast<int>( progression.Tiers().size() ) - 1 );
    for( const char* venue : { "Club", "Festival", "Arena", "Backyard" } )
    {
        CHECK( progression.VenueOpen( venue, profile ) );
    }
}


TEST_CASE( "Hideout: the radio sounds better in each room than in the one before" )
{
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / "Assets/Progression/Progression.json" ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream file( root / "Assets/Progression/Progression.json" );
    if( !file )
    {
        MESSAGE( "Progression.json not reachable from the test's working folder; skipped" );
        return;
    }
    std::stringstream text;
    text << file.rdbuf();
    const Progression progression( json::parse( text.str() ) );

    // Each room's HideoutSpeaker, in the order the player moves through them.
    std::vector<RoomSpeaker> speakers;
    for( const ProgressionTier& tier : progression.Tiers() )
    {
        CAPTURE( tier.Scene );
        std::ifstream scene( root / tier.Scene );
        REQUIRE( scene );
        std::stringstream sceneText;
        sceneText << scene.rdbuf();
        RoomSpeaker speaker;
        int found = 0;
        const std::function<void( const json& )> find = [&]( const json& inNode ) {
            if( inNode.is_object() )
            {
                if( inNode.contains( "Type" ) && inNode["Type"].is_string() && inNode["Type"].get<std::string>() == "HideoutSpeaker" )
                {
                    ++found;
                    speaker.LowCut = inNode.value( "LowCut", speaker.LowCut );
                    speaker.HighCut = inNode.value( "HighCut", speaker.HighCut );
                    speaker.Honk = inNode.value( "Honk", speaker.Honk );
                    speaker.HonkAt = inNode.value( "HonkAt", speaker.HonkAt );
                    speaker.Width = inNode.value( "Width", speaker.Width );
                    speaker.Drive = inNode.value( "Drive", speaker.Drive );
                }
                for( const auto& item : inNode.items() )
                {
                    find( item.value() );
                }
            }
            else if( inNode.is_array() )
            {
                for( const json& child : inNode )
                {
                    find( child );
                }
            }
        };
        find( json::parse( sceneText.str() ) );
        CHECK( found == 1 );
        speakers.push_back( speaker );
    }
    REQUIRE( speakers.size() >= 2 );
    for( size_t room = 1; room < speakers.size(); ++room )
    {
        CAPTURE( room );
        for( float open : { 0.f, 0.35f, 1.f } )
        {
            CAPTURE( open );
            const RoomSpeaker::Mix was = speakers[room - 1].Resolve( open, 0.f, 1.f );
            const RoomSpeaker::Mix now = speakers[room].Resolve( open, 0.f, 1.f );
            CHECK( now.HighPass <= was.HighPass );
            CHECK( now.LowPass >= was.LowPass );
            CHECK( std::abs( now.Honk ) <= std::abs( was.Honk ) );
            CHECK( now.Drive <= was.Drive );
            // Less of each side in the other: wider.
            CHECK( now.Matrix[1] <= was.Matrix[1] );
        }
        // And by more than nothing: more of the song at both ends, standing at it.
        const RoomSpeaker::Mix was = speakers[room - 1].Resolve( 1.f, 0.f, 1.f );
        const RoomSpeaker::Mix now = speakers[room].Resolve( 1.f, 0.f, 1.f );
        CHECK( now.HighPass < was.HighPass );
        CHECK( now.LowPass > was.LowPass );
    }
    // The last room's radio, up close, is the song as it is.
    CHECK( speakers.back().Resolve( 1.f, 0.f, 1.f ).Off );
}


TEST_CASE( "Hideout: every room has a shelf for the song library, with its items in or not" )
{
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / "Assets/Progression/Progression.json" ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream progressionFile( root / "Assets/Progression/Progression.json" );
    if( !progressionFile )
    {
        MESSAGE( "Progression.json not reachable from the test's working folder; skipped" );
        return;
    }
    std::stringstream progressionText;
    progressionText << progressionFile.rdbuf();
    const Progression progression( json::parse( progressionText.str() ) );
    REQUIRE( !progression.Tiers().empty() );
    for( const ProgressionTier& tier : progression.Tiers() )
    {
        CAPTURE( tier.Scene );
        std::ifstream scene( root / tier.Scene );
        REQUIRE( scene );
        std::stringstream sceneText;
        sceneText << scene.rdbuf();
        const json level = json::parse( sceneText.str() );
        REQUIRE( level.contains( "Entities" ) );
        // Each entity's parent, and the item slot on it (a stand-in: shown only while locked).
        std::map<std::string, std::string> parents;
        std::map<std::string, bool> slots;
        std::vector<std::string> shelves;
        for( const json& entity : level["Entities"] )
        {
            const std::string guid = entity.value( "GUID", std::string() );
            parents[guid] = entity.value( "Parent", std::string() );
            for( const json& component : entity.value( "Components", json::array() ) )
            {
                const std::string type = component.value( "Type", std::string() );
                if( type == "HideoutItemSlot" )
                {
                    slots[guid] = component.value( "WhenLocked", false );
                }
                if( type == "HideoutRecords" && component.value( "Library", true ) )
                {
                    const std::string mode = component.value( "Mode", std::string( "Shelf" ) );
                    CHECK( ( mode == "Shelf" || mode == "Crate" ) );
                    shelves.push_back( guid );
                }
            }
        }
        // With every item in, and with none: a library shelf is left either way.
        for( const bool itemsIn : { true, false } )
        {
            CAPTURE( itemsIn );
            int left = 0;
            for( const std::string& shelf : shelves )
            {
                bool kept = true;
                for( std::string up = shelf; !up.empty() && parents.count( up ); up = parents[up] )
                {
                    const auto slot = slots.find( up );
                    if( slot != slots.end() && slot->second == itemsIn )
                    {
                        kept = false;
                    }
                }
                left += kept ? 1 : 0;
            }
            CHECK( left >= 1 );
        }
    }
}


TEST_CASE( "Hideout: every room has a spot for each seat the story auditions" )
{
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / kShippedStory ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream progressionFile( root / "Assets/Progression/Progression.json" );
    std::ifstream storyFile( root / kShippedStory );
    if( !progressionFile || !storyFile )
    {
        MESSAGE( "Progression.json or Story.json not reachable from the test's working folder; skipped" );
        return;
    }
    std::stringstream progressionText;
    progressionText << progressionFile.rdbuf();
    std::stringstream storyText;
    storyText << storyFile.rdbuf();
    Progression progression( json::parse( progressionText.str() ) );
    progression.LoadStory( json::parse( storyText.str() ) );
    std::set<std::string> seats;
    for( const ProgressionAudition& audition : progression.Auditions() )
    {
        seats.insert( audition.Seat );
    }
    REQUIRE( !seats.empty() );

    for( const ProgressionTier& tier : progression.Tiers() )
    {
        CAPTURE( tier.Scene );
        std::ifstream scene( root / tier.Scene );
        REQUIRE( scene );
        std::stringstream sceneText;
        sceneText << scene.rdbuf();
        std::map<std::string, int> spots;
        const std::function<void( const json& )> find = [&]( const json& inNode ) {
            if( inNode.is_object() )
            {
                if( inNode.contains( "Type" ) && inNode["Type"].is_string() && inNode["Type"].get<std::string>() == "HideoutMember" )
                {
                    ++spots[inNode.value( "Seat", std::string() )];
                }
                for( const auto& item : inNode.items() )
                {
                    find( item.value() );
                }
            }
            else if( inNode.is_array() )
            {
                for( const json& child : inNode )
                {
                    find( child );
                }
            }
        };
        find( json::parse( sceneText.str() ) );
        for( const std::string& seat : seats )
        {
            CAPTURE( seat );
            CHECK( spots[seat] == 1 );
        }
        // Nothing for a seat nobody auditions for.
        CHECK( spots.size() == seats.size() );
    }
}


TEST_CASE( "Hideout: every item has a place in the room it comes in and every room after" )
{
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / kShippedStory ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream progressionFile( root / "Assets/Progression/Progression.json" );
    std::ifstream storyFile( root / kShippedStory );
    if( !progressionFile || !storyFile )
    {
        MESSAGE( "Progression.json or Story.json not reachable from the test's working folder; skipped" );
        return;
    }
    std::stringstream progressionText;
    progressionText << progressionFile.rdbuf();
    std::stringstream storyText;
    storyText << storyFile.rdbuf();
    Progression progression( json::parse( progressionText.str() ) );
    progression.LoadStory( json::parse( storyText.str() ) );
    const std::vector<ProgressionTier>& tiers = progression.Tiers();
    REQUIRE( !tiers.empty() );
    const auto tierOf = [&tiers]( const std::string& inId ) {
        const auto tier = std::find_if( tiers.begin(), tiers.end(), [&inId]( const ProgressionTier& inTier ) { return inTier.Id == inId; } );
        return tier == tiers.end() ? -1 : static_cast<int>( tier - tiers.begin() );
    };
    // The room each item is first earned in: a story set's keepsake in the room the band is in by
    // the end of that set (sets move the band on as they're played in order); everything else
    // (the rooms', gigs', lessons' and milestones' rewards) can come in any room, so in all of them.
    std::map<std::string, int> from;
    int current = 0;
    for( const ProgressionStorySet& set : progression.StorySets() )
    {
        current = std::max( current, tierOf( set.MovesInto ) );
        for( const std::string& reward : set.Rewards )
        {
            from.emplace( reward, current );
        }
    }

    for( size_t tier = 0; tier < tiers.size(); ++tier )
    {
        CAPTURE( tiers[tier].Scene );
        std::ifstream scene( root / tiers[tier].Scene );
        REQUIRE( scene );
        std::stringstream sceneText;
        sceneText << scene.rdbuf();
        const json level = json::parse( sceneText.str() );
        REQUIRE( level.contains( "Entities" ) );
        // Each slot that shows its item (not a stand-in), and how many entities stand under it.
        std::map<std::string, std::string> parents;
        std::map<std::string, std::string> slotOf;
        for( const json& entity : level["Entities"] )
        {
            const std::string guid = entity.value( "GUID", std::string() );
            parents[guid] = entity.value( "Parent", std::string() );
            for( const json& component : entity.value( "Components", json::array() ) )
            {
                if( component.value( "Type", std::string() ) == "HideoutItemSlot" && !component.value( "WhenLocked", false ) )
                {
                    slotOf[guid] = component.value( "Slot", std::string() );
                }
            }
        }
        std::map<std::string, int> pieces;
        for( const auto& [guid, slot] : slotOf )
        {
            pieces.emplace( slot, 0 );
        }
        for( const auto& [guid, parent] : parents )
        {
            for( std::string up = parent; !up.empty(); up = parents.count( up ) ? parents[up] : std::string() )
            {
                if( slotOf.count( up ) )
                {
                    ++pieces[slotOf[up]];
                    break;
                }
            }
        }
        for( const ProgressionItem& item : progression.Items() )
        {
            const auto earned = from.find( item.Id );
            if( earned != from.end() && static_cast<int>( tier ) < earned->second )
            {
                continue;
            }
            CAPTURE( item.Id );
            REQUIRE( pieces.count( item.Slot ) );
            // The kit's slot marks the drummer's kit, which the room builds as it loads.
            if( item.Slot != "Kit" )
            {
                CHECK( pieces[item.Slot] > 0 );
            }
        }
    }
}


TEST_CASE( "Hideout: every room shows the collection on a wall, in crates or shelves and in tapes, for every unit it has" )
{
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / "Assets/Progression/Progression.json" ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream progressionFile( root / "Assets/Progression/Progression.json" );
    if( !progressionFile )
    {
        MESSAGE( "Progression.json not reachable from the test's working folder; skipped" );
        return;
    }
    std::stringstream progressionText;
    progressionText << progressionFile.rdbuf();
    const Progression progression( json::parse( progressionText.str() ) );
    const RecordRules& rules = progression.CollectionRules();
    REQUIRE( !progression.Tiers().empty() );
    REQUIRE( !rules.Units.empty() );

    int previousWall = 0;
    for( size_t tier = 0; tier < progression.Tiers().size(); ++tier )
    {
        const std::string& path = progression.Tiers()[tier].Scene;
        CAPTURE( path );
        std::ifstream scene( root / path );
        REQUIRE( scene );
        std::stringstream sceneText;
        sceneText << scene.rdbuf();
        const json level = json::parse( sceneText.str() );
        REQUIRE( level.contains( "Entities" ) );
        // The room's own displays (not the library's shelf): their modes, units and wall places.
        bool wall = false, records = false, tapes = false;
        int wallCapacity = 0;
        std::set<std::string> units;
        for( const json& entity : level["Entities"] )
        {
            for( const json& component : entity.value( "Components", json::array() ) )
            {
                if( component.value( "Type", std::string() ) != "HideoutRecords" || component.value( "Library", true ) )
                {
                    continue;
                }
                const std::string mode = component.value( "Mode", std::string( "Shelf" ) );
                const std::string unit = component.value( "Unit", std::string() );
                CAPTURE( mode );
                CAPTURE( unit );
                if( mode == "Wall" )
                {
                    wall = true;
                    // A wall of "the rest" (0) would hide how many it shows.
                    CHECK( component.value( "Capacity", 0 ) > 0 );
                    wallCapacity += component.value( "Capacity", 0 );
                }
                records = records || mode == "Crate" || mode == "Shelf";
                tapes = tapes || mode == "Tapes";
                if( !unit.empty() )
                {
                    // No typo: every unit a display names is in the rules, and is in this room.
                    const RecordStorageUnit* known = rules.FindUnit( unit );
                    REQUIRE( known != nullptr );
                    CHECK( known->Tier <= static_cast<int>( tier ) );
                    units.insert( unit );
                }
            }
        }
        CHECK( wall );
        CHECK( records );
        CHECK( tapes );
        // Every unit the room has is on show somewhere in it, so no record goes missing on moving up.
        for( const RecordStorageUnit& unit : rules.Units )
        {
            if( unit.Tier <= static_cast<int>( tier ) )
            {
                CAPTURE( unit.Id );
                CHECK( units.count( unit.Id ) == 1 );
            }
        }
        // The most-played wall never gets smaller as the band moves up.
        CHECK( wallCapacity >= previousWall );
        previousWall = wallCapacity;
    }
}


TEST_CASE( "Hideout: every room has its five zone views and every menu entry's prop" )
{
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / "Assets/Progression/Progression.json" ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream progressionFile( root / "Assets/Progression/Progression.json" );
    std::ifstream menuFile( root / FrontEndMenu::kFile );
    if( !progressionFile || !menuFile )
    {
        MESSAGE( "Progression.json or FrontEnd.json not reachable from the test's working folder; skipped" );
        return;
    }
    std::stringstream progressionText;
    progressionText << progressionFile.rdbuf();
    const Progression progression( json::parse( progressionText.str() ) );
    REQUIRE( !progression.Tiers().empty() );
    std::stringstream menuText;
    menuText << menuFile.rdbuf();
    FrontEndMenu menu;
    REQUIRE( menu.Parse( json::parse( menuText.str() ) ) );

    // The rooms' authored views (HideoutZone markers). The menu is one flat list now and no
    // longer flies to them, but the markers stay in the level files: none may go missing unnoticed.
    const std::array<const char*, 5> kZones = { "play", "collection", "arcade", "band", "settings" };
    for( const ProgressionTier& tier : progression.Tiers() )
    {
        CAPTURE( tier.Scene );
        std::ifstream scene( root / tier.Scene );
        REQUIRE( scene );
        std::stringstream sceneText;
        sceneText << scene.rdbuf();
        const json level = json::parse( sceneText.str() );
        REQUIRE( level.contains( "Entities" ) );
        // How many stations of each kind and zones of each name the room has.
        std::map<int, int> stations;
        std::map<std::string, int> zones;
        for( const json& entity : level["Entities"] )
        {
            for( const json& component : entity.value( "Components", json::array() ) )
            {
                const std::string type = component.value( "Type", std::string() );
                if( type == "HideoutStation" )
                {
                    const std::string name = component.value( "Station", std::string() );
                    CAPTURE( name );
                    // A station the game knows, by its name.
                    const int kind = FrontEndMenu::StationKind( name );
                    CHECK( kind >= 0 );
                    ++stations[kind];
                }
                if( type == "HideoutZone" )
                {
                    ++zones[component.value( "Zone", std::string() )];
                    CHECK( component.value( "FieldOfView", 50.f ) > 0.f );
                }
            }
        }
        // Each of the five zones once, and no others.
        for( const char* zone : kZones )
        {
            CAPTURE( zone );
            CHECK( zones[zone] == 1 );
        }
        CHECK( zones.size() == kZones.size() );
        // Every entry's prop is in the room, so each has its tag and light.
        for( const FrontEndMenu::Entry& entry : menu.Entries() )
        {
            if( entry.Prop < 0 )
            {
                continue;
            }
            CAPTURE( entry.Id );
            CHECK( stations[entry.Prop] >= 1 );
        }
    }
}


TEST_CASE( "Venues: free play skips a locked pick for an open room, else the first open scene" )
{
    std::vector<VenueEntry> registry( 1 );
    registry[0].Id = "Backyard";
    registry[0].ScenePath = "Assets/Venues/Backyard/Backyard.lvl";
    VenueChoiceInputs inputs;
    inputs.Registry = &registry;
    inputs.VenueStyle = 0;  // the Arena
    std::set<std::string> open = { "backyard" };
    inputs.VenueOpen = [&open]( const std::string& inId ) {
        std::string lower = inId;
        for( char& c : lower )
        {
            c = static_cast<char>( std::tolower( static_cast<unsigned char>( c ) ) );
        }
        return open.count( lower ) > 0;
    };
    VenueChoice choice = ChooseVenue( inputs );
    CHECK( choice.IsScene );
    CHECK( choice.Id == "Backyard" );

    open.insert( "club" );
    choice = ChooseVenue( inputs );
    CHECK_FALSE( choice.IsScene );
    CHECK( choice.Style == 1 );

    // A gig's venue isn't gated.
    inputs.GigVenue = "Arena";
    choice = ChooseVenue( inputs );
    CHECK_FALSE( choice.IsScene );
    CHECK( choice.Style == 0 );
}


TEST_CASE( "Gigs: the set's average of each song's best decides it, and it forces its venue" )
{
    const Progression progression( Journey() );
    const ProgressionGig& gig = *progression.FindGig( "backyard" );
    GigSession session;
    REQUIRE( session.Begin( gig, { 4, 7 } ) );
    CHECK( VenueRegistry::GigVenue() == "Backyard" );
    CHECK( session.CurrentTrack() == 4 );
    CHECK_FALSE( session.RecordSong( 7, 99.0 ) );  // not the song being played
    CHECK_FALSE( session.RecordSong( 4, 40.0 ) );
    CHECK_FALSE( session.RecordSong( 4, 60.0 ) );  // a retry: the better one counts
    CHECK_FALSE( session.SetDone() );
    // Moving on without launching (no scene loads in a test).
    PlayerProfile profile( "" );
    session.End();
    CHECK( VenueRegistry::GigVenue().empty() );

    // One song, 70% needed (the default): 65 isn't enough, a retry at 75 is, and completes it once.
    REQUIRE( session.Begin( gig, { 4 } ) );
    CHECK( session.IsLastSong() );
    CHECK( session.RecordSong( 4, 65.0 ) );
    CHECK_FALSE( session.Passed() );
    CHECK_FALSE( session.Complete( profile ) );
    CHECK( session.RecordSong( 4, 75.0 ) );
    CHECK( session.Passed() );
    CHECK( session.Complete( profile ) );
    CHECK_FALSE( session.Complete( profile ) );
    CHECK( profile.CompletedGigs.count( "backyard" ) == 1 );
    session.End();
}


namespace
{
    // Story.json for Journey: two sets and a bonus, a band seat between them, and a room the first
    // one moves into.
    json Story()
    {
        json root = json::object();
        root["Sets"] = json::parse( R"([
            { "Id": "s1", "Name": "The Basement", "PassAccuracy": 60, "MovesInto": "garage", "Rewards": [ "crate" ], "Audition": "aud-bass",
              "Songs": [ { "Artist": "Lorde", "Title": "Royals", "Spotify": "https://open.spotify.com/track/AAA", "Flags": [ "tape" ] },
                         { "Artist": "Queen", "Title": "We Will Rock You - Remastered 2011", "Flags": [ "tape", "crate" ] } ] },
            { "Id": "s2", "Name": "The Dive Bar", "Credits": true, "Requires": { "StorySets": [ "s1" ], "Members": [ "bass" ] },
              "Songs": [ { "Artist": "Jet", "Title": "Are You Gonna Be My Girl" } ] },
            { "Id": "s3", "Name": "The Hall", "PostCredits": true, "OneSitting": true, "Requires": { "StorySets": [ "s2" ] },
              "Songs": [ { "Artist": "Jet", "Title": "Are You Gonna Be My Girl", "Flags": [ "ring" ] }, { "Artist": "Lorde", "Title": "Royals" } ] }
        ])" );
        root["Auditions"] = json::parse( R"([
            { "Id": "aud-bass", "Seat": "bass", "After": "s1", "Candidates": [ { "Id": "jules", "Name": "Jules Park" }, { "Id": "ness", "Name": "Ness Caron" } ] },
            { "Id": "aud-keys", "Seat": "keys", "After": "s2", "Optional": true, "Candidates": [ { "Id": "dee", "Name": "Dee Lau" } ] }
        ])" );
        root["Items"] = json::parse( R"([ { "Id": "crate", "Name": "Busking crate" }, { "Id": "rug", "Name": "Not this one" } ])" );
        return root;
    }


    TrackData Recording( const std::string& inArtist, const std::string& inTitle )
    {
        TrackData track = Song( inArtist + " - " + inTitle, 600, 200.f );
        track.m_artistName = inArtist;
        track.m_trackName = inTitle;
        return track;
    }
}


TEST_CASE( "Hideout: a room remembers beaten songs, completed gigs and who actually joined" )
{
    Progression progression( Journey() );
    PlayerProfile profile( "" );
    HideoutWhen prop;
    prop.Show = HideoutWhen::When::Story;
    prop.Id = "s1";
    prop.Songs = 1;
    profile.Story["s1"].Banked = { 99.0, 95.0 };
    profile.Story["s1"].Beaten = { true, false };
    CHECK_FALSE( prop.MatchesProgress( progression, profile ) ); // Campaign absent
    progression.LoadStory( Story() );
    progression.UnlockAll = true;
    CHECK( prop.MatchesProgress( progression, profile ) );
    prop.Songs = 2;
    CHECK_FALSE( prop.MatchesProgress( progression, profile ) ); // An open song or a score alone is insufficient.
    prop.Invert = true;
    CHECK( prop.MatchesProgress( progression, profile ) );
    prop.Invert = false;
    prop.Songs = 0;
    CHECK_FALSE( prop.MatchesProgress( progression, profile ) );
    profile.Story["s1"].Beaten = { true, true };
    CHECK( prop.MatchesProgress( progression, profile ) );
    profile.Story["s1"].Beaten.clear();
    profile.Story["s1"].Passed = true;
    prop.Songs = 2;
    CHECK( prop.MatchesProgress( progression, profile ) ); // Older save with a whole-set pass
    prop.Songs = 3;
    CHECK_FALSE( prop.MatchesProgress( progression, profile ) );

    prop.Show = HideoutWhen::When::Gig;
    prop.Id = "backyard";
    CHECK_FALSE( prop.MatchesProgress( progression, profile ) );
    profile.CompletedGigs.insert( "backyard" );
    CHECK( prop.MatchesProgress( progression, profile ) );

    prop.Show = HideoutWhen::When::Member;
    prop.Id = "bass";
    CHECK_FALSE( prop.MatchesProgress( progression, profile ) );
    profile.BandMembers["bass"] = "jules";
    CHECK( prop.MatchesProgress( progression, profile ) );
    prop.Candidate = "ness";
    CHECK_FALSE( prop.MatchesProgress( progression, profile ) );
    profile.BandMembers["bass"] = "ness";
    CHECK( prop.MatchesProgress( progression, profile ) );
    progression.LoadStory( json::object() );
    CHECK_FALSE( prop.MatchesProgress( progression, profile ) );
}


TEST_CASE( "Story: songs are found by their Spotify link, else by artist and title" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    const ProgressionStorySet& set = *progression.FindStorySet( "s1" );
    std::vector<TrackData> tracks = { Recording( "Lorde", "Royals" ), Recording( "Queen", "We Will Rock You" ), Recording( "Lorde", "Royals" ) };
    // The second Royals is the recording the set names; the first is only the same title.
    tracks[2].m_links["Spotify"] = "https://open.spotify.com/track/AAA?si=123";
    CHECK( progression.StorySetlist( set, tracks ) == std::vector<int>{ 2, 1 } );
    // A song the library hasn't got (no chart yet) is -1.
    tracks.pop_back();
    tracks.erase( tracks.begin() + 1 );
    CHECK( progression.StorySetlist( set, tracks ) == std::vector<int>{ 0, -1 } );
    // The story's items join the hideout's, without replacing one already there.
    REQUIRE( progression.FindItem( "crate" ) );
    CHECK( progression.FindItem( "rug" )->Name == "Rug" );
}


TEST_CASE( "Story: a set can pin which chart of a song it plays" )
{
    json story = Story();
    story["Sets"][0]["Songs"][1]["Version"] = "sheetmusic";
    Progression progression( Journey() );
    progression.LoadStory( story );
    const ProgressionStorySet& set = *progression.FindStorySet( "s1" );
    CHECK( set.Songs[0].Version.empty() );
    CHECK( set.Songs[1].Version == "sheetmusic" );

    // The session answers for the song it is on and the one a continuous show opens next.
    PlayerProfile profile( "" );
    GigSession session;
    CHECK( session.StoryVersion( 7 ).empty() );
    REQUIRE( session.BeginStory( set, { 4, 7 }, profile ) );
    CHECK( session.StoryVersion( 4 ).empty() );
    CHECK( session.StoryVersion( 7 ) == "sheetmusic" );
    CHECK( session.StoryVersion( 9 ).empty() );
    REQUIRE( session.JumpTo( 1, true ) );
    CHECK( session.StoryVersion( 7 ) == "sheetmusic" );
    session.End();
    CHECK( session.StoryVersion( 7 ).empty() );

    // The pin asks by kind; the song answers with the chart it has of it, or its usual one.
    TrackData song = Recording( "Queen", "We Will Rock You" );
    song.m_chartKind = "original";
    CHECK( TrackDatabase::EffectiveVersion( song, set.Songs[1].Version, "" ) == "root" );
    song.m_chartKind = "sheetmusic";
    CHECK( TrackDatabase::EffectiveVersion( song, set.Songs[1].Version, "chartgen" ) == "root" );
}


TEST_CASE( "Story: beating a song opens the next, the set resumes, and passing moves the band in" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    const ProgressionStorySet& set = *progression.FindStorySet( "s1" );
    PlayerProfile profile( "" );
    progression.Evaluate( profile );
    CHECK( progression.StoryOpen( set, profile ) );
    CHECK( progression.StoryNextSong( set, profile ) == 0 );
    // A new player: only the first song is open.
    CHECK( progression.StorySongOpen( set, 0, profile ) );
    CHECK_FALSE( progression.StorySongOpen( set, 1, profile ) );
    CHECK_FALSE( progression.StorySongBeaten( set, 0, profile ) );

    // A run under the set's mark (60): its accuracy is kept as the song's best, but the song
    // isn't beaten and the next one stays shut.
    GigSession session;
    REQUIRE( session.BeginStory( set, { 3, 5 }, profile ) );
    CHECK( session.IsStory() );
    CHECK( session.CurrentTrack() == 3 );
    CHECK_FALSE( session.CanGoOn() );
    CHECK_FALSE( session.RecordSong( 3, 50.0 ) );
    session.Bank( profile );
    CHECK_FALSE( session.RunBeaten() );
    CHECK_FALSE( session.CurrentBeaten() );
    CHECK_FALSE( session.CanGoOn() );
    CHECK_FALSE( session.LaunchNext() );    // NEXT SONG is refused: nothing loads, nothing moves
    CHECK( session.SongIndex() == 0 );
    CHECK_FALSE( session.JumpTo( 1 ) );
    session.End();
    CHECK( progression.StorySongBest( set, 0, profile ) == doctest::Approx( 50.0 ) );
    CHECK_FALSE( progression.StorySongBeaten( set, 0, profile ) );
    CHECK_FALSE( progression.StorySongOpen( set, 1, profile ) );
    CHECK( progression.StoryNextSong( set, profile ) == 0 );
    CHECK( progression.StoryFlags( set, 1, profile ).empty() );
    CHECK_FALSE( progression.StoryPassed( set, profile ) );

    // Beating it opens the second song. Then the player leaves: it stays beaten.
    REQUIRE( session.BeginStory( set, { 3, 5 }, profile ) );
    CHECK( session.SongIndex() == 0 );
    CHECK_FALSE( session.RecordSong( 3, 60.0 ) );  // the mark itself is enough
    session.Bank( profile );
    CHECK( session.RunBeaten() );
    CHECK( session.CanGoOn() );
    session.End();
    CHECK( progression.StorySongBeaten( set, 0, profile ) );
    CHECK( progression.StorySongOpen( set, 1, profile ) );
    CHECK( progression.StoryNextSong( set, profile ) == 1 );
    CHECK( progression.StoryFlags( set, 1, profile ) == std::vector<std::string>{ "tape" } );
    CHECK( profile.Story["s1"].Banked == std::vector<double>{ 60.0, -1.0 } );

    // Back the next day: it starts at song two. A run under the mark doesn't pass the set, though
    // every song has now been played and the two would have averaged 60.
    REQUIRE( session.BeginStory( set, { 3, 5 }, profile ) );
    CHECK( session.SongIndex() == 1 );
    CHECK( session.IsLastSong() );
    CHECK_FALSE( session.RecordSong( 5, 59.0 ) );
    session.Bank( profile );
    CHECK_FALSE( session.Passed() );
    CHECK_FALSE( session.Complete( profile ) );
    CHECK( progression.Evaluate( profile ).empty() );
    CHECK_FALSE( progression.StoryPassed( set, profile ) );
    // A retry that beats it finishes the set, once.
    CHECK( session.RecordSong( 5, 80.0 ) );
    session.Bank( profile );
    CHECK( session.Passed() );
    CHECK( session.Complete( profile ) );
    CHECK_FALSE( session.Complete( profile ) );
    // Playing it again is no second finish, and a worse run takes nothing back.
    CHECK_FALSE( session.RecordSong( 5, 20.0 ) );
    session.Bank( profile );
    CHECK( session.Passed() );
    session.End();
    CHECK( profile.Story["s1"].Banked == std::vector<double>{ 60.0, 80.0 } );
    CHECK( profile.Story["s1"].AllBeaten( 2 ) );
    CHECK( profile.Story["s1"].Passed );

    // Passing gives the reward and moves into the garage, past the gig the garage asks for.
    const std::vector<ProgressionUnlock> unlocks = progression.Evaluate( profile );
    CHECK( Has( unlocks, "story", "s1" ) );
    CHECK( Has( unlocks, "item", "crate" ) );
    CHECK( Has( unlocks, "tier", "garage" ) );
    CHECK( profile.HideoutTier == 1 );
    // The next booking waits for a bassist.
    CHECK( Has( unlocks, "audition", "aud-bass" ) );
    CHECK_FALSE( progression.StoryOpen( *progression.FindStorySet( "s2" ), profile ) );
    CHECK( progression.Describe( progression.FindStorySet( "s2" )->Requires, profile ) == "find a bassist" );
    CHECK( progression.HowToUnlock( "crate", profile ) == "Finish The Basement (story mode)" );
    // All of it once: nothing is new the second time round.
    CHECK( progression.Evaluate( profile ).empty() );
    // A song of a set that isn't booked is shut, the first too.
    CHECK_FALSE( progression.StorySongOpen( *progression.FindStorySet( "s2" ), 0, profile ) );

    // Every song is beaten, so the set replays from the top, and every song can be picked.
    CHECK( progression.StoryNextSong( set, profile ) == 0 );
    REQUIRE( session.BeginStory( set, { 3, 5 }, profile ) );
    CHECK( session.SongIndex() == 0 );
    CHECK( session.Passed() );
    CHECK( session.JumpTo( 1 ) );
    CHECK( session.CurrentTrack() == 5 );
    session.End();

    // A missing song keeps a set from starting.
    CHECK_FALSE( session.BeginStory( set, { 3, -1 }, profile ) );
}


TEST_CASE( "Story: a run beats its song at the set's mark, unless the crowd meter failed it" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    const ProgressionStorySet& set = *progression.FindStorySet( "s1" );
    GigSongRun run;
    run.Accuracy = 59.9;
    CHECK_FALSE( GigSession::SongBeaten( run, set ) );
    run.Accuracy = 60.0;
    CHECK( GigSession::SongBeaten( run, set ) );
    run.Accuracy = 100.0;
    run.MeterFailed = true;
    CHECK_FALSE( GigSession::SongBeaten( run, set ) );

    // In a session: a run the meter failed keeps its accuracy as the best, and beats nothing.
    PlayerProfile profile( "" );
    GigSession session;
    CHECK_FALSE( session.SongBeaten( GigSongRun{ 100.0, false } ) );  // no story set being played
    REQUIRE( session.BeginStory( set, { 3, 5 }, profile ) );
    REQUIRE( session.StorySet() );
    CHECK( session.StorySet()->Id == "s1" );
    CHECK( session.SongBeaten( GigSongRun{ 60.0, false } ) );
    CHECK_FALSE( session.RecordSong( 3, run ) );
    session.Bank( profile );
    CHECK_FALSE( session.RunBeaten() );
    CHECK_FALSE( session.CanGoOn() );
    CHECK( profile.Story["s1"].Banked == std::vector<double>{ 100.0, -1.0 } );
    CHECK_FALSE( profile.Story["s1"].IsBeaten( 0 ) );
    CHECK_FALSE( progression.StorySongOpen( set, 1, profile ) );
    session.End();
    // A gig's songs are never locked, and a side gig keeps its average.
    CHECK_FALSE( session.SongOpen( 0 ) );
    REQUIRE( session.Begin( *progression.FindGig( "backyard" ), { 4, 7 } ) );
    CHECK( session.StorySet() == nullptr );
    CHECK( session.SongOpen( 1 ) );
    CHECK( session.CanGoOn() );
    CHECK( session.JumpTo( 1 ) );
    CHECK_FALSE( session.CanGoOn() );
    session.End();
}


TEST_CASE( "Story: any open song can be picked, a beaten one replayed, and a worse run takes nothing back" )
{
    json root = json::object();
    root["Sets"] = json::parse( R"([
        { "Id": "five", "Name": "Five", "PassAccuracy": 70,
          "Songs": [ { "Artist": "A", "Title": "One" }, { "Artist": "B", "Title": "Two" }, { "Artist": "C", "Title": "Three" },
                     { "Artist": "D", "Title": "Four" }, { "Artist": "E", "Title": "Five" } ] }
    ])" );
    Progression progression( Journey() );
    progression.LoadStory( root );
    const ProgressionStorySet& set = *progression.FindStorySet( "five" );
    const std::vector<int> setlist = { 10, 11, 12, 13, 14 };
    PlayerProfile profile( "" );
    GigSession session;

    // Two songs beaten in one go, on to the third.
    REQUIRE( session.BeginStory( set, setlist, profile ) );
    CHECK_FALSE( session.RecordSong( 10, 90.0 ) );
    session.Bank( profile );
    REQUIRE( session.CanGoOn() );
    REQUIRE( session.JumpTo( 1 ) );  // LaunchNext without the scene load
    CHECK_FALSE( session.RecordSong( 11, 75.0 ) );
    session.Bank( profile );
    session.End();
    CHECK( progression.StoryNextSong( set, profile ) == 2 );
    for( int song = 0; song < 5; ++song )
    {
        CAPTURE( song );
        CHECK( progression.StorySongBeaten( set, song, profile ) == ( song < 2 ) );
        CHECK( progression.StorySongOpen( set, song, profile ) == ( song < 3 ) );
    }

    // The board: any open song, not only the next one. A locked one is refused.
    REQUIRE( session.BeginStory( set, setlist, profile ) );
    CHECK( session.SongIndex() == 2 );
    CHECK( session.SongOpen( 0 ) );
    CHECK( session.SongOpen( 2 ) );
    CHECK_FALSE( session.SongOpen( 3 ) );
    CHECK_FALSE( session.SongOpen( 5 ) );
    CHECK_FALSE( session.JumpTo( 3 ) );
    CHECK_FALSE( session.JumpTo( 4 ) );
    CHECK( session.SongIndex() == 2 );
    // The first song again, worse: it stays beaten, its best stays 90, and the next is its
    // neighbour (song two), which is open because this one is beaten.
    REQUIRE( session.JumpTo( 0 ) );
    CHECK( session.CurrentBeaten() );
    CHECK_FALSE( session.RecordSong( 10, 30.0 ) );
    session.Bank( profile );
    CHECK_FALSE( session.RunBeaten() );
    CHECK( session.CurrentBeaten() );
    CHECK( session.CanGoOn() );
    session.End();
    CHECK( profile.Story["five"].Banked[0] == doctest::Approx( 90.0 ) );
    CHECK( progression.StorySongBeaten( set, 0, profile ) );
    CHECK( progression.StoryNextSong( set, profile ) == 2 );

    // The debug route (the board's DEBUG buttons, --story-song) goes anywhere, and the session's
    // locks stay off; what it beats is still judged.
    REQUIRE( session.BeginStory( set, setlist, profile ) );
    CHECK( session.JumpTo( 4, true ) );
    CHECK( session.SongOpen( 3 ) );
    CHECK_FALSE( session.RecordSong( 14, 95.0 ) );
    session.Bank( profile );
    CHECK_FALSE( session.Passed() );
    session.End();
    // Song five is beaten out of turn: it can be replayed, song four is still locked behind
    // song three, and the next song is still the third.
    CHECK( progression.StorySongBeaten( set, 4, profile ) );
    CHECK( progression.StorySongOpen( set, 4, profile ) );
    CHECK_FALSE( progression.StorySongOpen( set, 3, profile ) );
    CHECK( progression.StoryNextSong( set, profile ) == 2 );
    CHECK_FALSE( progression.StoryPassed( set, profile ) );

    // --unlock-all opens every song and beats none.
    progression.UnlockAll = true;
    for( int song = 0; song < 5; ++song )
    {
        CAPTURE( song );
        CHECK( progression.StorySongOpen( set, song, profile ) );
    }
    CHECK_FALSE( progression.StorySongBeaten( set, 3, profile ) );
    CHECK_FALSE( progression.StorySongOpen( set, 5, profile ) );
    CHECK_FALSE( progression.StorySongOpen( set, -1, profile ) );
    REQUIRE( session.BeginStory( set, setlist, profile, progression.UnlockAll ) );
    CHECK( session.JumpTo( 3 ) );
    CHECK( session.CanGoOn() );  // though song four isn't beaten
    session.End();
    progression.UnlockAll = false;

    // The last two beaten: the set is finished by the run that beats the last one.
    REQUIRE( session.BeginStory( set, setlist, profile ) );
    CHECK( session.SongIndex() == 2 );
    CHECK_FALSE( session.RecordSong( 12, 70.0 ) );
    session.Bank( profile );
    REQUIRE( session.JumpTo( 3 ) );
    CHECK( session.RecordSong( 13, 71.0 ) );
    session.Bank( profile );
    CHECK( session.Complete( profile ) );
    session.End();
    CHECK( progression.StoryPassed( set, profile ) );
    CHECK( progression.StoryNextSong( set, profile ) == 0 );
}


TEST_CASE( "Story: a one-sitting set keeps nothing until every song is beaten in one run" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    const ProgressionStorySet& bonus = *progression.FindStorySet( "s3" );  // 70 to beat a song
    PlayerProfile profile( "" );
    profile.Story["s1"].Passed = true;
    profile.Story["s2"].Passed = true;
    // Only its first song is ever open: it is played from the top.
    CHECK( progression.StorySongOpen( bonus, 0, profile ) );
    CHECK_FALSE( progression.StorySongOpen( bonus, 1, profile ) );

    // The first song beaten, the second not: the sitting is over and nothing is kept.
    GigSession session;
    REQUIRE( session.BeginStory( bonus, { 1, 2 }, profile ) );
    CHECK_FALSE( session.SongOpen( 1 ) );
    CHECK_FALSE( session.RecordSong( 1, 95.0 ) );
    CHECK( session.CanGoOn() );
    CHECK_FALSE( session.SittingOver() );
    CHECK_FALSE( session.JumpTo( 1 ) );     // not by picking
    REQUIRE( session.JumpTo( 1, true ) );   // LaunchNext without the scene load
    CHECK_FALSE( session.RecordSong( 2, 69.0 ) );
    CHECK( session.SittingOver() );
    CHECK_FALSE( session.Passed() );
    // A retry can't rescue it: the run was already over.
    CHECK_FALSE( session.RecordSong( 2, 99.0 ) );
    CHECK_FALSE( session.Passed() );
    CHECK_FALSE( session.Complete( profile ) );
    session.Bank( profile );
    session.End();
    CHECK( profile.FindStory( "s3" ) == nullptr );
    CHECK_FALSE( progression.StoryPassed( bonus, profile ) );
    CHECK( progression.StoryNextSong( bonus, profile ) == 0 );

    // A failed first song ends it there: no going on.
    REQUIRE( session.BeginStory( bonus, { 1, 2 }, profile ) );
    CHECK_FALSE( session.RecordSong( 1, 10.0 ) );
    CHECK( session.SittingOver() );
    CHECK_FALSE( session.CanGoOn() );
    CHECK( session.NextTrack() == -1 );
    session.End();

    // Both beaten in one run: the set passes, and its songs go into the profile together.
    REQUIRE( session.BeginStory( bonus, { 1, 2 }, profile ) );
    CHECK( session.SongIndex() == 0 );
    CHECK_FALSE( session.RecordSong( 1, 88.0 ) );
    session.Bank( profile );
    CHECK( profile.FindStory( "s3" ) == nullptr );
    REQUIRE( session.CanGoOn() );
    REQUIRE( session.JumpTo( 1, true ) );
    CHECK( session.RecordSong( 2, 70.0 ) );
    CHECK( session.Passed() );
    CHECK( session.Complete( profile ) );
    session.End();
    REQUIRE( profile.FindStory( "s3" ) );
    CHECK( profile.FindStory( "s3" )->Passed );
    CHECK( profile.FindStory( "s3" )->AllBeaten( 2 ) );
    CHECK( profile.FindStory( "s3" )->Banked == std::vector<double>{ 88.0, 70.0 } );
    CHECK( progression.StoryPassed( bonus, profile ) );
    CHECK( progression.StorySongBeaten( bonus, 1, profile ) );

    // Played again, it is one sitting again: from the top, nothing counted from before.
    REQUIRE( session.BeginStory( bonus, { 1, 2 }, profile ) );
    CHECK( session.SongIndex() == 0 );
    CHECK_FALSE( session.CurrentBeaten() );
    CHECK_FALSE( session.Passed() );
    CHECK_FALSE( session.RecordSong( 1, 20.0 ) );
    CHECK( session.SittingOver() );
    session.End();
    // The pass, and the bests, are the player's to keep.
    CHECK( progression.StoryPassed( bonus, profile ) );
    CHECK( profile.FindStory( "s3" )->Banked == std::vector<double>{ 88.0, 70.0 } );
}


TEST_CASE( "Story: an older profile keeps what it had: banked songs are beaten, a passed set is all open" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    const ProgressionStorySet& first = *progression.FindStorySet( "s1" );
    const ProgressionStorySet& credits = *progression.FindStorySet( "s2" );
    const ProgressionStorySet& bonus = *progression.FindStorySet( "s3" );

    // Version 1 (no Version key): songs were banked at any accuracy, sets passed on their
    // average, and a one-sitting set kept no songs at all.
    PlayerProfile profile( "" );
    profile.FromJson( json::parse( R"({
        "BandMembers": { "bass": "ness" },
        "Story": {
            "s1": { "Banked": [ 20.0, 30.0 ], "Passed": false },
            "s2": { "Banked": [ -1.0 ], "Passed": false },
            "s3": { "Banked": [], "Passed": true }
        }
    })" ) );
    REQUIRE( profile.LoadedVersion() == 1 );

    // Every banked song is beaten, whatever it scored, so s1 has every song beaten though its
    // average (25) was far under its mark (60): it counts as passed at once...
    CHECK( progression.StorySongBeaten( first, 0, profile ) );
    CHECK( progression.StorySongBeaten( first, 1, profile ) );
    CHECK( progression.StoryPassed( first, profile ) );
    CHECK_FALSE( profile.FindStory( "s1" )->Passed );
    // ...and the rules write that down and give what passing gives, once, with no other play.
    const std::vector<ProgressionUnlock> unlocks = progression.Evaluate( profile );
    CHECK( profile.FindStory( "s1" )->Passed );
    CHECK( Has( unlocks, "story", "s1" ) );
    CHECK( Has( unlocks, "item", "crate" ) );
    CHECK( Has( unlocks, "tier", "garage" ) );
    CHECK( Has( unlocks, "booking", "s2" ) );
    CHECK( progression.Evaluate( profile ).empty() );

    // A set with nothing banked is where a new player's would be.
    CHECK( progression.StoryOpen( credits, profile ) );
    CHECK( progression.StorySongOpen( credits, 0, profile ) );
    CHECK_FALSE( progression.StorySongBeaten( credits, 0, profile ) );
    CHECK_FALSE( progression.StoryPassed( credits, profile ) );

    // The one-sitting set passed with no song kept: passed still, and every song counts as beaten.
    CHECK( profile.FindStory( "s3" )->BeatenCount() == 0 );
    CHECK( progression.StoryPassed( bonus, profile ) );
    CHECK( progression.StorySongBeaten( bonus, 0, profile ) );
    CHECK( progression.StorySongBeaten( bonus, 1, profile ) );
    CHECK_FALSE( progression.StorySongBeaten( bonus, 2, profile ) );  // no such song

    // A set passed on its average with a song never banked (a profile changed by hand, a set
    // that grew a song): passed is passed, and nobody is locked out of any of it.
    PlayerProfile hand( "" );
    hand.FromJson( json::parse( R"({ "Story": { "s1": { "Banked": [ 90.0 ], "Passed": true } } })" ) );
    CHECK( progression.StorySongBeaten( first, 1, hand ) );
    CHECK( progression.StorySongOpen( first, 1, hand ) );
    CHECK( progression.StoryNextSong( first, hand ) == 0 );
    GigSession session;
    REQUIRE( session.BeginStory( first, { 3, 5 }, hand ) );
    CHECK( session.Passed() );
    CHECK( session.JumpTo( 1 ) );
    session.End();

    // Half a set from version 1: the banked song is beaten and the next one is open.
    PlayerProfile half( "" );
    half.FromJson( json::parse( R"({ "Story": { "s1": { "Banked": [ 12.0, -1.0 ], "Passed": false } } })" ) );
    CHECK( progression.StorySongBeaten( first, 0, half ) );
    CHECK_FALSE( progression.StorySongBeaten( first, 1, half ) );
    CHECK( progression.StorySongOpen( first, 1, half ) );
    CHECK( progression.StoryNextSong( first, half ) == 1 );
    CHECK_FALSE( progression.StoryPassed( first, half ) );
    REQUIRE( session.BeginStory( first, { 3, 5 }, half ) );
    CHECK( session.SongIndex() == 1 );
    CHECK( session.AverageAccuracy() == doctest::Approx( 6.0 ) );
    session.End();

    // A profile of this version with a song banked and not beaten (a run under the mark) keeps
    // it that way through a save and a load.
    PlayerProfile now( "" );
    now.Story["s1"].Banked = { 40.0, -1.0 };
    PlayerProfile again( "" );
    again.FromJson( now.ToJson() );
    CHECK( progression.StorySongBest( first, 0, again ) == doctest::Approx( 40.0 ) );
    CHECK_FALSE( progression.StorySongBeaten( first, 0, again ) );
    CHECK_FALSE( progression.StorySongOpen( first, 1, again ) );
}


TEST_CASE( "Story: a library track knows its place in the campaign, and a proposed set isn't the campaign" )
{
    Progression progression( Journey() );
    json root = Story();
    root["ProposedSets"] = json::parse( R"([
        { "Id": "maybe", "Name": "Maybe", "Songs": [ { "Artist": "Muse", "Title": "Hysteria" } ] }
    ])" );
    progression.LoadStory( root );
    std::vector<TrackData> tracks = { Recording( "Lorde", "Royals" ), Recording( "Queen", "We Will Rock You" ), Recording( "Lorde", "Royals" ),
        Recording( "Muse", "Hysteria" ), Recording( "Toto", "Africa" ), Recording( "Jet", "Are You Gonna Be My Girl" ) };
    // The stand-in carries the link, the real chart only the names: they answer alike.
    tracks[0].m_dlcSource = "story-stub";
    tracks[0].m_links["Spotify"] = "https://open.spotify.com/track/AAA";
    PlayerProfile profile( "" );

    const ProgressionCampaignSong royals = progression.CampaignSong( tracks[2], profile );
    REQUIRE( royals.InCampaign() );
    CHECK( royals.Set->Id == "s1" );
    CHECK( royals.Song == 0 );
    CHECK( royals.Unbeaten() );
    CHECK( progression.CampaignSong( tracks[0], profile ).Unbeaten() );
    CHECK( progression.CampaignSong( tracks[1], profile ).Song == 1 );
    // Not in the campaign: a song of a proposed set, and a song of no set.
    CHECK_FALSE( progression.CampaignSong( tracks[3], profile ).InCampaign() );
    CHECK_FALSE( progression.CampaignSong( tracks[3], profile ).Unbeaten() );
    CHECK_FALSE( progression.CampaignSong( tracks[4], profile ).InCampaign() );
    // By song key, as the profile's records name songs.
    CHECK( progression.CampaignSong( TrackDatabase::FavoriteKey( tracks[1] ), tracks, profile ).Unbeaten() );
    CHECK_FALSE( progression.CampaignSong( std::string( "no such song" ), tracks, profile ).InCampaign() );

    // Beaten in the set: the real chart and the stand-in both say so.
    profile.Story["s1"].SetBeaten( 0 );
    CHECK( progression.CampaignSong( tracks[2], profile ).Beaten );
    CHECK( progression.CampaignSong( tracks[0], profile ).Beaten );
    CHECK( progression.CampaignSong( tracks[1], profile ).Unbeaten() );

    // A song two sets play (Jet: s2's only song, s3's first) is beaten once either has it, and
    // names the set where it is.
    const ProgressionCampaignSong jet = progression.CampaignSong( tracks[5], profile );
    CHECK( jet.Set->Id == "s2" );
    CHECK( jet.Unbeaten() );
    profile.Story["s3"].Passed = true;
    const ProgressionCampaignSong jetBeaten = progression.CampaignSong( tracks[5], profile );
    CHECK( jetBeaten.Beaten );
    CHECK( jetBeaten.Set->Id == "s3" );
    CHECK( jetBeaten.Song == 0 );

    // A proposed set is played and passed like any other, but nothing is announced or given.
    const ProgressionStorySet& maybe = *progression.FindStorySet( "maybe" );
    PlayerProfile fresh( "" );
    progression.Evaluate( fresh );
    CHECK( progression.StorySongOpen( maybe, 0, fresh ) );
    fresh.Story["maybe"].SetBeaten( 0 );
    CHECK( progression.StoryPassed( maybe, fresh ) );
    const std::vector<ProgressionUnlock> unlocks = progression.Evaluate( fresh );
    CHECK( unlocks.empty() );
    CHECK( fresh.FindStory( "maybe" )->Passed );
}


namespace
{
    // CampaignSongs answers for every track as CampaignSong does for each.
    void CheckLookupMatches( const Progression& inProgression, const std::vector<TrackData>& inTracks, const PlayerProfile& inProfile )
    {
        const std::vector<ProgressionCampaignSong> places = inProgression.CampaignSongs( inTracks, inProfile );
        REQUIRE( places.size() == inTracks.size() );
        for( size_t i = 0; i < inTracks.size(); ++i )
        {
            CAPTURE( i );
            const ProgressionCampaignSong one = inProgression.CampaignSong( inTracks[i], inProfile );
            CHECK( places[i].Set == one.Set );
            CHECK( places[i].Song == one.Song );
            CHECK( places[i].Beaten == one.Beaten );
        }
    }
}


TEST_CASE( "Library: a campaign song not beaten is radio only, its chart and its stand-in alike" )
{
    Progression progression( Journey() );
    json root = Story();
    root["ProposedSets"] = json::parse( R"([
        { "Id": "maybe", "Name": "Maybe", "Songs": [ { "Artist": "Muse", "Title": "Hysteria" } ] }
    ])" );
    progression.LoadStory( root );
    std::vector<TrackData> tracks = { Recording( "Lorde", "Royals" ), Recording( "Queen", "We Will Rock You" ), Recording( "Lorde", "Royals" ),
        Recording( "Muse", "Hysteria" ), Recording( "Toto", "Africa" ), Recording( "Jet", "Are You Gonna Be My Girl" ),
        Recording( "Queen", "We Will Rock You" ), Recording( "Lorde", "Royals" ) };
    // Royals: a stand-in found only by its link (retitled), a real chart found by its names. We
    // Will Rock You: a real chart and a stand-in, both by name. The last Royals is a practice chart.
    tracks[0].m_dlcSource = "story-stub";
    tracks[0].m_trackName = "Royals Stand-In";
    tracks[0].m_links["Spotify"] = "https://open.spotify.com/track/AAA";
    tracks[6].m_dlcSource = "story-stub";
    tracks[7].m_practice = true;
    PlayerProfile profile( "" );
    progression.Evaluate( profile );
    CheckLookupMatches( progression, tracks, profile );
    const std::vector<ProgressionCampaignSong> fresh = progression.CampaignSongs( tracks, profile );

    // A new player: every campaign song is radio only, and both charts of a song agree.
    CHECK_FALSE( progression.SongPlayable( tracks[0], profile ) );
    CHECK_FALSE( progression.SongPlayable( tracks[2], profile ) );
    CHECK_FALSE( progression.SongPlayable( tracks[1], profile ) );
    CHECK_FALSE( progression.SongPlayable( tracks[6], profile ) );
    CHECK_FALSE( progression.SongPlayable( tracks[5], profile ) );
    CHECK_FALSE( progression.SongPlayable( fresh[0] ) );
    REQUIRE( fresh[0].InCampaign() );
    CHECK( fresh[0].Set->Id == "s1" );
    CHECK( fresh[0].Song == 0 );
    // The line a locked song shows names its set and place; a song outside the campaign has none.
    CHECK( TrackRadioUtils::LockedLine( fresh[1] ) == "On the radio. Beat it in the campaign to play it: The Basement, song 2." );
    CHECK( TrackRadioUtils::LockedLine( fresh[4] ).empty() );
    // The rest of the library plays: no set's song, a proposed set's, a practice chart.
    CHECK( progression.SongPlayable( tracks[3], profile ) );
    CHECK( progression.SongPlayable( tracks[4], profile ) );
    CHECK( progression.SongPlayable( tracks[7], profile ) );
    CHECK( progression.SongPlayable( fresh[4] ) );
    // The next one to beat is the open set's first, under either chart; a later song and a song
    // of a set not booked yet are not.
    CHECK( progression.CampaignNextUp( fresh[0], profile ) );
    CHECK( progression.CampaignNextUp( fresh[2], profile ) );
    CHECK_FALSE( progression.CampaignNextUp( fresh[1], profile ) );
    CHECK_FALSE( progression.CampaignNextUp( fresh[5], profile ) );
    CHECK_FALSE( progression.CampaignNextUp( fresh[4], profile ) );

    // Beating Royals opens both its charts, and We Will Rock You is next up under both of its.
    profile.Story["s1"].SetBeaten( 0 );
    CheckLookupMatches( progression, tracks, profile );
    const std::vector<ProgressionCampaignSong> beaten = progression.CampaignSongs( tracks, profile );
    CHECK( progression.SongPlayable( tracks[0], profile ) );
    CHECK( progression.SongPlayable( tracks[2], profile ) );
    CHECK( progression.SongPlayable( beaten[0] ) );
    CHECK( progression.SongPlayable( beaten[2] ) );
    CHECK_FALSE( progression.CampaignNextUp( beaten[0], profile ) );
    CHECK_FALSE( progression.SongPlayable( beaten[1] ) );
    CHECK_FALSE( progression.SongPlayable( beaten[6] ) );
    CHECK( progression.CampaignNextUp( beaten[1], profile ) );
    CHECK( progression.CampaignNextUp( beaten[6], profile ) );

    // A song two sets play opens once either has it beaten.
    profile.Story["s3"].Passed = true;
    CheckLookupMatches( progression, tracks, profile );
    CHECK( progression.SongPlayable( tracks[5], profile ) );

    // --unlock-all opens every song.
    PlayerProfile other( "" );
    progression.UnlockAll = true;
    CHECK( progression.SongPlayable( tracks[1], other ) );
    CHECK( progression.SongPlayable( progression.CampaignSong( tracks[6], other ) ) );
    progression.UnlockAll = false;
    CHECK_FALSE( progression.SongPlayable( tracks[1], other ) );
}


TEST_CASE( "Story: auditions fill the seats, the credits roll, and the bonus counts one sitting" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    PlayerProfile profile( "" );
    profile.Story["s1"].Passed = true;
    REQUIRE( progression.PendingAudition( profile ) );
    CHECK( progression.PendingAudition( profile )->Id == "aud-bass" );
    CHECK_FALSE( progression.ChooseMember( "aud-bass", "nobody", profile ) );
    CHECK_FALSE( progression.DeclineAudition( "aud-bass", profile ) );  // not optional
    CHECK( progression.ChooseMember( "aud-bass", "ness", profile ) );
    CHECK( profile.BandMembers["bass"] == "ness" );
    CHECK( progression.PendingAudition( profile ) == nullptr );
    const std::vector<ProgressionUnlock> booked = progression.Evaluate( profile );
    CHECK( Has( booked, "booking", "s2" ) );
    CHECK_FALSE( progression.StoryFinished( profile ) );

    // The credits set: the story is told, and the optional keys audition can be passed on.
    profile.Story["s2"].Passed = true;
    CHECK( progression.StoryFinished( profile ) );
    CHECK( progression.PendingAudition( profile )->Id == "aud-keys" );
    CHECK( progression.DeclineAudition( "aud-keys", profile ) );
    CHECK( progression.PendingAudition( profile ) == nullptr );
    CHECK( profile.BandMembers.count( "keys" ) == 0 );

    // The bonus keeps nothing of a run that is left: it starts over from the first song.
    const ProgressionStorySet& bonus = *progression.FindStorySet( "s3" );
    GigSession session;
    REQUIRE( session.BeginStory( bonus, { 1, 2 }, profile ) );
    CHECK( session.IsOneSitting() );
    CHECK_FALSE( session.RecordSong( 1, 95.0 ) );
    session.Bank( profile );
    CHECK( profile.Story.count( "s3" ) == 0 );
    session.End();
    REQUIRE( session.BeginStory( bonus, { 1, 2 }, profile ) );
    CHECK( session.SongIndex() == 0 );
    CHECK( session.AverageAccuracy() == doctest::Approx( 0.0 ) );
    session.End();
    // Within a run, the venue has moved on with every song before this one.
    CHECK( progression.StoryFlags( bonus, 1, profile ) == std::vector<std::string>{ "ring" } );
}


TEST_CASE( "Story: the profile keeps banked songs and the band" )
{
    PlayerProfile profile( "" );
    profile.Story["s1"].Banked = { 80.0, -1.0 };
    profile.Story["s2"].Passed = true;
    profile.BandMembers["bass"] = "jules";
    PlayerProfile copy( "" );
    copy.FromJson( profile.ToJson() );
    CHECK( copy.Story["s1"].Banked == std::vector<double>{ 80.0, -1.0 } );
    CHECK_FALSE( copy.Story["s1"].Passed );
    CHECK( copy.Story["s2"].Passed );
    CHECK( copy.BandMembers["bass"] == "jules" );
}


TEST_CASE( "Story: the shipped story names only sets, rooms, auditions and items that exist" )
{
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / kShippedStory ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream file( root / "Assets/Progression/Progression.json" );
    std::ifstream storyFile( root / kShippedStory );
    if( !file || !storyFile )
    {
        MESSAGE( "Progression.json or Story.json not reachable from the test's working folder; skipped" );
        return;
    }
    std::stringstream text;
    text << file.rdbuf();
    std::stringstream storyText;
    storyText << storyFile.rdbuf();
    Progression progression( json::parse( text.str() ) );
    progression.LoadStory( json::parse( storyText.str() ) );

    REQUIRE( progression.StorySets().size() >= 12 );
    int credits = 0;
    for( const ProgressionStorySet& set : progression.StorySets() )
    {
        CAPTURE( set.Id );
        CHECK( set.Songs.size() == ( set.Id == "highway-afterlife" ? 4 : 5 ) );
        credits += set.Credits ? 1 : 0;
        for( const std::string& id : set.Requires.StorySets )
        {
            CHECK( progression.FindStorySet( id ) );
        }
        for( const std::string& id : set.Rewards )
        {
            CHECK( progression.FindItem( id ) );
        }
        if( !set.MovesInto.empty() )
        {
            CHECK( std::any_of( progression.Tiers().begin(), progression.Tiers().end(), [&set]( const ProgressionTier& inTier ) { return inTier.Id == set.MovesInto; } ) );
        }
        if( !set.Audition.empty() )
        {
            CHECK( progression.FindAudition( set.Audition ) );
        }
    }
    // One set rolls the credits.
    CHECK( credits == 1 );
    const auto* highway = progression.FindStorySet( "highway-afterlife" );
    const auto* gardens = progression.FindStorySet( "s11-gardens" );
    REQUIRE( highway );
    REQUIRE( gardens );
    REQUIRE( highway->Songs.size() == 4 );
    CHECK( highway->Act == 3 );
    CHECK( highway->OneSitting );
    CHECK( highway->Continuous );
    CHECK( highway->Songs[0].Venue == "StoryHighway" );
    CHECK( highway->Songs[1].Venue == "StoryHell" );
    CHECK( highway->Songs[2].Venue == "StoryHeaven" );
    CHECK( highway->Songs[3].Venue == "StoryHeaven" );
    PlayerProfile tour( "" );
    tour.BandMembers = { { "bass", "jules" }, { "guitar", "rory" }, { "vocals", "kit" } };
    CHECK_FALSE( progression.StoryOpen( *highway, tour ) );
    tour.Story["s10-steel-mill"].Passed = true;
    CHECK( progression.StoryOpen( *highway, tour ) );
    CHECK_FALSE( progression.StoryOpen( *gardens, tour ) );
    // An older tour that already banked a Gardens song can resume there.
    tour.Story[gardens->Id].SetBeaten( 0 );
    CHECK( progression.StorySongOpen( *gardens, 1, tour ) );
    tour.BandMembers.erase( "bass" );
    CHECK_FALSE( progression.StoryOpen( *gardens, tour ) );
    tour.BandMembers["bass"] = "jules";
    tour.Story.erase( gardens->Id );
    tour.Story["highway-afterlife"].Passed = true;
    CHECK( progression.StoryOpen( *gardens, tour ) );
    for( const ProgressionAudition& audition : progression.Auditions() )
    {
        CAPTURE( audition.Id );
        CHECK( progression.FindStorySet( audition.After ) );
        CHECK( audition.Candidates.size() >= 2 );
    }
    // The first booking is open to a new player, and of the whole campaign only its first song.
    PlayerProfile profile( "" );
    CHECK( progression.StoryOpen( progression.StorySets().front(), profile ) );
    for( const ProgressionStorySet& set : progression.StorySets() )
    {
        for( int song = 0; song < static_cast<int>( set.Songs.size() ); ++song )
        {
            CAPTURE( set.Id );
            CAPTURE( song );
            CHECK( progression.StorySongOpen( set, song, profile ) == ( &set == &progression.StorySets().front() && song == 0 ) );
            CHECK_FALSE( progression.StorySongBeaten( set, song, profile ) );
            // An invalid body or outfit drops the guest when the show is booked.
            CHECK( GigSession::MakeStage( set, song, &profile ).Guests.size() == set.Songs[song].GuestCast.size() );
        }
    }
}


TEST_CASE( "Story: Event Horizon hands Contact to the campaign credits with a clean stage" )
{
    std::filesystem::path root = std::filesystem::current_path();
    while( !std::filesystem::exists( root / kShippedStory ) && root.has_parent_path() && root != root.parent_path() )
    {
        root = root.parent_path();
    }
    std::ifstream file( root / kShippedStory );
    if( !file )
    {
        MESSAGE( "Story.json not reachable from the test's working folder; skipped" );
        return;
    }
    Progression progression( Journey() );
    progression.LoadStory( json::parse( file ) );
    const auto* hall = progression.FindStorySet( "s13-event-horizon" );
    REQUIRE( hall );
    REQUIRE( hall->Songs.size() == 5 );
    CHECK( hall->Credits );
    CHECK_FALSE( hall->PostCredits );
    CHECK( hall->Continuous );
    CHECK( hall->OneSitting );
    const std::vector<TrackData> tracks = { Recording( "Led Zeppelin", "Good Times Bad Times" ), Recording( "Muse", "Assassin" ),
        Recording( "TOOL", "Lateralus" ), Recording( "Snarky Puppy", "What About Me?" ), Recording( "Daft Punk", "Contact" ),
        Recording( "The Smashing Pumpkins", "Tonight, Tonight" ) };
    const auto setlist = progression.StorySetlist( *hall, tracks );
    REQUIRE( setlist == std::vector<int>{ 0, 1, 2, 4, 5 } );

    PlayerProfile profile( "" );
    profile.BandMembers = { { "guitar", "g" }, { "bass", "b" }, { "vocals", "v" } };
    CHECK_FALSE( progression.StoryOpen( *hall, profile ) );
    profile.Story["s12-stadium"].Passed = true;
    CHECK( progression.StoryOpen( *hall, profile ) );
    CHECK_FALSE( progression.StoryFinished( profile ) );
    GigSession session;
    REQUIRE( session.BeginStory( *hall, setlist, profile ) );
    for( int song = 0; song < 3; ++song )
    {
        CHECK_FALSE( session.RecordSong( setlist[song], 95.0 ) );
        REQUIRE( session.Advance() == setlist[song + 1] );
    }
    const auto contact = VenueRegistry::Story();
    CHECK( contact.Flags.count( "fourth_ring_charged" ) == 1 );
    CHECK( contact.AtCue == std::set<std::string>{ "fifth_ring_armed" } );
    CHECK( contact.Has( "tv_off" ) );
    CHECK_FALSE( contact.NotesUntil.empty() );
    CHECK_FALSE( session.IsCreditsSong() );
    CHECK_FALSE( session.FinishCredits( profile ) );
    CHECK_FALSE( session.RecordSong( setlist[3], 95.0 ) );
    REQUIRE( session.Advance() == setlist[4] );
    REQUIRE( session.IsCreditsSong() );
    CHECK( VenueRegistry::GigVenue() == "StoryBasement" );
    const auto& finale = VenueRegistry::Story();
    CHECK( finale.Flags.empty() );
    CHECK( finale.AtCue == std::set<std::string>{ "campaign_finale" } );
    CHECK( finale.Cue == "start" );
    CHECK( finale.Moments.empty() );
    CHECK( finale.NotesUntil.empty() );
    CHECK( progression.StoryFlags( *hall, 4, profile ).empty() );
    // Arriving at the credits, even with a perfect stray score, must not release the song.
    CHECK_FALSE( session.RecordSong( setlist[4], 100.0 ) );
    CHECK_FALSE( session.RunBeaten() );
    CHECK_FALSE( session.Complete( profile ) );
    CHECK_FALSE( progression.SongPlayable( tracks.back(), profile ) );
    CHECK( TrackRadioUtils::LockedLine( progression.CampaignSong( tracks.back(), profile ) ).find( "credits" ) != std::string::npos );
    CHECK_FALSE( progression.StoryFinished( profile ) );
    CHECK( profile.FindStory( hall->Id ) == nullptr );
    // The playback clock reached the end. Only the four playable slots have scores.
    CHECK( session.FinishCredits( profile ) );
    CHECK( session.Passed() );
    CHECK( session.AverageAccuracy() == doctest::Approx( 95.0 ) );
    CHECK_FALSE( session.FinishCredits( profile ) );
    CHECK( profile.Songs().empty() );
    CHECK( Has( progression.Evaluate( profile ), "story", hall->Id ) );
    CHECK( progression.StoryFinished( profile ) );
    session.End();
    CHECK_FALSE( session.IsCreditsSong() );
    CHECK_FALSE( session.FinishCredits( profile ) );

    PlayerProfile saved( "" );
    saved.FromJson( profile.ToJson() );
    CHECK( progression.SongPlayable( tracks.back(), saved ) );
    REQUIRE( saved.FindStory( hall->Id ) );
    CHECK( saved.FindStory( hall->Id )->AllBeaten( 5 ) );
    CHECK( saved.FindStory( hall->Id )->Banked == std::vector<double>{ 95., 95., 95., 95., -1. } );
    // A subsequent full sitting can improve scores but cannot pay the pass bonus again.
    REQUIRE( session.BeginStory( *hall, setlist, saved ) );
    for( int song = 0; song < 4; ++song )
    {
        CHECK_FALSE( session.RecordSong( setlist[song], 97.0 ) );
        REQUIRE( session.Advance() == setlist[song + 1] );
    }
    CHECK_FALSE( session.FinishCredits( saved ) );
    CHECK( session.Passed() );
    CHECK_FALSE( Has( progression.Evaluate( saved ), "story", hall->Id ) );
    CHECK( saved.FindStory( hall->Id )->Banked == std::vector<double>{ 97., 97., 97., 97., -1. } );
    session.End();
}


TEST_CASE( "Story: a credits preview cannot rescue a skipped or failed sitting" )
{
    ProgressionStorySet set;
    set.Id = "show";
    set.OneSitting = set.Continuous = set.Credits = true;
    set.Songs.resize( 2 );
    set.Songs.back().Flags = { "campaign_finale" };
    PlayerProfile profile( "" );
    GigSession session;
    REQUIRE( session.BeginStory( set, { 7, 9 }, profile ) );
    SUBCASE( "debug jump" ) { REQUIRE( session.JumpTo( 1, true ) ); }
    SUBCASE( "unrecorded run" ) { REQUIRE( session.Advance() == 9 ); }
    SUBCASE( "failed, then forced ahead after a retry" )
    {
        CHECK_FALSE( session.RecordSong( 7, 25.0 ) );
        CHECK_FALSE( session.RecordSong( 7, 100.0 ) );
        CHECK( session.SittingOver() );
        REQUIRE( session.JumpTo( 1, true ) );
    }
    CHECK( session.IsCreditsSong() );
    CHECK_FALSE( session.FinishCredits( profile ) );
    CHECK_FALSE( session.CurrentBeaten() );
    CHECK_FALSE( session.Passed() );
    CHECK( profile.FindStory( set.Id ) == nullptr );
    session.End();
}


TEST_CASE( "Story: rewatching keeps an older scored finale and its pass" )
{
    ProgressionStorySet set;
    set.Id = "show";
    set.OneSitting = set.Continuous = set.Credits = true;
    set.Songs.resize( 2 );
    CHECK_FALSE( GigSession::IsCreditsSong( set, 1 ) );
    set.Songs.back().Flags = { "campaign_finale" };
    PlayerProfile profile( "" );
    auto& old = profile.Story[set.Id];
    old.Passed = true;
    old.Banked = { 83., 91. };
    CHECK( Progression::StorySongBeaten( set, 1, profile ) );
    GigSession session;
    REQUIRE( session.BeginStory( set, { 7, 9 }, profile ) );
    CHECK_FALSE( session.RecordSong( 7, 85.0 ) );
    REQUIRE( session.Advance() == 9 );
    CHECK_FALSE( session.FinishCredits( profile ) );
    CHECK( session.Passed() );
    CHECK( old.Banked == std::vector<double>{ 85., 91. } );
    session.End();
}


TEST_CASE( "Story: Steel Mill trios fill open seats, keep the saved lineup and bring the visiting bassist for one song" )
{
    std::filesystem::path root = std::filesystem::current_path();
    while( !std::filesystem::exists( root / kShippedStory ) && root.has_parent_path() && root != root.parent_path() )
    {
        root = root.parent_path();
    }
    std::ifstream file( root / kShippedStory );
    if( !file )
    {
        MESSAGE( "Story.json not reachable from the test's working folder; skipped" );
        return;
    }
    Progression progression( Journey() );
    progression.LoadStory( json::parse( file ) );
    const auto* mill = progression.FindStorySet( "s10-steel-mill" );
    REQUIRE( mill );
    REQUIRE( mill->Songs.size() == 5 );
    PlayerProfile profile( "" );
    const std::set<int> seats = { BandRoster::StageMember( "guitar" ), BandRoster::StageMember( "bass" ), BandRoster::StageMember( "vocals" ) };
    std::set<std::pair<int, int>> looks;
    for( int song = 0; song < 5; ++song )
    {
        CAPTURE( song );
        const auto stage = GigSession::MakeStage( *mill, song, &profile );
        REQUIRE( stage.Guests.size() == 3 );
        std::set<int> playing;
        for( const auto& guest : stage.Guests )
        {
            playing.insert( guest.Member );
            looks.emplace( guest.Body, guest.Skin );
        }
        CHECK( playing == seats );
        CHECK_FALSE( stage.Has( "cameo_jules" ) );
        CHECK_FALSE( stage.Has( "cameo_ness" ) );
    }
    CHECK( looks.size() == 15 );
    // A booked show has all three hires. Use the same body with different skins
    // and accessories so that a guest or a swap of two roles is visible.
    PlayerProfile booked( "" );
    booked.BandMembers = { { "bass", "jules" }, { "guitar", "rory" }, { "vocals", "kit" } };
    for( auto member : BandRoster::Members( progression, booked ) )
    {
        const int index = BandRoster::StageMember( member.Seat );
        member.Body = BandRoster::BodyIndex( "BodyType1_Fursuit_01" );
        member.Skin = BandRoster::SkinsFor( member.Body ).First + index;
        member.Colors.Eyes = "Amber";
        member.Attachments = { "fox-cuffs-gold" };
        REQUIRE( BandRoster::Keep( member, booked ) );
    }
    const auto roster = BandRoster::Members( progression, booked );
    REQUIRE( roster.size() == 4 );
    Band band;
    for( int song = 0; song < 5; ++song )
    {
        CAPTURE( song );
        const auto stage = GigSession::MakeStage( *mill, song, &booked );
        VenuePlan plan;
        plan.Members[VenueData::Keys].Present = false;
        VenueShow::CastBand( band, plan, {}, stage, roster );
        for( const auto& member : roster )
        {
            const auto& pick = band.Picks[BandRoster::StageMember( member.Seat )];
            CHECK( pick.Model == member.Body );
            CHECK( pick.Skin == member.Skin );
            CHECK( pick.Colors == member.Colors );
            CHECK( pick.Attachments == member.Attachments );
        }
        VenueShow::CastBand( band, plan, {}, stage, BandRoster::Members( progression, profile ) );
        for( const auto& guest : stage.Guests )
        {
            const auto& pick = band.Picks[guest.Member];
            CHECK( pick.Model == guest.Body );
            CHECK( pick.Skin == guest.Skin );
            CHECK( pick.Colors.Empty() );
            CHECK( pick.Attachments.empty() );
        }
    }
    profile.BandMembers["bass"] = "ness";
    const auto withJules = GigSession::MakeStage( *mill, 1, &profile );
    CHECK( withJules.AtCue.count( "cameo_jules" ) == 1 );
    CHECK_FALSE( withJules.Has( "cameo_ness" ) );
    VenuePlan plan;
    const auto partial = BandRoster::Members( progression, profile );
    VenueShow::CastBand( band, plan, {}, withJules, partial );
    REQUIRE( partial.size() == 2 );
    for( const auto& member : partial )
    {
        CHECK( band.Picks[BandRoster::StageMember( member.Seat )].Model == member.Body );
    }
    for( const auto& guest : withJules.Guests )
    {
        if( guest.Member != VenueData::Bass ) CHECK( band.Picks[guest.Member].Model == guest.Body );
    }
    profile.BandMembers["bass"] = "jules";
    const auto withNess = GigSession::MakeStage( *mill, 1, &profile );
    CHECK( withNess.AtCue.count( "cameo_ness" ) == 1 );
    CHECK_FALSE( withNess.Has( "cameo_jules" ) );
    const auto next = GigSession::MakeStage( *mill, 2, &profile );
    CHECK( next.Flags.count( "sheet_two" ) == 1 );
    CHECK_FALSE( next.Has( "cameo_ness" ) );
    auto broken = *mill;
    auto& cast = broken.Songs.front().GuestCast;
    cast[0].Seat = BandRoster::kPlayerSeat;
    cast[1].Body = "missing";
    cast[2].Clothes = "missing";
    CHECK( GigSession::MakeStage( broken, 0, &profile ).Guests.empty() );
}


TEST_CASE( "Story: keys follow the booking and the available spot, free play follows the chart" )
{
    Band band;
    VenueRegistry::StoryStage story;
    story.Set = "test";
    VenueData chart;
    const auto plays = [&]( VenuePlan plan, const std::vector<BandRoster::Member>& roster ) {
        VenueShow::CastBand( band, plan, chart, story, roster );
        return plan.HasMember( VenueData::Keys );
    };
    BandRoster::Member hire;
    hire.Seat = "keys";
    CHECK( plays( VenuePlan(), { hire } ) );
    CHECK_FALSE( plays( VenuePlan::Empty(), { hire } ) );
    story.Guests.push_back( { VenueData::Keys, 1, 2 } );
    CHECK( plays( VenuePlan(), {} ) );
    CHECK( band.Picks[VenueData::Keys].Model == 1 );
    story.Guests.clear();
    chart.m_keysStrums.push_back( 1.f );
    CHECK_FALSE( plays( VenuePlan(), {} ) );
    story = {};
    CHECK( plays( VenuePlan(), {} ) );
    chart.m_keysStrums.clear();
    CHECK_FALSE( plays( VenuePlan(), { hire } ) );
    chart.m_bandStates[VenueData::Keys].push_back( { 0.f, "play" } );
    CHECK( plays( VenuePlan(), {} ) );
}


TEST_CASE( "Story: a song's venue state is the songs before it, and its own flags at its cue" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    const ProgressionStorySet& set = *progression.FindStorySet( "s1" );
    GigSession::StageStory( set, 1 );
    const VenueRegistry::StoryStage& stage = VenueRegistry::Story();
    CHECK( stage.Active() );
    CHECK( stage.Set == "s1" );
    CHECK( stage.Flags == std::set<std::string>{ "tape" } );
    // The song's flags already set before it don't wait for its cue.
    CHECK( stage.AtCue == std::set<std::string>{ "crate" } );
    GigSession::StageStory( set, 5 );
    CHECK_FALSE( VenueRegistry::Story().Active() );
    GigSession session;
    session.End();
    CHECK_FALSE( VenueRegistry::Story().Active() );
}


namespace
{
    json Show()
    {
        json root = json::object();
        root["Sets"] = json::array();
        root["ProposedSets"] = json::parse( R"([
            { "Id": "show", "Name": "The Show", "Venue": "Road", "Continuous": true, "OneSitting": true,
              "Songs": [ { "Artist": "Lorde", "Title": "Royals", "Flags": [ "crash" ], "Cue": "last_note",
                           "Moments": [ { "Cue": "start", "Flags": [ "open" ] }, { "Cue": "section:verse", "Flags": [ "cop" ] }, { "Cue": "at:0.5" } ] },
                         { "Artist": "Jet", "Title": "Are You Gonna Be My Girl", "Venue": "Hell",
                           "Moments": [ { "Cue": "at:0.4", "Flags": [ "fell", "open" ] } ] },
                         { "Artist": "Queen", "Title": "We Will Rock You" } ] }
        ])" );
        return root;
    }
}


TEST_CASE( "Story: a proposed set loads apart from the campaign, with its show's cues and venues" )
{
    Progression progression( Journey() );
    progression.LoadStory( Show() );
    // Nothing books, lists or unlocks it; --gig finds it.
    CHECK( progression.StorySets().empty() );
    REQUIRE( progression.ProposedStorySets().size() == 1 );
    const ProgressionStorySet* set = progression.FindStorySet( "show" );
    REQUIRE( set );
    CHECK( set->Continuous );
    CHECK( set->OneSitting );
    REQUIRE( set->Songs.size() == 3 );
    // A moment with no flags is dropped.
    REQUIRE( set->Songs[0].Moments.size() == 2 );
    CHECK( set->Songs[0].Moments[1].Cue == "section:verse" );
    CHECK( set->Songs[0].Moments[1].Flags == std::vector<std::string>{ "cop" } );
    CHECK( set->Songs[0].Venue.empty() );
    CHECK( set->Songs[1].Venue == "Hell" );
}


TEST_CASE( "Story: a real chart wins over the stand-in of the same song" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    const ProgressionStorySet& set = *progression.FindStorySet( "s1" );
    // The stand-in carries the recording's link; the real chart only the artist and title.
    std::vector<TrackData> tracks = { Recording( "Lorde", "Royals" ), Recording( "Queen", "We Will Rock You" ), Recording( "Lorde", "Royals" ) };
    tracks[0].m_dlcSource = "story-stub";
    tracks[0].m_links["Spotify"] = "https://open.spotify.com/track/AAA";
    tracks[1].m_dlcSource = "story-stub";
    CHECK( progression.StorySetlist( set, tracks ) == std::vector<int>{ 2, 1 } );
    // With only the stand-in, the stand-in plays.
    tracks.pop_back();
    CHECK( progression.StorySetlist( set, tracks ) == std::vector<int>{ 0, 1 } );
}


TEST_CASE( "Story: a stand-in with a real chart of its song is superseded" )
{
    // Royals' stand-in is matched by name, We Will Rock You's by the recording's link alone (the
    // real chart's title is spelled otherwise); Bohemian Rhapsody's has no real chart.
    std::vector<TrackData> tracks = { Recording( "Lorde", "Royals" ), Recording( "Queen", "We Will Rock You" ), Recording( "Queen", "Bohemian Rhapsody" ),
        Recording( " Lorde", " Royals" ), Recording( "Queen", "WWRY" ) };
    for( int i = 0; i < 3; ++i )
    {
        tracks[i].m_dlcSource = "story-stub";
    }
    tracks[1].m_links["Spotify"] = "https://open.spotify.com/track/BBB";
    tracks[4].m_links["Spotify"] = "https://open.spotify.com/track/BBB?si=1";
    CHECK( Progression::SupersededStandIns( tracks ) == std::vector<bool>{ true, true, false, false, false } );
    // Without its real chart, a stand-in is listed again.
    tracks.pop_back();
    CHECK( Progression::SupersededStandIns( tracks ) == std::vector<bool>{ true, false, false, false } );
}


TEST_CASE( "Story: a continuous show hands each song to the next in place, at its own venue" )
{
    Progression progression( Journey() );
    progression.LoadStory( Show() );
    const ProgressionStorySet& set = *progression.FindStorySet( "show" );
    PlayerProfile profile( "" );
    GigSession session;
    REQUIRE( session.BeginStory( set, { 7, 8, 9 }, profile ) );
    CHECK( session.IsContinuous() );
    // The first song is at the set's venue, its moments staged after its cue's flags.
    CHECK( VenueRegistry::GigVenue() == "Road" );
    GigSession::StageStory( set, 0 );
    const VenueRegistry::StoryStage& first = VenueRegistry::Story();
    CHECK( first.AtCue == std::set<std::string>{ "crash" } );
    REQUIRE( first.Moments.size() == 2 );
    CHECK( first.Moments[0].Cue == "start" );
    CHECK( first.Moments[0].Flags == std::set<std::string>{ "open" } );
    REQUIRE( session.CurrentStorySong() );
    CHECK( session.CurrentStorySong()->Title == "Royals" );
    CHECK( session.NextTrack() == 8 );

    // The hand-off: the next song, its own venue, everything before it already happened.
    CHECK( session.Advance() == 8 );
    CHECK( session.SongIndex() == 1 );
    CHECK( VenueRegistry::GigVenue() == "Hell" );
    const VenueRegistry::StoryStage& second = VenueRegistry::Story();
    CHECK( second.Song == 1 );
    CHECK( second.Flags == std::set<std::string>{ "crash", "open", "cop" } );
    // A moment's flag already set stays set; only the new one lands at the moment.
    REQUIRE( second.Moments.size() == 1 );
    CHECK( second.Moments[0].Flags == std::set<std::string>{ "fell" } );
    CHECK( session.CurrentStorySong()->Venue == "Hell" );

    // Back to the set's venue for a song with none of its own; nothing after the last.
    CHECK( session.Advance() == 9 );
    CHECK( VenueRegistry::GigVenue() == "Road" );
    CHECK( session.IsLastSong() );
    CHECK( session.NextTrack() == -1 );
    CHECK( session.Advance() == -1 );
    session.End();
    CHECK( VenueRegistry::GigVenue().empty() );
}


TEST_CASE( "Story: a set that isn't continuous never hands off in place" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    PlayerProfile profile( "" );
    GigSession session;
    REQUIRE( session.BeginStory( *progression.FindStorySet( "s1" ), { 0, 1 }, profile ) );
    CHECK_FALSE( session.IsContinuous() );
    CHECK( session.Advance() == -1 );
    CHECK( session.SongIndex() == 0 );
    session.End();
}


TEST_CASE( "Story: a show stops at a song that isn't beaten, and a run that isn't recorded stops nothing" )
{
    Progression progression( Journey() );
    progression.LoadStory( Show() );
    const ProgressionStorySet& set = *progression.FindStorySet( "show" );  // continuous, one sitting, 70
    PlayerProfile profile( "" );
    GigSession session;

    // No-fail, a skip ahead: nothing is recorded, and the show plays through.
    REQUIRE( session.BeginStory( set, { 7, 8, 9 }, profile ) );
    CHECK( session.NextTrack() == 8 );
    CHECK( session.Advance() == 8 );
    CHECK( session.Advance() == 9 );
    CHECK_FALSE( session.Passed() );
    session.End();

    // A beaten song hands off; one that isn't stops the show where it is.
    REQUIRE( session.BeginStory( set, { 7, 8, 9 }, profile ) );
    CHECK_FALSE( session.RecordSong( 7, 90.0 ) );
    CHECK( session.NextTrack() == 8 );
    CHECK( session.Advance() == 8 );
    CHECK_FALSE( session.RunBeaten() );     // the new song has no run yet
    CHECK_FALSE( session.RecordSong( 8, 40.0 ) );
    CHECK( session.NextTrack() == -1 );
    CHECK( session.Advance() == -1 );
    CHECK( session.SongIndex() == 1 );
    CHECK_FALSE( session.IsLastSong() );
    CHECK_FALSE( session.CanGoOn() );
    CHECK( session.SittingOver() );
    session.End();
    CHECK( profile.FindStory( "show" ) == nullptr );

    // With the locks off (the debug route) the show goes on, to be looked at. It can't pass:
    // every song was played and the other two beaten, but the run ended at the second.
    REQUIRE( session.BeginStory( set, { 7, 8, 9 }, profile ) );
    REQUIRE( session.JumpTo( 0, true ) );
    CHECK_FALSE( session.RecordSong( 7, 90.0 ) );
    CHECK( session.Advance() == 8 );
    CHECK_FALSE( session.RecordSong( 8, 40.0 ) );
    CHECK( session.SittingOver() );
    CHECK( session.Advance() == 9 );
    CHECK_FALSE( session.RecordSong( 9, 100.0 ) );
    CHECK_FALSE( session.Passed() );
    CHECK_FALSE( session.Complete( profile ) );
    session.End();
    CHECK( profile.FindStory( "show" ) == nullptr );

    // A continuous set that isn't one sitting: the show stops at the failed song, but what was
    // beaten is kept, and a retry that beats the song lets it go on.
    json root = json::object();
    root["Sets"] = json::parse( R"([
        { "Id": "tour", "Name": "The Tour", "Continuous": true, "PassAccuracy": 50,
          "Songs": [ { "Artist": "A", "Title": "One" }, { "Artist": "B", "Title": "Two" }, { "Artist": "C", "Title": "Three" } ] }
    ])" );
    progression.LoadStory( root );
    const ProgressionStorySet& tour = *progression.FindStorySet( "tour" );
    REQUIRE( session.BeginStory( tour, { 1, 2, 3 }, profile ) );
    CHECK_FALSE( session.RecordSong( 1, 80.0 ) );
    session.Bank( profile );
    CHECK( session.Advance() == 2 );
    CHECK_FALSE( session.RecordSong( 2, 49.0 ) );
    session.Bank( profile );
    CHECK( session.Advance() == -1 );
    CHECK_FALSE( session.SittingOver() );
    CHECK_FALSE( session.RecordSong( 2, 50.0 ) );
    session.Bank( profile );
    CHECK( session.Advance() == 3 );
    CHECK( session.RecordSong( 3, 100.0 ) );
    session.Bank( profile );
    CHECK( session.Complete( profile ) );
    session.End();
    CHECK( profile.Story["tour"].Banked == std::vector<double>{ 80.0, 50.0, 100.0 } );
    // A beaten song played worse hands off all the same: the song is beaten.
    REQUIRE( session.BeginStory( tour, { 1, 2, 3 }, profile ) );
    CHECK_FALSE( session.RecordSong( 1, 10.0 ) );
    CHECK_FALSE( session.RunBeaten() );
    CHECK( session.CanGoOn() );
    CHECK( session.Advance() == 2 );
    session.End();
}


TEST_CASE( "Story: the band's own flags stay with their song, and a moment can be only a line" )
{
    json root = json::object();
    root["ProposedSets"] = json::parse( R"([
        { "Id": "ghosts", "Name": "Ghosts", "Continuous": true,
          "Songs": [ { "Artist": "A", "Title": "One", "Moments": [ { "Cue": "start", "Flags": [ "crash", "band_hidden", "rush_0!" ] } ] },
                     { "Artist": "B", "Title": "Two", "Moments": [ { "Cue": "start", "Flags": [ "band_ghost", "rush_0!" ] },
                                                                  { "Cue": "last_note+1", "Caption": "You gotta hear these guys.", "CaptionSeconds": 3.5 } ] } ] }
    ])" );
    Progression progression( Journey() );
    progression.LoadStory( root );
    const ProgressionStorySet& set = *progression.FindStorySet( "ghosts" );
    REQUIRE( set.Songs[1].Moments.size() == 2 );
    CHECK( set.Songs[1].Moments[1].Flags.empty() );
    CHECK( set.Songs[1].Moments[1].Caption == "You gotta hear these guys." );
    CHECK( set.Songs[1].Moments[1].CaptionSeconds == doctest::Approx( 3.5 ) );

    GigSession::StageStory( set, 1 );
    const VenueRegistry::StoryStage& stage = VenueRegistry::Story();
    // The crash happened; the band's being hidden was the first song's alone.
    CHECK( stage.Flags == std::set<std::string>{ "crash" } );
    REQUIRE( stage.Moments.size() == 2 );
    CHECK( stage.Moments[0].Flags == std::set<std::string>{ "band_ghost", "rush_0!" } );
    CHECK( stage.Moments[1].Caption == "You gotta hear these guys." );
    GigSession::StageStory( set, 5 );
}


TEST_CASE( "Story: a set's crowd meter tuning loads clamped, and a set without one gets the defaults" )
{
    Progression progression( Journey() );
    progression.LoadStory( json::parse( R"({
        "Sets": [
            { "Id": "tuned", "Songs": [ { "Artist": "A", "Title": "One" } ],
              "Meter": { "Start": 0.6, "Danger": 0.2, "Perfect": 0.12, "Great": 0.1, "Good": 0.05, "Miss": 0.04, "GraceSeconds": 20 } },
            { "Id": "plain", "Songs": [ { "Artist": "A", "Title": "Two" } ] },
            { "Id": "partial", "Songs": [ { "Artist": "A", "Title": "Three" } ], "Meter": { "Miss": 0.09, "Great": "loud" } },
            { "Id": "wild", "Songs": [ { "Artist": "A", "Title": "Four" } ],
              "Meter": { "Start": -3, "Danger": 7, "Perfect": 50, "Good": -1, "Miss": -0.5, "GraceSeconds": 100000 } },
            { "Id": "wrong", "Songs": [ { "Artist": "A", "Title": "Five" } ], "Meter": [ 1, 2, 3 ] }
        ]
    })" ) );
    const CrowdMeterTuning defaults;

    const ProgressionStorySet* tuned = progression.FindStorySet( "tuned" );
    REQUIRE( tuned );
    CHECK( tuned->Meter.Start == doctest::Approx( 0.6 ) );
    CHECK( tuned->Meter.Danger == doctest::Approx( 0.2 ) );
    CHECK( tuned->Meter.Perfect == doctest::Approx( 0.12 ) );
    CHECK( tuned->Meter.Great == doctest::Approx( 0.1 ) );
    CHECK( tuned->Meter.Good == doctest::Approx( 0.05 ) );
    CHECK( tuned->Meter.Miss == doctest::Approx( 0.04 ) );
    CHECK( tuned->Meter.GraceSeconds == doctest::Approx( 20.0 ) );

    // No block, or one that isn't an object: the defaults.
    for( const char* id : { "plain", "wrong" } )
    {
        CAPTURE( id );
        const ProgressionStorySet* set = progression.FindStorySet( id );
        REQUIRE( set );
        CHECK( set->Meter.Start == defaults.Start );
        CHECK( set->Meter.Danger == defaults.Danger );
        CHECK( set->Meter.Perfect == defaults.Perfect );
        CHECK( set->Meter.Great == defaults.Great );
        CHECK( set->Meter.Good == defaults.Good );
        CHECK( set->Meter.Miss == defaults.Miss );
        CHECK( set->Meter.GraceSeconds == defaults.GraceSeconds );
    }

    // A block sets only what it names, and a value that isn't a number is as good as missing.
    const ProgressionStorySet* partial = progression.FindStorySet( "partial" );
    REQUIRE( partial );
    CHECK( partial->Meter.Miss == doctest::Approx( 0.09 ) );
    CHECK( partial->Meter.Great == defaults.Great );
    CHECK( partial->Meter.GraceSeconds == defaults.GraceSeconds );

    // Out of range comes back into it: a meter never starts empty or pays more than a full bar a second.
    const ProgressionStorySet* wild = progression.FindStorySet( "wild" );
    REQUIRE( wild );
    CHECK( wild->Meter.Start > 0.0 );
    CHECK( wild->Meter.Start <= 1.0 );
    CHECK( wild->Meter.Danger == doctest::Approx( 1.0 ) );
    CHECK( wild->Meter.Perfect == doctest::Approx( 1.0 ) );
    CHECK( wild->Meter.Good == doctest::Approx( 0.0 ) );
    CHECK( wild->Meter.Miss == doctest::Approx( 0.0 ) );
    CHECK( wild->Meter.GraceSeconds <= 600.0 );
}


TEST_CASE( "Story: the shipped sets tune the crowd meter from forgiving to strict, each under its pass mark" )
{
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / kShippedStory ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream storyFile( root / kShippedStory );
    if( !storyFile )
    {
        MESSAGE( "Story.json not reachable from the test's working folder; skipped" );
        return;
    }
    std::stringstream storyText;
    storyText << storyFile.rdbuf();
    const json story = json::parse( storyText.str() );
    Progression progression( Journey() );
    progression.LoadStory( story );
    const std::vector<ProgressionStorySet>& sets = progression.StorySets();
    REQUIRE( sets.size() >= 13 );

    // Every campaign set says its own tuning: none rides on the defaults.
    REQUIRE( story["Sets"].size() == sets.size() );
    for( const json& entry : story["Sets"] )
    {
        CAPTURE( entry.value( "Id", std::string() ) );
        REQUIRE( entry.contains( "Meter" ) );
        for( const char* key : { "Start", "Danger", "Perfect", "Great", "Good", "Miss", "GraceSeconds" } )
        {
            CAPTURE( key );
            CHECK( entry["Meter"].contains( key ) );
        }
    }

    for( size_t i = 0; i < sets.size(); ++i )
    {
        const CrowdMeterTuning& meter = sets[i].Meter;
        CAPTURE( sets[i].Id );
        CHECK( meter.Start == doctest::Approx( 0.5 ) );
        CHECK( meter.Danger < meter.Start );
        CHECK( meter.Perfect >= meter.Great );
        CHECK( meter.Great >= meter.Good );
        CHECK( meter.Good > 0.0 );
        CHECK( meter.Miss > 0.0 );
        // The meter fails the lost, and the pass mark judges the rest: holding level takes well
        // under the share of notes the pass mark does, Relaxed less again.
        CHECK( meter.BreakEven() * 100.0 <= sets[i].PassAccuracy - 15.0 );
        CHECK( meter.BreakEven( true ) < meter.BreakEven() );
        if( i > 0 )
        {
            // No set is more forgiving than the one before it.
            const CrowdMeterTuning& before = sets[i - 1].Meter;
            CHECK( meter.Miss >= before.Miss );
            CHECK( meter.Great <= before.Great );
            CHECK( meter.GraceSeconds <= before.GraceSeconds );
            CHECK( meter.BreakEven() >= before.BreakEven() );
        }
    }
    // The first set forgives a long rough patch; the last, a short one.
    CHECK( sets.front().Meter.DrainSeconds() >= 18.0 );
    CHECK( sets.back().Meter.DrainSeconds() <= 10.0 );
    CHECK( sets.back().Meter.DrainSeconds() >= 6.0 );

    // The first set as a learner meets it: three minutes of eighth notes at 120 bpm, a kick or a
    // snare under every other one. Hitting 7 notes in 10 never comes near failing; 2 in 10 fails.
    std::vector<double> times;
    for( int i = 0; i < 720; ++i )
    {
        times.push_back( 2000.0 + 250.0 * i );
        if( i % 2 == 0 )
        {
            times.push_back( 2000.0 + 250.0 * i );
        }
    }
    const auto play = [&]( int inHitsInTen )
    {
        CrowdMeter meter;
        meter.Begin( sets.front().Meter, times );
        for( size_t i = 0; i < times.size(); ++i )
        {
            // 7 in 10: every third and tenth note missed; 2 in 10: only the fourth and ninth hit.
            const size_t step = i % 10;
            const bool hit = inHitsInTen >= 7 ? ( step != 2 && step != 5 && step != 9 ) : ( step == 3 || step == 8 );
            meter.Judge( times[i], hit ? CrowdMeter::Judgement::Great : CrowdMeter::Judgement::Miss );
        }
        return meter;
    };
    const CrowdMeter steady = play( 7 );
    CHECK_FALSE( steady.Failed() );
    CHECK( steady.Lowest() >= sets.front().Meter.Start );
    CHECK( steady.Value() > 0.9 );
    const CrowdMeter lost = play( 2 );
    CHECK( lost.Failed() );
    CHECK( lost.FailedAtMs() < 90000.0 );
}


namespace
{
    // One finished run: inMissed notes of 200 missed, the rest hit in one combo when none were.
    PlayerProfile::SongResult Played( double inAccuracy, int inMissed )
    {
        PlayerProfile::SongResult result;
        result.Accuracy = inAccuracy;
        result.TotalNotes = 200;
        result.Missed = inMissed;
        result.MaxCombo = inMissed == 0 ? 200 : 80;
        return result;
    }


    // The record collection's lines among what Evaluate unlocked, in order.
    std::vector<std::string> RecordLines( const std::vector<ProgressionUnlock>& inUnlocks )
    {
        std::vector<std::string> lines;
        for( const ProgressionUnlock& unlock : inUnlocks )
        {
            if( unlock.Kind == "tape" || unlock.Kind == "vinyl" || unlock.Kind == "gold" || unlock.Kind == "collection" )
            {
                lines.push_back( unlock.Text );
            }
        }
        return lines;
    }


    bool HasNotice( const PlayerProfile& inProfile, const std::string& inText )
    {
        return std::find( inProfile.Notices.begin(), inProfile.Notices.end(), inText ) != inProfile.Notices.end();
    }


    // The library the collection's tests play: a campaign song (s1's first), two library songs
    // (one with album art, one whose art path is only its folder), and a practice lesson's chart.
    std::vector<TrackData> CollectionLibrary()
    {
        std::vector<TrackData> tracks = { Recording( "Lorde", "Royals" ), Recording( "Toto", "Africa" ), Recording( "Muse", "Uprising" ), Recording( "Lesson", "Singles" ) };
        tracks[1].m_albumArtFilename = "album.png";
        tracks[1].m_albumArtPath = "/songs/Toto - Africa/album.png";
        tracks[2].m_albumArtPath = "/songs/Muse - Uprising/";
        tracks[3].m_practice = true;
        return tracks;
    }
}


TEST_CASE( "Collection: the rules load with the journey" )
{
    // No block: the defaults, and nowhere to keep a record.
    const Progression plain( Journey() );
    CHECK( plain.CollectionRules().Tape.Accuracy == doctest::Approx( 60.0 ) );
    CHECK( plain.CollectionRules().Vinyl.Accuracy == doctest::Approx( 90.0 ) );
    CHECK( plain.CollectionRules().Gold.FullCombo );
    CHECK( plain.CollectionRules().Units.empty() );

    json root = Journey();
    root["Collection"] = json::parse( R"({ "Formats": { "Tape": { "Accuracy": 50 }, "Vinyl": { "Accuracy": 80 } },
        "Storage": [ { "Id": "box", "Stores": "Tape", "Capacity": 4, "Appears": 1, "Tier": 0 } ] })" );
    Progression progression( root );
    CHECK( progression.CollectionRules().Tape.Accuracy == doctest::Approx( 50.0 ) );
    CHECK( progression.CollectionRules().Vinyl.Accuracy == doctest::Approx( 80.0 ) );
    REQUIRE( progression.CollectionRules().Units.size() == 1 );
    CHECK( progression.CollectionRules().Units[0].Id == "box" );
    // The marks are the data's: 55% is a tape here, 85% a vinyl.
    const std::vector<TrackData> tracks = CollectionLibrary();
    PlayerProfile profile( "" );
    profile.RecordSong( "Toto - Africa", Played( 55.0, 40 ), 100 );
    profile.RecordSong( "Muse - Uprising", Played( 85.0, 10 ), 200 );
    const std::vector<RecordEntry> collection = progression.Collection( profile, tracks );
    REQUIRE( collection.size() == 2 );
    CHECK( collection[0].Key == "Muse - Uprising" );
    CHECK( collection[0].Format == RecordFormat::Vinyl );
    CHECK( collection[1].Format == RecordFormat::Tape );
    // Loading again with no block goes back to the defaults.
    progression.Load( Journey() );
    CHECK( progression.CollectionRules().Units.empty() );
    CHECK( progression.CollectionRules().Tape.Accuracy == doctest::Approx( 60.0 ) );

    // The shipped file, as the game loads it.
    std::filesystem::path top = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( top / "Assets/Progression/Progression.json" ) && top.has_parent_path() && top != top.parent_path(); ++up )
    {
        top = top.parent_path();
    }
    std::ifstream file( top / "Assets/Progression/Progression.json" );
    if( !file )
    {
        MESSAGE( "Progression.json not reachable from the test's working folder; skipped" );
        return;
    }
    std::stringstream text;
    text << file.rdbuf();
    const Progression shipped( json::parse( text.str() ) );
    CHECK( shipped.CollectionRules().Units.size() == 10 );
    CHECK( shipped.CollectionRules().FindUnit( "tape-shoebox" ) != nullptr );
    CHECK( shipped.CollectionRules().FindUnit( "vinyl-wall" ) != nullptr );
    // Every unit's room is one of the journey's.
    for( const RecordStorageUnit& unit : shipped.CollectionRules().Units )
    {
        CAPTURE( unit.Id );
        CHECK( shipped.TierAt( unit.Tier ) != nullptr );
    }
}


TEST_CASE( "Collection: what the player owns comes from the profile's records and the library's tracks" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    std::vector<TrackData> tracks = CollectionLibrary();
    PlayerProfile profile( "" );
    profile.RecordSong( "Toto - Africa", Played( 72.5, 30 ), 100 );
    profile.RecordSong( "Toto - Africa", Played( 64.0, 50 ), 150 );
    profile.RecordSong( "Muse - Uprising", Played( 93.0, 6 ), 200 );
    profile.RecordSong( "Lorde - Royals", Played( 95.0, 3 ), 300 );      // the campaign's, not beaten yet
    profile.RecordSong( "Lesson - Singles", Played( 99.0, 0 ), 400 );    // a lesson's chart is no song
    profile.RecordSong( "Deleted - Song", Played( 99.0, 0 ), 500 );      // its folder is gone

    std::vector<RecordEntry> collection = progression.Collection( profile, tracks );
    REQUIRE( collection.size() == 2 );
    CHECK( collection[0].Key == "Muse - Uprising" );
    CHECK( collection[0].Title == "Uprising" );
    CHECK( collection[0].Artist == "Muse" );
    CHECK( collection[0].Format == RecordFormat::Vinyl );
    CHECK( collection[0].ArtPath.empty() );     // no art file: not the folder its path holds
    CHECK_FALSE( collection[0].Campaign );
    CHECK( collection[1].Key == "Toto - Africa" );
    CHECK( collection[1].Format == RecordFormat::Tape );
    CHECK( collection[1].ArtPath == "/songs/Toto - Africa/album.png" );
    CHECK( collection[1].Plays == 2 );
    CHECK( collection[1].BestAccuracy == doctest::Approx( 72.5 ) );
    CHECK( collection[1].LastPlayed == 150 );

    // Beaten in the campaign, the song is owned, as well as its record says.
    profile.Story["s1"].SetBeaten( 0 );
    collection = progression.Collection( profile, tracks );
    REQUIRE( collection.size() == 3 );
    CHECK( collection[0].Key == "Lorde - Royals" );
    CHECK( collection[0].Format == RecordFormat::Vinyl );
    CHECK( collection[0].Campaign );

    // A second folder of the same name is the same song: the first track stands for it.
    tracks.push_back( Recording( "Toto", "Africa" ) );
    tracks.back().m_trackName = "Africa (again)";
    CHECK( progression.Collection( profile, tracks ).size() == 3 );
    CHECK( progression.Collection( profile, tracks )[2].Title == "Africa" );

    // Most played: every played song the library still has, owned or not.
    profile.Story["s1"].SetBeaten( 0, false );
    const std::vector<RecordEntry> played = progression.MostPlayed( profile, tracks, 10 );
    REQUIRE( played.size() == 3 );
    CHECK( played[0].Key == "Toto - Africa" );     // twice
    CHECK( played[1].Key == "Lorde - Royals" );    // once each, the later one first
    CHECK( played[1].Format == RecordFormat::None );
    CHECK( played[1].Campaign );
    CHECK( played[2].Key == "Muse - Uprising" );
    CHECK( progression.MostPlayed( profile, tracks, 1 ).size() == 1 );
    CHECK( progression.MostPlayed( profile, {}, 10 ).empty() );
    CHECK( progression.Collection( profile, {} ).empty() );
}


TEST_CASE( "Collection: a run that crosses 90% puts 'pressed to vinyl' among the run's unlocks" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    const std::vector<TrackData> tracks = CollectionLibrary();
    PlayerProfile profile( "" );

    // A new player's first visit: nothing owned, nothing said.
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );
    CHECK( profile.UnlockedItems.count( Progression::kCollectionStarted ) == 1 );

    // Under the tape mark: nothing.
    profile.RecordSong( "Toto - Africa", Played( 52.0, 60 ), 100 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );

    // The run that reaches it.
    profile.RecordSong( "Toto - Africa", Played( 71.0, 30 ), 200 );
    std::vector<ProgressionUnlock> unlocks = progression.Evaluate( profile, &tracks );
    CHECK( RecordLines( unlocks ) == std::vector<std::string>{ "New tape: Africa" } );
    CHECK( Has( unlocks, "tape", "Toto - Africa" ) );
    CHECK( HasNotice( profile, "New tape: Africa" ) );
    CHECK( profile.UnlockedItems.count( "tape:Toto - Africa" ) == 1 );
    // Said once.
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );

    // A better run that is still a tape.
    profile.RecordSong( "Toto - Africa", Played( 84.0, 12 ), 300 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );

    // The run that crosses 90%. The results screen shows every unlock's text, a line each
    // (NoteHighwayCore::RecordResult joins them into result_unlocks).
    profile.RecordSong( "Toto - Africa", Played( 91.5, 4 ), 400 );
    unlocks = progression.Evaluate( profile, &tracks );
    CHECK( RecordLines( unlocks ) == std::vector<std::string>{ "Africa pressed to vinyl" } );
    CHECK( Has( unlocks, "vinyl", "Toto - Africa" ) );
    std::string resultUnlocks;
    for( const ProgressionUnlock& unlock : unlocks )
    {
        resultUnlocks += ( resultUnlocks.empty() ? "" : "\n" ) + unlock.Text;
    }
    CHECK( resultUnlocks.find( "Africa pressed to vinyl" ) != std::string::npos );
    CHECK( HasNotice( profile, "Africa pressed to vinyl" ) );
    CHECK( profile.UnlockedItems.count( "vinyl:Toto - Africa" ) == 1 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );

    // A worse run takes nothing back and says nothing; a full combo is the gold pressing.
    profile.RecordSong( "Toto - Africa", Played( 70.0, 25 ), 500 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );
    profile.RecordSong( "Toto - Africa", Played( 97.0, 0 ), 600 );
    unlocks = progression.Evaluate( profile, &tracks );
    CHECK( RecordLines( unlocks ) == std::vector<std::string>{ "Gold pressing: Africa" } );
    CHECK( Has( unlocks, "gold", "Toto - Africa" ) );
    // The full combo's own milestone came with it: the collection rides beside the other unlocks.
    CHECK( Has( unlocks, "milestone", "fc" ) );

    // A campaign song played well is nothing until it is beaten; then it is what its record says.
    profile.RecordSong( "Lorde - Royals", Played( 93.0, 5 ), 700 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );
    profile.Story["s1"].SetBeaten( 0 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ) == std::vector<std::string>{ "Royals pressed to vinyl" } );

    // A first play straight to vinyl has the vinyl line alone.
    profile.RecordSong( "Muse - Uprising", Played( 95.0, 2 ), 800 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ) == std::vector<std::string>{ "Uprising pressed to vinyl" } );
    CHECK( profile.UnlockedItems.count( "tape:Muse - Uprising" ) == 0 );
    CHECK( profile.UnlockedItems.count( "vinyl:Muse - Uprising" ) == 1 );
}


TEST_CASE( "Collection: without a library Evaluate announces no records and marks nothing" )
{
    // A Progression built from JSON never reads the game's library: the tests before this one
    // run as they always did.
    const Progression progression( Journey() );
    const std::vector<TrackData> tracks = CollectionLibrary();
    PlayerProfile profile( "" );
    profile.RecordSong( "Toto - Africa", Played( 95.0, 0 ), 100 );
    CHECK( RecordLines( progression.Evaluate( profile ) ).empty() );
    CHECK( RecordLines( progression.Evaluate( profile, nullptr ) ).empty() );
    CHECK( profile.UnlockedItems.count( Progression::kCollectionStarted ) == 0 );
    CHECK( profile.UnlockedItems.count( "gold:Toto - Africa" ) == 0 );
    // With one, the new player's first record is announced: one song is not a returning player.
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ) == std::vector<std::string>{ "Gold pressing: Africa" } );
    // And with an empty library nothing is owned, so nothing is said.
    PlayerProfile other( "" );
    other.RecordSong( "Toto - Africa", Played( 95.0, 0 ), 100 );
    const std::vector<TrackData> none;
    CHECK( RecordLines( progression.Evaluate( other, &none ) ).empty() );
}


TEST_CASE( "Collection: a returning player's records are known, not news" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    const std::vector<TrackData> tracks = CollectionLibrary();
    // A profile from before there was a collection: three songs played, two of them owned.
    PlayerProfile profile( "" );
    profile.RecordSong( "Toto - Africa", Played( 75.0, 20 ), 100 );
    profile.RecordSong( "Muse - Uprising", Played( 96.0, 0 ), 200 );
    profile.RecordSong( "Lorde - Royals", Played( 88.0, 9 ), 300 );
    profile.Notices.clear();

    std::vector<ProgressionUnlock> unlocks = progression.Evaluate( profile, &tracks );
    CHECK( RecordLines( unlocks ).empty() );
    for( const std::string& notice : profile.Notices )
    {
        CAPTURE( notice );
        CHECK( notice.find( "tape" ) == std::string::npos );
        CHECK( notice.find( "Gold pressing" ) == std::string::npos );
        CHECK( notice.find( "collection" ) == std::string::npos );
    }
    // They are marked as said all the same.
    CHECK( profile.UnlockedItems.count( Progression::kCollectionStarted ) == 1 );
    CHECK( profile.UnlockedItems.count( "tape:Toto - Africa" ) == 1 );
    CHECK( profile.UnlockedItems.count( "gold:Muse - Uprising" ) == 1 );
    CHECK( profile.UnlockedItems.count( "tape:Lorde - Royals" ) == 0 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );

    // From then on a record is news again: a tape pressed, a campaign song beaten.
    profile.RecordSong( "Toto - Africa", Played( 92.0, 3 ), 400 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ) == std::vector<std::string>{ "Africa pressed to vinyl" } );
    profile.Story["s1"].SetBeaten( 0 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ) == std::vector<std::string>{ "New tape: Royals" } );

    // The profile as saved and loaded keeps what was said.
    PlayerProfile loaded( "" );
    loaded.FromJson( profile.ToJson() );
    CHECK( RecordLines( progression.Evaluate( loaded, &tracks ) ).empty() );
}


TEST_CASE( "Collection: many records at once are one line" )
{
    const Progression progression( Journey() );
    std::vector<TrackData> tracks;
    for( int i = 0; i < 9; ++i )
    {
        tracks.push_back( Recording( "Band", "Song " + std::to_string( i ) ) );
    }
    PlayerProfile profile( "" );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );    // the first look, at nothing

    // Six at once still have a line each, in shelf order.
    for( int i = 0; i < 6; ++i )
    {
        profile.RecordSong( "Band - Song " + std::to_string( i ), Played( 70.0, 20 ), 100 + i );
    }
    std::vector<ProgressionUnlock> unlocks = progression.Evaluate( profile, &tracks );
    REQUIRE( RecordLines( unlocks ).size() == 6 );
    CHECK( RecordLines( unlocks )[0] == "New tape: Song 0" );
    CHECK( RecordLines( unlocks )[5] == "New tape: Song 5" );

    // Seven are one line, and every one of them is marked as said.
    for( int i = 0; i < 6; ++i )
    {
        profile.RecordSong( "Band - Song " + std::to_string( i ), Played( 92.0, 4 ), 200 + i );
    }
    profile.RecordSong( "Band - Song 6", Played( 99.0, 0 ), 300 );
    unlocks = progression.Evaluate( profile, &tracks );
    CHECK( RecordLines( unlocks ) == std::vector<std::string>{ "The collection grew: 6 pressed to vinyl, 1 gold pressing" } );
    CHECK( Has( unlocks, "collection", "" ) );
    CHECK( HasNotice( profile, "The collection grew: 6 pressed to vinyl, 1 gold pressing" ) );
    CHECK( profile.UnlockedItems.count( "vinyl:Band - Song 3" ) == 1 );
    CHECK( profile.UnlockedItems.count( "gold:Band - Song 6" ) == 1 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );
}


TEST_CASE( "Collection: a returning player's first look waits for a library that has their songs" )
{
    Progression progression( Journey() );
    progression.LoadStory( Story() );
    PlayerProfile profile( "" );
    profile.RecordSong( "Toto - Africa", Played( 75.0, 20 ), 100 );
    profile.RecordSong( "Muse - Uprising", Played( 96.0, 0 ), 200 );

    // The songs aren't there (a reinstall, the DLC not downloaded yet): the first look waits.
    const std::vector<TrackData> none;
    CHECK( RecordLines( progression.Evaluate( profile, &none ) ).empty() );
    const std::vector<TrackData> others = { Recording( "Lorde", "Royals" ) };
    CHECK( RecordLines( progression.Evaluate( profile, &others ) ).empty() );
    CHECK( profile.UnlockedItems.count( Progression::kCollectionStarted ) == 0 );

    // Once they are back, the first look happens, silently, and marks what is owned.
    const std::vector<TrackData> tracks = CollectionLibrary();
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );
    CHECK( profile.UnlockedItems.count( Progression::kCollectionStarted ) == 1 );
    CHECK( profile.UnlockedItems.count( "tape:Toto - Africa" ) == 1 );
    CHECK( profile.UnlockedItems.count( "gold:Muse - Uprising" ) == 1 );
    CHECK( RecordLines( progression.Evaluate( profile, &tracks ) ).empty() );
}


TEST_CASE( "Radio: every song is on it but lessons, calibration and story stand-ins" )
{
    std::vector<TrackData> tracks = CollectionLibrary();
    tracks.push_back( Recording( "Toto", "Africa" ) );      // a second chart in the same folder name
    tracks.push_back( Recording( "Stand", "In" ) );
    tracks.back().m_dlcSource = "story-stub";
    tracks.push_back( Recording( "Click", "Track" ) );
    tracks.back().m_calibration = true;

    // Owned or not, locked or not: the lesson's chart, the stand-in and calibration are left out.
    CHECK( Progression::RadioTracks( tracks ) == std::vector<int>{ 0, 1, 2, 4 } );
    CHECK( Progression::RadioTracks( {} ).empty() );
}


TEST_CASE( "Hideout: the library's scene is the main menu's, started at the library" )
{
    std::filesystem::path root = std::filesystem::current_path();
    for( int up = 0; up < 8 && !std::filesystem::exists( root / "Assets/MainMenu.lvl" ) && root.has_parent_path() && root != root.parent_path(); ++up )
    {
        root = root.parent_path();
    }
    std::ifstream menuFile( root / "Assets/MainMenu.lvl" );
    std::ifstream libraryFile( root / "Assets/TrackList.lvl" );
    if( !menuFile || !libraryFile )
    {
        MESSAGE( "The menu scenes are not reachable from the test's working folder; skipped" );
        return;
    }
    // The two differ only in where they start: which page shows, and StartInLibrary.
    const auto common = []( std::ifstream& inFile ) {
        std::stringstream text;
        text << inFile.rdbuf();
        json scene = json::parse( text.str() );
        for( json& entity : scene["Scene"] )
        {
            for( json& component : entity["Components"] )
            {
                component.erase( "Visible" );
                component.erase( "StartInLibrary" );
            }
        }
        return scene;
    };
    CHECK( common( menuFile ) == common( libraryFile ) );
}
