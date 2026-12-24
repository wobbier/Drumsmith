#include <doctest/doctest.h>
#include "CoreGame/BeatGrid.h"
#include "CoreGame/CustomTrackDefineTest.h"
#include "CoreGame/TrackList.h"
#include "Venue/Band.h"
#include "Venue/VenueShow.h"
#include "JSON.h"
#include "MidiFile.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    // A chart with something in every list the files carry.
    TrackData FullTrack()
    {
        TrackData track;
        NoteData kick;
        kick.m_editorLane = PadId::Bass;
        kick.m_noteName = PadUtils::GetPadId( PadId::Bass );
        kick.m_triggerTime = 1.f;
        NoteData snare;
        snare.m_editorLane = PadId::Snare;
        snare.m_noteName = PadUtils::GetPadId( PadId::Snare );
        snare.m_triggerTime = 1.5f;
        snare.m_velocity = 30;
        snare.m_articulation = Articulation::Rim;
        track.m_noteData = { kick, snare };
        track.m_beats = { { 0.f, true }, { 0.5f, false }, { 1.f, false }, { 1.5f, false }, { 2.f, true } };
        track.m_starPower = { { 1.f, 2.f, 0 } };
        track.m_drumFills = { { 3.f, 4.f, 0 } };
        track.m_drumSolos = { { 5.f, 9.f, 0 } };
        track.m_bigRockEndings = { { 10.f, 20.f, 0 } };
        track.m_drumRolls = { { 6.f, 6.5f, 0 } };
        track.m_drumDoubleRolls = { { 7.f, 8.f, 0 } };
        track.m_authored = true;

        VenueData& venue = track.m_venue;
        const std::vector<TimedCueData> cues = { { 0.5f, "a" }, { 2.5f, "b" } };
        const std::vector<VenueData::SpanData> spans = { { 1.f, 2.f, 0 } };
        venue.m_lighting = cues;
        venue.m_keyframes = { { 1.f, VenueData::Keyframe::Previous } };
        venue.m_fog = { { 1.f, true }, { 2.f, false } };
        venue.m_bonusFx = { 3.f };
        venue.m_spotlights = { { 1.f, 2.f, 3 } };
        venue.m_sections = cues;
        venue.m_story = cues;
        venue.m_crowd = cues;
        venue.m_cameras = cues;
        venue.m_mvCameras = cues;
        venue.m_postFx = cues;
        venue.m_mvPostFx = cues;
        venue.m_singalong = { { 1.f, 2.f, 2 } };
        for( auto& states : venue.m_bandStates ) states = cues;
        venue.m_drumHits = { { 1.f, VenueData::Limb::LeftFoot, VenueData::DrumPiece::Kick, true } };
        venue.m_guitarStrums = { 1.f, 2.f };
        venue.m_bassStrums = { 1.f };
        venue.m_keysStrums = { 2.f };
        venue.m_vocalNotes = spans;
        venue.m_guitarFrets = { { 1.f, 1.f, 7 } };
        venue.m_bassFrets = { { 2.f, 2.f, 3 } };
        venue.m_guitarSolos = spans;
        venue.m_guitarOpenNotes = { { 1.f, 1.25f, VenueData::Guitar } };
        venue.m_bassOpenNotes = { { 2.f, 2.5f, VenueData::Bass }, { 3.f, 3.f, VenueData::Bass } };
        venue.m_keysLeftHand = { { 1.f, 2.f, 0 }, { 1.f, 2.f, 7 } };
        venue.m_keysRightHand = { { 1.5f, 1.75f, 24 } };
        venue.m_lyrics = cues;
        venue.m_vocalPhrases = spans;
        venue.m_vocalPercussion = { 4.f };
        venue.m_vocalCues = cues;
        for( auto& notes : venue.m_harmonyNotes ) notes = spans;
        for( auto& lyrics : venue.m_harmonyLyrics ) lyrics = cues;
        venue.m_guitarMaps = cues;
        venue.m_bassMaps = cues;
        venue.m_songEvents = cues;
        return track;
    }
}


TEST_CASE( "TrackData: a chart with every list survives save, load, save" )
{
    TrackData track = FullTrack();
    json first;
    track.OnSaveNoteData( first );

    TrackData loaded;
    loaded.OnLoadNoteData( first );
    json second;
    loaded.OnSaveNoteData( second );

    CHECK( first == second );
    CHECK( loaded.m_authored );
    REQUIRE( loaded.m_starPower.size() == 1 );
    CHECK( loaded.m_starPower[0].m_end == doctest::Approx( 2.f ) );
    REQUIRE( loaded.m_drumFills.size() == 1 );
    REQUIRE( loaded.m_drumSolos.size() == 1 );
    REQUIRE( loaded.m_bigRockEndings.size() == 1 );
    CHECK( loaded.m_bigRockEndings[0].m_start == doctest::Approx( 10.f ) );
    REQUIRE( loaded.m_drumRolls.size() == 1 );
    CHECK( loaded.m_drumRolls[0].m_end == doctest::Approx( 6.5f ) );
    REQUIRE( loaded.m_drumDoubleRolls.size() == 1 );
    CHECK( loaded.m_drumDoubleRolls[0].m_start == doctest::Approx( 7.f ) );
    REQUIRE( loaded.m_noteData.size() == 2 );
    CHECK( loaded.m_noteData[1].m_velocity == 30 );
    CHECK( loaded.m_noteData[1].m_articulation == Articulation::Rim );
    CHECK( loaded.m_venue.m_spotlights[0].m_slot == 3 );
    REQUIRE( loaded.m_venue.m_bassOpenNotes.size() == 2 );
    CHECK( loaded.m_venue.m_bassOpenNotes[0].m_end == doctest::Approx( 2.5f ) );
    CHECK( loaded.m_venue.m_bassOpenNotes[0].m_member == VenueData::Bass );
    REQUIRE( loaded.m_venue.m_guitarOpenNotes.size() == 1 );
    CHECK( loaded.m_venue.m_guitarOpenNotes[0].m_member == VenueData::Guitar );
    REQUIRE( loaded.m_venue.m_keysLeftHand.size() == 2 );
    CHECK( loaded.m_venue.m_keysLeftHand[1].m_member == 7 );
    REQUIRE( loaded.m_venue.m_keysRightHand.size() == 1 );
    CHECK( loaded.m_venue.m_keysRightHand[0].m_member == 24 );
    CHECK( loaded.m_venue.m_keysRightHand[0].m_end == doctest::Approx( 1.75f ) );
}


TEST_CASE( "TrackData: a chart from before drum phrases loads with none, and saves no new keys" )
{
    json old;
    old["Notes"].push_back( { { "EditorLane", 1 }, { "NoteName", PadUtils::GetPadId( PadId::Snare ) }, { "TriggerTime", 2.0 }, { "TriggerTimeMS", 2000 } } );
    TrackData track;
    track.OnLoadNoteData( old );
    CHECK( track.m_noteData.size() == 1 );
    CHECK( track.m_starPower.empty() );
    CHECK( track.m_bigRockEndings.empty() );
    CHECK( track.m_drumRolls.empty() );
    CHECK( track.m_drumDoubleRolls.empty() );
    CHECK_FALSE( track.m_authored );

    json saved;
    track.OnSaveNoteData( saved );
    CHECK_FALSE( saved.contains( "StarPower" ) );
    CHECK_FALSE( saved.contains( "DrumFills" ) );
    CHECK_FALSE( saved.contains( "DrumSolos" ) );
    CHECK_FALSE( saved.contains( "BigRockEndings" ) );
    CHECK_FALSE( saved.contains( "DrumRolls" ) );
    CHECK_FALSE( saved.contains( "DrumDoubleRolls" ) );
    CHECK_FALSE( saved.contains( "Authored" ) );
}


