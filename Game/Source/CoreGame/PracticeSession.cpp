#include "PracticeSession.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace
{
    struct PendingRequest
    {
        bool Set = false;
        PracticeRequest Request;
        // The track it was first taken for (RequestFor); empty until then.
        std::string Key;
    };


    PendingRequest& Pending()
    {
        static PendingRequest pending;
        return pending;
    }


    int NotesBetween( const std::vector<double>& inNoteTimesMs, double inFromMs, double inToMs )
    {
        const auto from = std::lower_bound( inNoteTimesMs.begin(), inNoteTimesMs.end(), inFromMs );
        const auto to = std::lower_bound( from, inNoteTimesMs.end(), inToMs );
        return static_cast<int>( to - from );
    }


    std::string ClockText( double inMs )
    {
        const int seconds = static_cast<int>( std::max( 0.0, inMs ) / 1000.0 );
        char text[16];
        std::snprintf( text, sizeof( text ), "%d:%02d", seconds / 60, seconds % 60 );
        return text;
    }


    void CountNotes( std::vector<PracticeSection>& ioSections, const std::vector<double>& inNoteTimesMs )
    {
        for( PracticeSection& section : ioSections )
        {
            section.Notes = NotesBetween( inNoteTimesMs, section.StartMs, section.EndMs );
        }
    }
}


double PracticePass::Accuracy() const
{
    return PracticeSession::Accuracy( Perfect, Great, Good, Missed, 0.0 );
}


int PracticeSession::SnapSpeed( int inPercent )
{
    const int held = std::clamp( inPercent, kMinSpeedPercent, kMaxSpeedPercent );
    const int snapped = ( ( held + kSpeedStepPercent / 2 ) / kSpeedStepPercent ) * kSpeedStepPercent;
    return std::clamp( snapped, kMinSpeedPercent, kMaxSpeedPercent );
}


int PracticeSession::StepSpeed( int inPercent, int inSteps )
{
    return SnapSpeed( SnapSpeed( inPercent ) + inSteps * kSpeedStepPercent );
}


double PracticeSession::SongToRealMs( double inSongMs, int inSpeedPercent )
{
    // (Full speed is the song's own time, to the last bit.)
    return inSpeedPercent == 100 ? inSongMs : inSongMs * 100.0 / static_cast<double>( std::max( inSpeedPercent, 1 ) );
}


double PracticeSession::RealToSongMs( double inRealMs, int inSpeedPercent )
{
    return inSpeedPercent == 100 ? inRealMs : inRealMs * static_cast<double>( inSpeedPercent ) / 100.0;
}


double PracticeSession::RealOffsetMs( double inHitSongMs, double inNoteSongMs, int inSpeedPercent )
{
    return SongToRealMs( inHitSongMs - inNoteSongMs, inSpeedPercent );
}


double PracticeSession::Accuracy( int inPerfect, int inGreat, int inGood, int inMissed, double inEmpty )
{
    const int judged = inPerfect + inGreat + inGood + inMissed;
    return judged > 0 ? ( inPerfect + inGreat * 0.75 + inGood * 0.5 ) * 100.0 / judged : inEmpty;
}


std::string PracticeSession::SectionTitle( const std::string& inName, int inIndex )
{
    std::string title;
    bool anyUpper = false;
    for( char c : inName )
    {
        anyUpper = anyUpper || std::isupper( static_cast<unsigned char>( c ) ) != 0;
        title += c == '_' ? ' ' : c;
    }
    const size_t first = title.find_first_not_of( ' ' );
    if( first == std::string::npos )
    {
        return "Section " + std::to_string( inIndex + 1 );
    }
    title = title.substr( first, title.find_last_not_of( ' ' ) - first + 1 );
    if( !anyUpper )
    {
        // Rock Band's event names are lower case ("chorus_1"): a capital on each word.
        bool wordStart = true;
        for( char& c : title )
        {
            if( wordStart )
            {
                c = static_cast<char>( std::toupper( static_cast<unsigned char>( c ) ) );
            }
            wordStart = c == ' ';
        }
    }
    return title;
}


