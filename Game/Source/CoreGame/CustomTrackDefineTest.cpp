#include "CustomTrackDefineTest.h"
#include "Dementia.h"
//#include "MidiFile.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
//#include "Options.h"
#include "Core/Assert.h"
#include "Editor/PadBindings.h"
#include "MidiFile.h"
DISABLE_OPTIMIZATION;


std::vector<std::string> split( const std::string& s, char delimiter ) {
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream tokenStream( s );
    while( getline( tokenStream, token, delimiter ) ) {
        tokens.push_back( token );
    }
    return tokens;
}


namespace
{
    // A song.ini number, or the fallback when the value is blank or not a number: a hand-edited
    // file must not take the converter down.
    int IniNumber( const std::string& inValue, int inFallback )
    {
        char* end = nullptr;
        const long number = std::strtol( inValue.c_str(), &end, 10 );
        return end == inValue.c_str() ? inFallback : static_cast<int>( number );
    }


    // Drops trailing whitespace, the carriage return of a Windows (CRLF) line among it.
    void TrimTrailing( std::string& ioText )
    {
        while( !ioText.empty() && isspace( static_cast<unsigned char>( ioText.back() ) ) )
        {
            ioText.pop_back();
        }
    }


    std::string TrimmedLower( std::string inText )
    {
        TrimTrailing( inText );
        size_t start = 0;
        while( start < inText.size() && isspace( static_cast<unsigned char>( inText[start] ) ) )
        {
            ++start;
        }
        inText.erase( 0, start );
        std::transform( inText.begin(), inText.end(), inText.begin(), []( unsigned char c ) { return static_cast<char>( tolower( c ) ); } );
        return inText;
    }
}


LegacySongMetaData CustomTrackDefineTest::readSongMetaData( const std::string& filePath )
{
    std::ifstream file( filePath );
    std::string line;
    LegacySongMetaData metadata;
    std::string currentSection;

    // Check for UTF-8 BOM and skip it
    char bom[4] = { 0 };
    file.read( bom, 3 );
    if( bom[0] != (char)0xEF || bom[1] != (char)0xBB || bom[2] != (char)0xBF ) {
        // Not a BOM, rewind the file
        file.seekg( 0 );
    }

    while( getline( file, line ) ) {
        // Most song.ini files are written on Windows. Off Windows the stream keeps each line's
        // carriage return, which would leave "[song]\r" matching no section and every value unread.
        TrimTrailing( line );
        if( line.empty() || line[0] == '/' ) continue; // Skip empty lines and comments

        if( line[0] == '[' ) {
            currentSection = TrimmedLower( line );
            continue;
        }

        std::istringstream iss( line );
        if( currentSection == "[song]" ) {
            std::string key;
            std::string value;
            getline( iss, key, '=' );
            getline( iss, value );
            key.erase( remove_if( key.begin(), key.end(), isspace ), key.end() );

            // #TODO: These names seem to have different cases if included in the chart file vs the ini file, move to mainly support ini files only and use this as a fallback.
            if( key == "name" )
            {
                metadata.m_name = value;
            }
            else if( key == "artist" )
            {
                metadata.m_artist = value;
            }
            else if( key == "album" )
            {
                metadata.m_album = value;
            }
            else if( key == "genre" )
            {
                metadata.m_genre = value;
            }
            else if( key == "year" )
            {
                metadata.m_year = value;
            }
            else if( key == "icon" )
            {
                metadata.m_icon = value;
            }
            else if( key == "charter" || ( key == "frets" && metadata.m_charter.empty() ) )
            {
                // Who charted it ("frets" is the older name for the same thing).
                metadata.m_charter = value;
            }
            else if( key == "pro_drums" )
            {
                const std::string flag = TrimmedLower( value );
                metadata.m_proDrums = flag == "true" || flag == "1";
            }
            else if( key == "song_length" )
            {
                metadata.m_songLength = IniNumber( value, 0 );
            }
            else if( key == "preview_start_time" )
            {
                metadata.m_previewStartTime = IniNumber( value, metadata.m_previewStartTime );
            }
        }
    }

    return metadata;
}

Song CustomTrackDefineTest::readSongFile( const std::string& filePath )
{
    std::ifstream file( filePath );
    std::string line;
    Song song;
    std::string currentSection;
    int noteTotal = 0;

    // Check for UTF-8 BOM and skip it
    char bom[4] = { 0 };
    file.read( bom, 3 );
    if( bom[0] != (char)0xEF || bom[1] != (char)0xBB || bom[2] != (char)0xBF ) {
        // Not a BOM, rewind the file
        file.seekg( 0 );
    }

    while( getline( file, line ) ) {
        if( line.empty() || line[0] == '/' ) continue; // Skip empty lines and comments

        if( line[0] == '[' ) {
            currentSection = line;
            continue;
        }

        std::istringstream iss( line );
        if( currentSection == "[Song]" ) {
            std::string key;
            std::string value;
            getline( iss, key, '=' );
            getline( iss, value );
            key.erase( remove_if( key.begin(), key.end(), isspace ), key.end() );

            // #TODO: These names seem to have different cases if included in the chart file vs the ini file, move to mainly support ini files only and use this as a fallback.
        }
        else if( currentSection == "[SyncTrack]" ) {
            // not sure what this is atm...
            int time;
            std::string value;
            iss >> time >> value;
            song.syncTracks[time] = { time, value };
        }
        else if( currentSection == "[EasyDrums]" ) {
            std::vector<std::string> parts = split( line, '=' );
            if( parts.size() < 2 ) continue; // Skip if the line is not correctly formatted

            int time = std::stoi( parts[0] );
            std::istringstream eventStream( parts[1] );
            char typeCode;
            eventStream >> typeCode;
            DrumEvent event;
            event.time = time;
            event.typeCode = typeCode;

            //TODO: Switch on event type
            int val;
            while( eventStream >> val ) {
                event.values.push_back( val );
                noteTotal++;
            }

            song.easyDrums[time].push_back( event );
        }
    }
    song.noteCount = noteTotal;
    //ParseMidi( Path( filePath ) );
    return song;
}

PadId GetNoteIdFromLegacy(int inNoteName)
{
    if( inNoteName == 96 )
    {
        return PadId::Bass;
    }
    else if( inNoteName == 97 )
    {
        return PadId::Snare;
    }
    else if( inNoteName == 98 )
    {
        return PadId::ClosedHiHat;
    }
    else if( inNoteName == 99 )
    {
        return PadId::HighTom;
    }
    return PadId::Crash2;
}



namespace
{
    // Rock Band exports often continue running status after a meta event, which smf::MidiFile
    // rejects ("running status not permitted with meta and sysex"), dropping the rest of the
    // track. Rewrite every channel event with an explicit status byte before parsing.
    bool ReadVarLen( const std::vector<uint8_t>& inBytes, size_t& ioPos, size_t inEnd, uint32_t& outValue )
    {
        outValue = 0;
        for( int i = 0; i < 4 && ioPos < inEnd; ++i )
        {
            const uint8_t byte = inBytes[ioPos++];
            outValue = ( outValue << 7 ) | ( byte & 0x7F );
            if( !( byte & 0x80 ) )
            {
                return true;
            }
        }
        return false;
    }


    void WriteVarLen( std::string& ioOut, uint32_t inValue )
    {
        uint8_t buffer[5];
        int count = 0;
        do
        {
            buffer[count++] = inValue & 0x7F;
            inValue >>= 7;
        } while( inValue && count < 5 );
        for( int i = count - 1; i >= 0; --i )
        {
            ioOut.push_back( static_cast<char>( buffer[i] | ( i ? 0x80 : 0 ) ) );
        }
    }