TEST_CASE( "TrackData: notes placed without a millisecond stamp are not merged on save" )
{
    TrackData track;
    for( float time : { 1.f, 2.f, 3.f } )
    {
        NoteData note;
        note.m_editorLane = PadId::Snare;
        note.m_noteName = PadUtils::GetPadId( PadId::Snare );
        note.m_triggerTime = time;
        track.m_noteData.push_back( note );
    }
    json saved;
    track.OnSaveNoteData( saved );
    CHECK( saved["Notes"].size() == 3 );
}


TEST_CASE( "MIDI import: star power, drum solos and fills come from PART DRUMS" )
{
    smf::MidiFile midi;
    midi.absoluteTicks();
    midi.setTicksPerQuarterNote( 480 );
    const int track = midi.addTrack();
    midi.addTempo( 0, 0, 120.0 );
    midi.addTrackName( track, 0, "PART DRUMS" );
    // 120 BPM: 480 ticks is half a second.
    midi.addNoteOn( track, 960, 0, 116, 100 );
    midi.addNoteOff( track, 1920, 0, 116 );
    midi.addNoteOn( track, 1920, 0, 103, 100 );
    midi.addNoteOff( track, 3840, 0, 103 );
    for( int key = 120; key <= 124; ++key )
    {
        midi.addNoteOn( track, 4800, 0, key, 100 );
        midi.addNoteOff( track, 5760, 0, key );
    }
    midi.sortTracks();
    // Through the file format, as the importer reads charts (events learn their track on read).
    std::stringstream file;
    midi.write( file );
    smf::MidiFile read;
    REQUIRE( read.read( file ) );
    read.doTimeAnalysis();

    TrackData chart;
    chart.m_starPower = { { 9.f, 10.f, 0 } };
    CustomTrackDefineTest::ReadMidiDrumPhrases( read, track, chart );

    REQUIRE( chart.m_starPower.size() == 1 );
    CHECK( chart.m_starPower[0].m_start == doctest::Approx( 1.0 ) );
    CHECK( chart.m_starPower[0].m_end == doctest::Approx( 2.0 ) );
    REQUIRE( chart.m_drumSolos.size() == 1 );
    CHECK( chart.m_drumSolos[0].m_start == doctest::Approx( 2.0 ) );
    CHECK( chart.m_drumSolos[0].m_end == doctest::Approx( 4.0 ) );
    REQUIRE( chart.m_drumFills.size() == 1 );
    CHECK( chart.m_drumFills[0].m_start == doctest::Approx( 5.0 ) );
    CHECK( chart.m_drumFills[0].m_end == doctest::Approx( 6.0 ) );
}


namespace
{
    // A 120 BPM, 480 ticks a beat file (480 ticks is half a second), written and read back as the
    // importer reads charts.
    struct PhraseMidi
    {
        smf::MidiFile Midi;
        int Drums = -1;

