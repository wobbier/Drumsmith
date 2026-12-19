#include <doctest/doctest.h>
#include "CoreGame/CustomTrackDefineTest.h"
#include "CoreGame/TrackList.h"
#include "Editor/PadBindings.h"
#include "JSON.h"
#include "MidiFile.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <tuple>

// The reduced drum charts (Easy / Medium / Hard), practice mode's assist samples (EVENTS 24-26)
// and Beatles: Rock Band's member tracks (RINGO / PAUL / GEORGE).

namespace
{
    // A 120 BPM, 480 ticks a beat file (480 ticks is half a second), written and read back as the
    // importer reads charts.
    struct ImportMidi
    {
        smf::MidiFile Midi;

        ImportMidi()
        {
            Midi.absoluteTicks();
            Midi.setTicksPerQuarterNote( 480 );
            Midi.addTempo( 0, 0, 120.0 );
            Midi.addTimeSignature( 0, 0, 4, 4 );
        }

        int AddPart( const std::string& inName )
        {
            const int track = Midi.addTrack();
            Midi.addTrackName( track, 0, inName );
            return track;
        }

        void Hold( int inTrack, int inKey, int inOn, int inOff, int inVelocity = 100 )
        {
            Midi.addNoteOn( inTrack, inOn, 0, inKey, inVelocity );
            Midi.addNoteOff( inTrack, inOff, 0, inKey );
        }

        void Hit( int inTrack, int inKey, int inTick, int inVelocity = 100 )
        {
            Hold( inTrack, inKey, inTick, inTick + 60, inVelocity );
        }

        void Sysex( int inTrack, int inTick, int inDifficulty, int inCode, int inOn )
        {
            std::vector<smf::uchar> sysex = { 0xF0, 'P', 'S', 0x00, 0x00, static_cast<smf::uchar>( inDifficulty ), static_cast<smf::uchar>( inCode ), static_cast<smf::uchar>( inOn ), 0xF7 };
            Midi.addEvent( inTrack, inTick, sysex );
        }

        // Drumsmith's own stroke phrase: F0 7D 'D' 'S' <difficulty> <gem> <code> <on> F7.
        void Stroke( int inTrack, int inTick, int inDifficulty, int inGem, int inCode, int inOn )
        {
            std::vector<smf::uchar> sysex = { 0xF0, 0x7D, 'D', 'S', static_cast<smf::uchar>( inDifficulty ), static_cast<smf::uchar>( inGem ), static_cast<smf::uchar>( inCode ), static_cast<smf::uchar>( inOn ), 0xF7 };
            Midi.addEvent( inTrack, inTick, sysex );
        }

        void Write( std::ostream& outStream )
        {
            Midi.sortTracks();
            Midi.write( outStream );
        }

        void Read( smf::MidiFile& outRead )
        {
            std::stringstream file;
            Write( file );
            REQUIRE( outRead.read( file ) );
            outRead.doTimeAnalysis();
        }
    };


    std::vector<std::pair<float, PadId>> Pads( const std::vector<NoteData>& inNotes )
    {
        std::vector<std::pair<float, PadId>> pads;
        for( const NoteData& note : inNotes )
        {
            pads.push_back( { note.m_triggerTime, note.m_editorLane } );
        }
        std::sort( pads.begin(), pads.end() );
        return pads;
    }


    NoteData Note( float inTime, PadId inPad, uint8_t inVelocity = 100, Articulation inStroke = Articulation::Normal )
    {
        NoteData note;
        note.m_triggerTime = inTime;
        note.m_editorLane = inPad;
        note.m_noteName = PadUtils::GetPadId( inPad );
        note.m_velocity = inVelocity;
        note.m_articulation = inStroke;
        return note;
    }
}