    bool NormalizeRunningStatus( const std::vector<uint8_t>& inBytes, std::string& outBytes )
    {
        if( inBytes.size() < 14 || std::memcmp( inBytes.data(), "MThd", 4 ) != 0 )
        {
            return false;
        }
        const uint32_t headerLength = ( inBytes[4] << 24 ) | ( inBytes[5] << 16 ) | ( inBytes[6] << 8 ) | inBytes[7];
        size_t pos = 8 + headerLength;
        outBytes.assign( reinterpret_cast<const char*>( inBytes.data() ), std::min( pos, inBytes.size() ) );
        while( pos + 8 <= inBytes.size() )
        {
            const uint32_t length = ( inBytes[pos + 4] << 24 ) | ( inBytes[pos + 5] << 16 ) | ( inBytes[pos + 6] << 8 ) | inBytes[pos + 7];
            const size_t start = pos + 8;
            const size_t end = std::min( inBytes.size(), start + length );
            if( std::memcmp( &inBytes[pos], "MTrk", 4 ) != 0 )
            {
                outBytes.append( reinterpret_cast<const char*>( &inBytes[pos] ), end - pos );
                pos = end;
                continue;
            }
            std::string track;
            uint8_t running = 0;
            size_t i = start;
            while( i < end )
            {
                uint32_t delta = 0;
                if( !ReadVarLen( inBytes, i, end, delta ) || i >= end )
                {
                    break;
                }
                WriteVarLen( track, delta );
                uint8_t status = inBytes[i];
                if( status == 0xFF || status == 0xF0 || status == 0xF7 )
                {
                    const size_t eventStart = i;
                    i += status == 0xFF ? 2 : 1;
                    uint32_t dataLength = 0;
                    if( !ReadVarLen( inBytes, i, end, dataLength ) )
                    {
                        break;
                    }
                    i = std::min<size_t>( end, i + dataLength );
                    track.append( reinterpret_cast<const char*>( &inBytes[eventStart] ), i - eventStart );
                    continue;
                }
                if( status & 0x80 )
                {
                    running = status;
                    ++i;
                }
                else if( !running )
                {
                    break;
                }
                const uint8_t type = running & 0xF0;
                const size_t dataBytes = type == 0xC0 || type == 0xD0 ? 1 : 2;
                if( i + dataBytes > end )
                {
                    break;
                }
                track.push_back( static_cast<char>( running ) );
                track.append( reinterpret_cast<const char*>( &inBytes[i] ), dataBytes );
                i += dataBytes;
            }
            outBytes.append( "MTrk", 4 );
            const uint32_t newLength = static_cast<uint32_t>( track.size() );
            const char lengthBytes[4] = { static_cast<char>( newLength >> 24 ), static_cast<char>( newLength >> 16 ), static_cast<char>( newLength >> 8 ), static_cast<char>( newLength ) };
            outBytes.append( lengthBytes, 4 );
            outBytes += track;
            pos = start + length;
        }
        return true;
    }
}


bool CustomTrackDefineTest::ReadMidi( smf::MidiFile& outMidi, const std::string& inPath )
{
    std::ifstream file( inPath, std::ios::binary );
    if( !file )
    {
        return false;
    }
    const std::vector<uint8_t> bytes( ( std::istreambuf_iterator<char>( file ) ), std::istreambuf_iterator<char>() );
    std::string normalized;
    if( !NormalizeRunningStatus( bytes, normalized ) )
    {
        return false;
    }
    std::istringstream stream( normalized );
    if( !outMidi.read( stream ) )
    {
        return false;
    }
    outMidi.doTimeAnalysis();
    return true;
}

bool CustomTrackDefineTest::ParseMidi( Path& inFilePath, TrackData& outTrackData, LegacySongMetaData& inLegacyData )
{
    smf::MidiFile midifile;
    if( !ReadMidi( midifile, Path( inFilePath.FullPath + "/notes.mid" ).FullPath ) )
    {
        return false;
    }
    //midifile.linkNotePairs();
    //midifile.splitTracks();

    if( false )
    {
        int tracks = midifile.getTrackCount();
        std::cout << "TPQ: " << midifile.getTicksPerQuarterNote() << std::endl;
        if( tracks > 1 ) std::cout << "TRACKS: " << tracks << std::endl;
        for( int track = 0; track < tracks; track++ )
        {
            if( tracks > 1 ) std::cout << "\nTrack " << track << std::endl;
            std::cout << "Tick\tSeconds\tDur\tMessage" << std::endl;
            for( int event = 0; event < midifile[track].size(); event++ )
            {
                std::cout << std::dec << midifile[track][event].tick;
                std::cout << '\t' << std::dec << midifile[track][event].seconds;
                std::cout << '\t';
                if( midifile[track][event].isNoteOn() )
                    std::cout << midifile[track][event].getDurationInSeconds();
                std::cout << '\t' << std::hex;
                for( int i = 0; i < static_cast<int>( midifile[track][event].size() ); i++ )
                    std::cout << (int)midifile[track][event][i] << ' ';
                std::cout << std::endl;
            }
        }
    }

    outTrackData.m_noteData.clear();
    outTrackData.m_beats.clear();
    outTrackData.m_noteCount = 0;

    const int tracks = midifile.getTrackCount();
    int drumTrackIndex = -1;
    for( int track = 0; track < tracks && drumTrackIndex < 0; ++track )
    {
        for( int event = 0; event < midifile[track].size(); ++event )
        {
            if( midifile[track][event].isTrackName() && midifile[track][event].getMetaContent() == "PART DRUMS" )
            {
                drumTrackIndex = track;
                break;
            }
        }
    }
    if( drumTrackIndex < 0 )
    {
        return false;
    }
    ReadMidiDrumNotes( midifile, drumTrackIndex, inLegacyData.m_proDrums, outTrackData );
    if( outTrackData.m_noteData.empty() )
    {
        return false;
    }
    for( int difficulty = 0; difficulty < TrackData::kReducedDifficulties; ++difficulty )
    {
        outTrackData.m_reducedNotes[difficulty] = ReadMidiDrumChart( midifile, drumTrackIndex, inLegacyData.m_proDrums, static_cast<ChartDifficulty>( difficulty ) );
    }

    // Tempo: the first tempo event, and the beat grid for the highway.
    for( int event = 0; event < midifile[0].size(); ++event )
    {
        if( midifile[0][event].isTempo() )
        {
            outTrackData.m_bpm = static_cast<int>( std::lround( midifile[0][event].getTempoBPM() ) );
            break;
        }
    }
    double lastNote = 0.0;
    for( const NoteData& note : outTrackData.m_noteData )
    {
        lastNote = std::max( lastNote, static_cast<double>( note.m_triggerTime ) );
    }
    outTrackData.m_beats = ReadMidiBeats( midifile, lastNote + 4.0 );
    outTrackData.m_venue = ReadMidiVenue( midifile );
    ReadMidiDrumPhrases( midifile, drumTrackIndex, outTrackData );
    ReadMidiPracticeAssist( midifile, outTrackData );
    return true;
}


void CustomTrackDefineTest::ReadMidiDrumNotes( smf::MidiFile& inMidi, int inDrumTrack, bool inProDrums, TrackData& outTrackData )
{
    for( const NoteData& note : ReadMidiDrumChart( inMidi, inDrumTrack, inProDrums, ChartDifficulty::Expert ) )
    {
        outTrackData.m_noteData.push_back( note );
        ++outTrackData.m_noteCount;
    }
}