        PhraseMidi()
        {
            Midi.absoluteTicks();
            Midi.setTicksPerQuarterNote( 480 );
            Midi.addTempo( 0, 0, 120.0 );
            Drums = AddPart( "PART DRUMS" );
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

        TrackData Import( bool inSort = true )
        {
            if( inSort )
            {
                Midi.sortTracks();
            }
            std::stringstream file;
            Midi.write( file );
            smf::MidiFile read;
            REQUIRE( read.read( file ) );
            read.doTimeAnalysis();
            TrackData chart;
            CustomTrackDefineTest::ReadMidiDrumPhrases( read, Drums, chart );
            return chart;
        }
    };
}


TEST_CASE( "MIDI import: phrase edges (back to back, never closed, staggered fill notes)" )
{
    PhraseMidi midi;
    // Two star power phrases that touch at 1.0 s, and one that never ends.
    midi.Hold( midi.Drums, 116, 0, 960 );
    midi.Hold( midi.Drums, 116, 960, 1920 );
    midi.Midi.addNoteOn( midi.Drums, 7680, 0, 116, 100 );
    // A fill whose five notes start and end a little apart is one fill, from the first on to the
    // last off; a fill held on one of the five alone counts too.
    midi.Hold( midi.Drums, 120, 2400, 2800 );
    for( int key = 121; key <= 124; ++key )
    {
        midi.Hold( midi.Drums, key, 2410, 2880 );
    }
    midi.Hold( midi.Drums, 124, 3840, 4320 );
    // A roll that never ends is no roll.
    midi.Midi.addNoteOn( midi.Drums, 4800, 0, 126, 100 );
    TrackData chart = midi.Import();

    REQUIRE( chart.m_starPower.size() == 2 );
    CHECK( chart.m_starPower[0].m_start == doctest::Approx( 0.0 ) );
    CHECK( chart.m_starPower[0].m_end == doctest::Approx( 1.0 ) );
    CHECK( chart.m_starPower[1].m_start == doctest::Approx( 1.0 ) );
    CHECK( chart.m_starPower[1].m_end == doctest::Approx( 2.0 ) );
    REQUIRE( chart.m_drumFills.size() == 2 );
    CHECK( chart.m_drumFills[0].m_start == doctest::Approx( 2.5 ) );
    CHECK( chart.m_drumFills[0].m_end == doctest::Approx( 3.0 ) );
    CHECK( chart.m_drumFills[1].m_start == doctest::Approx( 4.0 ) );
    CHECK( chart.m_drumFills[1].m_end == doctest::Approx( 4.5 ) );
    CHECK( chart.m_bigRockEndings.empty() );
    CHECK( chart.m_drumRolls.empty() );
}


TEST_CASE( "MIDI import: the fill at [coda] is the big rock ending; 126 and 127 are roll lanes" )
{
    PhraseMidi midi;
    const int events = midi.AddPart( "EVENTS" );
    // A section named after the coda is not the [coda] event.
    midi.Midi.addText( events, 0, "[prc_coda]" );
    midi.Midi.addText( events, 4800, "[coda]\t" );
    midi.Hold( midi.Drums, 116, 0, 480 );
    for( int key = 120; key <= 124; ++key )
    {
        midi.Hold( midi.Drums, key, 960, 1440 );
        // Exported a tick early: still held at [coda], so it is the ending.
        midi.Hold( midi.Drums, key, 4799, 9600 );
    }
    // A single-lane roll, and a two-lane one with Clone Hero's "Hard too" velocity (still Expert).
    midi.Hold( midi.Drums, 126, 1920, 2400 );
    midi.Hold( midi.Drums, 127, 2880, 3840, 45 );
    TrackData chart = midi.Import();

    REQUIRE( chart.m_drumFills.size() == 1 );
    CHECK( chart.m_drumFills[0].m_start == doctest::Approx( 1.0 ) );
    REQUIRE( chart.m_bigRockEndings.size() == 1 );
    CHECK( chart.m_bigRockEndings[0].m_start == doctest::Approx( 5.0 ).epsilon( 0.001 ) );
    CHECK( chart.m_bigRockEndings[0].m_end == doctest::Approx( 10.0 ) );
    REQUIRE( chart.m_drumRolls.size() == 1 );
    CHECK( chart.m_drumRolls[0].m_start == doctest::Approx( 2.0 ) );
    CHECK( chart.m_drumRolls[0].m_end == doctest::Approx( 2.5 ) );
    REQUIRE( chart.m_drumDoubleRolls.size() == 1 );
    CHECK( chart.m_drumDoubleRolls[0].m_start == doctest::Approx( 3.0 ) );
    CHECK( chart.m_drumDoubleRolls[0].m_end == doctest::Approx( 4.0 ) );
    CHECK( chart.m_starPower.size() == 1 );

    // The imported lists survive the chart's own file.
    json saved;
    chart.OnSaveNoteData( saved );
    CHECK( saved["BigRockEndings"].size() == 1 );
    CHECK( saved["DrumRolls"].size() == 1 );
    CHECK( saved["DrumDoubleRolls"].size() == 1 );
    TrackData loaded;
    loaded.OnLoadNoteData( saved );
    REQUIRE( loaded.m_bigRockEndings.size() == 1 );
    CHECK( loaded.m_bigRockEndings[0].m_end == doctest::Approx( 10.0 ) );
    CHECK( loaded.m_drumFills.size() == 1 );
    CHECK( loaded.m_drumRolls.size() == 1 );
    CHECK( loaded.m_drumDoubleRolls.size() == 1 );
}


TEST_CASE( "MIDI import: without [coda], the drum fill under the other parts' 120-124 is the big rock ending" )
{
    PhraseMidi midi;
    const int guitar = midi.AddPart( "PART GUITAR" );
    for( int key = 120; key <= 124; ++key )
    {
        midi.Hold( guitar, key, 4800, 9600 );
        midi.Hold( midi.Drums, key, 960, 1440 );
        midi.Hold( midi.Drums, key, 4800, 9600 );
    }
    TrackData chart = midi.Import();

    REQUIRE( chart.m_drumFills.size() == 1 );
    CHECK( chart.m_drumFills[0].m_end == doctest::Approx( 1.5 ) );
    REQUIRE( chart.m_bigRockEndings.size() == 1 );
    CHECK( chart.m_bigRockEndings[0].m_start == doctest::Approx( 5.0 ) );
}


TEST_CASE( "MIDI import: spans back to back survive a file that presses before it releases at the same tick" )
{
    PhraseMidi midi;
    // Written in this order, unsorted: at 960 the next roll and fill start before the last end.
    midi.Midi.addNoteOn( midi.Drums, 0, 0, 126, 100 );
    for( int key = 120; key <= 124; ++key ) midi.Midi.addNoteOn( midi.Drums, 0, 0, key, 100 );
    midi.Midi.addNoteOn( midi.Drums, 960, 0, 126, 100 );
    for( int key = 120; key <= 124; ++key ) midi.Midi.addNoteOn( midi.Drums, 960, 0, key, 100 );
    midi.Midi.addNoteOff( midi.Drums, 960, 0, 126 );
    for( int key = 120; key <= 124; ++key ) midi.Midi.addNoteOff( midi.Drums, 960, 0, key );
    midi.Midi.addNoteOff( midi.Drums, 1920, 0, 126 );
    for( int key = 120; key <= 124; ++key ) midi.Midi.addNoteOff( midi.Drums, 1920, 0, key );
    TrackData chart = midi.Import( false );

    REQUIRE( chart.m_drumRolls.size() == 2 );
    CHECK( chart.m_drumRolls[0].m_end == doctest::Approx( 1.0 ) );
    CHECK( chart.m_drumRolls[1].m_start == doctest::Approx( 1.0 ) );
    CHECK( chart.m_drumRolls[1].m_end == doctest::Approx( 2.0 ) );
    REQUIRE( chart.m_drumFills.size() == 2 );
    CHECK( chart.m_drumFills[1].m_start == doctest::Approx( 1.0 ) );
    CHECK( chart.m_drumFills[1].m_end == doctest::Approx( 2.0 ) );
}


TEST_CASE( "MIDI import: note 102 in PART DRUMS is the hi-hat pedal, beside Rock Band's gems" )
{
    smf::MidiFile midi;
    midi.absoluteTicks();
    midi.setTicksPerQuarterNote( 480 );
    const int track = midi.addTrack();
    midi.addTempo( 0, 0, 120.0 );
    midi.addTrackName( track, 0, "PART DRUMS" );
    // 120 BPM: 480 ticks is half a second. A crash with the foot under it, the foot alone, then
    // a five-lane chart's orange gem (101), which is not a pad here.
    const std::vector<std::pair<int, int>> notes = { { 960, 100 }, { 960, 102 }, { 1440, 102 }, { 1920, 101 }, { 1920, 97 } };
    for( const auto& [tick, key] : notes )
    {
        midi.addNoteOn( track, tick, 0, key, 100 );
        midi.addNoteOff( track, tick + 60, 0, key );
    }
    midi.sortTracks();
    std::stringstream file;
    midi.write( file );
    smf::MidiFile read;
    REQUIRE( read.read( file ) );
    read.doTimeAnalysis();

    TrackData chart;
    CustomTrackDefineTest::ReadMidiDrumNotes( read, track, true, chart );

    std::vector<std::pair<float, PadId>> found;
    for( const NoteData& note : chart.m_noteData )
    {
        found.push_back( { note.m_triggerTime, note.m_editorLane } );
    }
    std::sort( found.begin(), found.end() );
    REQUIRE( found.size() == 4 );
    CHECK( chart.m_noteCount == 4 );
    CHECK( found[0].first == doctest::Approx( 1.0 ) );
    CHECK( found[0].second == PadId::Crash1 );
    CHECK( found[1].first == doctest::Approx( 1.0 ) );
    CHECK( found[1].second == PadId::HiHatPedal );
    CHECK( found[2].first == doctest::Approx( 1.5 ) );
    CHECK( found[2].second == PadId::HiHatPedal );
    CHECK( found[3].second == PadId::Snare );

    // The pedal's notes survive the chart's own files.
    json saved;
    chart.OnSaveNoteData( saved );
    TrackData loaded;
    loaded.OnLoadNoteData( saved );
    int pedals = 0;
    for( const NoteData& note : loaded.m_noteData )
    {
        pedals += note.m_editorLane == PadId::HiHatPedal ? 1 : 0;
    }
    CHECK( pedals == 2 );
}


TEST_CASE( "MIDI import: Phase Shift SysEx phrases open the hi-hat, put it under the foot, and rim the snare" )
{
    smf::MidiFile midi;
    midi.absoluteTicks();
    midi.setTicksPerQuarterNote( 480 );
    const int track = midi.addTrack();
    midi.addTempo( 0, 0, 120.0 );
    midi.addTrackName( track, 0, "PART DRUMS" );
    const auto phrase = [&]( int inTick, int inDifficulty, int inCode, int inOn ) {
        std::vector<smf::uchar> sysex = { 0xF0, 'P', 'S', 0x00, 0x00, static_cast<smf::uchar>( inDifficulty ), static_cast<smf::uchar>( inCode ), static_cast<smf::uchar>( inOn ), 0xF7 };
        midi.addEvent( track, inTick, sysex );
    };
    // 120 BPM: 480 ticks is half a second. Yellow gems at 0.5 s (open, a one-tick phrase like the
    // bundled chart's), 1.0 s (sizzle), 1.5 s (pedal), 2.0 s (the open phrase ends on it, so it is
    // not covered) and 2.5 s (a Hard-only phrase, not Expert). Snares at 3.0 s (rimshot) and 3.5 s.
    phrase( 480, 3, 5, 1 );
    phrase( 481, 3, 5, 0 );
    phrase( 960, 0xFF, 8, 1 );
    phrase( 961, 0xFF, 8, 0 );
    phrase( 1440, 3, 6, 1 );
    phrase( 1441, 3, 6, 0 );
    phrase( 1900, 3, 5, 1 );
    phrase( 1920, 3, 5, 0 );
    phrase( 2400, 2, 5, 1 );
    phrase( 2401, 2, 5, 0 );
    phrase( 2880, 3, 7, 1 );
    phrase( 2881, 3, 7, 0 );
    const std::vector<std::pair<int, int>> notes = { { 480, 98 }, { 960, 98 }, { 1440, 98 }, { 1920, 98 }, { 2400, 98 }, { 2880, 97 }, { 3360, 97 } };
    for( const auto& [tick, key] : notes )
    {
        midi.addNoteOn( track, tick, 0, key, 100 );
        midi.addNoteOff( track, tick + 60, 0, key );
    }
    midi.sortTracks();
    std::stringstream file;
    midi.write( file );
    smf::MidiFile read;
    REQUIRE( read.read( file ) );
    read.doTimeAnalysis();

    // Not pro: a yellow gem with no hi-hat phrase is a tom.
    TrackData chart;
    CustomTrackDefineTest::ReadMidiDrumNotes( read, track, false, chart );
    std::sort( chart.m_noteData.begin(), chart.m_noteData.end(), []( const NoteData& a, const NoteData& b ) { return a.m_triggerTime < b.m_triggerTime; } );
    REQUIRE( chart.m_noteData.size() == 7 );
    CHECK( chart.m_noteData[0].m_editorLane == PadId::OpenHiHat );
    CHECK( chart.m_noteData[1].m_editorLane == PadId::OpenHiHat );
    CHECK( chart.m_noteData[2].m_editorLane == PadId::HiHatPedal );
    CHECK( chart.m_noteData[3].m_editorLane == PadId::HighTom );
    CHECK( chart.m_noteData[4].m_editorLane == PadId::HighTom );
    CHECK( chart.m_noteData[5].m_editorLane == PadId::Snare );
    CHECK( chart.m_noteData[5].m_articulation == Articulation::Rim );
    CHECK( chart.m_noteData[6].m_articulation == Articulation::Normal );

    // Pro: the uncovered yellow gems are the closed hi-hat.
    TrackData pro;
    CustomTrackDefineTest::ReadMidiDrumNotes( read, track, true, pro );
    std::sort( pro.m_noteData.begin(), pro.m_noteData.end(), []( const NoteData& a, const NoteData& b ) { return a.m_triggerTime < b.m_triggerTime; } );
    REQUIRE( pro.m_noteData.size() == 7 );
    CHECK( pro.m_noteData[0].m_editorLane == PadId::OpenHiHat );
    CHECK( pro.m_noteData[3].m_editorLane == PadId::ClosedHiHat );
    CHECK( pro.m_noteData[4].m_editorLane == PadId::ClosedHiHat );

    // The rimshot survives the chart's own files.
    json saved;
    chart.OnSaveNoteData( saved );
    TrackData loaded;
    loaded.OnLoadNoteData( saved );
    int rims = 0;
    for( const NoteData& note : loaded.m_noteData )
    {
        rims += note.m_articulation == Articulation::Rim ? 1 : 0;
    }
    CHECK( rims == 1 );
}


TEST_CASE( "BeatGrid: a long intro can start two bars before any drum hit" )
{
    TrackData chart;
    chart.m_bpm = 120.f;
    CHECK( BeatGrid::DrumStart( chart ) == 0.0 );
    chart.m_noteData.resize( 2 );
    chart.m_noteData[0].m_triggerTime = 30.f;
    chart.m_noteData[1].m_triggerTime = 4.f;
    CHECK( BeatGrid::DrumStart( chart ) == 0.0 );
    chart.m_noteData[1].m_triggerTime = 20.f;
    CHECK( BeatGrid::DrumStart( chart ) == doctest::Approx( 16.0 ) );
    // The first playable downbeat is rounded slightly earlier in the map.
    chart.m_beats = { { 12.f, true }, { 15.f, true }, { 17.5f, true }, { 19.9999f, true } };
    CHECK( BeatGrid::DrumStart( chart ) == doctest::Approx( 15.0 ) );
    // Even on a fast chart leave enough time to read the notes.
    chart.m_beats = BeatGrid::Generate( 240.f, 4, 0, 32 );
    CHECK( BeatGrid::DrumStart( chart ) == doctest::Approx( 17.0 ) );
}


TEST_CASE( "BeatGrid: snapping follows a tempo change" )
{
    // Two beats at 120 BPM, then beats a second apart.
    const std::vector<BeatData> beats = { { 0.f, true }, { 0.5f, false }, { 1.f, false }, { 2.f, false }, { 3.f, true } };
    CHECK( BeatGrid::Snap( beats, 120.f, 0.3, 1 ) == doctest::Approx( 0.5 ) );
    CHECK( BeatGrid::Snap( beats, 120.f, 0.3, 2 ) == doctest::Approx( 0.25 ) );
    CHECK( BeatGrid::Snap( beats, 120.f, 1.6, 2 ) == doctest::Approx( 1.5 ) );
    CHECK( BeatGrid::Snap( beats, 120.f, 2.2, 4 ) == doctest::Approx( 2.25 ) );
    // Past the map, the last tempo carries on.
    CHECK( BeatGrid::Snap( beats, 120.f, 4.4, 2 ) == doctest::Approx( 4.5 ) );
    CHECK( BeatGrid::TimeOfBeat( beats, 120.f, BeatGrid::BeatOfTime( beats, 120.f, 1.37 ) ) == doctest::Approx( 1.37 ) );
}


TEST_CASE( "BeatGrid: without a tempo map the grid is the BPM in 4/4" )
{
    const std::vector<BeatData> none;
    CHECK( BeatGrid::Snap( none, 120.f, 0.74, 1 ) == doctest::Approx( 0.5 ) );
    CHECK( BeatGrid::Snap( none, 120.f, 0.74, 2 ) == doctest::Approx( 0.75 ) );

    std::vector<BeatGrid::Line> lines;
    BeatGrid::GridLines( none, 120.f, 0.0, 2.0, 2, lines );
    REQUIRE( lines.size() == 9 );
    CHECK( lines[0].Level == 0 );
    CHECK( lines[1].Level == 2 );
    CHECK( lines[2].Level == 1 );
    CHECK( lines[8].Level == 0 );

    const std::vector<BeatData> made = BeatGrid::Generate( 60.f, 3, 1.0, 5.0 );
    REQUIRE( made.size() == 5 );
    CHECK( made[0].m_measure );
    CHECK_FALSE( made[1].m_measure );
    CHECK( made[3].m_measure );
}


TEST_CASE( "Story cues: a chart's own Story cue moves a set's moment, the rest keep the set's cue" )
{
    VenueData venue;
    venue.m_sections = { { 20.f, "verse_1" }, { 60.f, "chorus_1" } };
    // The set says the chorus; nothing in the chart says otherwise.
    CHECK( VenueShow::StoryMomentTime( venue, { "loading" }, "section:chorus_1", 200.0, 5.0, 190.0 ) == doctest::Approx( 60.0 ) );
    CHECK( VenueShow::StoryCueTime( venue, "section:chorus_1+2.5", 200.0, 5.0, 190.0 ) == doctest::Approx( 62.5 ) );
    CHECK( VenueShow::StoryCueTime( venue, "section:bre|at:0.5", 200.0, 5.0, 190.0 ) == doctest::Approx( 100.0 ) );
    // The Track Editor's Story track has it somewhere else: any of the moment's flags names it.
    venue.m_story = { { 71.5f, "loading" } };
    CHECK( VenueShow::StoryMomentTime( venue, { "band_ghost", "loading" }, "section:chorus_1", 200.0, 5.0, 190.0 ) == doctest::Approx( 71.5 ) );
    CHECK( VenueShow::StoryMomentTime( venue, { "defib" }, "last_note+0.5", 200.0, 5.0, 190.0 ) == doctest::Approx( 190.5 ) );
}


TEST_CASE( "VenueShow: a story track's sum is its speed added up, so a rushed clock never jumps" )
{
    // rush_100 at 10 s, turning to rush_300 by 20 s, held after.
    const std::vector<std::pair<double, float>> keys = { { 10.0, 100.f }, { 20.0, 300.f } };
    // Held at its first value before the first key, at its last after the last.
    CHECK( VenueShow::StoryTrackSumOf( keys, 0.0, 10.0 ) == doctest::Approx( 1000.0 ) );
    CHECK( VenueShow::StoryTrackSumOf( keys, 20.0, 25.0 ) == doctest::Approx( 1500.0 ) );
    // Between two keys it is the mean of its ends over the stretch.
    CHECK( VenueShow::StoryTrackSumOf( keys, 10.0, 20.0 ) == doctest::Approx( 2000.0 ) );
    CHECK( VenueShow::StoryTrackSumOf( keys, 10.0, 15.0 ) == doctest::Approx( 750.0 ) );
    // Whole or in pieces, the same: where a clock has got to does not depend on how it was asked.
    const double whole = VenueShow::StoryTrackSumOf( keys, 3.0, 27.0 );
    double pieces = 0.0;
    for( double at = 3.0; at < 27.0 - 1e-9; at += 0.4 )
    {
        pieces += VenueShow::StoryTrackSumOf( keys, at, std::min( at + 0.4, 27.0 ) );
    }
    CHECK( pieces == doctest::Approx( whole ) );
    // Nothing backwards, and nothing from no keys.
    CHECK( VenueShow::StoryTrackSumOf( keys, 20.0, 10.0 ) == 0.0 );
    CHECK( VenueShow::StoryTrackSumOf( {}, 0.0, 10.0 ) == 0.0 );
}


TEST_CASE( "TrackVerify: a complete song is clean" )
{
    TrackData track;
    track.m_trackName = "Song";
    track.m_artistName = "Artist";
    track.m_albumName = "Album";
    track.m_genre = "Rock";
    track.m_dlcSource = "rb2";
    track.m_year = 2001;
    track.m_bpm = 120;
    track.m_duration = 200.f;
    track.m_noteCount = 900;
    track.m_trackFileName = "song.ogg";
    track.m_albumArtFilename = "album.png";
    const std::vector<std::string> files = { "song.ogg", "drums_1.ogg", "album.png", "NoteData.txt", "TrackData.txt" };
    CHECK( TrackVerify::Check( track, files ).m_issues.empty() );
    CHECK( TrackVerify::Check( track, files ).Worst() == -1 );

    SUBCASE( "a click stem that plays is an error, one that doesn't a warning" )
    {
        track.m_trackFileName = "click.ogg";
        std::vector<std::string> withClick = files;
        withClick.push_back( "click.ogg" );
        withClick.push_back( "Metronome.wav" );
        const TrackVerification result = TrackVerify::Check( track, withClick );
        CHECK( result.Has( "metronome-stem" ) );
        CHECK( result.Has( "metronome-file" ) );
        CHECK( result.Worst() == static_cast<int>( TrackIssue::Level::Error ) );
        CHECK( result.m_issues.front().m_level == TrackIssue::Level::Error );
    }

    SUBCASE( "a song named for a title with click in it is no metronome" )
    {
        track.m_trackName = "Click Click Boom";
        track.m_trackFileName = "Click Click Boom.ogg";
        const TrackVerification result = TrackVerify::Check( track, { "Click Click Boom.ogg", "drums.ogg", "album.png", "NoteData.txt" } );
        CHECK( result.m_issues.empty() );
    }

    SUBCASE( "no notes, missing audio" )
    {
        track.m_noteCount = 0;
        const TrackVerification result = TrackVerify::Check( track, { "album.png", "NoteData.txt" } );
        CHECK( result.Has( "no-notes" ) );
        CHECK( result.Has( "audio-missing" ) );
        CHECK( result.Count( TrackIssue::Level::Error ) == 2 );
    }

    SUBCASE( "incomplete metadata is graded" )
    {
        track.m_artistName.clear();
        track.m_albumName.clear();
        track.m_year = 0;
        track.m_albumArtFilename = "gone.png";
        const TrackVerification result = TrackVerify::Check( track, files );
        CHECK( result.Has( "no-artist" ) );
        CHECK( result.Has( "no-year" ) );
        CHECK( result.Has( "art-missing" ) );
        CHECK( result.Has( "no-album" ) );
        CHECK( result.Count( TrackIssue::Level::Error ) == 0 );
        CHECK( result.Count( TrackIssue::Level::Warning ) == 3 );
        CHECK( result.Count( TrackIssue::Level::Note ) == 1 );
    }
}


namespace
{
    // A 120 BPM, 480 ticks a beat file read back as the importer reads charts.
    struct ChartMidi
    {
        smf::MidiFile Midi;

