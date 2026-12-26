#include "GigSession.h"
#include "Config/PlayerProfile.h"
#include "CoreGame/BandRoster.h"
#include "CoreGame/Progression.h"
#include "UI/TrackRadioUtils.h"
#include "Venue/VenueRegistry.h"
#include <algorithm>
#include <numeric>

bool GigSession::Begin( const ProgressionGig& inGig, const std::vector<int>& inSetlist )
{
    End();
    if( inSetlist.empty() )
    {
        return false;
    }
    m_active = true;
    m_gigId = inGig.Id;
    m_gigName = inGig.Name;
    m_setlist = inSetlist;
    m_accuracy.assign( inSetlist.size(), -1.0 );
    m_song = 0;
    m_passAccuracy = inGig.PassAccuracy;
    m_setVenue = inGig.Venue;
    VenueRegistry::GigVenue() = inGig.Venue;
    return true;
}


bool GigSession::BeginStory( const ProgressionStorySet& inSet, const std::vector<int>& inSetlist, const PlayerProfile& inProfile, bool inUnlockAll )
{
    End();
    if( inSetlist.empty() || inSetlist.size() != inSet.Songs.size() || std::find( inSetlist.begin(), inSetlist.end(), -1 ) != inSetlist.end() )
    {
        return false;
    }
    m_active = true;
    m_story = true;
    m_oneSitting = inSet.OneSitting;
    m_continuous = inSet.Continuous;
    m_locksOff = inUnlockAll;
    m_storySet = inSet;
    m_gigId = inSet.Id;
    m_gigName = inSet.Name;
    m_setlist = inSetlist;
    m_accuracy.assign( inSetlist.size(), -1.0 );
    m_beaten.assign( inSetlist.size(), false );
    // What the profile has kept. A OneSitting set kept nothing that counts toward this run: every
    // song is to be beaten again, from the first.
    if( !m_oneSitting )
    {
        for( int i = 0; i < SongCount(); ++i )
        {
            m_accuracy[i] = Progression::StorySongBest( inSet, i, inProfile );
            m_beaten[i] = Progression::StorySongBeaten( inSet, i, inProfile );
        }
    }
    // The first song not beaten (Progression::StoryNextSong); from the top once all are.
    const auto next = std::find( m_beaten.begin(), m_beaten.end(), false );
    m_song = next == m_beaten.end() ? 0 : static_cast<int>( next - m_beaten.begin() );
    m_passAccuracy = inSet.PassAccuracy;
    m_setVenue = inSet.Venue;
    ApplyVenue();
    return true;
}


bool GigSession::LaunchCurrent() const
{
    if( !m_active )
    {
        return false;
    }
    if( m_story )
    {
        StageStory( m_storySet, m_song );
        ApplyVenue();
    }
    return TrackRadioUtils::LaunchTrack( CurrentTrack(), TrackLaunch::Gig );
}


int GigSession::NextTrack() const
{
    if( !m_active || IsLastSong() )
    {
        return -1;
    }
    // A show stops at a song a recorded run has failed to beat, until one beats it, and a
    // OneSitting run stops for good at its first such song.
    if( m_story && !m_locksOff && ( m_sittingFailed || ( m_runRecorded && !m_beaten[m_song] ) ) )
    {
        return -1;
    }
    return m_setlist[m_song + 1];
}


int GigSession::Advance()
{
    if( !IsContinuous() || NextTrack() < 0 )
    {
        return -1;
    }
    ++m_song;
    m_runRecorded = false;
    m_runFailed = false;
    StageStory( m_storySet, m_song );
    ApplyVenue();
    return CurrentTrack();
}


const ProgressionStorySong* GigSession::CurrentStorySong() const
{
    return IsStory() && m_song >= 0 && m_song < static_cast<int>( m_storySet.Songs.size() ) ? &m_storySet.Songs[m_song] : nullptr;
}


bool GigSession::IsCreditsSong( const ProgressionStorySet& inSet, int inSong )
{
    if( !inSet.Credits || inSong < 0 || inSong != static_cast<int>( inSet.Songs.size() ) - 1 ) return false;
    const auto& flags = inSet.Songs[inSong].Flags;
    return std::find( flags.begin(), flags.end(), "campaign_finale" ) != flags.end();
}


bool GigSession::IsCreditsSong() const
{
    return IsStory() && IsCreditsSong( m_storySet, m_song );
}