TEST_CASE( "MIDI import: each difficulty reads its own PART DRUMS gems" )
{
    ImportMidi midi;
    const int drums = midi.AddPart( "PART DRUMS" );
    // A blue tom marker over 1.0-1.5 s counts for every difficulty.
    midi.Hold( drums, 111, 960, 1440 );
    // Expert at 0.5 s: double kick, kick, snare, the hi-hat pedal; at 1.0 s a blue (a tom).
    for( int key : { 95, 96, 97, 102 } ) midi.Hit( drums, key, 480 );
    midi.Hit( drums, 99, 960 );
    // Hard: kick and green at 0.5 s (green is a crash on a pro chart), blue at 1.0 s; 83 and 89
    // are outside its five gems.
    for( int key : { 84, 88, 83, 89 } ) midi.Hit( drums, key, 480 );
    midi.Hit( drums, 87, 960 );
    // Medium: a yellow at 0.5 s under an every-difficulty open hi-hat phrase.
    midi.Sysex( drums, 480, 0xFF, 5, 1 );
    midi.Sysex( drums, 600, 0xFF, 5, 0 );
    midi.Hit( drums, 74, 480 );
    // Easy: a snare under an Easy rimshot, and a kick; Expert's snare at the same tick stays plain.
    midi.Sysex( drums, 1920, 0, 7, 1 );
    midi.Sysex( drums, 2000, 0, 7, 0 );
    midi.Hit( drums, 61, 1920 );
    midi.Hit( drums, 97, 1920 );
    midi.Hit( drums, 60, 2400, 127 );
    smf::MidiFile read;
    midi.Read( read );

    const std::vector<NoteData> expert = CustomTrackDefineTest::ReadMidiDrumChart( read, drums, true, ChartDifficulty::Expert );
    const std::vector<NoteData> hard = CustomTrackDefineTest::ReadMidiDrumChart( read, drums, true, ChartDifficulty::Hard );
    const std::vector<NoteData> medium = CustomTrackDefineTest::ReadMidiDrumChart( read, drums, true, ChartDifficulty::Medium );
    const std::vector<NoteData> easy = CustomTrackDefineTest::ReadMidiDrumChart( read, drums, true, ChartDifficulty::Easy );

    REQUIRE( expert.size() == 6 );
    CHECK( std::count_if( expert.begin(), expert.end(), []( const NoteData& n ) { return n.m_secondPedal; } ) == 1 );
    CHECK( std::all_of( expert.begin(), expert.end(), []( const NoteData& n ) { return n.m_articulation == Articulation::Normal; } ) );

    const auto hardPads = Pads( hard );
    REQUIRE( hardPads.size() == 3 );
    CHECK( hardPads[0] == std::make_pair( 0.5f, PadId::Bass ) );
    CHECK( hardPads[1] == std::make_pair( 0.5f, PadId::Crash1 ) );
    CHECK( hardPads[2] == std::make_pair( 1.0f, PadId::MidTom ) );
    CHECK( std::none_of( hard.begin(), hard.end(), []( const NoteData& n ) { return n.m_secondPedal; } ) );

    REQUIRE( medium.size() == 1 );
    CHECK( medium[0].m_editorLane == PadId::OpenHiHat );

    const auto easyPads = Pads( easy );
    REQUIRE( easyPads.size() == 2 );
    CHECK( easyPads[0] == std::make_pair( 2.0f, PadId::Snare ) );
    CHECK( easyPads[1] == std::make_pair( 2.5f, PadId::Bass ) );
    const auto easySnare = std::find_if( easy.begin(), easy.end(), []( const NoteData& n ) { return n.m_editorLane == PadId::Snare; } );
    CHECK( easySnare->m_articulation == Articulation::Rim );
    CHECK( easySnare->m_noteName == "snare1" );

    SUBCASE( "without pro drums or tom markers the reduced cymbal lanes are toms" )
    {
        // The tom marker above makes that chart pro whatever song.ini says; this one has none.
        ImportMidi plainMidi;
        const int part = plainMidi.AddPart( "PART DRUMS" );
        plainMidi.Hit( part, 86, 480 );
        plainMidi.Hit( part, 88, 960 );
        smf::MidiFile plainRead;
        plainMidi.Read( plainRead );
        const auto plain = Pads( CustomTrackDefineTest::ReadMidiDrumChart( plainRead, part, false, ChartDifficulty::Hard ) );
        REQUIRE( plain.size() == 2 );
        CHECK( plain[0].second == PadId::HighTom );
        CHECK( plain[1].second == PadId::FloorTom );
        const auto pro = Pads( CustomTrackDefineTest::ReadMidiDrumChart( plainRead, part, true, ChartDifficulty::Hard ) );
        CHECK( pro[0].second == PadId::ClosedHiHat );
    }

    SUBCASE( "a bad track or difficulty reads nothing" )
    {
        CHECK( CustomTrackDefineTest::ReadMidiDrumChart( read, 99, true, ChartDifficulty::Easy ).empty() );
        CHECK( CustomTrackDefineTest::ReadMidiDrumChart( read, drums, true, ChartDifficulty::Count ).empty() );
    }
}