std::vector<NoteData> CustomTrackDefineTest::ReadMidiDrumChart( smf::MidiFile& inMidi, int inDrumTrack, bool inProDrums, ChartDifficulty inDifficulty )
{
    std::vector<NoteData> notes;
    if( inDrumTrack < 0 || inDrumTrack >= inMidi.getTrackCount() || inDifficulty == ChartDifficulty::Count )
    {
        return notes;
    }
    auto& drumTrack = inMidi[inDrumTrack];
    const bool expert = inDifficulty == ChartDifficulty::Expert;
    const int difficultyIndex = static_cast<int>( inDifficulty );
    // Each difficulty's five gems sit 12 notes apart: Easy 60-64, Medium 72-76, Hard 84-88, Expert
    // 96-100. Kick, snare, yellow, blue, green from its base.
    const int baseKey = 60 + 12 * difficultyIndex;

    // Rock Band pro drums: yellow, blue and green gems are cymbals unless a tom marker (110, 111,
    // 112) covers them. Collect those spans, and whether the chart marks dynamics (velocity 1 is a
    // ghost note, 127 an accent, after an "[ENABLE_CHART_DYNAMICS]" text event).
    struct Span { int Start; int End; };
    std::map<int, std::vector<Span>> tomMarkers;
    std::map<int, int> openMarker;
    // Phase Shift's drum techniques, as SysEx phrases: F0 'P' 'S' 00 00 <difficulty> <code> <1 on
    // / 0 off> F7. Difficulty 0 Easy to 3 Expert, FF every difficulty (this chart's and FF are read). Codes:
    // 5 hi-hat open, 6 hi-hat pedal, 7 snare rimshot, 8 hi-hat sizzle (YARG.Core's
    // PhaseShiftSysEx). A phrase covers its start tick up to its end tick, not the end itself.
    constexpr int kHiHatOpen = 5;
    constexpr int kHiHatPedal = 6;
    constexpr int kSnareRimshot = 7;
    constexpr int kHiHatSizzle = 8;
    std::map<int, std::vector<Span>> techniques;
    std::map<int, int> openTechnique;
    // Drumsmith's own strokes, which a Rock Band gem cannot say: SysEx phrases F0 7D 'D' 'S'
    // <difficulty> <gem> <code> <1 on / 0 off> F7 (7D is MIDI's manufacturer ID for non-commercial
    // use, so no other game reads them; they play the plain gem underneath). The gem is its offset
    // from the difficulty's kick (1 red, 2 yellow, 3 blue, 4 green). Codes: 1 crash 2, 2 splash,
    // 3 china (on a cymbal gem), 4 bell (on a cymbal gem), 5 cross-stick (on the snare). Difficulty
    // 0 Easy to 3 Expert (no FF: SysEx data bytes stop at 7F). A phrase covers its start tick up
    // to its end tick, like Phase Shift's.
    static constexpr int kStrokeCrash2 = 1;
    static constexpr int kStrokeSplash = 2;
    static constexpr int kStrokeChina = 3;
    static constexpr int kStrokeBell = 4;
    static constexpr int kStrokeCrossStick = 5;
    std::map<int, std::vector<Span>> strokes;   // keyed by gem * 256 + code
    std::map<int, int> openStroke;
    // "[mix <difficulty> drums<N><suffix>]" sets a difficulty's drum mix from there on (0 Easy to
    // 3 Expert): N picks the stems, which the game doesn't use, and the suffix "d" starts a disco
    // flip, where the red gems are the hi-hat and the yellow gems the snare. The next mix of that
    // difficulty without it ("drums2", "drums2dnoflip", "drums2easy" ...) ends the flip.
    struct Flip { int Tick; bool Flipped; };
    std::vector<Flip> discoFlips;
    bool dynamics = false;
    for( int event = 0; event < drumTrack.size(); ++event )
    {
        const smf::MidiEvent& message = drumTrack[event];
        if( message.isMetaMessage() )
        {
            // The pinned midifile declares getMetaContent() non-const, so read it from a copy.
            const std::string text = smf::MidiEvent( message ).getMetaContent();
            if( text.find( "ENABLE_CHART_DYNAMICS" ) != std::string::npos )
            {
                dynamics = true;
            }
            const size_t mix = text.find( "[mix " );
            int mixDifficulty = -1;
            int stems = 0;
            char suffix[16] = { 0 };
            if( mix != std::string::npos && std::sscanf( text.c_str() + mix, "[mix %d drums%d%15[a-z]", &mixDifficulty, &stems, suffix ) >= 2
                && mixDifficulty == difficultyIndex )
            {
                discoFlips.push_back( { message.tick, std::strcmp( suffix, "d" ) == 0 } );
            }
        }
        if( message.size() == 9 && message[0] == 0xF0 && message[1] == 'P' && message[2] == 'S' && message[3] == 0 && message[4] == 0
            && ( message[5] == difficultyIndex || message[5] == 0xFF ) )
        {
            const int code = message[6];
            if( message[7] == 1 )
            {
                openTechnique.try_emplace( code, message.tick );
            }
            else if( openTechnique.count( code ) )
            {
                techniques[code].push_back( { openTechnique[code], message.tick } );
                openTechnique.erase( code );
            }
            continue;
        }
        if( message.size() == 9 && message[0] == 0xF0 && message[1] == 0x7D && message[2] == 'D' && message[3] == 'S'
            && message[4] == difficultyIndex )
        {
            const int stroke = message[5] * 256 + message[6];
            if( message[7] == 1 )
            {
                openStroke.try_emplace( stroke, message.tick );
            }
            else if( openStroke.count( stroke ) )
            {
                strokes[stroke].push_back( { openStroke[stroke], message.tick } );
                openStroke.erase( stroke );
            }
            continue;
        }
        const int key = message.isNoteOn() || message.isNoteOff() ? message.getKeyNumber() : -1;
        if( key < 110 || key > 112 )
        {
            continue;
        }
        if( message.isNoteOn() )
        {
            openMarker[key] = message.tick;
        }
        else if( openMarker.count( key ) )
        {
            tomMarkers[key].push_back( { openMarker[key], message.tick } );
            openMarker.erase( key );
        }
    }
    const bool pro = inProDrums || !tomMarkers.empty();
    const auto underTomMarker = [&tomMarkers]( int inMarker, int inTick ) {
        for( const Span& span : tomMarkers[inMarker] )
        {
            if( inTick >= span.Start && inTick < span.End )
            {
                return true;
            }
        }
        return false;
    };

    std::stable_sort( discoFlips.begin(), discoFlips.end(), []( const Flip& a, const Flip& b ) { return a.Tick < b.Tick; } );
    const auto discoFlipped = [&discoFlips]( int inTick ) {
        bool flipped = false;
        for( const Flip& flip : discoFlips )
        {
            if( flip.Tick > inTick )
            {
                break;
            }
            flipped = flip.Flipped;
        }
        return flipped;
    };

    const auto underTechnique = [&techniques]( int inCode, int inTick ) {
        for( const Span& span : techniques[inCode] )
        {
            if( inTick >= span.Start && ( inTick < span.End || inTick == span.Start ) )
            {
                return true;
            }
        }
        return false;
    };

    const auto underStroke = [&strokes]( int inGem, int inCode, int inTick ) {
        for( const Span& span : strokes[inGem * 256 + inCode] )
        {
            if( inTick >= span.Start && ( inTick < span.End || inTick == span.Start ) )
            {
                return true;
            }
        }
        return false;
    };

    // Which cymbal a cymbal gem is, when a stroke phrase names one other than the gem's own.
    const auto otherCymbal = [&underStroke]( int inGem, int inTick ) {
        return underStroke( inGem, kStrokeCrash2, inTick ) ? PadId::Crash2
            : underStroke( inGem, kStrokeSplash, inTick ) ? PadId::Splash
            : underStroke( inGem, kStrokeChina, inTick ) ? PadId::China
            : PadId::Invalid;
    };

    // Expert notes: 95 double-kick, 96 kick, 97 snare, 98 yellow, 99 blue, 100 green. 102 is
    // Drumsmith's own: the hi-hat pedal, which Rock Band has no note for (101 is a five-lane
    // chart's orange gem; nothing else uses 102, and other games skip it). The double kick and
    // the pedal are Expert's only; the other difficulties have their five gems. 109, Clone Hero's
    // flam marker, is not read: a flam plays as a single stroke.
    for( int event = 0; event < drumTrack.size(); ++event )
    {
        const smf::MidiEvent& message = drumTrack[event];
        if( !message.isNoteOn() )
        {
            continue;
        }
        const int key = message.getKeyNumber();
        const int gem = key == 95 && expert ? 0 : key == 102 && expert ? 6 : key >= baseKey && key <= baseKey + 4 ? key - baseKey : -1;
        PadId pad = PadId::Invalid;
        // In a disco flip the red gem is the hi-hat and the yellow gem the snare, tom marker or not.
        const bool flipped = ( gem == 1 || gem == 2 ) && discoFlipped( message.tick );
        // A cymbal gem a stroke phrase names as another cymbal (only where the gem is a cymbal:
        // a pro chart, no tom marker).
        const bool cymbal = !flipped && gem >= 2 && gem <= 4 && pro && !underTomMarker( 108 + gem, message.tick );
        const PadId named = cymbal ? otherCymbal( gem, message.tick ) : PadId::Invalid;
        switch( gem )
        {
        case 0: pad = PadId::Bass; break;
        case 1:
            if( !flipped )
            {
                pad = PadId::Snare;
            }
            else if( underTechnique( kHiHatPedal, message.tick ) )
            {
                pad = PadId::HiHatPedal;
            }
            else
            {
                pad = underTechnique( kHiHatOpen, message.tick ) || underTechnique( kHiHatSizzle, message.tick ) ? PadId::OpenHiHat : PadId::ClosedHiHat;
            }
            break;
        case 2:
            // A stroke phrase naming another cymbal comes first; a hi-hat technique makes the
            // yellow gem the hi-hat, pro chart or not.
            if( flipped )
            {
                pad = PadId::Snare;
            }
            else if( named != PadId::Invalid )
            {
                pad = named;
            }
            else if( underTechnique( kHiHatPedal, message.tick ) )
            {
                pad = PadId::HiHatPedal;
            }
            else if( underTechnique( kHiHatOpen, message.tick ) || underTechnique( kHiHatSizzle, message.tick ) )
            {
                // Drumsmith has no half-open hi-hat: a sizzle is played open.
                pad = PadId::OpenHiHat;
            }
            else
            {
                pad = !pro || underTomMarker( 110, message.tick ) ? PadId::HighTom : PadId::ClosedHiHat;
            }
            break;
        case 3: pad = !cymbal ? PadId::MidTom : named != PadId::Invalid ? named : PadId::Ride; break;
        case 4: pad = !cymbal ? PadId::FloorTom : named != PadId::Invalid ? named : PadId::Crash1; break;
        case 6: pad = PadId::HiHatPedal; break;
        default: break;
        }
        if( pad == PadId::Invalid )
        {
            continue;
        }
        NoteData note;
        note.m_triggerTime = static_cast<float>( message.seconds );
        note.m_triggerTimeMS = static_cast<uint32_t>( std::lround( message.seconds * 1000.0 ) );
        note.m_editorLane = pad;
        note.m_noteName = PadUtils::GetPadId( pad );
        const int velocity = message.getVelocity();
        note.m_velocity = !dynamics ? 100 : velocity <= 1 ? 30 : velocity >= 127 ? 127 : 100;
        note.m_secondPedal = expert && key == 95;
        if( pad == PadId::Snare && underStroke( 1, kStrokeCrossStick, message.tick ) )
        {
            note.m_articulation = Articulation::CrossStick;
        }
        else if( pad == PadId::Snare && underTechnique( kSnareRimshot, message.tick ) )
        {
            note.m_articulation = Articulation::Rim;
        }
        else if( cymbal && pad != PadId::ClosedHiHat && pad != PadId::OpenHiHat && pad != PadId::HiHatPedal && underStroke( gem, kStrokeBell, message.tick ) )
        {
            note.m_articulation = Articulation::Bell;
        }
        notes.push_back( note );
    }
    return notes;
}