std::string GigSession::StoryVersion( int inTrackIndex ) const
{
    if( !IsStory() )
    {
        return std::string();
    }
    for( const int song : { m_song, m_song + 1 } )
    {
        if( song >= 0 && song < SongCount() && song < static_cast<int>( m_storySet.Songs.size() ) && m_setlist[song] == inTrackIndex )
        {
            return m_storySet.Songs[song].Version;
        }
    }
    return std::string();
}


void GigSession::ApplyVenue() const
{
    const ProgressionStorySong* song = CurrentStorySong();
    VenueRegistry::GigVenue() = song && !song->Venue.empty() ? song->Venue : m_setVenue;
}


void GigSession::StageStory( const ProgressionStorySet& inSet, int inSong )
{
    VenueRegistry::Story() = MakeStage( inSet, inSong );
}


VenueRegistry::StoryStage GigSession::MakeStage( const ProgressionStorySet& inSet, int inSong, const PlayerProfile* inProfile )
{
    VenueRegistry::StoryStage stage;
    if( inSong < 0 || inSong >= static_cast<int>( inSet.Songs.size() ) )
    {
        return stage;
    }
    stage.Set = inSet.Id;
    stage.Song = inSong;
    // The set is played in order, so everything before this song has happened. The band's own
    // state (band_ flags: VenueShow::UpdateStoryBand) is each song's to set, and so are the sky's
    // keys (VenueShow::UpdateStorySky): a song's sky_31 is a key in its own sky even when an
    // earlier song's sky passed through the same hour. The crowd's (crowd_gone), the
    // picture's (tv_off, lens_, cross_), motion speed (rush_) and camera shake (ride_) are each song's too: the next song
    // has its house and a steady, straight picture back.
    const auto own = []( const std::string& inFlag ) {
        for( const char* prefix : { "band_", "sky_", "alt_", "cover_", "towers_", "clear_", "heaps_", "high_", "north_", "detail_", "crowd_", "tv_", "ride_", "lens_", "cross_", "rush_" } )
        {
            if( inFlag.rfind( prefix, 0 ) == 0 )
            {
                return true;
            }
        }
        return false;
    };
    const auto carry = [&stage, &own]( const std::vector<std::string>& inFlags ) {
        for( const std::string& flag : inFlags )
        {
            if( !own( flag ) )
            {
                stage.Flags.insert( flag );
            }
        }
    };
    for( int i = inSet.StageStart( inSong ); i < inSong; ++i )
    {
        const ProgressionStorySong& before = inSet.Songs[i];
        carry( before.Flags );
        for( const ProgressionStorySong::Moment& moment : before.Moments )
        {
            carry( moment.Flags );
        }
    }
    const ProgressionStorySong& song = inSet.Songs[inSong];
    for( const std::string& flag : song.Flags )
    {
        if( stage.Flags.count( flag ) == 0 )
        {
            stage.AtCue.insert( flag );
        }
    }
    stage.Cue = song.Cue;
    stage.NotesUntil = song.NotesUntil;
    for( const auto& guest : song.GuestCast )
    {
        const int member = BandRoster::StageMember( guest.Seat );
        const int body = BandRoster::BodyIndex( guest.Body );
        const int skin = BandRoster::SkinIndex( guest.Clothes );
        if( member >= 0 && guest.Seat != BandRoster::kPlayerSeat && BandRoster::BodyWears( body, skin ) )
        {
            stage.Guests.push_back( { member, body, skin } );
        }
    }
    // A pending audition has no runner-up. These flags never carry to the
    // next song, even when the principal changeover flag stays set.
    for( const auto& cameo : song.NotSelected )
    {
        const auto& seats = ( inProfile ? *inProfile : PlayerProfile::GetInstance() ).BandMembers;
        const auto hired = seats.find( cameo.Seat );
        if( hired != seats.end() && !hired->second.empty() && hired->second != cameo.Id )
        {
            stage.AtCue.insert( "cameo_" + cameo.Id );
        }
    }
    for( const ProgressionStorySong::Moment& moment : song.Moments )
    {
        VenueRegistry::StoryStage::Moment staged;
        staged.Cue = moment.Cue;
        staged.Caption = moment.Caption;
        staged.CaptionSeconds = moment.CaptionSeconds;
        for( const std::string& flag : moment.Flags )
        {
            if( stage.Flags.count( flag ) == 0 )
            {
                staged.Flags.insert( flag );
            }
        }
        if( !staged.Flags.empty() || !staged.Caption.empty() )
        {
            stage.Moments.push_back( std::move( staged ) );
        }
    }
    return stage;
}