        ChartMidi()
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

        void Hold( int inTrack, int inKey, int inOn, int inOff )
        {
            Midi.addNoteOn( inTrack, inOn, 0, inKey, 100 );
            Midi.addNoteOff( inTrack, inOff, 0, inKey );
        }

        void Sysex( int inTrack, int inTick, int inDifficulty, int inCode, int inOn )
        {
            std::vector<smf::uchar> sysex = { 0xF0, 'P', 'S', 0x00, 0x00, static_cast<smf::uchar>( inDifficulty ), static_cast<smf::uchar>( inCode ), static_cast<smf::uchar>( inOn ), 0xF7 };
            Midi.addEvent( inTrack, inTick, sysex );
        }

        void Read( smf::MidiFile& outRead, bool inSort = true )
        {
            if( inSort )
            {
                Midi.sortTracks();
            }
            std::stringstream file;
            Midi.write( file );
            REQUIRE( outRead.read( file ) );
            outRead.doTimeAnalysis();
        }
    };
}


TEST_CASE( "MIDI import: the BEAT track is the beat grid; without one the tempo map is" )
{
    SUBCASE( "no BEAT track: the time signatures' grid, as before" )
    {
        ChartMidi midi;
        const int drums = midi.AddPart( "PART DRUMS" );
        midi.Hold( drums, 96, 0, 60 );
        midi.Hold( drums, 96, 4800, 4860 );
        smf::MidiFile read;
        midi.Read( read );
        std::vector<BeatData> beats;
        CHECK_FALSE( CustomTrackDefineTest::ReadMidiBeatTrack( read, 10.0, beats ) );
        CHECK( beats.empty() );
        beats = CustomTrackDefineTest::ReadMidiBeats( read, 2.0 );
        REQUIRE( beats.size() == 5 );
        CHECK( beats[1].m_time == doctest::Approx( 0.5f ) );
        CHECK( beats[0].m_measure );
        CHECK_FALSE( beats[3].m_measure );
        CHECK( beats[4].m_measure );
    }

    SUBCASE( "a half-time BEAT track with a 3-beat bar wins over the 4/4 tempo map, and runs on past its end" )
    {
        ChartMidi midi;
        const int beat = midi.AddPart( "BEAT" );
        // Downbeats at 0 and 3840 (beats a half note apart), then a bar of three: 3840, 4800,
        // 5760, and the next downbeat at 6720 (12 and 13 on one tick: a downbeat). Then nothing,
        // though the song (a drum note at 8 s) goes on.
        const std::vector<std::pair<int, int>> notes = { { 0, 12 }, { 960, 13 }, { 1920, 13 }, { 2880, 13 }, { 3840, 12 }, { 4800, 13 }, { 5760, 13 }, { 6720, 12 }, { 6720, 13 } };
        for( const auto& [tick, key] : notes ) midi.Hold( beat, key, tick, tick + 120 );
        midi.Hold( beat, 60, 1000, 1100 );   // not a beat note
        const int drums = midi.AddPart( "PART DRUMS" );
        midi.Hold( drums, 96, 7680, 7740 );
        smf::MidiFile read;
        midi.Read( read );
        const std::vector<BeatData> beats = CustomTrackDefineTest::ReadMidiBeats( read, 9.0 );
        // 8 charted beats (1 s apart), then on at 1 s a beat in bars of 3 while the file has
        // time (its last event is at 7.74 s): one more, at 7 s + 1.
        REQUIRE( beats.size() == 9 );
        CHECK( beats[1].m_time == doctest::Approx( 1.f ) );
        CHECK( beats[0].m_measure );
        CHECK_FALSE( beats[1].m_measure );
        CHECK( beats[4].m_measure );
        CHECK_FALSE( beats[6].m_measure );
        CHECK( beats[7].m_measure );
        CHECK( beats[7].m_time == doctest::Approx( 7.f ) );
        CHECK( beats[8].m_time == doctest::Approx( 8.f ) );
        CHECK_FALSE( beats[8].m_measure );

        // Cut at the end time like the tempo grid.
        CHECK( CustomTrackDefineTest::ReadMidiBeats( read, 2.5 ).size() == 3 );
    }

    SUBCASE( "the grid continues past the BEAT track's last beat in its last bar's length" )
    {
        ChartMidi midi;
        const int beat = midi.AddPart( "BEAT" );
        // Bars of three quarter notes: downbeats at 0 and 1440, the track stopping at 2400.
        const std::vector<std::pair<int, int>> notes = { { 0, 12 }, { 480, 13 }, { 960, 13 }, { 1440, 12 }, { 1920, 13 }, { 2400, 13 } };
        for( const auto& [tick, key] : notes ) midi.Hold( beat, key, tick, tick + 60 );
        const int drums = midi.AddPart( "PART DRUMS" );
        midi.Hold( drums, 96, 4800, 4860 );
        smf::MidiFile read;
        midi.Read( read );
        const std::vector<BeatData> beats = CustomTrackDefineTest::ReadMidiBeats( read, 3.5 );
        // Charted to 2.5 s (tick 2400), then 3.0 and 3.5 s, a downbeat at 3.0.
        REQUIRE( beats.size() == 8 );
        CHECK( beats[5].m_time == doctest::Approx( 2.5f ) );
        CHECK_FALSE( beats[5].m_measure );
        CHECK( beats[6].m_time == doctest::Approx( 3.f ) );
        CHECK( beats[6].m_measure );
        CHECK_FALSE( beats[7].m_measure );
    }

    SUBCASE( "a BEAT track without a downbeat is not a grid" )
    {
        ChartMidi midi;
        const int beat = midi.AddPart( "BEAT" );
        for( int tick = 0; tick <= 1920; tick += 480 ) midi.Hold( beat, 13, tick, tick + 60 );
        smf::MidiFile read;
        midi.Read( read );
        const std::vector<BeatData> beats = CustomTrackDefineTest::ReadMidiBeats( read, 2.0 );
        REQUIRE( beats.size() == 5 );
        CHECK( beats[0].m_measure );
        CHECK( beats[4].m_measure );
    }

    SUBCASE( "a BEAT track with one beat is not a grid" )
    {
        ChartMidi midi;
        const int beat = midi.AddPart( "BEAT" );
        midi.Hold( beat, 12, 0, 60 );
        const int drums = midi.AddPart( "PART DRUMS" );
        midi.Hold( drums, 96, 1920, 1980 );
        smf::MidiFile read;
        midi.Read( read );
        const std::vector<BeatData> beats = CustomTrackDefineTest::ReadMidiBeats( read, 2.0 );
        CHECK( beats.size() == 5 );
    }
}


TEST_CASE( "MIDI import: Phase Shift open-note phrases turn Expert green bass and guitar gems open" )
{
    ChartMidi midi;
    const int bass = midi.AddPart( "PART BASS" );
    // Greens at 0.5, 1.0, 1.5, 2.0, 2.5 and 3.0 s; a red at 0.5 s.
    for( int tick = 480; tick <= 2880; tick += 480 ) midi.Hold( bass, 96, tick, tick + 240 );
    midi.Hold( bass, 97, 480, 540 );
    midi.Sysex( bass, 480, 3, 1, 1 );      // Expert: the 0.5 s green
    midi.Sysex( bass, 481, 3, 1, 0 );
    midi.Sysex( bass, 960, 0xFF, 1, 1 );   // every difficulty: the 1.0 s green, ending on 1.5 s's
    midi.Sysex( bass, 1440, 0xFF, 1, 0 );
    midi.Sysex( bass, 1920, 2, 1, 1 );     // Hard only: not read
    midi.Sysex( bass, 1921, 2, 1, 0 );
    midi.Sysex( bass, 2400, 3, 4, 1 );     // another code (tap): not an open note
    midi.Sysex( bass, 2401, 3, 4, 0 );
    const int guitar = midi.AddPart( "PART GUITAR" );
    midi.Hold( guitar, 96, 960, 1000 );
    midi.Sysex( guitar, 960, 3, 1, 1 );
    midi.Sysex( guitar, 972, 3, 1, 0 );
    smf::MidiFile read;
    midi.Read( read );

    const VenueData venue = CustomTrackDefineTest::ReadMidiVenue( read );
    REQUIRE( venue.m_bassOpenNotes.size() == 2 );
    CHECK( venue.m_bassOpenNotes[0].m_start == doctest::Approx( 0.5f ) );
    CHECK( venue.m_bassOpenNotes[0].m_end == doctest::Approx( 0.75f ) );
    CHECK( venue.m_bassOpenNotes[0].m_member == VenueData::Bass );
    CHECK( venue.m_bassOpenNotes[1].m_start == doctest::Approx( 1.f ) );
    REQUIRE( venue.m_guitarOpenNotes.size() == 1 );
    CHECK( venue.m_guitarOpenNotes[0].m_member == VenueData::Guitar );
    // The gems themselves are still strums.
    CHECK( venue.m_bassStrums.size() == 6 );

    SUBCASE( "back-to-back phrases written press first survive" )
    {
        ChartMidi pressFirst;
        const int part = pressFirst.AddPart( "PART BASS" );
        // In time order as written: the second phrase opens before the first closes.
        pressFirst.Sysex( part, 0, 3, 1, 1 );
        pressFirst.Hold( part, 96, 0, 60 );
        pressFirst.Sysex( part, 480, 3, 1, 1 );
        pressFirst.Sysex( part, 480, 3, 1, 0 );
        pressFirst.Hold( part, 96, 480, 540 );
        pressFirst.Sysex( part, 960, 3, 1, 0 );
        smf::MidiFile file;
        pressFirst.Read( file, false );
        const VenueData both = CustomTrackDefineTest::ReadMidiVenue( file );
        CHECK( both.m_bassOpenNotes.size() == 2 );
    }

    SUBCASE( "an Expert phrase inside an every-difficulty one does not cut it short" )
    {
        ChartMidi overlap;
        const int part = overlap.AddPart( "PART BASS" );
        overlap.Hold( part, 96, 0, 60 );
        overlap.Hold( part, 96, 480, 540 );
        overlap.Sysex( part, 0, 0xFF, 1, 1 );
        overlap.Sysex( part, 0, 3, 1, 1 );
        overlap.Sysex( part, 240, 3, 1, 0 );
        overlap.Sysex( part, 960, 0xFF, 1, 0 );
        smf::MidiFile file;
        overlap.Read( file );
        CHECK( CustomTrackDefineTest::ReadMidiVenue( file ).m_bassOpenNotes.size() == 2 );
    }

    SUBCASE( "no phrases, no open notes" )
    {
        ChartMidi none;
        const int part = none.AddPart( "PART BASS" );
        none.Hold( part, 96, 0, 60 );
        smf::MidiFile file;
        none.Read( file );
        const VenueData plain = CustomTrackDefineTest::ReadMidiVenue( file );
        CHECK( plain.m_bassOpenNotes.empty() );
        CHECK( plain.m_guitarOpenNotes.empty() );
        json saved;
        plain.Save( saved );
        CHECK_FALSE( saved.contains( "BassOpenNotes" ) );
        CHECK_FALSE( saved.contains( "KeysLeftHand" ) );
    }
}


TEST_CASE( "MIDI import: PART KEYS_ANIM_LH / _RH are the keyboardist's hands" )
{
    ChartMidi midi;
    const int left = midi.AddPart( "PART KEYS_ANIM_LH" );
    const int right = midi.AddPart( "PART KEYS_ANIM_RH" );
    // Written in time order (the file is not re-sorted): a C3 + G3 chord and a key below the
    // range; C5 and a key above it; then E4 twice back to back, pressed again before released.
    for( int key : { 48, 55, 47 } ) midi.Midi.addNoteOn( left, 0, 0, key, 100 );
    for( int key : { 48, 55, 47 } ) midi.Midi.addNoteOff( left, 480, 0, key );
    for( int key : { 72, 73 } ) midi.Midi.addNoteOn( right, 240, 0, key, 100 );
    for( int key : { 72, 73 } ) midi.Midi.addNoteOff( right, 360, 0, key );
    midi.Midi.addNoteOn( right, 480, 0, 64, 100 );
    midi.Midi.addNoteOn( right, 960, 0, 64, 100 );
    midi.Midi.addNoteOff( right, 960, 0, 64 );
    midi.Midi.addNoteOff( right, 1440, 0, 64 );
    smf::MidiFile read;
    midi.Read( read, false );

    const VenueData venue = CustomTrackDefineTest::ReadMidiVenue( read );
    REQUIRE( venue.m_keysLeftHand.size() == 2 );
    CHECK( venue.m_keysLeftHand[0].m_member == 0 );
    CHECK( venue.m_keysLeftHand[1].m_member == 7 );
    CHECK( venue.m_keysLeftHand[0].m_end == doctest::Approx( 0.5f ) );
    REQUIRE( venue.m_keysRightHand.size() == 3 );
    CHECK( venue.m_keysRightHand[0].m_member == 24 );
    CHECK( venue.m_keysRightHand[1].m_start == doctest::Approx( 0.5f ) );
    CHECK( venue.m_keysRightHand[1].m_end == doctest::Approx( 1.f ) );
    CHECK( venue.m_keysRightHand[2].m_start == doctest::Approx( 1.f ) );
    CHECK( venue.m_keysRightHand[2].m_end == doctest::Approx( 1.5f ) );
}


TEST_CASE( "Band: a keyboardist's hand sits over its chord, presses while held and glides to the next" )
{
    float key = -1.f;
    float press = -1.f;
    CHECK_FALSE( Band::KeyHandAt( {}, 1.0, key, press ) );

    // A C3 + G3 chord held 1 to 2 s, then E4 alone at 3 s.
    const std::vector<VenueData::SpanData> keys = { { 1.f, 2.f, 0 }, { 1.f, 2.f, 7 }, { 3.f, 3.5f, 16 } };
    REQUIRE( Band::KeyHandAt( keys, 0.5, key, press ) );
    CHECK( key == doctest::Approx( 3.5f ) );
    CHECK( press == doctest::Approx( 0.f ) );
    REQUIRE( Band::KeyHandAt( keys, 1.5, key, press ) );
    CHECK( key == doctest::Approx( 3.5f ) );
    CHECK( press == doctest::Approx( 1.f ) );
    REQUIRE( Band::KeyHandAt( keys, 2.5, key, press ) );
    CHECK( key == doctest::Approx( 3.5f ) );
    CHECK( press == doctest::Approx( 0.f ) );
    // Halfway through the 0.15 s glide.
    REQUIRE( Band::KeyHandAt( keys, 2.925, key, press ) );
    CHECK( key == doctest::Approx( 9.75f ) );
    REQUIRE( Band::KeyHandAt( keys, 3.2, key, press ) );
    CHECK( key == doctest::Approx( 16.f ) );
    CHECK( press == doctest::Approx( 1.f ) );
}


namespace
{
    // A song folder with two more charts in it: a sheet-music chart on the song's own audio and a
    // ChartGen chart with stems of its own, plus two folders that aren't versions.
    struct VersionedSong
    {
        std::filesystem::path Base = std::filesystem::temp_directory_path() / "drumsmith_chart_versions_test";
        std::filesystem::path Folder = Base / "Band - Song (Harmonix)";