void CustomTrackDefineTest::ReadMidiDrumPhrases( smf::MidiFile& inMidi, int inDrumTrack, TrackData& outTrackData )
{
    // PART DRUMS phrase markers, each held for its span: 116 star power (overdrive), 103 a drum
    // solo, 120-124 a fill that activates star power (one fill however many of the five are held),
    // 126 a single-lane roll and 127 a two-lane roll (both Expert; Clone Hero's velocity 41-50
    // "Hard too" is not read: the phrases kept are Expert's, whatever difficulty is played).
    // The big rock ending is a 120-124 span too: RB3 charts put EVENTS' [coda] on its first tick;
    // older ones only mark it on every part at once, where guitar, bass and keys have no other use
    // for 120-124. A drum fill at or after [coda], or overlapping another part's 120-124, is it.
    outTrackData.m_starPower.clear();
    outTrackData.m_drumFills.clear();
    outTrackData.m_drumSolos.clear();
    outTrackData.m_bigRockEndings.clear();
    outTrackData.m_drumRolls.clear();
    outTrackData.m_drumDoubleRolls.clear();
    if( inDrumTrack < 0 || inDrumTrack >= inMidi.getTrackCount() )
    {
        return;
    }
    struct TickSpan { int Start; int End; };
    int codaTick = -1;
    std::vector<TickSpan> otherPartEndings;
    for( int track = 0; track < inMidi.getTrackCount(); ++track )
    {
        std::string name;
        for( int i = 0; i < inMidi[track].size() && name.empty(); ++i )
        {
            if( inMidi[track][i].isTrackName() )
            {
                name = smf::MidiEvent( inMidi[track][i] ).getMetaContent();
            }
        }
        const bool otherPart = name == "PART GUITAR" || name == "PART BASS" || name == "PART KEYS" || name == "PART RHYTHM";
        if( name != "EVENTS" && !otherPart )
        {
            continue;
        }
        int laneStart = -1;
        for( int i = 0; i < inMidi[track].size(); ++i )
        {
            const smf::MidiEvent& message = inMidi[track][i];
            if( name == "EVENTS" )
            {
                // "[coda]" read as ReadMidiVenue reads song events (text, lyric, marker or cue
                // point; spaces, tabs and brackets dropped): sections such as "[prc_coda]" are not
                // it. The earliest wins, whatever track it is in.
                const int type = message.isMetaMessage() ? message.getMetaType() : -1;
                if( type == 0x01 || type == 0x05 || type == 0x06 || type == 0x07 )
                {
                    std::string text = smf::MidiEvent( message ).getMetaContent();
                    text.erase( std::remove_if( text.begin(), text.end(), []( char c ) { return c == ' ' || c == '\t' || c == '[' || c == ']'; } ), text.end() );
                    if( text == "coda" && ( codaTick < 0 || message.tick < codaTick ) )
                    {
                        codaTick = message.tick;
                    }
                }
                continue;
            }
            // One of the five is enough to mark the span; read 120.
            if( ( message.isNoteOn() || message.isNoteOff() ) && message.getKeyNumber() == 120 )
            {
                if( message.isNoteOn() && laneStart < 0 ) laneStart = message.tick;
                else if( !message.isNoteOn() && laneStart >= 0 )
                {
                    otherPartEndings.push_back( { laneStart, message.tick } );
                    laneStart = -1;
                }
            }
        }
    }
    const auto isBigRockEnding = [&]( int inStart, int inEnd ) {
        // Still held at [coda]: a regular fill never crosses it.
        if( codaTick >= 0 && inEnd > codaTick )
        {
            return true;
        }
        for( const TickSpan& span : otherPartEndings )
        {
            if( inStart < span.End && span.Start < inEnd )
            {
                return true;
            }
        }
        return false;
    };

    auto& drumTrack = inMidi[inDrumTrack];
    double starStart = -1.0;
    double soloStart = -1.0;
    double fillStart = -1.0;
    int fillStartTick = -1;
    double rollStart = -1.0;
    double doubleRollStart = -1.0;
    bool fillHeld[5] = { false, false, false, false, false };
    const auto close = []( std::vector<VenueData::SpanData>& outSpans, double& ioStart, double inEnd ) {
        if( ioStart >= 0.0 && inEnd > ioStart )
        {
            outSpans.push_back( VenueData::SpanData{ static_cast<float>( ioStart ), static_cast<float>( inEnd ), 0 } );
        }
        ioStart = -1.0;
    };
    // The file's order at one tick is the charting tool's: read every release before the presses
    // at the same tick, so spans charted back to back stay two spans.
    std::vector<const smf::MidiEvent*> phraseNotes;
    for( int event = 0; event < drumTrack.size(); ++event )
    {
        const smf::MidiEvent& message = drumTrack[event];
        if( ( message.isNoteOn() || message.isNoteOff() ) && message.getKeyNumber() >= 103 )
        {
            phraseNotes.push_back( &message );
        }
    }
    std::stable_sort( phraseNotes.begin(), phraseNotes.end(), []( const smf::MidiEvent* a, const smf::MidiEvent* b ) {
        return a->tick != b->tick ? a->tick < b->tick : ( !a->isNoteOn() && b->isNoteOn() );
    } );
    for( const smf::MidiEvent* event : phraseNotes )
    {
        const smf::MidiEvent& message = *event;
        const bool on = message.isNoteOn();
        const int key = message.getKeyNumber();
        if( key == 116 )
        {
            if( on && starStart < 0.0 ) starStart = message.seconds;
            else if( !on ) close( outTrackData.m_starPower, starStart, message.seconds );
        }
        else if( key == 103 )
        {
            if( on && soloStart < 0.0 ) soloStart = message.seconds;
            else if( !on ) close( outTrackData.m_drumSolos, soloStart, message.seconds );
        }
        else if( key == 126 )
        {
            if( on && rollStart < 0.0 ) rollStart = message.seconds;
            else if( !on ) close( outTrackData.m_drumRolls, rollStart, message.seconds );
        }
        else if( key == 127 )
        {
            if( on && doubleRollStart < 0.0 ) doubleRollStart = message.seconds;
            else if( !on ) close( outTrackData.m_drumDoubleRolls, doubleRollStart, message.seconds );
        }
        else if( key >= 120 && key <= 124 )
        {
            fillHeld[key - 120] = on;
            const bool any = fillHeld[0] || fillHeld[1] || fillHeld[2] || fillHeld[3] || fillHeld[4];
            if( on && fillStart < 0.0 )
            {
                fillStart = message.seconds;
                fillStartTick = message.tick;
            }
            else if( !any && fillStart >= 0.0 )
            {
                close( isBigRockEnding( fillStartTick, message.tick ) ? outTrackData.m_bigRockEndings : outTrackData.m_drumFills, fillStart, message.seconds );
            }
        }
    }
}


namespace
{
    // A drummer's animation note (Rock Band's PART DRUMS 24-51, the same on Beatles: Rock Band's
    // RINGO track) as the stroke it plays, after the Rock Band Network drum authoring guide. False
    // for the notes that are not strokes: 25, the held-open hi-hat, and 32, percussion with the
    // right hand (a cowbell or other mounted piece, which the kit doesn't have). 40 and 41 are
    // crash chokes: struck with the right hand (the left hand's choke isn't animated).
    bool DrumStroke( int inKey, float inTime, VenueData::DrumHitData& outHit )
    {
        using Limb = VenueData::Limb;
        using Piece = VenueData::DrumPiece;
        struct Stroke { Limb L; Piece P; bool Soft; };
        static const std::map<int, Stroke> kStrokes = {
            { 24, { Limb::RightFoot, Piece::Kick, false } },
            { 26, { Limb::LeftHand, Piece::Snare, false } }, { 27, { Limb::RightHand, Piece::Snare, false } },
            { 28, { Limb::LeftHand, Piece::Snare, true } }, { 29, { Limb::RightHand, Piece::Snare, true } },
            { 30, { Limb::LeftHand, Piece::HiHat, false } }, { 31, { Limb::RightHand, Piece::HiHat, false } },
            { 34, { Limb::LeftHand, Piece::Crash1, false } }, { 35, { Limb::LeftHand, Piece::Crash1, true } },
            { 36, { Limb::RightHand, Piece::Crash1, false } }, { 37, { Limb::RightHand, Piece::Crash1, true } },
            { 38, { Limb::RightHand, Piece::Crash2, false } }, { 39, { Limb::RightHand, Piece::Crash2, true } },
            { 40, { Limb::RightHand, Piece::Crash1, false } }, { 41, { Limb::RightHand, Piece::Crash2, false } },
            { 42, { Limb::RightHand, Piece::Ride, false } }, { 43, { Limb::LeftHand, Piece::Ride, false } },
            { 44, { Limb::LeftHand, Piece::Crash2, false } }, { 45, { Limb::LeftHand, Piece::Crash2, true } },
            { 46, { Limb::LeftHand, Piece::Tom1, false } }, { 47, { Limb::RightHand, Piece::Tom1, false } },
            { 48, { Limb::LeftHand, Piece::Tom2, false } }, { 49, { Limb::RightHand, Piece::Tom2, false } },
            { 50, { Limb::LeftHand, Piece::FloorTom, false } }, { 51, { Limb::RightHand, Piece::FloorTom, false } },
        };
        const auto stroke = kStrokes.find( inKey );
        if( stroke == kStrokes.end() )
        {
            return false;
        }
        outHit = VenueData::DrumHitData{ inTime, stroke->second.L, stroke->second.P, stroke->second.Soft };
        return true;
    }
}