std::vector<PracticeSection> PracticeSession::BuildSections( const std::vector<std::pair<double, std::string>>& inMarks, const std::vector<PracticeBeat>& inBeats,
    const std::vector<double>& inNoteTimesMs, double inEndMs )
{
    const double firstNoteMs = inNoteTimesMs.empty() ? 0.0 : inNoteTimesMs.front();
    const double endMs = std::max( inEndMs, inNoteTimesMs.empty() ? 1.0 : inNoteTimesMs.back() + 1.0 );
    std::vector<PracticeSection> sections;

    // The chart's own sections, each to the next one's start.
    std::vector<std::pair<double, std::string>> marks;
    for( const auto& mark : inMarks )
    {
        if( mark.first < endMs )
        {
            marks.emplace_back( std::max( 0.0, mark.first ), mark.second );
        }
    }
    std::stable_sort( marks.begin(), marks.end(), []( const auto& a, const auto& b ) { return a.first < b.first; } );
    if( !marks.empty() && marks.front().first > 0.0 && firstNoteMs < marks.front().first && !inNoteTimesMs.empty() )
    {
        sections.push_back( { "Start", 0.0, marks.front().first, 0 } );
    }
    for( size_t i = 0; i < marks.size(); ++i )
    {
        const double end = i + 1 < marks.size() ? marks[i + 1].first : endMs;
        // Two marks on one tick: the later one names the stretch.
        if( end > marks[i].first )
        {
            sections.push_back( { SectionTitle( marks[i].second, static_cast<int>( sections.size() ) ), marks[i].first, end, 0 } );
        }
    }
    // They are worth looping when at least two of the chart's own have notes in them: one mark,
    // or marks around a single stretch of drums, give nothing to choose between.
    CountNotes( sections, inNoteTimesMs );
    const size_t firstMarked = !sections.empty() && sections.front().StartMs < ( marks.empty() ? 0.0 : marks.front().first ) ? 1 : 0;
    int withNotes = 0;
    for( size_t i = firstMarked; i < sections.size(); ++i )
    {
        withNotes += sections[i].Notes > 0 ? 1 : 0;
    }
    if( withNotes >= 2 )
    {
        return sections;
    }
    sections.clear();

    // No sections to speak of: even chunks of bars from the beat grid, from the first note's bar.
    std::vector<double> beats;
    std::vector<double> bars;
    {
        std::vector<PracticeBeat> sorted = inBeats;
        std::stable_sort( sorted.begin(), sorted.end(), []( const PracticeBeat& a, const PracticeBeat& b ) { return a.TimeMs < b.TimeMs; } );
        for( const PracticeBeat& beat : sorted )
        {
            beats.push_back( beat.TimeMs );
            if( beat.Measure )
            {
                bars.push_back( beat.TimeMs );
            }
        }
        if( bars.size() < 2 )
        {
            // A grid with no bar lines: four beats to the bar.
            bars.clear();
            for( size_t i = 0; i < beats.size(); i += 4 )
            {
                bars.push_back( beats[i] );
            }
        }
    }
    if( bars.size() >= 2 )
    {
        // A grid that stops before the notes do carries on at its last bar's length.
        const double barMs = bars.back() - bars[bars.size() - 2];
        for( int added = 0; barMs >= 250.0 && bars.back() + barMs < endMs && added < 4096; ++added )
        {
            bars.push_back( bars.back() + barMs );
        }
        size_t bar = static_cast<size_t>( std::upper_bound( bars.begin(), bars.end(), firstNoteMs ) - bars.begin() );
        bar = bar > 0 ? bar - 1 : 0;
        const auto barsName = []( size_t inFirst, size_t inLast ) {
            return inLast <= inFirst ? "Bar " + std::to_string( inFirst + 1 ) : "Bars " + std::to_string( inFirst + 1 ) + "-" + std::to_string( inLast + 1 );
        };
        std::vector<std::pair<size_t, size_t>> ranges;
        for( ; bar < bars.size() && bars[bar] < endMs; bar += static_cast<size_t>( kChunkBars ) )
        {
            const size_t next = bar + static_cast<size_t>( kChunkBars );
            const double end = next < bars.size() ? std::min( bars[next], endMs ) : endMs;
            // The last bar that starts inside the chunk.
            const size_t last = static_cast<size_t>( std::lower_bound( bars.begin(), bars.end(), end ) - bars.begin() ) - 1;
            const double start = sections.empty() ? std::min( bars[bar], firstNoteMs ) : bars[bar];
            sections.push_back( { std::string(), start, end, 0 } );
            ranges.emplace_back( bar, std::max( bar, last ) );
        }
        // A last chunk of a bar or so joins the one before it.
        if( sections.size() >= 2 && ranges.back().second - ranges.back().first < 2 )
        {
            sections[sections.size() - 2].EndMs = sections.back().EndMs;
            ranges[ranges.size() - 2].second = ranges.back().second;
            sections.pop_back();
            ranges.pop_back();
        }
        for( size_t i = 0; i < sections.size(); ++i )
        {
            sections[i].Name = barsName( ranges[i].first, ranges[i].second );
        }
        if( !sections.empty() )
        {
            sections.back().EndMs = endMs;
            CountNotes( sections, inNoteTimesMs );
            return sections;
        }
    }

    // No beat grid either: chunks of clock time, from the one the first note is in.
    for( double start = std::floor( firstNoteMs / kChunkMs ) * kChunkMs; start < endMs; start += kChunkMs )
    {
        sections.push_back( { std::string(), start, std::min( start + kChunkMs, endMs ), 0 } );
    }
    if( sections.size() >= 2 && sections.back().EndMs - sections.back().StartMs < kChunkMs * 0.25 )
    {
        sections[sections.size() - 2].EndMs = sections.back().EndMs;
        sections.pop_back();
    }
    for( PracticeSection& section : sections )
    {
        section.Name = ClockText( section.StartMs ) + " - " + ClockText( section.EndMs );
    }
    CountNotes( sections, inNoteTimesMs );
    return sections;
}