        VersionedSong()
        {
            std::filesystem::remove_all( Base );
            const auto write = []( const std::filesystem::path& inFile, const std::string& inText ) {
                std::filesystem::create_directories( inFile.parent_path() );
                std::ofstream( inFile, std::ios::binary ) << inText;
            };
            write( Folder / "TrackData.txt", R"json({ "Title": " Song ", "Artist": " Band", "Album": "Record", "Year": 2001, "TrackFileName": "song.ogg",
                "Duration": 200.0, "PreviewPercent": 0.25, "NoteCount": 100, "Charter": "Harmonix", "Links": { "Spotify": "https://example.invalid/track/1" },
                "FormerKeys": [ "Band - Song" ], "RetiredKeys": [ "BandSong" ] })json" );
            write( Folder / "song.ogg", "x" );
            write( Folder / "album.png", "x" );
            write( Folder / "Versions/sheetmusic/TrackData.txt", R"json({ "Title": "Song (sheetmusic)", "Artist": "Band", "TrackFileName": "song.ogg",
                "Duration": 200.0, "NoteCount": 80, "Charter": "Harmonix", "FormerKeys": [ "Band - Song (Harmonix) (sheetmusic)" ] })json" );
            write( Folder / "Versions/sheetmusic/score.json", "{}" );
            write( Folder / "Versions/chartgen/TrackData.txt", R"json({ "Title": "Song (ChartGen)", "Artist": "Band", "TrackFileName": "song.ogg",
                "Duration": 190.0, "PreviewPercent": 0.3, "NoteCount": 60, "Charter": "ChartGen", "FormerKeys": [ "Band - Song (ChartGen)" ] })json" );
            write( Folder / "Versions/chartgen/chartgen.json", "{}" );
            write( Folder / "Versions/chartgen/song.ogg", "x" );
            // Not versions: the root's own name, somebody's scratch folder, a folder with no chart.
            write( Folder / "Versions/root/TrackData.txt", "{}" );
            write( Folder / "Versions/.staging/TrackData.txt", "{}" );
            write( Folder / "Versions/empty/notes.mid", "x" );
        }

        ~VersionedSong()
        {
            std::filesystem::remove_all( Base );
        }

        TrackData Load() const
        {
            TrackData song;
            song.SetDirectory( Folder.generic_string() + "/" );
            song.Load();
            return song;
        }
    };
}


