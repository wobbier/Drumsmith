#include "PCH.h"
#include "HideoutMarkers.h"
#include "CoreGame/BandRoster.h"
#include "CoreGame/Progression.h"

ME_REFLECT_ENUM( HideoutStation::Kind, { { "Kit", HideoutStation::Kind::Kit }, { "PracticePad", HideoutStation::Kind::PracticePad }, { "Radio", HideoutStation::Kind::Radio }, { "Laptop", HideoutStation::Kind::Laptop }, { "TrophyWall", HideoutStation::Kind::TrophyWall }, { "Mixer", HideoutStation::Kind::Mixer }, { "GigBoard", HideoutStation::Kind::GigBoard }, { "Door", HideoutStation::Kind::Door }, { "Wishlist", HideoutStation::Kind::Wishlist }, { "Records", HideoutStation::Kind::Records }, { "Slots", HideoutStation::Kind::Slots }, { "Band", HideoutStation::Kind::Band }, { "BandName", HideoutStation::Kind::BandName }, { "VocalTest", HideoutStation::Kind::VocalTest } } )

ME_REFLECT_BEGIN( HideoutStation )
    ME_FIELD( Station ).Tooltip( "What choosing it does: Kit the song library, PracticePad the lessons, Radio the radio, Laptop the DLC catalogue, TrophyWall your records, Mixer the settings, GigBoard the gigs, Door quits, Wishlist the gear still to come and how to get it, Records the player's record collection (play one, practise it or put it on the radio), Slots the slot machine (the band fund staked on its screen: a UISurface with a SlotMachineController within reach), Band the band panel (looks and names), BandName the band's name, VocalTest the vocal test" );
    ME_FIELD( Label ).Tooltip( "The label shown over it; empty uses the station's usual name" );
    ME_FIELD( ViewOffset ).Unit( Reflection::Unit::Meters ).Tooltip( "Where the camera stands when the station is chosen, from the entity's position (room space)" );
    ME_FIELD( FieldOfView ).Unit( Reflection::Unit::Degrees ).Range( 10.f, 120.f ).Tooltip( "Vertical field of view while chosen" );
    ME_FIELD( LabelOffset ).Unit( Reflection::Unit::Meters ).Tooltip( "Where the label and the hover light sit, from the entity's position (room space), for a station the overview can't see; the camera still looks at the entity. All zero: on the station" );
ME_REFLECT_END()

ME_REFLECT_BEGIN( HideoutItemSlot )
    ME_FIELD( Slot ).Tooltip( "The slot an item names (Assets/Progression/Progression.json). This entity and its children are hidden until that item is unlocked" );
    ME_FIELD( WhenLocked ).Tooltip( "A stand-in instead: shown only until the slot's item is unlocked" );
    ME_FIELD( RequireDefinition ).Tooltip( "Keep this slot out of the room if the item is missing, for example when its mod is disabled" );
    ME_FIELD( ViewOffset ).Unit( Reflection::Unit::Meters ).Tooltip( "Where the new items' tour camera stands, from the middle of the item's pieces; all zero picks a spot toward the doorway" );
ME_REFLECT_END()

ME_REFLECT_ENUM( HideoutMotion::Kind, { { "Sway", HideoutMotion::Kind::Sway }, { "Flicker", HideoutMotion::Kind::Flicker }, { "Pulse", HideoutMotion::Kind::Pulse }, { "Spin", HideoutMotion::Kind::Spin }, { "Breathe", HideoutMotion::Kind::Breathe }, { "Blink", HideoutMotion::Kind::Blink }, { "Bob", HideoutMotion::Kind::Bob }, { "Pass", HideoutMotion::Kind::Pass }, { "Hour", HideoutMotion::Kind::Hour }, { "Minute", HideoutMotion::Kind::Minute }, { "Second", HideoutMotion::Kind::Second } } )

