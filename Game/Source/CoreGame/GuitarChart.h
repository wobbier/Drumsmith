#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// A song's five-fret guitar part (Docs/Guitar.md): what a Guitar Hero style controller plays
// beside the drums. Read from the song folder's notes.mid (PART GUITAR) when the song starts;
// nothing of it is saved.

enum class GuitarDifficulty : int { Easy = 0, Medium, Hard, Expert, Count };

namespace GuitarFret
{
    // A note's frets as bits: green is the lowest, orange the highest.
    constexpr uint8_t Green = 1 << 0;
    constexpr uint8_t Red = 1 << 1;
    constexpr uint8_t Yellow = 1 << 2;
    constexpr uint8_t Blue = 1 << 3;
    constexpr uint8_t Orange = 1 << 4;
    constexpr int Count = 5;
}

// One thing to play: a single fret or a chord, struck at TimeMs.
struct GuitarNote
{
    double TimeMs = 0.0;
    // How long it is held after the strike (0: not a sustain).
    double SustainMs = 0.0;
    uint8_t Frets = 0;
    // A hammer-on or pull-off: while the streak holds it can be played by fretting alone.
    bool Hopo = false;
};

struct GuitarChart
{
    std::vector<GuitarNote> Notes;
    // Star power phrases, [start, end] in ms (charted; not scored yet).
    std::vector<std::pair<double, double>> StarPower;

    bool Empty() const { return Notes.empty(); }
    // The end of the last note, its sustain included (0 for an empty chart).
    double EndMs() const;
};

namespace GuitarCharts
{
    // One note of the MIDI track as it was written: a key held from Tick to EndTick.
    struct RawNote
    {
        int Tick = 0;
        int EndTick = 0;
        double Ms = 0.0;
        double EndMs = 0.0;
        int Key = 0;
    };

    // The lowest of a difficulty's keys in PART GUITAR (its green); the next four are red to
    // orange, then force-hammer-on and force-strum.
    int BaseKey( GuitarDifficulty inDifficulty );
    const char* DifficultyName( GuitarDifficulty inDifficulty );

    // The chart of one difficulty from a track's notes (any order; keys of other difficulties and
    // markers are picked out here). Notes on one tick are a chord. A single note close behind a
    // different one (a twelfth note at most: inTicksPerQuarter / 3, 170 at Rock Band's 480) is a
    // hammer-on, unless the force keys say otherwise. A note held for longer than that is a sustain.
    GuitarChart Build( std::vector<RawNote> inNotes, int inTicksPerQuarter, GuitarDifficulty inDifficulty );

    // Whether a song folder has a guitar part at all (a notes.mid with a PART GUITAR track).
    // Cheap enough to ask per song in a list: it only scans the file's bytes.
    bool HasPart( const std::string& inSongFolder );
    // Reads the folder's notes.mid. False when there is none, it has no guitar track, or the
    // track has no notes on this difficulty.
    bool Load( const std::string& inSongFolder, GuitarDifficulty inDifficulty, GuitarChart& outChart );
}