TEST_CASE( "Chart versions: a song folder's Versions are its other charts" )
{
    const VersionedSong files;
    const TrackData song = files.Load();

    CHECK( song.m_trackName == "Song" );
    CHECK( song.m_artistName == "Band" );
    CHECK( song.m_chartKind == "original" );
    CHECK( song.m_charter == "Harmonix" );
    CHECK_FALSE( song.IsVersion() );
    CHECK( std::string( song.VersionId() ) == TrackData::kRootVersion );
    CHECK( TrackData::VersionFolders( song.GetDirectory() ) == std::vector<std::string>{ "chartgen", "sheetmusic" } );
    REQUIRE( song.ChartCount() == 3 );
    CHECK( &song.Chart( 0 ) == &song );

    const TrackData& generated = song.Chart( 1 );
    const TrackData& sheet = song.Chart( 2 );
    CHECK( std::string( generated.VersionId() ) == "chartgen" );
    CHECK( std::string( sheet.VersionId() ) == "sheetmusic" );
    CHECK( generated.m_chartKind == "chartgen" );
    CHECK( sheet.m_chartKind == "sheetmusic" );

    SUBCASE( "a version is its song: the name, the art and the links are the root's" )
    {
        for( const TrackData* chart : { &generated, &sheet } )
        {
            CHECK( chart->IsVersion() );
            CHECK( chart->m_trackName == "Song" );
            CHECK( chart->m_albumName == "Record" );
            CHECK( chart->m_year == 2001 );
            CHECK( chart->m_albumArtPath == song.m_albumArtPath );
            CHECK( chart->m_links == song.m_links );
            CHECK( chart->SongDirectory() == song.GetDirectory() );
            CHECK( TrackDatabase::FavoriteKey( *chart ) == "Band - Song (Harmonix)" );
            CHECK( chart->m_versions.empty() );
        }
        CHECK( TrackDatabase::FavoriteKey( song ) == "Band - Song (Harmonix)" );
    }
    SUBCASE( "a chart without audio plays the song's; one with its own keeps it, and its length" )
    {
        CHECK( sheet.m_trackSourcePath == song.m_trackSourcePath );
        CHECK( sheet.m_duration == doctest::Approx( 200.f ) );
        CHECK( sheet.m_previewPercent == doctest::Approx( 0.25f ) );
        CHECK( sheet.m_noteCount == 80 );
        CHECK( generated.m_trackSourcePath != song.m_trackSourcePath );
        CHECK( generated.m_trackSourcePath.find( "Versions/chartgen" ) != std::string::npos );
        CHECK( generated.m_duration == doctest::Approx( 190.f ) );
        CHECK( generated.m_previewPercent == doctest::Approx( 0.3f ) );
        CHECK( generated.m_noteCount == 60 );
    }
    SUBCASE( "FindVersion: the root by its name or none, a version by its id" )
    {
        CHECK( song.FindVersion( "" ) == &song );
        CHECK( song.FindVersion( TrackData::kRootVersion ) == &song );
        CHECK( song.FindVersion( "sheetmusic" ) == &sheet );
        CHECK( song.FindVersion( "live" ) == nullptr );
    }
    SUBCASE( "a copy of the song still has its charts" )
    {
        const TrackData copy = song;
        REQUIRE( copy.ChartCount() == 3 );
        CHECK( std::string( copy.Chart( 2 ).VersionId() ) == "sheetmusic" );
    }
}