ME_REFLECT_BEGIN( HideoutMotion )
    ME_FIELD( Motion ).Tooltip( "Sway: swings about Axis. Flicker: the Light dips at random. Pulse: the Light (or scale) jumps on each beat. Spin: turns about Axis. Breathe: scales along Axis. Blink: on and off. Bob: moves along Axis on each beat. Pass: sweeps along Axis now and then. Hour/Minute/Second: a clock hand on the player's clock" );
    ME_FIELD( Amount ).Tooltip( "Degrees for Sway, 0..1 for Flicker/Pulse/Breathe/Blink (Blink: the share of each cycle it's on), metres for Bob" );
    ME_FIELD( Speed ).Tooltip( "Cycles a second (Spin: degrees a second)" );
    ME_FIELD( Axis ).Tooltip( "Local axis for Sway, Spin, Breathe and Bob" );
    ME_FIELD( Phase ).Range( 0.f, 1.f ).Tooltip( "Where in its cycle it starts" );
    ME_FIELD( Music ).Tooltip( "Follow the radio: its beat and how loud it is, instead of a clock" );
ME_REFLECT_END()

ME_REFLECT_BEGIN( HideoutDrummer )
    ME_FIELD( Cast ).Range( 0, 1000 ).Tooltip( "Which character plays; the same one whatever the song" );
    ME_FIELD( Yaw ).Unit( Reflection::Unit::Degrees ).Tooltip( "Which way the drummer faces (180: -z); the kit is in front of them" );
    ME_FIELD( Energy ).Range( 0.f, 1.f ).Tooltip( "How hard the drummer goes at it" );
    ME_FIELD( Finish ).Color().Tooltip( "The drum shells' lacquer; black (all zero) keeps the kit's own oxblood" );
    ME_FIELD( FinishMetallic ).Range( 0.f, 1.f ).Tooltip( "The lacquer's metal flake" );
    ME_FIELD( FinishRoughness ).Range( 0.f, 1.f ).Tooltip( "How glossy the lacquer is (low: glossy)" );
ME_REFLECT_END()

ME_REFLECT_ENUM( HideoutMember::Rest, { { "Lounge", HideoutMember::Rest::Lounge }, { "Perch", HideoutMember::Rest::Perch }, { "Stand", HideoutMember::Rest::Stand }, { "Floor", HideoutMember::Rest::Floor } } )

ME_REFLECT_BEGIN( HideoutMember )
    ME_FIELD( Seat ).Tooltip( "Whose spot it is: bass, guitar, vocals or keys. Empty in the profile, nobody here" );
    ME_FIELD( How ).Tooltip( "Lounge: sat back on a couch. Perch: sat forward, elbows on knees. Stand: on their feet. Floor: sat on the floor" );
    ME_FIELD( Yaw ).Unit( Reflection::Unit::Degrees ).Tooltip( "Which way they face (0: +z)" );
    ME_FIELD( SeatHeight ).Unit( Reflection::Unit::Meters ).Range( 0.f, 1.2f ).Tooltip( "Sitting: the hip joints' height above the floor" );
    ME_FIELD( Phone ).Tooltip( "On their phone, looking up now and then" );
    ME_FIELD( LookAt ).Unit( Reflection::Unit::Meters ).Tooltip( "What they glance at now and then (room space); all zero: ahead" );
ME_REFLECT_END()

ME_REFLECT_BEGIN( HideoutSpeaker )
    ME_FIELD( LowCut ).Unit( Reflection::Unit::Hertz ).Range( 20.f, 2000.f ).Tooltip( "The lowest it plays, standing at it; 20 Hz is all of it" );
    ME_FIELD( HighCut ).Unit( Reflection::Unit::Hertz ).Range( 1000.f, 20000.f ).Tooltip( "The highest it plays, standing at it; 20 kHz is all of it" );
    ME_FIELD( Honk ).Unit( Reflection::Unit::Decibels ).Range( -12.f, 12.f ).Tooltip( "The box's bump in the mids, at HonkAt; 0 for none" );
    ME_FIELD( HonkAt ).Unit( Reflection::Unit::Hertz ).Range( 200.f, 6000.f ).Tooltip( "Where the honk is" );
    ME_FIELD( Width ).Range( 0.f, 1.f ).Tooltip( "Stereo width: 0 one cone (mono), 1 as recorded. Across the room it's this squared" );
    ME_FIELD( Drive ).Range( 0.f, 0.9f ).Tooltip( "How hard the little amp breaks up; 0 clean" );
