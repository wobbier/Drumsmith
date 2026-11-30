#include "CoreGame/GuitarChart.h"
#include "CoreGame/CustomTrackDefineTest.h"
#include "MidiFile.h"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>

namespace
{
    // Offsets from a difficulty's base key.
    constexpr int kForceHopo = 5;
    constexpr int kForceStrum = 6;
    // Star power, on every difficulty.
    constexpr int kStarPowerKey = 116;


    std::string MidiPath( const std::string& inSongFolder )
    {
        std::string path = inSongFolder;
        if( !path.empty() && path.back() != '/' && path.back() != '\\' )
        {
            path += '/';
        }
        return path + "notes.mid";
    }


    // The guitar track's name: Rock Band's, or the one Guitar Hero 1 and 2 conversions carry.
    bool IsGuitarTrackName( const std::string& inName )
    {
        return inName == "PART GUITAR" || inName == "T1 GEMS";
    }
}


double GuitarChart::EndMs() const
{
    double end = 0.0;
    for( const GuitarNote& note : Notes )
    {
        end = std::max( end, note.TimeMs + note.SustainMs );
    }
    return end;
}


int GuitarCharts::BaseKey( GuitarDifficulty inDifficulty )
{
    return 60 + 12 * std::clamp( static_cast<int>( inDifficulty ), 0, 3 );
}


const char* GuitarCharts::DifficultyName( GuitarDifficulty inDifficulty )
{
    static constexpr const char* kNames[] = { "Easy", "Medium", "Hard", "Expert" };
    return kNames[std::clamp( static_cast<int>( inDifficulty ), 0, 3 )];
}


GuitarChart GuitarCharts::Build( std::vector<RawNote> inNotes, int inTicksPerQuarter, GuitarDifficulty inDifficulty )
{
    GuitarChart chart;
    const int base = BaseKey( inDifficulty );
    const int nearTicks = std::max( 1, inTicksPerQuarter * 170 / 480 );
    std::stable_sort( inNotes.begin(), inNotes.end(), []( const RawNote& a, const RawNote& b ) { return a.Tick < b.Tick; } );

    struct Span
    {
        int Start;
        int End;
    };
    std::vector<Span> forcedHopo;
    std::vector<Span> forcedStrum;
    for( const RawNote& raw : inNotes )
    {
        if( raw.Key == base + kForceHopo ) forcedHopo.push_back( { raw.Tick, raw.EndTick } );
        else if( raw.Key == base + kForceStrum ) forcedStrum.push_back( { raw.Tick, raw.EndTick } );
        else if( raw.Key == kStarPowerKey ) chart.StarPower.emplace_back( raw.Ms, raw.EndMs );
    }
    // A marker covers the notes from its start up to its end, not the end itself.
    const auto under = []( const std::vector<Span>& inSpans, int inTick ) {
        return std::any_of( inSpans.begin(), inSpans.end(), [inTick]( const Span& s ) { return inTick >= s.Start && ( inTick < s.End || s.End <= s.Start ); } );
    };

    // Chords: the frets that start on one tick.
    std::vector<int> ticks;
    for( const RawNote& raw : inNotes )
    {
        if( raw.Key < base || raw.Key >= base + GuitarFret::Count )
        {
            continue;
        }
        const uint8_t fret = static_cast<uint8_t>( 1 << ( raw.Key - base ) );
        const double sustainMs = raw.EndTick - raw.Tick > nearTicks ? std::max( 0.0, raw.EndMs - raw.Ms ) : 0.0;
        if( !ticks.empty() && raw.Tick == ticks.back() )
        {
            // Another fret of the same chord; it is held as long as its longest note.
            GuitarNote& chord = chart.Notes.back();
            chord.Frets |= fret;
            chord.SustainMs = std::max( chord.SustainMs, sustainMs );
            continue;
        }
        GuitarNote note;
        note.TimeMs = raw.Ms;
        note.SustainMs = sustainMs;
        note.Frets = fret;
        chart.Notes.push_back( note );
        ticks.push_back( raw.Tick );
    }

    // Hammer-ons, now that chords are whole: a single note close behind a different one, and not
    // one the chord before it already held.
    for( size_t i = 1; i < chart.Notes.size(); ++i )
    {
        GuitarNote& note = chart.Notes[i];
        const GuitarNote& previous = chart.Notes[i - 1];
        const bool chord = ( note.Frets & ( note.Frets - 1 ) ) != 0;
        bool hopo = !chord && ticks[i] - ticks[i - 1] <= nearTicks && ( note.Frets & previous.Frets ) == 0;
        if( under( forcedHopo, ticks[i] ) ) hopo = true;
        if( under( forcedStrum, ticks[i] ) ) hopo = false;
        note.Hopo = hopo;
    }
    return chart;
}


bool GuitarCharts::HasPart( const std::string& inSongFolder )
{
    std::ifstream file( MidiPath( inSongFolder ), std::ios::binary );
    if( !file )
    {
        return false;
    }
    const std::string bytes( ( std::istreambuf_iterator<char>( file ) ), std::istreambuf_iterator<char>() );
    return bytes.find( "PART GUITAR" ) != std::string::npos || bytes.find( "T1 GEMS" ) != std::string::npos;
}


bool GuitarCharts::Load( const std::string& inSongFolder, GuitarDifficulty inDifficulty, GuitarChart& outChart )
{
    outChart = GuitarChart();
    smf::MidiFile midi;
    if( !CustomTrackDefineTest::ReadMidi( midi, MidiPath( inSongFolder ) ) )
    {
        return false;
    }
    int guitarTrack = -1;
    for( int track = 0; track < midi.getTrackCount() && guitarTrack < 0; ++track )
    {
        for( int event = 0; event < midi[track].size(); ++event )
        {
            if( midi[track][event].isTrackName() && IsGuitarTrackName( midi[track][event].getMetaContent() ) )
            {
                guitarTrack = track;
                break;
            }
        }
    }
    if( guitarTrack < 0 )
    {
        return false;
    }
    // Pair every note-on with its note-off (a note-on at velocity 0 is one too).
    std::vector<RawNote> notes;
    std::map<int, size_t> open;
    for( int event = 0; event < midi[guitarTrack].size(); ++event )
    {
        const smf::MidiEvent& message = midi[guitarTrack][event];
        if( !message.isNoteOn() && !message.isNoteOff() )
        {
            continue;
        }
        const int key = message.getKeyNumber();
        const auto held = open.find( key );
        if( held != open.end() )
        {
            notes[held->second].EndTick = message.tick;
            notes[held->second].EndMs = message.seconds * 1000.0;
            open.erase( held );
        }
        if( message.isNoteOn() )
        {
            RawNote raw;
            raw.Tick = raw.EndTick = message.tick;
            raw.Ms = raw.EndMs = message.seconds * 1000.0;
            raw.Key = key;
            open[key] = notes.size();
            notes.push_back( raw );
        }
    }
    outChart = Build( std::move( notes ), midi.getTicksPerQuarterNote(), inDifficulty );
    return !outChart.Empty();
}