TEST_CASE( "Chart versions: which chart plays" )
{
    const VersionedSong files;
    TrackData song = files.Load();
    const auto plays = [&song]( const std::string& inRequested, const std::string& inPreferred ) {
        return TrackDatabase::EffectiveVersion( song, inRequested, inPreferred );
    };

    // Nothing asked for: the song's sheet-music chart, since it has one.
    CHECK( plays( "", "" ) == "sheetmusic" );
    // The player's preferred kind, where the song has it.
    CHECK( plays( "", "sheetmusic" ) == "sheetmusic" );
    CHECK( plays( "", "chartgen" ) == "chartgen" );
    CHECK( plays( "", "original" ) == "root" );
    CHECK( plays( "", "tab" ) == "sheetmusic" );
    // A request wins over the preference, by id or by kind (the root is "original").
    CHECK( plays( "chartgen", "sheetmusic" ) == "chartgen" );
    CHECK( plays( "root", "sheetmusic" ) == "root" );
    CHECK( plays( "original", "sheetmusic" ) == "root" );
    // One the song doesn't have falls through to the preference.
    CHECK( plays( "live", "sheetmusic" ) == "sheetmusic" );
    CHECK( plays( "live", "" ) == "sheetmusic" );

    // The song's default comes after the preference and before the sheet-music chart.
    song.m_defaultVersion = "chartgen";
    CHECK( plays( "", "" ) == "chartgen" );
    CHECK( plays( "", "sheetmusic" ) == "sheetmusic" );
    CHECK( plays( "root", "" ) == "root" );
    // "root" keeps a song with a sheet-music chart on its own.
    song.m_defaultVersion = "root";
    CHECK( plays( "", "" ) == "root" );
    CHECK( plays( "", "sheetmusic" ) == "sheetmusic" );
    // A default naming a chart that is gone is no default.
    song.m_defaultVersion = "live";
    CHECK( plays( "", "" ) == "sheetmusic" );

    // A song of one chart plays it whatever is asked.
    TrackData single;
    single.m_chartKind = "chartgen";
    CHECK( TrackDatabase::EffectiveVersion( single, "sheetmusic", "sheetmusic" ) == "root" );
    CHECK( TrackDatabase::EffectiveVersion( single, "", "chartgen" ) == "root" );
}