bool GigSession::JumpTo( int inSong, bool inForce )
{
    if( !m_active || inSong < 0 || inSong >= SongCount() )
    {
        return false;
    }
    if( inForce )
    {
        m_locksOff = true;
    }
    else if( !SongOpen( inSong ) )
    {
        return false;
    }
    m_song = inSong;
    m_runRecorded = false;
    m_runFailed = false;
    return true;
}


bool GigSession::SongOpen( int inSong ) const
{
    if( !m_active || inSong < 0 || inSong >= SongCount() )
    {
        return false;
    }
    if( !m_story || m_locksOff )
    {
        return true;
    }
    if( m_oneSitting )
    {
        return inSong == 0;
    }
    return inSong == 0 || m_beaten[inSong - 1] || m_beaten[inSong];
}


bool GigSession::CanGoOn() const
{
    if( !m_active || IsLastSong() )
    {
        return false;
    }
    return !m_story || m_locksOff || ( CurrentBeaten() && !m_sittingFailed );
}


bool GigSession::LaunchNext()
{
    if( !CanGoOn() )
    {
        return false;
    }
    ++m_song;
    m_runRecorded = false;
    m_runFailed = false;
    return LaunchCurrent();
}


void GigSession::End()
{
    m_active = false;
    m_story = false;
    m_oneSitting = false;
    m_continuous = false;
    m_setVenue.clear();
    m_storySet = ProgressionStorySet();
    m_setlist.clear();
    m_accuracy.clear();
    m_beaten.clear();
    m_runRecorded = false;
    m_runFailed = false;
    m_sittingFailed = false;
    m_locksOff = false;
    m_song = 0;
    VenueRegistry::GigVenue().clear();
    VenueRegistry::Story() = VenueRegistry::StoryStage();
}


int GigSession::CurrentTrack() const
{
    return m_active && m_song >= 0 && m_song < SongCount() ? m_setlist[m_song] : -1;
}


bool GigSession::SongBeaten( const GigSongRun& inRun, const ProgressionStorySet& inSet )
{
    return !inRun.MeterFailed && inRun.Accuracy >= inSet.PassAccuracy;
}


bool GigSession::SongBeaten( const GigSongRun& inRun ) const
{
    return IsStory() && !IsCreditsSong() && SongBeaten( inRun, m_storySet );
}


GigVerdict GigSession::Verdict( const GigSongRun& inRun, const ProgressionStorySet& inSet )
{
    if( inRun.MeterFailed )
    {
        return GigVerdict::Failed;
    }
    return SongBeaten( inRun, inSet ) ? GigVerdict::Beaten : GigVerdict::NotEnough;
}


double GigSession::ChartAccuracy( int inPerfect, int inGreat, int inGood, int inChartNotes )
{
    const int hits = std::max( 0, inPerfect ) + std::max( 0, inGreat ) + std::max( 0, inGood );
    // (A chart never has fewer notes than were hit; a wrong count can't push it past 100.)
    const int notes = std::max( inChartNotes, hits );
    if( notes <= 0 )
    {
        return 0.0;
    }
    return ( std::max( 0, inPerfect ) + std::max( 0, inGreat ) * 0.75 + std::max( 0, inGood ) * 0.5 ) * 100.0 / notes;
}


bool GigSession::StartOver( const PlayerProfile& inProfile )
{
    if( !IsStory() )
    {
        return false;
    }
    // (Copies: BeginStory ends this session first.)
    const ProgressionStorySet set = m_storySet;
    const std::vector<int> setlist = m_setlist;
    const bool locksOff = m_locksOff;
    return BeginStory( set, setlist, inProfile, locksOff );
}