double PracticeSession::CountInMs( double inSpanStartMs, const std::vector<PracticeBeat>& inBeats, int inSpeedPercent )
{
    // The nearest bar line that gives a run-up of a sensible length; failing that the nearest
    // beat; failing that (no grid, or the loop is at the top of the song) the plain length.
    double beatMs = -1.0;
    double barMs = -1.0;
    for( const PracticeBeat& beat : inBeats )
    {
        const double songMs = inSpanStartMs - beat.TimeMs;
        const double realMs = SongToRealMs( songMs, inSpeedPercent );
        if( beat.TimeMs < 0.0 || realMs < kCountInMinRealMs || realMs > kCountInMaxRealMs )
        {
            continue;
        }
        if( beatMs < 0.0 || songMs < beatMs )
        {
            beatMs = songMs;
        }
        if( beat.Measure && ( barMs < 0.0 || songMs < barMs ) )
        {
            barMs = songMs;
        }
    }
    if( barMs >= 0.0 )
    {
        return barMs;
    }
    return beatMs >= 0.0 ? beatMs : RealToSongMs( kCountInRealMs, inSpeedPercent );
}


void PracticeSession::Request( const PracticeRequest& inRequest )
{
    Pending() = PendingRequest();
    Pending().Set = true;
    Pending().Request = inRequest;
    Pending().Request.SpeedPercent = SnapSpeed( inRequest.SpeedPercent );
}


void PracticeSession::ClearRequest()
{
    Pending() = PendingRequest();
}


bool PracticeSession::HasRequest()
{
    return Pending().Set;
}


const PracticeRequest* PracticeSession::RequestFor( int inTrackIndex, const std::string& inTrackKey )
{
    PendingRequest& pending = Pending();
    if( !pending.Set || inTrackIndex < 0 || pending.Request.TrackIndex != inTrackIndex )
    {
        return nullptr;
    }
    if( pending.Key.empty() )
    {
        pending.Key = inTrackKey;
    }
    else if( pending.Key != inTrackKey )
    {
        // The library was reloaded and the index is another song's now.
        pending = PendingRequest();
        return nullptr;
    }
    return &pending.Request;
}


const PracticeRequest* PracticeSession::CurrentRequest()
{
    return Pending().Set ? &Pending().Request : nullptr;
}


bool PracticeSession::AmendRequest( const PracticeRequest& inRequest )
{
    PendingRequest& pending = Pending();
    if( !pending.Set || inRequest.TrackIndex < 0 || pending.Request.TrackIndex != inRequest.TrackIndex )
    {
        return false;
    }
    pending.Request = inRequest;
    pending.Request.SpeedPercent = SnapSpeed( inRequest.SpeedPercent );
    return true;
}