TEST_CASE( "Chart versions: the version keys survive save and load, and aren't written when unset" )
{
    TrackData track;
    track.m_chartKind = "sheetmusic";
    track.m_charter = "Harmonix";
    track.m_defaultVersion = "chartgen";
    track.m_formerKeys = { "Band - Song (sheetmusic)" };
    track.m_retiredKeys = { "BandSong", "Band-Song" };
    json saved;
    track.OnSaveTrackData( saved );

    TrackData loaded;
    loaded.OnLoadTrackData( saved );
    CHECK( loaded.m_chartKind == "sheetmusic" );
    CHECK( loaded.m_charter == "Harmonix" );
    CHECK( loaded.m_defaultVersion == "chartgen" );
    CHECK( loaded.m_formerKeys == track.m_formerKeys );
    CHECK( loaded.m_retiredKeys == track.m_retiredKeys );

    json plain;
    TrackData().OnSaveTrackData( plain );
    for( const char* key : { "ChartKind", "Charter", "DefaultVersion", "FormerKeys", "RetiredKeys" } )
    {
        CHECK_FALSE( plain.contains( key ) );
    }
    CHECK( TrackDatabase::ChartLabel( loaded ) == "Sheet music" );
    loaded.m_chartKind = "original";
    CHECK( TrackDatabase::ChartLabel( loaded ) == "Original (Harmonix)" );
    loaded.m_chartKind = "chartgen";
    loaded.m_charter = "ChartGen";
    CHECK( TrackDatabase::ChartLabel( loaded ) == "ChartGen" );
    loaded.m_charter = "Chezy, ChartGen (drums)";
    CHECK( TrackDatabase::ChartLabel( loaded ) == "ChartGen drums (Chezy)" );
}


TEST_CASE( "Chart versions: merged folders' keys move to the song, unless the old folder is still a song" )
{
    const VersionedSong files;
    std::vector<TrackData> songs = { files.Load() };
    std::vector<TrackDatabase::KeyMove> moves = TrackDatabase::FormerKeyMoves( songs );
    REQUIRE( moves.size() == 4 );
    const auto find = [&moves]( const std::string& inFrom ) -> const TrackDatabase::KeyMove* {
        for( const TrackDatabase::KeyMove& move : moves )
        {
            if( move.From == inFrom )
            {
                return &move;
            }
        }
        return nullptr;
    };
    REQUIRE( find( "Band - Song" ) );
    CHECK( find( "Band - Song" )->To == "Band - Song (Harmonix)" );
    CHECK( find( "Band - Song" )->Version == "root" );
    CHECK( find( "Band - Song" )->Records );
    REQUIRE( find( "BandSong" ) );
    CHECK_FALSE( find( "BandSong" )->Records );
    REQUIRE( find( "Band - Song (ChartGen)" ) );
    CHECK( find( "Band - Song (ChartGen)" )->Version == "chartgen" );
    REQUIRE( find( "Band - Song (Harmonix) (sheetmusic)" ) );
    CHECK( find( "Band - Song (Harmonix) (sheetmusic)" )->Version == "sheetmusic" );

    // A player who still has the old ChartGen folder keeps its record where it is.
    TrackData old;
    old.m_trackSourcePath = "Assets/DLC/Band - Song (ChartGen)/song.ogg";
    songs.push_back( old );
    moves = TrackDatabase::FormerKeyMoves( songs );
    CHECK( moves.size() == 3 );
    CHECK( find( "Band - Song (ChartGen)" ) == nullptr );
}