VenueData CustomTrackDefineTest::ReadMidiVenue( smf::MidiFile& inMidi )
{
    // Rock Band venue authoring (Docs/Stage-Lighting.md, Docs/Venue-and-Band.md):
    //   VENUE / MV VENUE: lighting cues, keyframes, fog, pyro, spotlights, camera cuts (RB2 notes
    //   60-64 + 70-73, "[do_directed_cut x]", RB3 "[coop_x]" / "[directed_x]"), post-processing
    //   (RB2 notes 96-110, RB3 "[x.pp]") and singalongs (85-87). MV VENUE is the music video's cut.
    //   EVENTS: sections and crowd states.
    //   PART DRUMS / GUITAR / BASS / VOCALS / KEYS: the band's animation states ("[idle]", "[play]"
    //   ...), the drummer's limb notes (24-51) and open hi-hat spans (25), expert strums and sung
    //   notes.
    VenueData venue;
    const auto strip = []( std::string inText ) {
        while( !inText.empty() && ( inText.back() == ' ' || inText.back() == '\t' ) ) inText.pop_back();
        if( !inText.empty() && inText.front() == '[' ) inText.erase( 0, 1 );
        if( !inText.empty() && inText.back() == ']' ) inText.pop_back();
        return inText;
    };
    const auto startsWith = []( const std::string& inText, const char* inPrefix ) {
        return inText.rfind( inPrefix, 0 ) == 0;
    };
    // RB2's post-processing notes, in order from 96.
    static const char* kPostNotes[] = { "ProFilm_a", "ProFilm_b", "video_a", "film_16mm", "shitty_tv", "bloom", "film_sepia_ink", "film_silvertone",
        "film_b+w", "video_bw", "contrast_a", "photocopy", "film_blue_filter", "desat_blue", "video_trails" };
    // RB2 camera notes held with a cut (60): its constraints.
    static const std::map<int, const char*> kCameraNotes = { { 61, "no_close" }, { 62, "only_close" }, { 63, "only_far" }, { 64, "no_behind" },
        { 70, "focus_bass" }, { 71, "focus_drums" }, { 72, "focus_guitar" }, { 73, "focus_vocals" } };
    const auto isCameraCut = [&startsWith]( const std::string& inText ) {
        return startsWith( inText, "coop_" ) || startsWith( inText, "directed_" ) || startsWith( inText, "do_directed_cut " );
    };

    for( int track = 0; track < inMidi.getTrackCount(); ++track )
    {
        std::string name;
        for( int i = 0; i < inMidi[track].size() && name.empty(); ++i )
        {
            if( inMidi[track][i].isTrackName() )
            {
                name = inMidi[track][i].getMetaContent();
            }
        }
        const bool isMv = name == "MV VENUE";
        const bool isVenue = name == "VENUE" || isMv;
        const bool isEvents = name == "EVENTS";
        int member = -1;
        if( name == "PART DRUMS" ) member = VenueData::Drums;
        else if( name == "PART GUITAR" ) member = VenueData::Guitar;
        else if( name == "PART BASS" ) member = VenueData::Bass;
        else if( name == "PART VOCALS" ) member = VenueData::Vocals;
        else if( name == "PART KEYS" ) member = VenueData::Keys;
        // Harmony parts: HARM1-3 (RB3) or PART HARM1-3 (some customs).
        int harmony = -1;
        for( int part = 0; part < VenueData::kHarmonyParts; ++part )
        {
            const std::string harm = "HARM" + std::to_string( part + 1 );
            if( name == harm || name == "PART " + harm ) harmony = part;
        }
        if( !isVenue && !isEvents && member < 0 && harmony < 0 )
        {
            continue;
        }
        std::vector<TimedCueData>& cameras = isMv ? venue.m_mvCameras : venue.m_cameras;
        std::vector<TimedCueData>& postFx = isMv ? venue.m_mvPostFx : venue.m_postFx;
        std::map<int, float> held;
        // RB2 note cuts: the notes struck together at one tick make one cut.
        int cutTick = -1;
        float cutTime = 0.f;
        std::string cutTags;
        bool cutHasCut = false;
        const auto flushCut = [&]() {
            if( cutTick >= 0 && cutHasCut )
            {
                cameras.push_back( { cutTime, "auto" + cutTags } );
            }
            cutTick = -1;
            cutTags.clear();
            cutHasCut = false;
        };
        float lastStrum = -1.f;
        for( int i = 0; i < inMidi[track].size(); ++i )
        {
            const smf::MidiEvent& event = inMidi[track][i];
            const float time = static_cast<float>( event.seconds );
            if( event.isMetaMessage() )
            {
                const int type = event.getMetaType();
                if( type != 0x01 && type != 0x05 && type != 0x06 && type != 0x07 )
                {
                    continue;
                }
                const std::string raw = smf::MidiEvent( event ).getMetaContent();
                const std::string text = strip( raw );
                // On the vocal tracks, unbracketed text and lyric events are the lyrics, one per
                // syllable at its note; bracketed text is a cue.
                const bool vocalTrack = member == VenueData::Vocals || harmony >= 0;
                const bool bracketed = !raw.empty() && raw.front() == '[';
                if( vocalTrack && !bracketed && ( type == 0x01 || type == 0x05 ) )
                {
                    if( !text.empty() )
                    {
                        ( harmony >= 0 ? venue.m_harmonyLyrics[harmony] : venue.m_lyrics ).push_back( { time, text } );
                    }
                    continue;
                }
                if( harmony >= 0 )
                {
                    continue;
                }
                if( member == VenueData::Vocals && ( text.find( "tambourine" ) != std::string::npos || text.find( "cowbell" ) != std::string::npos || text.find( "clap" ) != std::string::npos ) )
                {
                    venue.m_vocalCues.push_back( { time, text } );
                    continue;
                }
                if( ( member == VenueData::Guitar || member == VenueData::Bass ) && startsWith( text, "map " ) )
                {
                    ( member == VenueData::Guitar ? venue.m_guitarMaps : venue.m_bassMaps ).push_back( { time, text.substr( 4 ) } );
                    continue;
                }
                if( member >= 0 )
                {
                    if( text == "idle" || text == "play" || text == "mellow" || text == "intense" || startsWith( text, "idle_" ) || startsWith( text, "play_" ) )
                    {
                        venue.m_bandStates[member].push_back( { time, text } );
                    }
                    continue;
                }
                if( isEvents )
                {
                    if( startsWith( text, "section " ) ) venue.m_sections.push_back( { time, text.substr( 8 ) } );
                    else if( startsWith( text, "prc_" ) ) venue.m_sections.push_back( { time, text.substr( 4 ) } );
                    else if( startsWith( text, "crowd_" ) ) venue.m_crowd.push_back( { time, text.substr( 6 ) } );
                    else if( text == "music_start" || text == "music_end" || text == "end" || text == "coda" ) venue.m_songEvents.push_back( { time, text } );
                    continue;
                }
                if( isCameraCut( text ) )
                {
                    cameras.push_back( { time, startsWith( text, "do_directed_cut " ) ? text.substr( 16 ) : text } );
                }
                else if( text.size() > 3 && text.compare( text.size() - 3, 3, ".pp" ) == 0 )
                {
                    postFx.push_back( { time, text.substr( 0, text.size() - 3 ) } );
                }
                else if( isMv )
                {
                    continue;
                }
                else if( startsWith( text, "lighting (" ) && text.back() == ')' )
                {
                    venue.m_lighting.push_back( { time, text.substr( 10, text.size() - 11 ) } );
                }
                else if( text == "verse" || text == "chorus" )
                {
                    venue.m_lighting.push_back( { time, text } );
                }
                else if( text == "FogOn" || text == "FogOff" )
                {
                    venue.m_fog.push_back( { time, text == "FogOn" } );
                }
                else if( startsWith( text, "bonusfx" ) )
                {
                    venue.m_bonusFx.push_back( time );
                }
                else if( text == "next" || text == "prev" || text == "first" )
                {
                    venue.m_keyframes.push_back( { time, text == "next" ? VenueData::Keyframe::Next : text == "prev" ? VenueData::Keyframe::Previous : VenueData::Keyframe::First } );
                }
                continue;
            }
            if( !( event.isNoteOn() || event.isNoteOff() ) )
            {
                continue;
            }
            const int key = event.getKeyNumber();
            if( harmony >= 0 )
            {
                // A harmony part's sung notes; its phrases are HARM1's, the same as PART VOCALS'.
                if( key >= 36 && key <= 84 )
                {
                    if( event.isNoteOn() ) held[key] = time;
                    else if( held.count( key ) )
                    {
                        venue.m_harmonyNotes[harmony].push_back( { held[key], time, VenueData::Vocals } );
                        held.erase( key );
                    }
                }
                continue;
            }
            if( member >= 0 )
            {
                if( !event.isNoteOn() )
                {
                    if( member == VenueData::Vocals && key >= 36 && key <= 84 && held.count( key ) )
                    {
                        venue.m_vocalNotes.push_back( { held[key], time, VenueData::Vocals } );
                        held.erase( key );
                    }
                    else if( member == VenueData::Vocals && ( key == 105 || key == 106 ) && held.count( key ) )
                    {
                        venue.m_vocalPhrases.push_back( { held[key], time, VenueData::Vocals } );
                        held.erase( key );
                    }
                    else if( member == VenueData::Guitar && key == 103 && held.count( key ) )
                    {
                        venue.m_guitarSolos.push_back( { held[key], time, VenueData::Guitar } );
                        held.erase( key );
                    }
                    else if( member == VenueData::Drums && key == 25 && held.count( key ) )
                    {
                        venue.m_hiHatOpen.push_back( { held[key], time, VenueData::Drums } );
                        held.erase( key );
                    }
                    continue;
                }
                if( member == VenueData::Guitar && key == 103 )
                {
                    // A solo section, held until its note-off.
                    held[key] = time;
                    continue;
                }
                if( member == VenueData::Vocals )
                {
                    if( ( key >= 36 && key <= 84 ) || key == 105 || key == 106 ) held[key] = time;
                    else if( key == 96 || key == 97 ) venue.m_vocalPercussion.push_back( time );
                }
                else if( member == VenueData::Drums && key == 25 )
                {
                    // Hi-hat pedal up: the hat is open for as long as the note is held.
                    held[key] = time;
                }
                else if( member == VenueData::Drums )
                {
                    VenueData::DrumHitData hit;
                    if( DrumStroke( key, time, hit ) )
                    {
                        venue.m_drumHits.push_back( hit );
                    }
                }
                else if( key >= 40 && key <= 59 && ( member == VenueData::Guitar || member == VenueData::Bass ) )
                {
                    ( member == VenueData::Guitar ? venue.m_guitarFrets : venue.m_bassFrets ).push_back( { time, time, key - 40 } );
                }
                else if( key >= 96 && key <= 100 && time - lastStrum > 0.01f )
                {
                    // Expert gems; a chord's notes land together and strum once.
                    lastStrum = time;
                    ( member == VenueData::Guitar ? venue.m_guitarStrums : member == VenueData::Bass ? venue.m_bassStrums : venue.m_keysStrums ).push_back( time );
                }
                continue;
            }
            if( isEvents )
            {
                continue;
            }
            if( event.isNoteOn() && event.tick != cutTick && ( key == 60 || kCameraNotes.count( key ) ) )
            {
                flushCut();
            }
            if( key == 60 || kCameraNotes.count( key ) )
            {
                if( event.isNoteOn() )
                {
                    cutTick = event.tick;
                    cutTime = time;
                    if( key == 60 ) cutHasCut = true;
                    else cutTags += std::string( " " ) + kCameraNotes.at( key );
                }
                continue;
            }
            if( key >= 96 && key <= 110 )
            {
                if( event.isNoteOn() ) postFx.push_back( { time, kPostNotes[key - 96] } );
                continue;
            }
            if( isMv )
            {
                continue;
            }
            if( ( key >= 37 && key <= 41 ) || ( key >= 85 && key <= 87 ) )
            {
                if( event.isNoteOn() )
                {
                    held[key] = time;
                }
                else if( held.count( key ) )
                {
                    if( key <= 41 ) venue.m_spotlights.push_back( { held[key], time, key - 37 } );
                    // 85 bass, 86 drums, 87 guitar.
                    else venue.m_singalong.push_back( { held[key], time, key == 85 ? VenueData::Bass : key == 86 ? VenueData::Drums : VenueData::Guitar } );
                    held.erase( key );
                }
            }
            else if( event.isNoteOn() )
            {
                switch( key )
                {
                case 48: venue.m_keyframes.push_back( { time, VenueData::Keyframe::Next } ); break;
                case 49: venue.m_keyframes.push_back( { time, VenueData::Keyframe::Previous } ); break;
                case 50: venue.m_keyframes.push_back( { time, VenueData::Keyframe::First } ); break;
                default: break;
                }
            }
        }
        flushCut();
    }
    ReadMidiMemberTracks( inMidi, venue );
    const auto byTime = []( const auto& a, const auto& b ) { return a.m_time < b.m_time; };
    const auto byStart = []( const auto& a, const auto& b ) { return a.m_start < b.m_start; };
    std::stable_sort( venue.m_lighting.begin(), venue.m_lighting.end(), byTime );
    std::stable_sort( venue.m_sections.begin(), venue.m_sections.end(), byTime );
    std::stable_sort( venue.m_crowd.begin(), venue.m_crowd.end(), byTime );
    std::stable_sort( venue.m_keyframes.begin(), venue.m_keyframes.end(), byTime );
    std::stable_sort( venue.m_fog.begin(), venue.m_fog.end(), byTime );
    for( auto* cues : { &venue.m_cameras, &venue.m_mvCameras, &venue.m_postFx, &venue.m_mvPostFx } )
    {
        std::stable_sort( cues->begin(), cues->end(), byTime );
    }
    for( auto& states : venue.m_bandStates )
    {
        std::stable_sort( states.begin(), states.end(), byTime );
    }
    std::stable_sort( venue.m_drumHits.begin(), venue.m_drumHits.end(), byTime );
    std::sort( venue.m_bonusFx.begin(), venue.m_bonusFx.end() );
    venue.m_bonusFx.erase( std::unique( venue.m_bonusFx.begin(), venue.m_bonusFx.end(), []( float a, float b ) { return b - a < 0.05f; } ), venue.m_bonusFx.end() );
    std::sort( venue.m_spotlights.begin(), venue.m_spotlights.end(), byStart );
    std::sort( venue.m_singalong.begin(), venue.m_singalong.end(), byStart );
    std::sort( venue.m_vocalNotes.begin(), venue.m_vocalNotes.end(), byStart );
    std::stable_sort( venue.m_guitarFrets.begin(), venue.m_guitarFrets.end(), byStart );
    std::stable_sort( venue.m_bassFrets.begin(), venue.m_bassFrets.end(), byStart );
    std::sort( venue.m_guitarSolos.begin(), venue.m_guitarSolos.end(), byStart );
    std::sort( venue.m_hiHatOpen.begin(), venue.m_hiHatOpen.end(), byStart );
    std::stable_sort( venue.m_lyrics.begin(), venue.m_lyrics.end(), byTime );
    // Phrases: 105 and 106 (RB1's second player) often mark the same lines; keep one of each.
    std::sort( venue.m_vocalPhrases.begin(), venue.m_vocalPhrases.end(), byStart );
    venue.m_vocalPhrases.erase( std::unique( venue.m_vocalPhrases.begin(), venue.m_vocalPhrases.end(), []( const VenueData::SpanData& a, const VenueData::SpanData& b ) {
        return std::fabs( a.m_start - b.m_start ) < 0.01f && std::fabs( a.m_end - b.m_end ) < 0.01f;
    } ), venue.m_vocalPhrases.end() );
    std::sort( venue.m_vocalPercussion.begin(), venue.m_vocalPercussion.end() );
    std::stable_sort( venue.m_vocalCues.begin(), venue.m_vocalCues.end(), byTime );
    for( int part = 0; part < VenueData::kHarmonyParts; ++part )
    {
        std::sort( venue.m_harmonyNotes[part].begin(), venue.m_harmonyNotes[part].end(), byStart );
        std::stable_sort( venue.m_harmonyLyrics[part].begin(), venue.m_harmonyLyrics[part].end(), byTime );
    }
    std::stable_sort( venue.m_guitarMaps.begin(), venue.m_guitarMaps.end(), byTime );
    std::stable_sort( venue.m_bassMaps.begin(), venue.m_bassMaps.end(), byTime );
    std::stable_sort( venue.m_songEvents.begin(), venue.m_songEvents.end(), byTime );
    ReadMidiOpenNotes( inMidi, venue );
    ReadMidiKeysHands( inMidi, venue );
    return venue;
}


