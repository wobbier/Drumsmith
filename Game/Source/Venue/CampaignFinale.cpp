#include "Venue/CampaignFinale.h"
#include "Venue/FinaleTape.h"
#include "CoreGame/BandRoster.h"
#include "CoreGame/Progression.h"
#include "CLog.h"
#include "Path.h"
#include "VFS/VFS.h"
#include <algorithm>
#include <cmath>


namespace
{
    bool PrepareStop( const json& entry, const Progression& inCampaign, CampaignFinale::Stop& stop, std::string& outProblem )
    {
        outProblem = "a stop needs shots and exactly one of Set, Hideout or Gig";
        const int sources = entry.contains( "Set" ) + entry.contains( "Hideout" ) + entry.contains( "Gig" );
        if( sources != 1 || !entry.at( "Shots" ).is_array() || entry["Shots"].empty() ) return false;
        if( entry.contains( "Gig" ) )
        {
            // Borrow only the venue. No setlist, unlock check, story flags or gig results.
            const auto id = entry.at( "Gig" ).get<std::string>();
            const auto* gig = inCampaign.FindGig( id );
            outProblem = "invalid Gig " + id + " (expected a venue and only Gig and Shots)";
            if( !gig || gig->Venue.empty() || entry.size() != 2 ) return false;
            stop.Venue = gig->Venue;
            stop.Stage.Set = "Gig/" + gig->Id;
            return true;
        }
        if( entry.contains( "Hideout" ) )
        {
            const auto id = entry.at( "Hideout" ).get<std::string>();
            outProblem = "invalid Hideout " + id;
            if( id.empty() || entry.contains( "Song" ) || entry.contains( "Through" ) || entry.contains( "Flags" ) ) return false;
            for( const auto& tier : inCampaign.Tiers() )
            {
                if( tier.Id != id || tier.Scene.empty() ) continue;
                stop.Venue = "Hideout/" + id;
                stop.HideoutScene = tier.Scene;
                stop.Stage.Set = stop.Venue;
                return true;
            }
            return false;
        }

        stop.Booking = entry.at( "Set" ).get<std::string>();
        const auto* booking = inCampaign.FindStorySet( stop.Booking );
        outProblem = "unknown set " + stop.Booking;
        if( !booking ) return false;
        stop.Venue = booking->Venue;
        stop.Stage.Set = booking->Id;
        const int count = static_cast<int>( booking->Songs.size() );
        if( entry.contains( "Song" ) )
        {
            // A multi-room booking can appear more than once. Follow the same venue
            // override as the gig, with song numbers as printed on the poster.
            outProblem = "invalid Song for " + stop.Booking;
            if( !entry["Song"].is_number_integer() ) return false;
            const int song = entry["Song"].get<int>();
            if( song < 1 || song > count ) return false;
            stop.Stage.Song = song - 1;
            const auto& venue = booking->Songs[song - 1].Venue;
            if( !venue.empty() ) stop.Venue = venue;
        }
        // Stage only the requested details of a memory. Never replay a song's entire
        // sequence of Moments (the wreck, the fall, or Contact's destruction of the Hall).
        if( entry.contains( "Flags" ) ) stop.Stage.Flags = entry.at( "Flags" ).get<std::set<std::string>>();
        // A story can remove its own props later. For example, the second drink hides
        // the umbrellas. "Through" lets a cut start before that later state exists.
        const int through = entry.value( "Through", stop.Stage.Song < 0 ? count : 0 );
        outProblem = "invalid Through for " + stop.Booking;
        if( through < 0 || through > count ) return false;
        for( int i = 0; i < through; ++i )
        {
            const auto& venue = booking->Songs[i].Venue;
            if( ( venue.empty() ? booking->Venue : venue ) != stop.Venue ) continue;
            for( const auto& flag : booking->Songs[i].Flags )
            {
                if( flag != "campaign_finale" ) stop.Stage.Flags.insert( flag );
            }
        }
        return true;
    }
}


bool CampaignFinale::Load( double inDuration )
{
    std::string text, problem;
    if( VFS::Get().ReadText( Path( kPath ), text ) && Parse( json::parse( text, nullptr, false ), inDuration,
        Progression::GetInstance(), PlayerProfile::GetInstance(), problem ) )
    {
        return true;
    }
    YIKES_FMT( "[Venues] Cannot play %s (%s), keeping the song's venue", kPath, problem.empty() ? "missing" : problem.c_str() );
    return false;
}