TEST_CASE( "MIDI import: Drumsmith's stroke phrases name crash 2, splash, china, bell and cross-stick" )
{
    ImportMidi midi;
    const int drums = midi.AddPart( "PART DRUMS" );
    const auto stroke = [&]( int inTick, int inGem, int inCode, int inDifficulty = 3 ) {
        midi.Stroke( drums, inTick, inDifficulty, inGem, inCode, 1 );
        midi.Stroke( drums, inTick + 1, inDifficulty, inGem, inCode, 0 );
    };
    // 0.5 s: green under crash 2, blue beside it plain (a phrase names one gem only).
    stroke( 480, 4, 1 );
    midi.Hit( drums, 100, 480 );
    midi.Hit( drums, 99, 480 );
    // 1.0 s: green under splash. 1.5 s: blue under china.
    stroke( 960, 4, 2 );
    midi.Hit( drums, 100, 960 );
    stroke( 1440, 3, 3 );
    midi.Hit( drums, 99, 1440 );
    // 2.0 s: blue under bell (the ride's bell), green under crash 2 and bell.
    stroke( 1920, 3, 4 );
    stroke( 1920, 4, 4 );
    stroke( 1920, 4, 1 );
    midi.Hit( drums, 99, 1920 );
    midi.Hit( drums, 100, 1920 );
    // 2.5 s: a snare under cross-stick and a Phase Shift rimshot: the cross-stick wins.
    stroke( 2400, 1, 5 );
    midi.Sysex( drums, 2400, 3, 7, 1 );
    midi.Sysex( drums, 2430, 3, 7, 0 );
    midi.Hit( drums, 97, 2400 );
    // 3.0 s: a yellow cymbal under splash.
    stroke( 2880, 2, 2 );
    midi.Hit( drums, 98, 2880 );
    // 3.5 s: a green under a tom marker is the floor tom, whatever the phrase says.
    stroke( 3360, 4, 1 );
    midi.Hold( drums, 112, 3360, 3400 );
    midi.Hit( drums, 100, 3360 );
    // 4.0 s: a Hard-only crash 2: Expert's green there stays crash 1, Hard's is crash 2.
    stroke( 3840, 4, 1, 2 );
    midi.Hit( drums, 100, 3840 );
    midi.Hit( drums, 88, 3840 );
    // 4.5 s: a flam marker (109) over a snare: one plain snare.
    midi.Hold( drums, 109, 4320, 4330 );
    midi.Hit( drums, 97, 4320 );
    smf::MidiFile read;
    midi.Read( read );

    std::vector<NoteData> expert = CustomTrackDefineTest::ReadMidiDrumChart( read, drums, true, ChartDifficulty::Expert );
    std::sort( expert.begin(), expert.end(), []( const NoteData& a, const NoteData& b ) { return a.m_triggerTime != b.m_triggerTime ? a.m_triggerTime < b.m_triggerTime : a.m_editorLane < b.m_editorLane; } );
    const std::vector<std::tuple<float, PadId, Articulation>> wanted = {
        { 0.5f, PadId::Ride, Articulation::Normal }, { 0.5f, PadId::Crash2, Articulation::Normal },
        { 1.0f, PadId::Splash, Articulation::Normal },
        { 1.5f, PadId::China, Articulation::Normal },
        { 2.0f, PadId::Ride, Articulation::Bell }, { 2.0f, PadId::Crash2, Articulation::Bell },
        { 2.5f, PadId::Snare, Articulation::CrossStick },
        { 3.0f, PadId::Splash, Articulation::Normal },
        { 3.5f, PadId::FloorTom, Articulation::Normal },
        { 4.0f, PadId::Crash1, Articulation::Normal },
        { 4.5f, PadId::Snare, Articulation::Normal },
    };
    REQUIRE( expert.size() == wanted.size() );
    for( size_t i = 0; i < wanted.size(); ++i )
    {
        CAPTURE( i );
        CHECK( expert[i].m_triggerTime == std::get<0>( wanted[i] ) );
        CHECK( expert[i].m_editorLane == std::get<1>( wanted[i] ) );
        CHECK( expert[i].m_articulation == std::get<2>( wanted[i] ) );
        CHECK( expert[i].m_noteName == PadUtils::GetPadId( std::get<1>( wanted[i] ) ) );
    }

    const auto hard = Pads( CustomTrackDefineTest::ReadMidiDrumChart( read, drums, true, ChartDifficulty::Hard ) );
    REQUIRE( hard.size() == 1 );
    CHECK( hard[0] == std::make_pair( 4.0f, PadId::Crash2 ) );

    SUBCASE( "a chart that is not pro reads its cymbal gems as toms, phrase or not" )
    {
        ImportMidi plainMidi;
        const int part = plainMidi.AddPart( "PART DRUMS" );
        plainMidi.Stroke( part, 480, 3, 4, 1, 1 );
        plainMidi.Stroke( part, 481, 3, 4, 1, 0 );
        plainMidi.Hit( part, 100, 480 );
        smf::MidiFile plainRead;
        plainMidi.Read( plainRead );
        const auto plain = Pads( CustomTrackDefineTest::ReadMidiDrumChart( plainRead, part, false, ChartDifficulty::Expert ) );
        REQUIRE( plain.size() == 1 );
        CHECK( plain[0].second == PadId::FloorTom );
    }
}


TEST_CASE( "Pad stand-ins: an unbound crash 2, splash or china plays on the crash" )
{
    std::array<bool, PadId::COUNT> bound;
    bound.fill( true );
    const std::vector<std::pair<uint32_t, PadId>> notes = {
        { 500, PadId::Crash2 }, { 1000, PadId::Splash }, { 1500, PadId::China },
        { 2000, PadId::Crash1 }, { 2000, PadId::China },     // the crash already has a note here
        { 2500, PadId::Splash }, { 2500, PadId::China },     // two stand-ins on one millisecond
        { 3000, PadId::Snare }, { 3000, PadId::Ride },
    };

    SUBCASE( "a kit that binds the pads plays every note on its own pad" )
    {
        const std::vector<PadId> played = PadStandIn::PlayedPads( notes, bound );
        REQUIRE( played.size() == notes.size() );
        for( size_t i = 0; i < notes.size(); ++i )
        {
            CHECK( played[i] == notes[i].second );
        }
    }

    SUBCASE( "unbound pads land in the crash lane, or are dropped where the crash has a note" )
    {
        bound[PadId::Crash2] = bound[PadId::Splash] = bound[PadId::China] = false;
        const std::vector<PadId> played = PadStandIn::PlayedPads( notes, bound );
        const std::vector<PadId> wanted = { PadId::Crash1, PadId::Crash1, PadId::Crash1, PadId::Crash1, PadId::Invalid, PadId::Crash1, PadId::Invalid, PadId::Snare, PadId::Ride };
        CHECK( played == wanted );
    }

    SUBCASE( "only the unbound pad moves" )
    {
        bound[PadId::China] = false;
        const std::vector<PadId> played = PadStandIn::PlayedPads( notes, bound );
        CHECK( played[0] == PadId::Crash2 );
        CHECK( played[1] == PadId::Splash );
        CHECK( played[2] == PadId::Crash1 );
        CHECK( played[4] == PadId::Invalid );
        CHECK( played[5] == PadId::Splash );
        CHECK( played[6] == PadId::Crash1 );
    }

    SUBCASE( "pads with no stand-in keep their notes unbound" )
    {
        bound.fill( false );
        const std::vector<PadId> played = PadStandIn::PlayedPads( { { 0, PadId::Snare }, { 0, PadId::HiHatPedal } }, bound );
        CHECK( played == std::vector<PadId>{ PadId::Snare, PadId::HiHatPedal } );
    }
}