namespace
{
    std::string MidiTrackName( smf::MidiFile& inMidi, int inTrack )
    {
        for( int i = 0; i < inMidi[inTrack].size(); ++i )
        {
            if( inMidi[inTrack][i].isTrackName() )
            {
                return smf::MidiEvent( inMidi[inTrack][i] ).getMetaContent();
            }
        }
        return {};
    }


    // A track's notes on the given keys, in time order, every release before the presses at
    // the same tick (charting tools write back-to-back notes either way round).
    std::vector<const smf::MidiEvent*> SortedNotes( smf::MidiFile& inMidi, int inTrack, int inLowKey, int inHighKey )
    {
        std::vector<const smf::MidiEvent*> notes;
        for( int i = 0; i < inMidi[inTrack].size(); ++i )
        {
            const smf::MidiEvent& event = inMidi[inTrack][i];
            if( ( event.isNoteOn() || event.isNoteOff() ) && event.getKeyNumber() >= inLowKey && event.getKeyNumber() <= inHighKey )
            {
                notes.push_back( &event );
            }
        }
        std::stable_sort( notes.begin(), notes.end(), []( const smf::MidiEvent* a, const smf::MidiEvent* b ) {
            return a->tick != b->tick ? a->tick < b->tick : ( !a->isNoteOn() && b->isNoteOn() );
        } );
        return notes;
    }