ME_REFLECT_END()

ME_REFLECT_ENUM( HideoutBandName::When, { { "Unnamed", HideoutBandName::When::Unnamed }, { "Named", HideoutBandName::When::Named } } )

ME_REFLECT_BEGIN( HideoutBandName )
    ME_FIELD( Show ).Tooltip( "Unnamed: shown while the band has no name. Named: shown once it has one (a TextRenderer here shows it)" );
    ME_FIELD( FitLetters ).Range( 1, 64 ).Tooltip( "A longer name shrinks the text to keep it this wide" );
ME_REFLECT_END()

ME_REFLECT_ENUM( HideoutWhen::When, { { "Day", HideoutWhen::When::Day }, { "Night", HideoutWhen::When::Night }, { "MovingIn", HideoutWhen::When::MovingIn }, { "Settled", HideoutWhen::When::Settled }, { "Menu", HideoutWhen::When::Menu }, { "Story", HideoutWhen::When::Story }, { "Gig", HideoutWhen::When::Gig }, { "Member", HideoutWhen::When::Member } } )

ME_REFLECT_BEGIN( HideoutWhen )
    ME_FIELD( Show ).Tooltip( "Day or Night: by the player's clock. MovingIn: only the first visit after moving into the room. Settled: every visit after. Menu: in the hideout's menu, not behind the song library (whose shelf takes its place)" );
    ME_FIELD( Id ).Tooltip( "Story set id, completed Gig id or Member seat" );
    ME_FIELD( Songs ).Range( 0, 100 ).Tooltip( "Story songs beaten in this set. Zero requires a passed set" );
    ME_FIELD( Candidate ).Tooltip( "Member only. Leave empty for any hire in this seat" );
    ME_FIELD( Invert ).Tooltip( "Show before the Story, Gig or Member condition is met" );
ME_REFLECT_END()

ME_REFLECT_ENUM( HideoutRecords::Kind, { { "Shelf", HideoutRecords::Kind::Shelf }, { "Crate", HideoutRecords::Kind::Crate }, { "Wall", HideoutRecords::Kind::Wall }, { "Tapes", HideoutRecords::Kind::Tapes }, { "Turntable", HideoutRecords::Kind::Turntable } } )