TEST_CASE( "Pad bindings: a pad is bound by a key, its main note or a further note" )
{
    PadMappingStorage& storage = PadMappingStorage::GetInstance();
    const PadDefinition saved = storage.mappedPads[PadId::China];
    PadDefinition& china = storage.mappedPads[PadId::China];
    china.keyboardBinding = 0;
    china.midiBinding = 0;
    china.extraMidi.clear();
    CHECK_FALSE( storage.IsBound( PadId::China ) );
    CHECK_FALSE( storage.BoundPads()[PadId::China] );
    china.extraMidi.push_back( { 52, Articulation::Normal } );
    CHECK( storage.IsBound( PadId::China ) );
    china.extraMidi.clear();
    china.midiBinding = 51;
    CHECK( storage.IsBound( PadId::China ) );
    china.midiBinding = 0;
    china.keyboardBinding = 12;
    CHECK( storage.BoundPads()[PadId::China] );
    CHECK_FALSE( storage.IsBound( PadId::Invalid ) );
    storage.mappedPads[PadId::China] = saved;
}


TEST_CASE( "song.ini: Windows line endings and blank numbers read the same on every platform" )
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "drumsmith_song_ini_test";
    std::filesystem::create_directories( folder );
    const std::filesystem::path ini = folder / "song.ini";
    {
        // Binary, so the carriage returns reach the file on Windows too.
        std::ofstream file( ini, std::ios::binary );
        file << "[song]\r\nname = Everlong\r\nartist = Foo Fighters\r\nyear = \r\npro_drums = True\r\nsong_length = 261930\r\npreview_start_time = \r\n";
    }
    const LegacySongMetaData read = CustomTrackDefineTest::GetInstance().readSongMetaData( ini.string() );
    CHECK( read.m_name == " Everlong" );
    CHECK( read.m_artist == " Foo Fighters" );
    CHECK( read.m_proDrums );
    CHECK( read.m_songLength == 261930 );
    CHECK( read.m_previewStartTime == -1 );
    std::filesystem::remove_all( folder );
}


TEST_CASE( "song.ini: the section in any case, trailing spaces, and pro_drums as True or 1 (ME-357)" )
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "drumsmith_song_ini_flags_test";
    std::filesystem::create_directories( folder );
    const std::filesystem::path ini = folder / "song.ini";
    const auto read = [&ini]( const std::string& inText ) {
        {
            std::ofstream file( ini, std::ios::binary );
            file << inText;
        }
        return CustomTrackDefineTest::GetInstance().readSongMetaData( ini.string() );
    };
    // Three bundled charts say "1"; a hand-edited file may shout its section or trail spaces.
    CHECK( read( "[Song]  \r\nname = A\r\npro_drums = 1\r\n" ).m_proDrums );
    CHECK( read( "[SONG]\nname = A\npro_drums = true  \n" ).m_proDrums );
    CHECK( read( "[song]\npro_drums=True\n" ).m_proDrums );
    CHECK_FALSE( read( "[song]\npro_drums = False\n" ).m_proDrums );
    CHECK_FALSE( read( "[song]\npro_drums = 0\n" ).m_proDrums );
    CHECK_FALSE( read( "[song]\nname = A\n" ).m_proDrums );
    const LegacySongMetaData padded = read( "[SONG]\r\nname = Everlong   \r\nyear = 1997 (remaster)\r\nsong_length = soon\r\n" );
    CHECK( padded.m_name == " Everlong" );
    CHECK( padded.m_year == " 1997 (remaster)" );
    CHECK( padded.m_songLength == 0 );
    std::filesystem::remove_all( folder );
}