    // Each held note on the keys as [start, end, key - inLowKey], in time order. A note never
    // released ends where it starts.
    std::vector<VenueData::SpanData> HeldNotes( smf::MidiFile& inMidi, int inTrack, int inLowKey, int inHighKey, std::vector<int>* outStartTicks = nullptr )
    {
        std::vector<VenueData::SpanData> held;
        std::map<int, std::pair<size_t, int>> open;
        for( const smf::MidiEvent* event : SortedNotes( inMidi, inTrack, inLowKey, inHighKey ) )
        {
            const int key = event->getKeyNumber();
            if( event->isNoteOn() )
            {
                if( !open.count( key ) )
                {
                    open[key] = { held.size(), event->tick };
                    held.push_back( { static_cast<float>( event->seconds ), static_cast<float>( event->seconds ), key - inLowKey } );
                    if( outStartTicks ) outStartTicks->push_back( event->tick );
                }
            }
            else if( open.count( key ) )
            {
                held[open[key].first].m_end = static_cast<float>( event->seconds );
                open.erase( key );
            }
        }
        return held;
    }
}


void CustomTrackDefineTest::ReadMidiOpenNotes( smf::MidiFile& inMidi, VenueData& ioVenue )
{
    // Phase Shift's open notes on PART GUITAR / BASS: SysEx F0 'P' 'S' 00 00 <difficulty> 01 <1 on
    // / 0 off> F7 (difficulty 3 Expert, FF all). The green gem under the phrase is played on the
    // open strings. A phrase covers its start tick up to its end tick, not the end itself.
    ioVenue.m_guitarOpenNotes.clear();
    ioVenue.m_bassOpenNotes.clear();
    for( int track = 0; track < inMidi.getTrackCount(); ++track )
    {
        const std::string name = MidiTrackName( inMidi, track );
        if( name != "PART GUITAR" && name != "PART BASS" )
        {
            continue;
        }
        // Expert and every-difficulty phrases each open and close on their own.
        struct Edge { int Tick; bool On; bool All; };
        std::vector<Edge> edges;
        for( int i = 0; i < inMidi[track].size(); ++i )
        {
            const smf::MidiEvent& message = inMidi[track][i];
            if( message.size() == 9 && message[0] == 0xF0 && message[1] == 'P' && message[2] == 'S' && message[3] == 0 && message[4] == 0
                && ( message[5] == 3 || message[5] == 0xFF ) && message[6] == 1 )
            {
                edges.push_back( { message.tick, message[7] == 1, message[5] == 0xFF } );
            }
        }
        if( edges.empty() )
        {
            continue;
        }
        std::stable_sort( edges.begin(), edges.end(), []( const Edge& a, const Edge& b ) { return a.Tick != b.Tick ? a.Tick < b.Tick : ( !a.On && b.On ); } );
        struct TickSpan { int Start; int End; };
        std::vector<TickSpan> phrases;
        int start[2] = { -1, -1 };
        for( const Edge& edge : edges )
        {
            int& open = start[edge.All ? 1 : 0];
            if( edge.On && open < 0 ) open = edge.Tick;
            else if( !edge.On && open >= 0 )
            {
                if( edge.Tick > open ) phrases.push_back( { open, edge.Tick } );
                open = -1;
            }
        }
        // Overlapping phrases (an Expert one inside an every-difficulty one) are one.
        std::sort( phrases.begin(), phrases.end(), []( const TickSpan& a, const TickSpan& b ) { return a.Start < b.Start; } );
        std::vector<TickSpan> merged;
        for( const TickSpan& span : phrases )
        {
            if( !merged.empty() && span.Start <= merged.back().End ) merged.back().End = std::max( merged.back().End, span.End );
            else merged.push_back( span );
        }
        phrases.swap( merged );
        // Expert green is 96.
        std::vector<int> ticks;
        const std::vector<VenueData::SpanData> greens = HeldNotes( inMidi, track, 96, 96, &ticks );
        std::vector<VenueData::SpanData>& open = name == "PART GUITAR" ? ioVenue.m_guitarOpenNotes : ioVenue.m_bassOpenNotes;
        const int member = name == "PART GUITAR" ? VenueData::Guitar : VenueData::Bass;
        size_t phrase = 0;
        for( size_t i = 0; i < greens.size(); ++i )
        {
            while( phrase < phrases.size() && phrases[phrase].End <= ticks[i] )
            {
                ++phrase;
            }
            if( phrase < phrases.size() && phrases[phrase].Start <= ticks[i] )
            {
                open.push_back( { greens[i].m_start, greens[i].m_end, member } );
            }
        }
    }
}


void CustomTrackDefineTest::ReadMidiKeysHands( smf::MidiFile& inMidi, VenueData& ioVenue )
{
    // Rock Band's PART KEYS_ANIM_LH / _RH: the keys each of the keyboardist's hands holds, notes
    // 48-72 (C3 to C5), whatever the gems are.
    ioVenue.m_keysLeftHand.clear();
    ioVenue.m_keysRightHand.clear();
    for( int track = 0; track < inMidi.getTrackCount(); ++track )
    {
        const std::string name = MidiTrackName( inMidi, track );
        if( name == "PART KEYS_ANIM_LH" && ioVenue.m_keysLeftHand.empty() )
        {
            ioVenue.m_keysLeftHand = HeldNotes( inMidi, track, VenueData::kKeysLowKey, VenueData::kKeysLowKey + VenueData::kKeysRange - 1 );
        }
        else if( name == "PART KEYS_ANIM_RH" && ioVenue.m_keysRightHand.empty() )
        {
            ioVenue.m_keysRightHand = HeldNotes( inMidi, track, VenueData::kKeysLowKey, VenueData::kKeysLowKey + VenueData::kKeysRange - 1 );
        }
    }
}