PracticeFocus PracticeSession::FocusSection( const std::vector<PracticeSection>& inSections, const std::vector<std::pair<double, Grade>>& inJudged, double inFailedAtMs )
{
    PracticeFocus focus;
    if( inSections.empty() )
    {
        return focus;
    }
    const int count = static_cast<int>( inSections.size() );
    const auto sectionAt = [&inSections, count]( double inMs ) {
        for( int i = 0; i < count; ++i )
        {
            if( inMs < inSections[i].EndMs )
            {
                return i;
            }
        }
        return count - 1;
    };
    std::vector<PracticePass> tally( inSections.size() );
    for( const std::pair<double, Grade>& judged : inJudged )
    {
        PracticePass& pass = tally[static_cast<size_t>( sectionAt( judged.first ) )];
        switch( judged.second )
        {
        case Grade::Perfect: ++pass.Perfect; break;
        case Grade::Great: ++pass.Great; break;
        case Grade::Good: ++pass.Good; break;
        case Grade::Miss: ++pass.Missed; break;
        }
    }
    const auto accuracyOf = [&tally]( int inSection ) {
        const PracticePass& pass = tally[static_cast<size_t>( inSection )];
        return pass.Judged() > 0 ? pass.Accuracy() : -1.0;
    };
    if( inFailedAtMs >= 0.0 )
    {
        focus.Section = sectionAt( inFailedAtMs );
        focus.WhereFailed = true;
        focus.Accuracy = accuracyOf( focus.Section );
        return focus;
    }
    // The worst section with enough notes to say so; failing that, the worst with any.
    for( const int minNotes : { kFocusMinNotes, 1 } )
    {
        for( int i = 0; i < count; ++i )
        {
            const double accuracy = accuracyOf( i );
            if( tally[static_cast<size_t>( i )].Judged() >= minNotes && ( focus.Section < 0 || accuracy < focus.Accuracy ) )
            {
                focus.Section = i;
                focus.Accuracy = accuracy;
            }
        }
        if( focus.Section >= 0 )
        {
            break;
        }
    }
    return focus;
}


std::pair<int, int> PracticeSession::PickSection( int inFirst, int inLast, int inPicked )
{
    if( inPicked < 0 )
    {
        return { inFirst, inLast };
    }
    if( inFirst < 0 )
    {
        return { inPicked, inPicked };
    }
    if( inLast < 0 )
    {
        inLast = inFirst;
    }
    if( inLast < inFirst )
    {
        std::swap( inFirst, inLast );
    }
    if( inPicked < inFirst )
    {
        return { inPicked, inLast };
    }
    if( inPicked > inLast )
    {
        return { inFirst, inPicked };
    }
    if( inFirst == inLast )
    {
        return { -1, -1 };
    }
    if( inPicked == inFirst )
    {
        return { inFirst + 1, inLast };
    }
    if( inPicked == inLast )
    {
        return { inFirst, inLast - 1 };
    }
    return { inPicked, inPicked };
}


void PracticeSession::Begin( std::vector<PracticeSection> inSections, std::vector<PracticeBeat> inBeats, std::vector<double> inNoteTimesMs, const PracticeRequest& inRequest )
{
    *this = PracticeSession();
    m_active = true;
    m_sections = std::move( inSections );
    m_beats = std::move( inBeats );
    m_noteTimesMs = std::move( inNoteTimesMs );
    std::sort( m_noteTimesMs.begin(), m_noteTimesMs.end() );
    m_speedPercent = SnapSpeed( inRequest.SpeedPercent );
    m_keepPitch = inRequest.KeepPitch;
    m_passes = std::max( 0, inRequest.Passes );
    SetLoop( inRequest.FirstSection, inRequest.LastSection );
    BeginPass();
}


void PracticeSession::End()
{
    *this = PracticeSession();
}


bool PracticeSession::SetSpeed( int inPercent )
{
    const int speed = SnapSpeed( inPercent );
    const bool changed = speed != m_speedPercent;
    m_speedPercent = speed;
    return changed;
}


bool PracticeSession::SetKeepPitch( bool inKeepPitch )
{
    const bool changed = inKeepPitch != m_keepPitch;
    m_keepPitch = inKeepPitch;
    return changed;
}


bool PracticeSession::SetLoop( int inFirstSection, int inLastSection )
{
    int first = -1;
    int last = -1;
    if( inFirstSection >= 0 && !m_sections.empty() )
    {
        const int top = static_cast<int>( m_sections.size() ) - 1;
        first = std::clamp( inFirstSection, 0, top );
        last = std::clamp( inLastSection < 0 ? inFirstSection : inLastSection, 0, top );
        if( last < first )
        {
            std::swap( first, last );
        }
    }
    const bool changed = first != m_first || last != m_last;
    m_first = first;
    m_last = last;
    return changed;
}