TEST_CASE( "MIDI import: a disco flip swaps red and yellow for the difficulty whose mix says so (ME-350)" )
{
    ImportMidi midi;
    const int drums = midi.AddPart( "PART DRUMS" );
    // Expert flips over 1.0-2.0 s; Easy's mix at the same tick does not. A yellow tom marker
    // lies over the flip's second half.
    midi.Midi.addText( drums, 0, "[mix 3 drums2]" );
    midi.Midi.addText( drums, 960, "[mix 3 drums2d]" );
    midi.Midi.addText( drums, 960, "[mix 0 drums2easy]" );
    midi.Midi.addText( drums, 1920, "[mix 3 drums2]" );
    midi.Hold( drums, 110, 1440, 1920 );
    for( int tick : { 480, 960, 1440, 1920 } )
    {
        midi.Hit( drums, 97, tick );      // Expert red
        midi.Hit( drums, 98, tick + 120 ); // Expert yellow
    }
    midi.Hit( drums, 61, 960 );           // Easy red
    midi.Hit( drums, 62, 1080 );          // Easy yellow
    // An open hi-hat phrase over one flipped red gem.
    midi.Sysex( drums, 1440, 3, 5, 1 );
    midi.Sysex( drums, 1500, 3, 5, 0 );
    smf::MidiFile read;
    midi.Read( read );

    const auto expert = Pads( CustomTrackDefineTest::ReadMidiDrumChart( read, drums, true, ChartDifficulty::Expert ) );
    REQUIRE( expert.size() == 8 );
    CHECK( expert[0].second == PadId::Snare );         // 0.5 s, before the flip
    CHECK( expert[1].second == PadId::ClosedHiHat );
    CHECK( expert[2].second == PadId::ClosedHiHat );   // 1.0 s, flipped: red is the hi-hat
    CHECK( expert[3].second == PadId::Snare );         // and yellow the snare
    CHECK( expert[4].second == PadId::OpenHiHat );     // 1.5 s, flipped red under the open phrase
    CHECK( expert[5].second == PadId::Snare );         // flipped yellow, tom marker or not
    CHECK( expert[6].second == PadId::Snare );         // 2.0 s, the flip is over
    CHECK( expert[7].second == PadId::ClosedHiHat );

    const auto easy = Pads( CustomTrackDefineTest::ReadMidiDrumChart( read, drums, true, ChartDifficulty::Easy ) );
    REQUIRE( easy.size() == 2 );
    CHECK( easy[0].second == PadId::Snare );
    CHECK( easy[1].second == PadId::ClosedHiHat );

    SUBCASE( "dnoflip is a mix without the swap" )
    {
        ImportMidi plain;
        const int part = plain.AddPart( "PART DRUMS" );
        plain.Midi.addText( part, 0, "[mix 3 drums3dnoflip]" );
        plain.Hit( part, 97, 480 );
        plain.Hit( part, 98, 600 );
        smf::MidiFile plainRead;
        plain.Read( plainRead );
        const auto notes = Pads( CustomTrackDefineTest::ReadMidiDrumChart( plainRead, part, true, ChartDifficulty::Expert ) );
        REQUIRE( notes.size() == 2 );
        CHECK( notes[0].second == PadId::Snare );
        CHECK( notes[1].second == PadId::ClosedHiHat );
    }
}


TEST_CASE( "MIDI import: the stage drummer's open hi-hat spans, crash chokes and percussion note (ME-359)" )
{
    ImportMidi midi;
    const int drums = midi.AddPart( "PART DRUMS" );
    midi.Hit( drums, 96, 480 );
    midi.Hold( drums, 25, 480, 1440 );   // the pedal up from 0.5 s to 1.5 s
    midi.Hit( drums, 31, 960 );          // right hand on the hi-hat, inside it
    midi.Hit( drums, 32, 1200 );         // percussion: the kit has none
    midi.Hit( drums, 40, 1920 );         // crash 1 choke
    midi.Hit( drums, 41, 2400 );         // crash 2 choke
    smf::MidiFile read;
    midi.Read( read );

    const VenueData venue = CustomTrackDefineTest::ReadMidiVenue( read );
    REQUIRE( venue.m_hiHatOpen.size() == 1 );
    CHECK( venue.m_hiHatOpen[0].m_start == doctest::Approx( 0.5f ) );
    CHECK( venue.m_hiHatOpen[0].m_end == doctest::Approx( 1.5f ) );
    REQUIRE( venue.m_drumHits.size() == 3 );
    CHECK( venue.m_drumHits[0].m_piece == VenueData::DrumPiece::HiHat );
    CHECK( venue.m_drumHits[1].m_piece == VenueData::DrumPiece::Crash1 );
    CHECK( venue.m_drumHits[1].m_limb == VenueData::Limb::RightHand );
    CHECK_FALSE( venue.m_drumHits[1].m_soft );
    CHECK( venue.m_drumHits[2].m_piece == VenueData::DrumPiece::Crash2 );
    CHECK( venue.m_drumHits[2].m_limb == VenueData::Limb::RightHand );
    CHECK_FALSE( venue.m_drumHits[2].m_soft );

    // The spans survive NoteData.txt.
    json saved;
    venue.Save( saved );
    VenueData loaded;
    loaded.Load( saved );
    REQUIRE( loaded.m_hiHatOpen.size() == 1 );
    CHECK( loaded.m_hiHatOpen[0].m_end == doctest::Approx( 1.5f ) );
}


TEST_CASE( "Track data: a song made of stems alone plays its bass as the main track" )
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "drumsmith_main_track_test";
    std::filesystem::remove_all( folder );
    std::filesystem::create_directories( folder );
    for( const char* name : { "bass.ogg", "drums.ogg", "guitar.ogg", "vocals.ogg" } )
    {
        std::ofstream( folder / name ) << "x";
    }
    TrackData track;
    track.SetDirectory( folder.string() + "/" );

    SUBCASE( "a folder converted before stems-only songs got a main track names none" )
    {
        track.OnLoadTrackData( json{ { "TrackFileName", "" } } );
        CHECK( track.m_trackFileName == "bass.ogg" );
        CHECK( track.m_trackSourcePath == folder.string() + "//bass.ogg" );
    }
    SUBCASE( "a named track that is not there is replaced too" )
    {
        track.OnLoadTrackData( json{ { "TrackFileName", "bass.opus" } } );
        CHECK( track.m_trackFileName == "bass.ogg" );
    }
    SUBCASE( "song.ogg wins when there is one, and a track that is there is kept" )
    {
        std::ofstream( folder / "song.ogg" ) << "x";
        track.OnLoadTrackData( json{ { "TrackFileName", "" } } );
        CHECK( track.m_trackFileName == "song.ogg" );
        track.OnLoadTrackData( json{ { "TrackFileName", "guitar.ogg" } } );
        CHECK( track.m_trackFileName == "guitar.ogg" );
    }
    std::filesystem::remove_all( folder );
}