void CustomTrackDefineTest::ReadMidiMemberTracks( smf::MidiFile& inMidi, VenueData& ioVenue )
{
    // Beatles: Rock Band's per-member animation tracks, named for the Beatle. Not documented
    // anywhere; decoded from the one bundled chart that has them (While My Guitar Gently Weeps):
    //   RINGO: the drummer's limb notes, the same map as PART DRUMS 24-51 (241 of its 243 Expert
    //   kicks carry a 24, every 26 and 27 sits on a snare, the 31s on the yellow gem).
    //   PAUL (bass) and GEORGE (lead guitar): notes 40-59 held one after another, the fretting
    //   hand's place on the neck as PART BASS / GUITAR 40-59 mark it.
    // Each fills its member's list only when the PART track gave none. Not read: JOHN (rhythm
    // guitar; the band has no second guitarist), the guitarists' 60-111 (chord shapes, picking and
    // strumming hands, undecoded).
    const bool drumHits = ioVenue.m_drumHits.empty();
    const bool guitarFrets = ioVenue.m_guitarFrets.empty();
    const bool bassFrets = ioVenue.m_bassFrets.empty();
    bool readRingo = false;
    bool readPaul = false;
    bool readGeorge = false;
    for( int track = 0; track < inMidi.getTrackCount(); ++track )
    {
        const std::string name = MidiTrackName( inMidi, track );
        const bool ringo = name == "RINGO" && drumHits && !readRingo;
        const bool paul = name == "PAUL" && bassFrets && !readPaul;
        const bool george = name == "GEORGE" && guitarFrets && !readGeorge;
        if( !ringo && !paul && !george )
        {
            continue;
        }
        readRingo = readRingo || ringo;
        readPaul = readPaul || paul;
        readGeorge = readGeorge || george;
        float hatOpened = -1.f;
        for( const smf::MidiEvent* event : SortedNotes( inMidi, track, ringo ? 24 : 40, ringo ? 51 : 59 ) )
        {
            if( ringo && event->getKeyNumber() == 25 )
            {
                // The hi-hat pedal up: open for as long as the note is held, as on PART DRUMS.
                if( event->isNoteOn() )
                {
                    hatOpened = static_cast<float>( event->seconds );
                }
                else if( hatOpened >= 0.f )
                {
                    ioVenue.m_hiHatOpen.push_back( { hatOpened, static_cast<float>( event->seconds ), VenueData::Drums } );
                    hatOpened = -1.f;
                }
                continue;
            }
            if( !event->isNoteOn() )
            {
                continue;
            }
            const float time = static_cast<float>( event->seconds );
            const int key = event->getKeyNumber();
            VenueData::DrumHitData hit;
            if( ringo && DrumStroke( key, time, hit ) )
            {
                ioVenue.m_drumHits.push_back( hit );
            }
            else if( !ringo )
            {
                ( paul ? ioVenue.m_bassFrets : ioVenue.m_guitarFrets ).push_back( { time, time, key - 40 } );
            }
        }
    }
}


void CustomTrackDefineTest::ReadMidiPracticeAssist( smf::MidiFile& inMidi, TrackData& outTrackData )
{
    // Rock Band's practice-mode assist samples on the EVENTS track: 24 a kick, 25 a snare, 26 a
    // hi-hat, each struck at its note-on. Checked against the bundled charts: 94% of the 24s land
    // on an Expert kick and 96% of the 25s on an Expert snare; the 26s are a steady hi-hat pulse
    // (a third on the yellow gem). The first EVENTS track is read.
    for( std::vector<float>& times : outTrackData.m_practiceAssist )
    {
        times.clear();
    }
    for( int track = 0; track < inMidi.getTrackCount(); ++track )
    {
        if( MidiTrackName( inMidi, track ) != "EVENTS" )
        {
            continue;
        }
        for( int i = 0; i < inMidi[track].size(); ++i )
        {
            const smf::MidiEvent& event = inMidi[track][i];
            const int key = event.isNoteOn() ? event.getKeyNumber() : -1;
            if( key >= 24 && key <= 26 )
            {
                outTrackData.m_practiceAssist[key - 24].push_back( static_cast<float>( event.seconds ) );
            }
        }
        break;
    }
    for( std::vector<float>& times : outTrackData.m_practiceAssist )
    {
        std::sort( times.begin(), times.end() );
        times.erase( std::unique( times.begin(), times.end() ), times.end() );
    }
}


bool CustomTrackDefineTest::ReadMidiBeatTrack( smf::MidiFile& inMidi, double inEndSeconds, std::vector<BeatData>& outBeats )
{
    outBeats.clear();
    // Rock Band's BEAT track: note 12 on each downbeat, 13 on the other beats. Authored, so it
    // carries what the tempo map can't (half-time feels, odd bars, pickups). Both on one tick is
    // one beat, a downbeat.
    std::map<int, bool> ticks;
    for( int track = 0; track < inMidi.getTrackCount(); ++track )
    {
        bool isBeat = false;
        for( int i = 0; i < inMidi[track].size() && !isBeat; ++i )
        {
            isBeat = inMidi[track][i].isTrackName() && inMidi[track][i].getMetaContent() == "BEAT";
        }
        if( !isBeat )
        {
            continue;
        }
        for( int i = 0; i < inMidi[track].size(); ++i )
        {
            const smf::MidiEvent& event = inMidi[track][i];
            if( event.isNoteOn() && ( event.getKeyNumber() == 12 || event.getKeyNumber() == 13 ) )
            {
                ticks[event.tick] = ticks[event.tick] || event.getKeyNumber() == 12;
            }
        }
        break;
    }
    // Without a downbeat it would lose every bar line the tempo map has: not a grid.
    if( ticks.size() < 2 || std::none_of( ticks.begin(), ticks.end(), []( const std::pair<const int, bool>& beat ) { return beat.second; } ) )
    {
        return false;
    }

    std::vector<std::pair<int, bool>> grid( ticks.begin(), ticks.end() );
    // Past the track's last beat (some end before the last note), keep its last beat length and
    // its last bar's length (4 when it never marks two downbeats).
    const int step = std::max( 1, grid.back().first - grid[grid.size() - 2].first );
    int perMeasure = 4;
    int sinceDownbeat = -1;
    for( size_t i = grid.size(); i-- > 0; )
    {
        if( !grid[i].second )
        {
            continue;
        }
        if( sinceDownbeat < 0 )
        {
            sinceDownbeat = static_cast<int>( grid.size() - 1 - i );
            continue;
        }
        perMeasure = std::max( 1, static_cast<int>( grid.size() - 1 - i ) - sinceDownbeat );
        break;
    }
    int beatInMeasure = sinceDownbeat < 0 ? 1 : sinceDownbeat + 1;
    for( int tick = grid.back().first + step; grid.size() < 4000; tick += step )
    {
        const double seconds = inMidi.getTimeInSeconds( tick );
        if( seconds < 0.0 || seconds > inEndSeconds )
        {
            break;
        }
        grid.push_back( { tick, beatInMeasure % perMeasure == 0 } );
        ++beatInMeasure;
    }

    for( const auto& [tick, measure] : grid )
    {
        const double seconds = inMidi.getTimeInSeconds( tick );
        if( ( tick > 0 && seconds < 0.0 ) || seconds > inEndSeconds || outBeats.size() >= 4000 )
        {
            break;
        }
        outBeats.push_back( BeatData{ static_cast<float>( seconds ), measure } );
    }
    if( outBeats.size() < 2 )
    {
        outBeats.clear();
        return false;
    }
    return true;
}


std::vector<BeatData> CustomTrackDefineTest::ReadMidiBeats( smf::MidiFile& inMidi, double inEndSeconds )
{
    std::vector<BeatData> beats;
    const int ticksPerQuarter = inMidi.getTicksPerQuarterNote();
    if( ticksPerQuarter <= 0 )
    {
        return beats;
    }
    if( ReadMidiBeatTrack( inMidi, inEndSeconds, beats ) )
    {
        return beats;
    }
    // Time signature changes (tick, beats per measure, beat length in ticks); 4/4 until the first.
    struct Signature { int Tick; int Beats; int BeatTicks; };
    std::vector<Signature> signatures{ { 0, 4, ticksPerQuarter } };
    for( int track = 0; track < inMidi.getTrackCount(); ++track )
    {
        for( int i = 0; i < inMidi[track].size(); ++i )
        {
            const smf::MidiEvent& event = inMidi[track][i];
            if( event.isTimeSignature() && event.size() >= 5 )
            {
                const int count = std::max( 1, static_cast<int>( event[3] ) );
                const int beatTicks = std::max( 1, ticksPerQuarter * 4 / ( 1 << std::min( 6, static_cast<int>( event[4] ) ) ) );
                if( event.tick == 0 )
                {
                    signatures[0] = { 0, count, beatTicks };
                }
                else
                {
                    signatures.push_back( { event.tick, count, beatTicks } );
                }
            }
        }
    }
    std::sort( signatures.begin(), signatures.end(), []( const Signature& a, const Signature& b ) { return a.Tick < b.Tick; } );

    size_t signature = 0;
    int beatInMeasure = 0;
    for( int tick = 0; tick >= 0 && beats.size() < 4000; tick += signatures[signature].BeatTicks )
    {
        while( signature + 1 < signatures.size() && tick >= signatures[signature + 1].Tick )
        {
            ++signature;
            tick = signatures[signature].Tick;
            beatInMeasure = 0;
        }
        // The library answers -1 past the file's last event (it doesn't extrapolate the tempo).
        const double seconds = inMidi.getTimeInSeconds( tick );
        if( ( tick > 0 && seconds < 0.0 ) || seconds > inEndSeconds )
        {
            break;
        }
        beats.push_back( BeatData{ static_cast<float>( seconds ), beatInMeasure == 0 } );
        beatInMeasure = ( beatInMeasure + 1 ) % signatures[signature].Beats;
    }
    return beats;
}


std::vector<BeatData> CustomTrackDefineTest::ReadMidiBeats( const std::string& inPath, double inEndSeconds )
{
    smf::MidiFile midi;
    if( !ReadMidi( midi, inPath ) )
    {
        return {};
    }
    return ReadMidiBeats( midi, inEndSeconds );
}