bool CampaignFinale::Parse( const json& inEdit, double inDuration, const Progression& inCampaign, const PlayerProfile& inProfile, std::string& outProblem )
{
    *this = {};
    outProblem.clear();
    std::vector<Stop> stops;
    std::string text;
    double duration = 0.0;
    double leadIn = 0.0;
    try
    {
        outProblem = "expected a positive Duration and nonempty Stops";
        if( !inEdit.is_object() || !inEdit.contains( "Stops" ) || !inEdit["Stops"].is_array() || inEdit["Stops"].empty() ) return false;
        const double reference = inEdit.value( "Duration", 0.0 );
        if( !std::isfinite( reference ) || reference <= 0.0 ) return false;
        outProblem = "LeadIn must be a finite, nonnegative number of seconds";
        leadIn = inEdit.value( "LeadIn", 0.0 );
        if( !std::isfinite( leadIn ) || leadIn < 0.0 ) return false;
        duration = std::isfinite( inDuration ) && inDuration > 0.0 ? inDuration : reference;
        const double scale = duration / reference;
        double last = 0.0;
        for( const json& entry : inEdit["Stops"] )
        {
            Stop stop;
            if( !PrepareStop( entry, inCampaign, stop, outProblem ) ) return false;
            for( const json& cut : entry["Shots"] )
            {
                Shot shot;
                // Negative marks are real seconds before playback, independent of the recording.
                const bool first = stops.empty() && stop.Shots.empty();
                const double at = cut.at( "At" ).get<double>();
                shot.At = at < 0.0 ? at : at * scale;
                outProblem = "shots must start at -LeadIn or zero and increase within the edit at " + stop.Stage.Set;
                if( !std::isfinite( shot.At ) || shot.At >= duration || ( first ? at != -leadIn && at != 0.0 : shot.At <= last ) ) return false;
                // Story cues at zero are already set during the count-in. Earlier close-ups
                // can change the view and title, but cannot advance the story or change rooms.
                if( at < 0.0 && ( !stops.empty() || ( !first && cut.contains( "Land" ) ) ) ) return false;
                last = shot.At;
                shot.Tag = cut.value( "Tag", "" );
                const std::string flag = cut.value( "Land", "" );
                if( !flag.empty() && shot.Tag.empty() ) shot.Tag = "story/" + flag;
                if( cut.contains( "Tape" ) )
                {
                    const auto name = cut.at( "Tape" ).get<std::string>();
                    const auto& room = stop.Stage.Set;
                    outProblem = "invalid Tape " + name + " or fallback angle in " + room;
                    for( const auto& cue : FinaleTape::Takes )
                    {
                        if( name == cue.Name && room == cue.Room && shot.Tag == cue.Fallback ) shot.Tape = &cue;
                    }
                    if( !shot.Tape ) return false;
                    // Only the phone on the hood replaces a named portrait. Keep the very
                    // same cue and cast credit when the regular truck camera covers it.
                    const size_t fields = cut.size() - cut.contains( "Right" );
                    if( shot.Tape->Bit == FinaleTape::Action::HoodSelfie )
                    {
                        if( stop.Stage.Song != 0 || !stop.Stage.Has( "pedal_jammed" ) || fields != 5 || flag != "hood_surf" ||
                            cut.value( "Seat", "" ) != "vocals" || !cut.contains( "Label" ) ) return false;
                    }
                    else if( fields != 3 || !cut.contains( "Tag" ) ) return false;
                    BandRoster::Member member;
                    if( !BandRoster::Find( VenueData::MemberName( shot.Tape->Lead ), inCampaign, inProfile, member ) ||
                        ( shot.Tape->Bit == FinaleTape::Action::Doorway && !BandRoster::Find( "vocals", inCampaign, inProfile, member ) ) )
                        shot.Tape = nullptr;
                }
                if( cut.contains( "Focus" ) )
                {
                    outProblem = "Focus needs a camera tag and a distance between 0.3 and 200 metres";
                    shot.Focus = cut.at( "Focus" ).get<float>();
                    if( shot.Tag.empty() || cut.contains( "Seat" ) || !( shot.Focus >= 0.3f && shot.Focus <= 200.f ) ) return false;
                }
                shot.Right = cut.value( "Right", false );
                shot.Wide = cut.value( "Wide", false );
                shot.End = cut.value( "End", false );
                shot.Credit = cut.value( "Credit", "" );
                shot.Independent = shot.End || !shot.Credit.empty();
                shot.Delay = std::max( 0.0, cut.value( "Delay", 0.0 ) ) * ( at < 0.0 ? 1.0 : scale );
                if( !flag.empty() )
                {
                    outProblem = "Land needs a story set at " + stop.Stage.Set;
                    if( stop.Booking.empty() ) return false;
                    stop.Stage.Flags.erase( flag );
                    VenueRegistry::StoryStage::Moment moment;
                    moment.Cue = "time:" + std::to_string( std::max( 0.0, shot.At ) );
                    moment.Flags.insert( flag );
                    stop.Stage.Moments.push_back( std::move( moment ) );
                }
                const json& card = !shot.Credit.empty() ? inEdit.at( "Credits" ).at( shot.Credit ) : cut;
                shot.Label = card.value( "Label", "" );
                shot.Role = card.value( "Role", "" );
                shot.Name = card.value( "Name", "" );
                shot.Also = card.value( "Also", "" );
                if( cut.value( "Band", false ) )
                {
                    shot.Name = inProfile.BandName.empty() ? "The band" : inProfile.BandName;
                }
                if( cut.contains( "Seat" ) )
                {
                    // An empty optional seat gets the cutaway, never a name over a stand-in.
                    const std::string seat = cut["Seat"].get<std::string>();
                    BandRoster::Member member;
                    if( BandRoster::Find( seat, inCampaign, inProfile, member ) )
                    {
                        shot.Member = BandRoster::StageMember( seat );
                        if( !cut.value( "Silent", false ) ) shot.Name = member.Name;
                    }
                }
                text += shot.Label + shot.Role + shot.Name + shot.Also;
                stop.Shots.push_back( std::move( shot ) );
            }
            stops.push_back( std::move( stop ) );
        }
    }
    catch( const json::exception& error )
    {
        outProblem = error.what();
        return false;
    }
    m_text = std::move( text );
    m_duration = duration;
    m_leadIn = leadIn;
    m_stops = std::move( stops );
    outProblem.clear();
    return true;
}