TEST_CASE( "Track data: NotesFor falls back to Expert when a difficulty has no chart" )
{
    TrackData track;
    track.m_noteData = { Note( 1.f, PadId::Bass ), Note( 1.5f, PadId::Snare ) };
    CHECK( track.HasDifficulty( ChartDifficulty::Expert ) );
    for( ChartDifficulty difficulty : { ChartDifficulty::Easy, ChartDifficulty::Medium, ChartDifficulty::Hard, ChartDifficulty::Count } )
    {
        CHECK_FALSE( track.HasDifficulty( difficulty ) );
        CHECK( &track.NotesFor( difficulty ) == &track.m_noteData );
    }
    track.m_reducedNotes[static_cast<int>( ChartDifficulty::Medium )] = { Note( 1.f, PadId::Bass ) };
    CHECK( track.HasDifficulty( ChartDifficulty::Medium ) );
    CHECK( track.NotesFor( ChartDifficulty::Medium ).size() == 1 );
    CHECK( &track.NotesFor( ChartDifficulty::Easy ) == &track.m_noteData );
    CHECK( &track.NotesFor( ChartDifficulty::Expert ) == &track.m_noteData );

    ChartDifficulty parsed = ChartDifficulty::Expert;
    CHECK( ChartDifficulties::Parse( "easy", parsed ) );
    CHECK( parsed == ChartDifficulty::Easy );
    CHECK( ChartDifficulties::Parse( "HARD", parsed ) );
    CHECK( parsed == ChartDifficulty::Hard );
    CHECK_FALSE( ChartDifficulties::Parse( "expert+", parsed ) );
    CHECK( parsed == ChartDifficulty::Hard );
    CHECK( std::string( ChartDifficulties::Name( ChartDifficulty::Medium ) ) == "Medium" );
}


TEST_CASE( "Track data: reduced charts and assist samples survive NoteData.txt" )
{
    TrackData track;
    track.m_noteData = { Note( 1.f, PadId::Bass ) };
    // Out of order on purpose, the ghost snare twice (saved once); one accented rimshot.
    track.m_reducedNotes[static_cast<int>( ChartDifficulty::Hard )] = { Note( 2.f, PadId::Snare, 30 ), Note( 1.f, PadId::Bass ),
        Note( 1.f, PadId::Crash1, 127, Articulation::Rim ), Note( 2.f, PadId::Snare, 30 ) };
    track.m_reducedNotes[static_cast<int>( ChartDifficulty::Easy )] = { Note( 1.f, PadId::Bass ) };
    track.m_practiceAssist[static_cast<int>( TrackData::AssistSample::HiHat )] = { 0.75f, 0.25f };
    track.m_practiceAssist[static_cast<int>( TrackData::AssistSample::Kick )] = { 0.25f };
    json saved;
    track.OnSaveNoteData( saved );
    CHECK( saved.contains( "EasyNotes" ) );
    CHECK_FALSE( saved.contains( "MediumNotes" ) );
    REQUIRE( saved["HardNotes"].size() == 3 );
    // Compact rows: [time, pad], with the velocity and stroke only when they aren't the default.
    CHECK( saved["HardNotes"][0].size() == 2 );
    CHECK( saved["HardNotes"][0][1] == "bass1" );
    CHECK( saved["HardNotes"][1].size() == 4 );
    CHECK( saved["HardNotes"][2].size() == 3 );
    CHECK( saved["PracticeAssist"]["HiHat"].size() == 2 );
    CHECK_FALSE( saved["PracticeAssist"].contains( "Snare" ) );

    TrackData loaded;
    loaded.OnLoadNoteData( saved );
    CHECK( loaded.m_noteData.size() == 1 );
    const std::vector<NoteData>& hard = loaded.m_reducedNotes[static_cast<int>( ChartDifficulty::Hard )];
    REQUIRE( hard.size() == 3 );
    CHECK( hard[0].m_editorLane == PadId::Bass );
    CHECK( hard[0].m_noteName == "bass1" );
    CHECK( hard[0].m_velocity == 100 );
    CHECK( hard[1].m_editorLane == PadId::Crash1 );
    CHECK( hard[1].m_velocity == 127 );
    CHECK( hard[1].m_articulation == Articulation::Rim );
    CHECK( hard[2].m_triggerTime == doctest::Approx( 2.f ) );
    CHECK( hard[2].m_triggerTimeMS == 2000u );
    CHECK( hard[2].m_velocity == 30 );
    CHECK( loaded.m_reducedNotes[static_cast<int>( ChartDifficulty::Easy )].size() == 1 );
    CHECK( loaded.m_reducedNotes[static_cast<int>( ChartDifficulty::Medium )].empty() );
    const std::vector<float>& hiHat = loaded.m_practiceAssist[static_cast<int>( TrackData::AssistSample::HiHat )];
    REQUIRE( hiHat.size() == 2 );
    CHECK( hiHat[0] == doctest::Approx( 0.25f ) );
    CHECK( loaded.m_practiceAssist[static_cast<int>( TrackData::AssistSample::Kick )].size() == 1 );
    CHECK( loaded.m_practiceAssist[static_cast<int>( TrackData::AssistSample::Snare )].empty() );

    SUBCASE( "an older file is Expert only, and loading it drops what was there" )
    {
        json old = saved;
        old.erase( "EasyNotes" );
        old.erase( "HardNotes" );
        old.erase( "PracticeAssist" );
        loaded.OnLoadNoteData( old );
        CHECK( loaded.m_noteData.size() == 1 );
        for( ChartDifficulty difficulty : { ChartDifficulty::Easy, ChartDifficulty::Medium, ChartDifficulty::Hard } )
        {
            CHECK_FALSE( loaded.HasDifficulty( difficulty ) );
            CHECK( &loaded.NotesFor( difficulty ) == &loaded.m_noteData );
        }
        for( const std::vector<float>& times : loaded.m_practiceAssist )
        {
            CHECK( times.empty() );
        }
    }

    SUBCASE( "rows with an unknown pad or the wrong shape are skipped" )
    {
        json odd = saved;
        odd["MediumNotes"] = json::array( { json::array( { 1.0, "cowbell" } ), json::array( { 1.0 } ), json::array( { "x", "bass1" } ), json::array( { 1.5, "tom1" } ) } );
        odd["PracticeAssist"]["Snare"] = json::array( { 1.0, "x" } );
        loaded.OnLoadNoteData( odd );
        const std::vector<NoteData>& medium = loaded.m_reducedNotes[static_cast<int>( ChartDifficulty::Medium )];
        REQUIRE( medium.size() == 1 );
        CHECK( medium[0].m_editorLane == PadId::HighTom );
        CHECK( loaded.m_practiceAssist[static_cast<int>( TrackData::AssistSample::Snare )].size() == 1 );
    }

    SUBCASE( "a chart with none writes none" )
    {
        TrackData plain;
        plain.m_noteData = { Note( 1.f, PadId::Bass ) };
        json bare;
        plain.OnSaveNoteData( bare );
        CHECK_FALSE( bare.contains( "EasyNotes" ) );
        CHECK_FALSE( bare.contains( "HardNotes" ) );
        CHECK_FALSE( bare.contains( "PracticeAssist" ) );
    }
}