ME_REFLECT_BEGIN( HideoutRecords )
    ME_FIELD( Mode ).Tooltip( "How the records are kept. Shelf and Crate: standing in a row (the song library fills these). Without Library: Shelf, Crate and Tapes are rows of the player's records, Wall the most played, Turntable a record spinning with the radio's song" );
    ME_FIELD( Library ).Tooltip( "The song library's shelf: filled with the library's list, in its order, behind the library page. Off: one of the room's own displays of the collection" );
    ME_FIELD( Unit ).Tooltip( "The collection's storage unit it shows (Progression.json Collection.Storage Id): until the unit is in the room, this entity and its children are taken out. Not used by the library's shelf" );
    ME_FIELD( Capacity ).Range( 0, 1000 ).Tooltip( "Records it holds (0: the rest of its unit or list); not used by the library's shelf" );
    ME_FIELD( Rank ).Range( 0, 1000 ).Tooltip( "A wall's first rank (0: the most played); a row without a Unit's first record of the collection" );
    ME_FIELD( Columns ).Range( 0, 100 ).Tooltip( "A wall's records a row (0: one row)" );
    ME_FIELD( Covers ).Range( 0, 1000 ).Tooltip( "A row's records with their covers printed, from the front (0: all); the rest show their tops and spines" );
    ME_FIELD( Stack ).Tooltip( "A row lies in a pile, covers up, Spacing apart going up" );
    ME_FIELD( Frame ).Color().Tooltip( "A wall's frames; black (all zero): no frames" );
    ME_FIELD( Crooked ).Unit( Reflection::Unit::Degrees ).Range( 0.f, 30.f ).Tooltip( "A wall's records hang up to this far off straight, each its own way" );
    ME_FIELD( GoldFirst ).Tooltip( "A wall: the gold pressings first" );
    ME_FIELD( Along ).Tooltip( "The run's direction, first record to last (room space)" );
    ME_FIELD( Out ).Tooltip( "The way a hovered record comes out: into the room for a shelf, up for a crate (room space)" );
    ME_FIELD( Spacing ).Unit( Reflection::Unit::Meters ).Range( 0.005f, 1.f ).Tooltip( "Between one record and the next (a wall: middle to middle; a stack: going up)" );
    ME_FIELD( Slots ).Range( 3, 61 ).Tooltip( "Records on show at once (odd: the hovered one in the middle)" );
    ME_FIELD( Sleeve ).Unit( Reflection::Unit::Meters ).Tooltip( "A record's full size: across the cover, height, thickness (a turntable: across is the record's width)" );
    ME_FIELD( SlideOut ).Unit( Reflection::Unit::Meters ).Range( 0.f, 1.f ).Tooltip( "How far the hovered record comes out of the run before it is held up to the camera (never less than clears its neighbours)" );
    ME_FIELD( Lift ).Unit( Reflection::Unit::Meters ).Range( 0.f, 0.5f ).Tooltip( "How far the hovered record rises as it comes out of the run" );
    ME_FIELD( Lean ).Unit( Reflection::Unit::Degrees ).Range( -30.f, 30.f ).Tooltip( "How far the resting records lean back" );
    ME_FIELD( ViewOffset ).Unit( Reflection::Unit::Meters ).Tooltip( "The library's camera: where it stands, from the entity (room space); back far enough to show the room around the records" );
    ME_FIELD( FieldOfView ).Unit( Reflection::Unit::Degrees ).Range( 10.f, 120.f ).Tooltip( "The library camera's vertical field of view" );
    ME_FIELD( ScreenX ).Range( 0.f, 1.f ).Tooltip( "Where across the screen the run and the record held up over it sit (0 left, 1 right): the middle of the gap between the library's list and details" );
ME_REFLECT_END()

ME_REFLECT_ENUM( HideoutReadout::Source, { { "NowPlaying", HideoutReadout::Source::NowPlaying }, { "RecentSong", HideoutReadout::Source::RecentSong }, { "SongsPlayed", HideoutReadout::Source::SongsPlayed }, { "FullCombos", HideoutReadout::Source::FullCombos }, { "GigsPlayed", HideoutReadout::Source::GigsPlayed }, { "LessonsPassed", HideoutReadout::Source::LessonsPassed }, { "Wishlist", HideoutReadout::Source::Wishlist }, { "NextGoal", HideoutReadout::Source::NextGoal }, { "BandName", HideoutReadout::Source::BandName }, { "Clock", HideoutReadout::Source::Clock } } )

ME_REFLECT_BEGIN( HideoutReadout )
    ME_FIELD( Show ).Tooltip( "What the TextRenderer on this entity says: the radio's song, a recent song, a count, a wishlist line, the next goal, the band's name or the time" );
    ME_FIELD( Line ).Range( 0, 64 ).Tooltip( "RecentSong: how many songs back. Wishlist: which item, when Item is empty" );
    ME_FIELD( Item ).Tooltip( "Wishlist: the item's id" );
    ME_FIELD( Prefix ).Tooltip( "Text before the value" );
    ME_FIELD( MaxLetters ).Range( 0, 200 ).Tooltip( "Cut longer text to this many letters; 0 for no limit" );
    ME_FIELD( Upper ).Tooltip( "In capitals" );
    ME_FIELD( Scroll ).Range( 0.f, 2.f ).Tooltip( "NowPlaying: seconds a letter, scrolling a long title through MaxLetters; 0 cuts it instead" );