bool GigSession::RecordSong( int inTrackIndex, const GigSongRun& inRun )
{
    if( !m_active || inTrackIndex != CurrentTrack() || IsCreditsSong() )
    {
        return false;
    }
    m_accuracy[m_song] = std::max( m_accuracy[m_song], inRun.Accuracy );
    if( !m_story )
    {
        return SetDone();
    }
    // A story song: a run that beats it is kept for good (a worse run later takes nothing back).
    // One that doesn't stops a show, and ends a OneSitting run whatever was beaten before it.
    const bool wasPassed = Passed();
    const bool beaten = SongBeaten( inRun, m_storySet );
    m_runRecorded = true;
    m_runFailed = !beaten;
    if( beaten )
    {
        m_beaten[m_song] = true;
    }
    else if( m_oneSitting )
    {
        m_sittingFailed = true;
    }
    return !wasPassed && Passed();
}


bool GigSession::RecordSong( int inTrackIndex, double inAccuracy )
{
    GigSongRun run;
    run.Accuracy = inAccuracy;
    return RecordSong( inTrackIndex, run );
}


bool GigSession::FinishCredits( PlayerProfile& ioProfile )
{
    // A debug jump can reach the film with songs missing. Check the actual run even
    // with the locks off. Never bank partial progress for a failed or skipped sitting.
    if( !IsCreditsSong() || m_sittingFailed || std::find( m_beaten.begin(), m_beaten.end() - 1, false ) != m_beaten.end() - 1 )
    {
        return false;
    }
    m_beaten[m_song] = true;
    // Complete banks all OneSitting flags together. Other sets normally write each
    // flag in Bank, which requires a score and so cannot be used for this slot.
    if( !m_oneSitting ) ioProfile.Story[m_gigId].SetBeaten( m_song );
    return Complete( ioProfile );
}


bool GigSession::CurrentBeaten() const
{
    return IsStory() && m_song >= 0 && m_song < SongCount() && m_beaten[m_song];
}


void GigSession::Bank( PlayerProfile& ioProfile ) const
{
    if( !IsStory() || m_oneSitting || m_song < 0 || m_song >= SongCount() || m_accuracy[m_song] < 0.0 )
    {
        return;
    }
    PlayerProfile::StoryRecord& record = ioProfile.Story[m_gigId];
    if( record.Banked.size() < m_accuracy.size() )
    {
        record.Banked.resize( m_accuracy.size(), -1.0 );
    }
    // The best accuracy of any finished run; beaten only once a run has beaten it.
    record.Banked[m_song] = std::max( record.Banked[m_song], m_accuracy[m_song] );
    if( m_beaten[m_song] )
    {
        record.SetBeaten( m_song );
    }
}


bool GigSession::SetDone() const
{
    if( m_story )
    {
        return Passed();
    }
    return m_active && !m_accuracy.empty() && std::all_of( m_accuracy.begin(), m_accuracy.end(), []( double inAccuracy ) { return inAccuracy >= 0.0; } );
}


double GigSession::AverageAccuracy() const
{
    const int scored = SongCount() - ( IsStory() && IsCreditsSong( m_storySet, SongCount() - 1 ) ? 1 : 0 );
    if( scored == 0 )
    {
        return 0.0;
    }
    double sum = 0.0;
    for( int i = 0; i < scored; ++i )
    {
        sum += std::max( 0.0, m_accuracy[i] );
    }
    return sum / static_cast<double>( scored );
}


bool GigSession::Passed() const
{
    if( !m_active )
    {
        return false;
    }
    if( m_story )
    {
        return !m_beaten.empty() && !m_sittingFailed && std::all_of( m_beaten.begin(), m_beaten.end(), []( bool inBeaten ) { return inBeaten; } );
    }
    return SetDone() && AverageAccuracy() >= m_passAccuracy;
}


bool GigSession::Complete( PlayerProfile& ioProfile ) const
{
    if( !Passed() )
    {
        return false;
    }
    if( m_story )
    {
        PlayerProfile::StoryRecord& record = ioProfile.Story[m_gigId];
        const bool first = !record.Passed;
        record.Passed = true;
        // A OneSitting run kept nothing until now: its songs go in together, as beaten as any.
        if( m_oneSitting )
        {
            if( record.Banked.size() < m_accuracy.size() )
            {
                record.Banked.resize( m_accuracy.size(), -1.0 );
            }
            for( int i = 0; i < SongCount(); ++i )
            {
                record.Banked[i] = std::max( record.Banked[i], m_accuracy[i] );
                record.SetBeaten( i );
            }
        }
        return first;
    }
    return ioProfile.CompletedGigs.insert( m_gigId ).second;
}