TEST_CASE( "MIDI import: EVENTS notes 24-26 are practice mode's kick, snare and hi-hat samples" )
{
    ImportMidi midi;
    const int events = midi.AddPart( "EVENTS" );
    midi.Hit( events, 24, 480 );
    midi.Hit( events, 25, 960 );
    midi.Hit( events, 26, 480 );
    midi.Hit( events, 26, 720 );
    midi.Hit( events, 23, 480 );   // not an assist sample
    midi.Hit( events, 27, 480 );
    // A drum part's 24-26 are the drummer's animation, not samples.
    const int drums = midi.AddPart( "PART DRUMS" );
    midi.Hit( drums, 24, 1440 );
    midi.Hit( drums, 96, 1440 );
    smf::MidiFile read;
    midi.Read( read );

    TrackData chart;
    chart.m_practiceAssist[0] = { 9.f };
    CustomTrackDefineTest::ReadMidiPracticeAssist( read, chart );
    const auto& kick = chart.m_practiceAssist[static_cast<int>( TrackData::AssistSample::Kick )];
    const auto& snare = chart.m_practiceAssist[static_cast<int>( TrackData::AssistSample::Snare )];
    const auto& hiHat = chart.m_practiceAssist[static_cast<int>( TrackData::AssistSample::HiHat )];
    REQUIRE( kick.size() == 1 );
    CHECK( kick[0] == doctest::Approx( 0.5f ) );
    REQUIRE( snare.size() == 1 );
    CHECK( snare[0] == doctest::Approx( 1.f ) );
    REQUIRE( hiHat.size() == 2 );
    CHECK( hiHat[1] == doctest::Approx( 0.75f ) );

    SUBCASE( "no EVENTS track, no samples" )
    {
        ImportMidi bare;
        const int part = bare.AddPart( "PART DRUMS" );
        bare.Hit( part, 24, 480 );
        smf::MidiFile file;
        bare.Read( file );
        CustomTrackDefineTest::ReadMidiPracticeAssist( file, chart );
        for( const std::vector<float>& times : chart.m_practiceAssist )
        {
            CHECK( times.empty() );
        }
    }
}