int CampaignFinale::StopAt( double inSeconds ) const
{
    if( m_stops.empty() ) return -1;
    auto after = std::upper_bound( m_stops.begin(), m_stops.end(), inSeconds, []( double time, const Stop& stop ) { return time < stop.At(); } );
    return std::max( 0, static_cast<int>( after - m_stops.begin() ) - 1 );
}


CampaignFinale::Frame CampaignFinale::At( double inSeconds ) const
{
    const int index = StopAt( inSeconds );
    if( index < 0 ) return {};
    const auto& shots = m_stops[index].Shots;
    const auto after = std::upper_bound( shots.begin(), shots.end(), inSeconds, []( double time, const Shot& shot ) { return time < shot.At; } );
    const auto current = after == shots.begin() ? shots.begin() : after - 1;
    const auto& shot = *current;
    const double end = after != shots.end() ? after->At : index + 1 < static_cast<int>( m_stops.size() ) ? m_stops[index + 1].At() : m_duration;
    const double age = inSeconds - shot.At;
    const double span = end - shot.At;
    Frame frame;
    frame.Picture = &shot;
    // Edits with no explicit pre-roll cuts still play their first move over the lead-in.
    const bool opening = index == 0 && current == shots.begin() && shot.At == 0.0 && m_leadIn > 0.0;
    const double progress = opening ? ( inSeconds + m_leadIn ) / m_leadIn : age / span;
    frame.Progress = static_cast<float>( std::clamp( progress, 0.0, 1.0 ) );
    if( !shot.Name.empty() && span > shot.Delay )
    {
        // Keep a production credit steady through adjacent angles. Compare the edit,
        // not the previous rendered frame, so a seek into the card gives the same hold.
        const auto continues = [&]( const Shot& adjacent ) {
            return !shot.Credit.empty() && shot.Credit == adjacent.Credit && shot.Right == adjacent.Right;
        };
        const double fade = std::min( shot.End ? 1.2 : 0.5, ( span - shot.Delay ) * 0.25 );
        const bool carryIn = current != shots.begin() && shot.Delay == 0.0 && continues( *( current - 1 ) );
        const bool carryOut = after != shots.end() && after->Delay == 0.0 && continues( *after );
        const double enter = carryIn ? fade : age - shot.Delay - fade * 0.38;
        const double leave = shot.End || carryOut ? fade : end - inSeconds - fade * 0.32;
        const double edge = std::min( enter, leave );
        const float t = static_cast<float>( std::clamp( edge / fade, 0.0, 1.0 ) );
        frame.Opacity = t * t * ( 3.f - 2.f * t );
    }
    return frame;
}