ME_REFLECT_END()

ME_REFLECT_BEGIN( HideoutView )
    ME_FIELD( FieldOfView ).Unit( Reflection::Unit::Degrees ).Range( 10.f, 120.f ).Tooltip( "The overview's vertical field of view. The camera looks along local +Z" );
    ME_FIELD( IntroEye ).Unit( Reflection::Unit::Meters ).Tooltip( "The first time the menu opens in a session, the camera starts here and comes to the overview. All zero: no intro" );
    ME_FIELD( IntroTarget ).Unit( Reflection::Unit::Meters ).Tooltip( "What the camera looks at as the intro starts" );
ME_REFLECT_END()

ME_REFLECT_BEGIN( HideoutZone )
    ME_FIELD( Zone ).Tooltip( "The menu category's zone this view is for (Assets/UI/FrontEnd.json: play, collection, arcade, band, settings). The camera looks along local +Z" );
    ME_FIELD( FieldOfView ).Unit( Reflection::Unit::Degrees ).Range( 10.f, 120.f ).Tooltip( "Vertical field of view while the zone's category is highlighted or open" );
ME_REFLECT_END()


HideoutStation::HideoutStation()
    : Component( "HideoutStation" )
{
}


void HideoutStation::Init()
{
}


HideoutItemSlot::HideoutItemSlot()
    : Component( "HideoutItemSlot" )
{
}


void HideoutItemSlot::Init()
{
}


HideoutMotion::HideoutMotion()
    : Component( "HideoutMotion" )
{
}


void HideoutMotion::Init()
{
}


HideoutDrummer::HideoutDrummer()
    : Component( "HideoutDrummer" )
{
}


void HideoutDrummer::Init()
{
}


HideoutMember::HideoutMember()
    : Component( "HideoutMember" )
{
}


void HideoutMember::Init()
{
}


HideoutSpeaker::HideoutSpeaker()
    : Component( "HideoutSpeaker" )
{
}


void HideoutSpeaker::Init()
{
}


HideoutBandName::HideoutBandName()
    : Component( "HideoutBandName" )
{
}


void HideoutBandName::Init()
{
}


HideoutView::HideoutView()
    : Component( "HideoutView" )
{
}


void HideoutView::Init()
{
}


HideoutZone::HideoutZone()
    : Component( "HideoutZone" )
{
}


void HideoutZone::Init()
{
}


HideoutWhen::HideoutWhen()
    : Component( "HideoutWhen" )
{
}


void HideoutWhen::Init()
{
}


bool HideoutWhen::MatchesProgress( const Progression& inProgression, const PlayerProfile& inProfile ) const
{
    bool reached = false;
    if( Show == When::Member )
    {
        BandRoster::Member member;
        reached = BandRoster::Find( Id, inProgression, inProfile, member )
            && ( Candidate.empty() || ( member.Candidate && member.Candidate->Id == Candidate ) );
    }
    else if( Show == When::Gig )
    {
        reached = inProfile.CompletedGigs.count( Id ) != 0;
    }
    else if( Show == When::Story )
    {
        if( const ProgressionStorySet* set = inProgression.FindStorySet( Id ) )
        {
            if( Songs <= 0 )
            {
                reached = inProgression.StoryPassed( *set, inProfile );
            }
            else
            {
                int beaten = 0;
                for( int song = 0; song < static_cast<int>( set->Songs.size() ); ++song )
                {
                    if( Progression::StorySongBeaten( *set, song, inProfile ) ) ++beaten;
                }
                reached = beaten >= Songs;
            }
        }
    }
    return reached != Invert;
}


HideoutReadout::HideoutReadout()
    : Component( "HideoutReadout" )
{
}


void HideoutReadout::Init()
{
}


HideoutRecords::HideoutRecords()
    : Component( "HideoutRecords" )
{
}


void HideoutRecords::Init()
{
}