TEST_CASE( "MIDI import: Beatles member tracks stand in for the PART tracks' animation" )
{
    ImportMidi midi;
    const int drums = midi.AddPart( "PART DRUMS" );
    midi.Hit( drums, 96, 480 );
    const int ringo = midi.AddPart( "RINGO" );
    midi.Hit( ringo, 24, 480 );                    // kick
    midi.Hit( ringo, 27, 960 );                    // right hand on the snare
    midi.Hold( ringo, 25, 480, 1440 );             // the hi-hat held open: not a stroke
    midi.Hit( ringo, 52, 960 );                    // above the map
    const int paul = midi.AddPart( "PAUL" );
    midi.Hold( paul, 43, 0, 960 );
    midi.Hold( paul, 45, 960, 1920 );
    midi.Hit( paul, 98, 480 );                     // not a fret
    const int george = midi.AddPart( "GEORGE" );
    midi.Hold( george, 50, 480, 960 );
    const int john = midi.AddPart( "JOHN" );
    midi.Hold( john, 42, 0, 960 );
    smf::MidiFile read;
    midi.Read( read );

    const VenueData venue = CustomTrackDefineTest::ReadMidiVenue( read );
    REQUIRE( venue.m_drumHits.size() == 2 );
    CHECK( venue.m_drumHits[0].m_time == doctest::Approx( 0.5f ) );
    CHECK( venue.m_drumHits[0].m_piece == VenueData::DrumPiece::Kick );
    CHECK( venue.m_drumHits[0].m_limb == VenueData::Limb::RightFoot );
    CHECK( venue.m_drumHits[1].m_piece == VenueData::DrumPiece::Snare );
    CHECK( venue.m_drumHits[1].m_limb == VenueData::Limb::RightHand );
    REQUIRE( venue.m_hiHatOpen.size() == 1 );
    CHECK( venue.m_hiHatOpen[0].m_start == doctest::Approx( 0.5f ) );
    CHECK( venue.m_hiHatOpen[0].m_end == doctest::Approx( 1.5f ) );
    REQUIRE( venue.m_bassFrets.size() == 2 );
    CHECK( venue.m_bassFrets[0].m_member == 3 );
    CHECK( venue.m_bassFrets[1].m_start == doctest::Approx( 1.f ) );
    CHECK( venue.m_bassFrets[1].m_member == 5 );
    // JOHN plays rhythm guitar, which the band has no one for: GEORGE's frets only.
    REQUIRE( venue.m_guitarFrets.size() == 1 );
    CHECK( venue.m_guitarFrets[0].m_member == 10 );

    SUBCASE( "the PART tracks' own animation wins" )
    {
        ImportMidi both;
        const int part = both.AddPart( "PART DRUMS" );
        both.Hit( part, 31, 240 );
        const int guitar = both.AddPart( "PART GUITAR" );
        both.Hit( guitar, 41, 240 );
        const int r = both.AddPart( "RINGO" );
        both.Hit( r, 24, 480 );
        const int g = both.AddPart( "GEORGE" );
        both.Hit( g, 50, 480 );
        const int p = both.AddPart( "PAUL" );
        both.Hit( p, 43, 480 );
        smf::MidiFile file;
        both.Read( file );
        const VenueData own = CustomTrackDefineTest::ReadMidiVenue( file );
        REQUIRE( own.m_drumHits.size() == 1 );
        CHECK( own.m_drumHits[0].m_piece == VenueData::DrumPiece::HiHat );
        REQUIRE( own.m_guitarFrets.size() == 1 );
        CHECK( own.m_guitarFrets[0].m_member == 1 );
        // PART BASS has no frets here: PAUL's stand in.
        CHECK( own.m_bassFrets.size() == 1 );
    }

    SUBCASE( "a chart without them has none" )
    {
        ImportMidi plain;
        const int part = plain.AddPart( "PART DRUMS" );
        plain.Hit( part, 96, 480 );
        smf::MidiFile file;
        plain.Read( file );
        const VenueData none = CustomTrackDefineTest::ReadMidiVenue( file );
        CHECK( none.m_drumHits.empty() );
        CHECK( none.m_guitarFrets.empty() );
        CHECK( none.m_bassFrets.empty() );
    }
}


TEST_CASE( "MIDI import: ParseMidi fills the reduced charts and assist samples, and a re-convert replaces them" )
{
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "drumsmith_chart_import_test";
    fs::remove_all( folder );
    fs::create_directories( folder );
    const auto writeChart = [&folder]( bool inReduced ) {
        ImportMidi midi;
        const int drums = midi.AddPart( "PART DRUMS" );
        midi.Hit( drums, 96, 480 );
        midi.Hit( drums, 97, 960 );
        if( inReduced )
        {
            midi.Hit( drums, 84, 480 );
            midi.Hit( drums, 61, 960 );
            const int events = midi.AddPart( "EVENTS" );
            midi.Hit( events, 26, 480 );
        }
        std::ofstream file( folder / "notes.mid", std::ios::binary );
        midi.Write( file );
    };
    writeChart( true );
    Path path( folder.generic_string() );
    LegacySongMetaData legacy;
    TrackData chart;
    REQUIRE( CustomTrackDefineTest::GetInstance().ParseMidi( path, chart, legacy ) );
    CHECK( chart.m_noteData.size() == 2 );
    CHECK( chart.m_reducedNotes[static_cast<int>( ChartDifficulty::Hard )].size() == 1 );
    CHECK( chart.m_reducedNotes[static_cast<int>( ChartDifficulty::Easy )].size() == 1 );
    CHECK_FALSE( chart.HasDifficulty( ChartDifficulty::Medium ) );
    CHECK( chart.m_practiceAssist[static_cast<int>( TrackData::AssistSample::HiHat )].size() == 1 );

    writeChart( false );
    REQUIRE( CustomTrackDefineTest::GetInstance().ParseMidi( path, chart, legacy ) );
    CHECK( chart.m_noteData.size() == 2 );
    for( ChartDifficulty difficulty : { ChartDifficulty::Easy, ChartDifficulty::Medium, ChartDifficulty::Hard } )
    {
        CHECK_FALSE( chart.HasDifficulty( difficulty ) );
    }
    CHECK( chart.m_practiceAssist[static_cast<int>( TrackData::AssistSample::HiHat )].empty() );
    fs::remove_all( folder );
}
