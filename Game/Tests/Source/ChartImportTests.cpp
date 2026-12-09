#include <doctest/doctest.h>
#include "CoreGame/CustomTrackDefineTest.h"
#include "CoreGame/TrackList.h"
#include "JSON.h"
#include "MidiFile.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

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