std::string PracticeSession::SpanTitle() const
{
    if( !IsLooping() )
    {
        return std::string();
    }
    return m_first == m_last ? m_sections[m_first].Name : m_sections[m_first].Name + " to " + m_sections[m_last].Name;
}


double PracticeSession::SpanStartMs() const
{
    return IsLooping() ? m_sections[m_first].StartMs : 0.0;
}


double PracticeSession::SpanEndMs() const
{
    if( IsLooping() )
    {
        return m_sections[m_last].EndMs;
    }
    return m_sections.empty() ? 0.0 : m_sections.back().EndMs;
}


bool PracticeSession::InSpan( double inSongMs ) const
{
    return !IsLooping() || ( inSongMs >= SpanStartMs() && inSongMs < SpanEndMs() );
}


std::pair<size_t, size_t> PracticeSession::SpanNotes() const
{
    if( !IsLooping() )
    {
        return { 0, m_noteTimesMs.size() };
    }
    const auto first = std::lower_bound( m_noteTimesMs.begin(), m_noteTimesMs.end(), SpanStartMs() );
    const auto last = std::lower_bound( first, m_noteTimesMs.end(), SpanEndMs() );
    return { static_cast<size_t>( first - m_noteTimesMs.begin() ), static_cast<size_t>( last - m_noteTimesMs.begin() ) };
}


double PracticeSession::FirstSpanNoteMs() const
{
    const std::pair<size_t, size_t> notes = SpanNotes();
    return notes.first < notes.second ? m_noteTimesMs[notes.first] : SpanStartMs();
}


double PracticeSession::CountInMs() const
{
    return IsLooping() ? CountInMs( SpanStartMs(), m_beats, m_speedPercent ) : 0.0;
}


double PracticeSession::RestartMs() const
{
    return SpanStartMs() - CountInMs();
}


bool PracticeSession::ShouldWrap( double inJudgeSongMs, double inWindowRealMs ) const
{
    if( !IsLooping() || inJudgeSongMs < SpanEndMs() )
    {
        return false;
    }
    // The loop's last note can still be hit until its window closes, which at the very end of a
    // section is a moment past the section's end.
    const std::pair<size_t, size_t> notes = SpanNotes();
    return notes.first >= notes.second || inJudgeSongMs > m_noteTimesMs[notes.second - 1] + RealToSongMs( inWindowRealMs, m_speedPercent );
}


void PracticeSession::BeginPass()
{
    m_current = PracticePass();
    m_current.Number = PassNumber();
    m_current.SpeedPercent = m_speedPercent;
    m_current.FirstSection = m_first;
    m_current.LastSection = m_last;
}


void PracticeSession::Count( Grade inGrade )
{
    switch( inGrade )
    {
    case Grade::Perfect: ++m_current.Perfect; break;
    case Grade::Great: ++m_current.Great; break;
    case Grade::Good: ++m_current.Good; break;
    default: ++m_current.Missed; break;
    }
}


PracticePass PracticeSession::EndPass()
{
    m_current.Number = PassNumber();
    m_current.SpeedPercent = m_speedPercent;
    m_current.FirstSection = m_first;
    m_current.LastSection = m_last;
    const PracticePass pass = m_current;
    m_history.push_back( pass );
    BeginPass();
    return pass;
}


bool PracticeSession::Done() const
{
    return m_passes > 0 && static_cast<int>( m_history.size() ) >= m_passes;
}


double PracticeSession::BestAccuracy() const
{
    const PracticePass* best = BestPass();
    return best ? best->Accuracy() : -1.0;
}


const PracticePass* PracticeSession::BestPass() const
{
    const PracticePass* best = nullptr;
    for( const PracticePass& pass : m_history )
    {
        if( pass.Judged() > 0 && ( !best || pass.Accuracy() > best->Accuracy() ) )
        {
            best = &pass;
        }
    }
    return best;
}


double PracticeSession::LastAccuracy() const
{
    for( auto pass = m_history.rbegin(); pass != m_history.rend(); ++pass )
    {
        if( pass->Judged() > 0 )
        {
            return pass->Accuracy();
        }
    }
    return -1.0;
}


double PracticeSession::LastChange() const
{
    double last = -1.0;
    for( auto pass = m_history.rbegin(); pass != m_history.rend(); ++pass )
    {
        if( pass->Judged() == 0 )
        {
            continue;
        }
        if( last < 0.0 )
        {
            last = pass->Accuracy();
            continue;
        }
        return last - pass->Accuracy();
    }
    return 0.0;
}
