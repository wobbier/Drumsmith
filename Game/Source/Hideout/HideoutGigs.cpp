#include "Hideout/Hideout.h"
#include "Hideout/GigPosterLayout.h"
#include "Engine/Engine.h"
#include "Engine/Input.h"
#include "Engine/World.h"

#include "Components/Transform.h"
#include "Components/UI/UIDocument.h"
#include "Components/UI/UISurface.h"
#include "Config/PlayerProfile.h"
#include "CoreGame/GigSession.h"
#include "CoreGame/Progression.h"
#include "Cores/UI/RmlUiCore.h"
#include "Global/TrackRadio.h"
#include "Materials/StandardMaterial.h"
#include "UI/TrackRadioUtils.h"
#include <RmlUi/Core.h>
#if USING( ME_EDITOR )
#include <imgui.h>
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
    // Keep the paper legible under every room's lighting.
    const Vector3 kPaper( 0.38f, 0.38f, 0.38f );
    const Vector3 kInkLight( 0.82f, 0.82f, 0.82f );

    // Original plates in Tools/Hideout/Posters. The same inks carry across
    // the fold onto the live running order. Width is the pinned print in px.
    struct Print
    {
        const char* Venue;
        const char* Ink;
        const char* Paper;
        const char* Accent;
        int Width;
        int Tilt;
    };

    const Print& Plate( const std::string& inVenue )
    {
        static constexpr Print prints[] = {
            { "StoryBasement",     "#1b1b21", "#fff1cf", "#ffd32e", 157, -4 },
            { "StorySubway",       "#132842", "#fff0ca", "#f39537", 162,  2 },
            { "StoryCoffeeShop",   "#442e32", "#fff1ce", "#84c7b1", 148, -2 },
            { "StoryDiveBar",      "#111f23", "#ffefc0", "#54cb86", 164,  5 },
            { "StoryLegion",       "#1d2a49", "#fff2da", "#e7bc69", 153, -1 },
            { "StoryRollerRink",   "#30144e", "#fff9ce", "#64f6ee", 174, -4 },
            { "StoryRadioStation", "#181d2b", "#fff1cf", "#ffca46", 156,  2 },
            { "StoryFoodCourt",    "#18151e", "#fff3dd", "#bbfb59", 168, -3 },
            { "StorySavior",       "#151329", "#f9dae6", "#ff4a89", 152,  4 },
            { "StoryDriveIn",      "#162449", "#fff0cb", "#ffae54", 172, -2 },
            { "StorySteelMill",    "#1b1b20", "#eedfc4", "#ff672e", 166,  3 },
            { "StoryGardens",      "#143669", "#fff6de", "#86cfe5", 174, -3 },
            { "StoryStadium",      "#0d1d48", "#fff3ce", "#ffb43f", 179,  1 },
            { "StoryEventHorizon", "#0b1121", "#fff2ce", "#edb86d", 181, -2 },
            { "StoryHighway",      "#101830", "#fff3d4", "#ff7949", 162,  4 },
            { "Backyard",          "#352148", "#fff5c2", "#ff644d", 145, -5 },
            { "Club",              "#191524", "#f9efdc", "#ff3949", 155,  3 },
            { "Festival",          "#341b55", "#fff2be", "#ff8155", 166, -3 },
            { "Arena",             "#34142e", "#ffefc5", "#edb641", 177,  2 },
            { "Audition",          "#241925", "#fff0c9", "#ff7c35", 173,  4 },
            { "Campaign",          "#112140", "#ffefc3", "#6be0d0", 177, -3 },
        };
        for( const Print& print : prints )
        {
            if( print.Venue == inVenue ) return print;
        }
        static constexpr Print fallback{ "OpenCall", "#18264b", "#fff4d6", "#ffcb27", 158, 2 };
        return fallback;
    }

    std::string Art( const Print& inPrint )
    {
        return std::string( "img/gigs/" ) + inPrint.Venue + ".png";
    }

    std::string Number( int inValue )
    {
        return ( inValue < 10 ? "0" : "" ) + std::to_string( inValue );
    }

}


void Hideout::BuildGigBoard( Station& inStation )
{
    // Use the same face as camera framing and picking, including the Studio's
    // front-facing cork. Keep the printed paper in metres, independent of slab scale.
    UISurface::WorldRect cork;
    if( !inStation.Screen->GetComponent<UISurface>().GetWorldRect( cork ) ) return;
    EntityHandle frame = m_gigKit.Group( "Gig board prints", nullptr, cork.Center );
    if( !frame ) return;
    Transform& parent = frame->GetComponent<Transform>();
    const float yaw = std::atan2( -cork.Normal.x, -cork.Normal.z ) * 57.29578f;
    parent.SetRotation( Vector3( 0.f, yaw, 0.f ) );

    // From across the room the next show and two local fliers are real paper.
    inStation.Handbills = m_gigKit.Group( "Handbills", &parent, Vector3( 0.f, 0.306f, -0.019f ) );
    if( !inStation.Handbills ) return;
    Transform& handbills = inStation.Handbills->GetComponent<Transform>();
    const Progression& progression = Progression::GetInstance();
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const auto pin = [&]( const std::string& venue, float x, float w ) {
        const Print& print = Plate( venue );
        auto texture = DisplayArt( "Assets/UI/" + Art( print ), 192 );
        if( !texture ) return EntityHandle();
        EntityHandle paper = m_gigKit.Piece( Moonlight::MeshType::Cube, Vector3( x, 0.f, 0.f ),
            Vector3( w, w * 4.f / 3.f, 0.001f ), Vector3( 1.f, 1.f, 1.f ), &handbills, Vector3( 0.f, 0.f, 0.f ), false, "Handbill" );
        if( StandardMaterial* stock = VenueKit::MaterialOf( paper ) )
        {
            paper->GetComponent<Transform>().SetRotation( Vector3( 0.f, 0.f, static_cast<float>( print.Tilt ) ) );
            // The record display loader binds the art upright once it arrives.
            m_pendingArt.push_back( { paper, texture, Vector3( 1.f, 1.f, 1.f ), false } );
            stock->SetRoughness( 1.f );
        }
        m_gigKit.Piece( Moonlight::MeshType::Sphere, Vector3( x, w * 0.56f, -0.005f ),
            Vector3( 0.014f, 0.014f, 0.012f ), Vector3( 0.85f, 0.055f, 0.025f ), &handbills, Vector3( 0.f, 0.f, 0.f ), false, "Thumbtack" );
        return paper;
    };
    std::string next = progression.HasStory() ? "OpenCall" : "Campaign";
    for( const auto& set : progression.StorySets() )
    {
        if( !progression.StoryPassed( set, profile ) && progression.StoryOpen( set, profile )
            && ( !set.PostCredits || progression.StoryFinished( profile ) ) )
        {
            next = set.Venue;
            break;
        }
    }
    inStation.Handbill = pin( progression.PendingAudition( profile ) ? "Audition" : next, 0.f, 0.155f );
    const auto& gigs = progression.Gigs();
    if( !gigs.empty() ) pin( gigs.front().Venue, -0.17f, 0.13f );
    if( gigs.size() > 1 ) pin( gigs[1].Venue, 0.17f, 0.132f );

    // Only the poster that lifts off the board needs a separate mesh.
    inStation.Poster = m_gigKit.Piece( Moonlight::MeshType::Cube, Vector3( 0.f, 0.f, 0.f ),
        Vector3( GigPosterLayout::PaperWidth, GigPosterLayout::PaperHeight, 0.002f ), kPaper, &parent, kInkLight, false, "Open poster" );
    if( !inStation.Poster ) return;
    if( StandardMaterial* material = VenueKit::MaterialOf( inStation.Poster ) )
    {
        material->SetTiling( Vector2( 1.f, -1.f ) );
        material->SetOffset( Vector2( 0.f, 1.f ) );
        material->SetRoughness( 1.f );
    }
    UISurface& face = inStation.Poster->AddComponent<UISurface>();
    face.Resolution = Vector2( 1600.f, 1000.f );
    face.Interactive = false;
    inStation.Poster->AddComponent<UIDocument>( std::string( "Assets/UI/GigPoster.rml" ) ).Visible = false;
    inStation.Poster->SetActive( false );
}


void Hideout::UpdateGigBoard( float inDeltaTime, RmlUiCore& inUi, const char* inModel )
{
    const bool visiting = m_chosen >= 0 && m_chosen < static_cast<int>( m_stations.size() )
        && m_stations[m_chosen].Screen && m_stations[m_chosen].Poster && !m_library;
    const bool reading = visiting && m_panel == "gigs";
    const bool opened = reading && m_gigNav.Level() > 0;
    const bool interactive = reading && !m_debugOpen && !m_noticeShown && !m_freeLook;
    inUi.ModelSetNumber( inModel, "gig_active", visiting ? 1 : 0 );
    for( Station& station : m_stations )
    {
        if( !station.Poster || !station.Screen ) continue;
        const bool here = visiting && &station == &m_stations[m_chosen];
        UIDocument& wall = station.Screen->GetComponent<UIDocument>();
        if( wall.Visible != here )
        {
            if( here ) FillGigs( inUi, inModel );
            wall.Visible = here;
            // Leave the cork active. Hiding its document uncovers the original
            // material. Switch the pin groups together, preserving each unlock.
            VenueKit::SetColor( station.Screen, here ? kPaper : Vector3( 1.f, 1.f, 1.f ), here ? kInkLight : Vector3( 0.f, 0.f, 0.f ) );
            station.Handbills->SetActive( !here );
            for( Transform* pins : station.Screen->GetComponent<Transform>().GetChildren() )
            {
                if( pins && pins->Parent ) pins->Parent->SetActive( !here );
            }
        }
        station.Screen->GetComponent<UISurface>().Interactive = here && interactive && !opened;
        UIDocument& poster = station.Poster->GetComponent<UIDocument>();
        if( poster.Visible != ( here && opened ) )
        {
            poster.Visible = here && opened;
            station.Poster->SetActive( poster.Visible );
            m_posterTime = 0.f;
        }
        station.Poster->GetComponent<UISurface>().Interactive = here && interactive && opened;
        if( !poster.Visible ) continue;
        // Lift off the pin, settle, then move just a few mm. The mesh carries
        // the hit plane with it. Neither camera nor individual lines bob.
        m_posterTime += inDeltaTime;
        const float enter = std::exp( -m_posterTime * 14.f );
        const float wave = std::sin( m_posterTime * 1.45f );
        Transform& transform = station.Poster->GetComponent<Transform>();
        transform.SetPosition( Vector3( 0.f, -0.026f * enter, -GigPosterLayout::Lift * ( 1.f - 0.72f * enter ) + 0.0015f * wave ) );
        transform.SetRotation( Vector3( 4.f * enter, 0.35f * wave, -1.8f * enter - 0.25f ) );
    }
    UpdateGigPreview( inDeltaTime, inUi, inModel, interactive );
    if( !visiting ) return;
    inUi.ModelSetNumber( inModel, "gig_level", m_gigNav.Level() );
    inUi.ModelSetNumber( inModel, "gig_open", m_gigNav.OpenSet() );
    inUi.ModelSetNumber( inModel, "gig_song", m_gigNav.OpenSong() );
    inUi.ModelSetNumber( inModel, "gig_at", m_gigNav.RowAt() );
    inUi.ModelSetNumber( inModel, "gig_song_at", m_gigNav.SongAt() );
    // Fresh surface contexts have no navigation history. Land before the
    // next hit so a snare always picks and the first tom always moves.
    if( interactive && m_gigFocus >= 0 )
    {
        Rml::Context* context = inUi.GetInputContext();
        if( !context || context == inUi.GetContext() ) return;
        const char* selector = m_gigFocus == 0 ? "#wall [autofocus]" : m_gigFocus == 1 ? "#order [autofocus]" : "#choice [autofocus]";
        Rml::Element* target = context->GetRootElement()->QuerySelector( selector );
        if( target && target->IsVisible( true ) && target->Focus( true ) ) m_gigFocus = -1;
    }
}


void Hideout::UpdateGigPreview( float inDeltaTime, RmlUiCore& inUi, const char* inModel, bool inInteractive )
{
    const int row = m_gigNav.RowAt();
    if( !inInteractive || row < 0 || row >= static_cast<int>( m_board.size() ) )
    {
        m_gigPreview = {};
        m_gigPointerMoved = false;
        inUi.ModelSetNumber( inModel, "gig_on_air", -1 );
        inUi.ModelSetString( inModel, "gig_radio", "" );
        return;
    }

    // Move real focus as well as the ticket so the next snare picks the
    // hovered gig. A camera move or the paper swaying under an idle cursor
    // must never take focus back from the kit.
    const BoardRow& card = m_board[row];
    Input& input = GetEngine().GetInput();
#if USING( ME_EDITOR )
    // As in RmlUiCore, an undocked Game View has its own window. SDL's
    // captured game mouse may still be on the main editor window.
    const auto position = ImGui::GetIO().MousePos;
    const Vector2 mouse( position.x, position.y );
#else
    const Vector2 mouse = input.GetMousePosition();
#endif
    // Surface picking may lag input by one frame. Expire the movement even
    // if the pointer stayed inside the same button, before the next tom hit.
    const bool moved = mouse.x != m_gigPointer.x || mouse.y != m_gigPointer.y || input.GetMouseScrollDelta().y != 0.f;
    const bool hover = m_gigFocus < 0 && m_gigNav.Level() < 2 && ( moved || m_gigPointerMoved );
    m_gigPointer = mouse;
    m_gigPointerMoved = hover && moved;
    Rml::Context* context = inUi.GetInputContext();
    if( hover && context && context != inUi.GetContext() )
    {
        Rml::Element* button = context->GetHoverElement();
        while( button && button->GetTagName() != "button" ) button = button->GetParentNode();
        const bool pin = button && m_gigNav.Level() == 0 && button->IsClassSet( "pinup" );
        const bool line = button && m_gigNav.Level() == 1 && button->IsClassSet( "song" );
        if( line && card.Gig )
        {
            // The side gig's only action is PLAY THE GIG. Listen to any
            // line with the mouse without adding dead stops for the kit.
            m_gigNav.FocusSong( button->GetAttribute<int>( "value", -1 ) );
        }
        else if( ( pin || line ) && button != context->GetFocusElement() )
        {
            button->Focus( true );
        }
    }

    const int song = m_gigNav.Level() > 0 ? m_gigNav.SongAt() : m_wallSong;
    const int track = song >= 0 && song < static_cast<int>( card.RadioTracks.size() ) ? card.RadioTracks[song] : -1;
    auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    TrackRadio& radio = TrackRadio::GetInstance();
    const bool available = track >= 0 && track < static_cast<int>( tracks.size() ) && !radio.IsPaused();
    if( m_gigPreview.Update( available ? track : -1, inDeltaTime ) >= 0 )
    {
        radio.Play( { &tracks[track], track, true } );
    }
    const bool onAir = available && radio.GetCurrentTrackIndex() == track && !radio.CanPlayNextTrack();
    inUi.ModelSetNumber( inModel, "gig_on_air", onAir ? song : -1 );
    inUi.ModelSetString( inModel, "gig_radio", onAir ? tracks[track].m_trackName + "  /  " + tracks[track].m_artistName : "" );
}


void Hideout::FillGigs( RmlUiCore& inUi, const char* inModel )
{
    const PlayerProfile& profile = PlayerProfile::GetInstance();
    const Progression& progression = Progression::GetInstance();
    const auto& tracks = TrackDatabase::GetInstance().m_trackList.m_tracks;
    // Hold the place through a debug completion, unless the booking itself
    // changed (an audition arrived, a new set unlocked after the credits).
    const int previous = m_gigNav.RowAt();
    const auto* oldSet = previous < static_cast<int>( m_board.size() ) ? m_board[previous].Story : nullptr;
    m_board.clear();
    std::vector<GigBoardNav::Row> rows;
    if( const ProgressionAudition* audition = progression.PendingAudition( profile ) )
    {
        BoardRow& card = m_board.emplace_back();
        card.Audition = audition;
        card.Print = "Audition";
        card.Name = "Auditions for " + audition->Seat;
        card.Description = audition->Description;
        card.Edition = "AUDITION";
        card.Detail = audition->Optional ? "Pick one to join the band, or keep the seat empty." : "Pick one to join the band.";
        card.State = "NOW";
        card.Booked = true;
        rows.push_back( { GigBoardNav::RowKind::Audition } );
    }
    if( !progression.HasStory() )
    {
        BoardRow& card = m_board.emplace_back();
        card.GetCampaign = true;
        card.Print = "Campaign";
        card.Name = "Story mode";
        card.Description = "Follow the band from a basement to the end of everything. Hold auditions, fill the empty seats and take the show on the road.";
        card.Edition = "CAMPAIGN";
        card.Detail = "Story mode is a separate download. Find it in the store on the laptop.";
        card.State = "GET IT";
        card.Booked = true;
        rows.push_back( { GigBoardNav::RowKind::SideGig, false, true } );
    }

    const auto addSet = [&]( const ProgressionStorySet& set, bool proposed ) {
        BoardRow& card = m_board.emplace_back();
        card.Story = &set;
        card.Setlist = progression.StorySetlist( set, tracks );
        card.Print = set.Venue;
        card.Name = set.Name;
        card.Description = set.Description;
        card.Proposed = proposed;
        card.Edition = proposed ? "PROPOSED" : set.PostCredits ? "ENCORE" : "ACT " + Number( set.Act );
        card.Booked = progression.StoryOpen( set, profile );
        const int count = static_cast<int>( set.Songs.size() );
        const bool passed = progression.StoryPassed( set, profile );
        const int missing = static_cast<int>( std::count( card.Setlist.begin(), card.Setlist.end(), -1 ) );
        if( !card.Booked ) card.Need = progression.Describe( set.Requires, profile );
        card.State = !card.Booked ? "LOCKED" : missing ? "NO CHART" : "BOOKED";
        char text[160];
        if( set.OneSitting && GigSession::IsCreditsSong( set, count - 1 ) )
        {
            std::snprintf( text, sizeof( text ), "Hit %.0f%% on each of the first %d songs in one sitting. Watch the full credits to unlock the last song.",
                set.PassAccuracy, count - 1 );
        }
        else if( set.OneSitting )
        {
            std::snprintf( text, sizeof( text ), "%d songs %s. Hit %.0f%% on every song. Miss the mark and the run ends with nothing kept.",
                count, set.Continuous ? "in one continuous show" : "in one sitting", set.PassAccuracy );
        }
        else if( set.Continuous )
        {
            std::snprintf( text, sizeof( text ), "%d songs in one show. Hit %.0f%% on each to keep the show going.", count, set.PassAccuracy );
        }
        else
        {
            std::snprintf( text, sizeof( text ), "%d songs. Score %.0f%% or better on each to open the next.", count, set.PassAccuracy );
        }
        card.Detail = text;
        int beaten = 0;
        for( int s = 0; s < count; ++s )
        {
            const ProgressionStorySong& song = set.Songs[s];
            GigSong& line = card.Songs.emplace_back();
            line.Title = song.Title;
            line.Artist = song.Artist;
            line.Beaten = progression.StorySongBeaten( set, s, profile );
            beaten += line.Beaten ? 1 : 0;
            const double best = progression.StorySongBest( set, s, profile );
            const auto grade = GigPosterLayout::Accuracy( best, set.PassAccuracy );
            line.Percent = grade.Percent;
            line.Grade = grade.Paper;
            const bool chart = card.Setlist[s] >= 0;
            const bool open = set.OneSitting ? s == 0 : progression.StorySongOpen( set, s, profile );
            line.Open = card.Booked && open && missing == 0;
            line.Practise = card.Booked && chart && TrackRadioUtils::CanPractise( card.Setlist[s] );
            if( line.Open )
            {
                line.Play = !set.OneSitting ? ( line.Beaten ? "PLAY AGAIN" : "PLAY" ) : set.Continuous ? "START THE SHOW" : "START THE RUN";
            }
            if( !chart )
            {
                line.State = "NO CHART";
                line.Detail = "Missing from your library. The set needs every chart.";
            }
            else if( !card.Booked )
            {
                line.State = "LOCKED";
            }
            else if( line.Beaten )
            {
                // A legacy pass may predate per-song accuracy records.
                if( line.Percent.empty() ) line.State = "DONE";
            }
            else if( !open )
            {
                line.State = set.OneSitting ? "IN RUN" : "LOCKED";
                if( !set.OneSitting && s > 0 ) line.Detail = "Finish " + set.Songs[s - 1].Title + " first.";
            }
            else if( best >= 0.0 )
            {
                line.State = "RETRY";
            }
        }
        if( passed || ( card.Booked && !missing && beaten > 0 && count > 0 && !set.OneSitting ) )
        {
            card.State = std::to_string( passed ? 100 : 100 * beaten / count ) + "% DONE";
        }
        if( card.Booked && missing > 0 )
        {
            card.Detail += " Missing " + std::to_string( missing ) + ( missing == 1 ? " chart." : " charts." );
        }
        if( card.Booked && !set.OneSitting )
        {
            card.NextSong = std::clamp( progression.StoryNextSong( set, profile ), 0, std::max( 0, count - 1 ) );
        }
        rows.push_back( { GigBoardNav::RowKind::StorySet, card.Booked, passed, missing == 0 } );
    };
    const bool finished = progression.StoryFinished( profile );
    for( const auto& set : progression.StorySets() )
    {
        if( !set.PostCredits || finished ) addSet( set, false );
    }
    if( DebugAllowed() )
    {
        for( const auto& set : progression.ProposedStorySets() ) addSet( set, true );
    }
    for( const ProgressionGig& gig : progression.Gigs() )
    {
        BoardRow& card = m_board.emplace_back();
        card.Gig = &gig;
        card.Print = gig.Venue;
        card.Name = gig.Name;
        card.Description = gig.Description;
        card.Edition = "SIDE GIG";
        card.Booked = progression.GigOpen( gig, profile );
        const bool done = profile.CompletedGigs.count( gig.Id ) > 0;
        card.State = done ? "PLAYED" : card.Booked ? "BOOKED" : "LOCKED";
        char text[160];
        std::snprintf( text, sizeof( text ), "%d songs at %s. Pass with an average of %.0f%%.", gig.Songs, gig.Venue.c_str(), gig.PassAccuracy );
        card.Detail = text;
        if( card.Booked )
        {
            card.Setlist = progression.Setlist( gig, tracks );
            for( int track : card.Setlist )
            {
                GigSong& line = card.Songs.emplace_back();
                line.Title = tracks[track].m_trackName;
                line.Artist = tracks[track].m_artistName;
                const auto* record = profile.FindSong( TrackDatabase::FavoriteKey( tracks[track] ) );
                if( record && record->Plays > 0 )
                {
                    const auto grade = GigPosterLayout::Accuracy( record->BestAccuracy, gig.PassAccuracy );
                    line.Percent = grade.Percent;
                    line.Grade = grade.Paper;
                }
            }
            if( card.Setlist.empty() )
            {
                card.Detail += " No songs available in your library yet.";
                card.State = "NO SONGS";
            }
        }
        else
        {
            card.Need = progression.Describe( gig.Requires, profile );
        }
        rows.push_back( { GigBoardNav::RowKind::SideGig, !card.Setlist.empty(), done } );
    }

    const int count = static_cast<int>( m_board.size() );
    const int next = GigBoardNav::NextUp( rows );
    if( next >= 0 )
    {
        // Hiring and debug completions can change the next show without reloading the room.
        for( const Station& station : m_stations )
        {
            if( station.Handbill )
            {
                m_pendingArt.erase( std::remove_if( m_pendingArt.begin(), m_pendingArt.end(), [&]( const PendingArt& item ) {
                    return item.Piece == station.Handbill;
                } ), m_pendingArt.end() );
                auto art = DisplayArt( "Assets/UI/" + Art( Plate( m_board[next].Print ) ), 192 );
                m_pendingArt.push_back( { station.Handbill, art, Vector3( 1.f, 1.f, 1.f ), false } );
            }
        }
    }
    if( m_panel != "gigs" || !oldSet || previous >= count || oldSet != m_board[previous].Story )
    {
        m_gigNav.Reset( next );
    }
    m_gigFocus = m_gigNav.Level();
    inUi.ModelSetString( inModel, "gig_band", profile.BandName );
    inUi.ModelSetListCount( inModel, "gigs", count );
    const std::vector<int> radio = Progression::RadioTracks( tracks );
    for( int i = 0; i < count; ++i )
    {
        BoardRow& card = m_board[i];
        card.Finished = rows[i].Done && !card.GetCampaign;
        card.RadioTracks = card.Setlist;
        for( int& track : card.RadioTracks )
        {
            if( !std::binary_search( radio.begin(), radio.end(), track ) ) track = -1;
        }
        const Print& print = Plate( card.Print );
        const auto placement = GigPosterLayout::Place( i, count, print.Width );
        inUi.ModelSetItemNumber( inModel, "gigs", i, "index", i );
        // The rack only needs thumbnails. Reserve full-resolution art for the open sheet.
        inUi.ModelSetItemString( inModel, "gigs", i, "art", Art( print ) + ( count <= 7 ? "#image-448" : "#image-320" ) );
        inUi.ModelSetItemString( inModel, "gigs", i, "state", card.Proposed ? "PROPOSED" : card.State );
        inUi.ModelSetItemString( inModel, "gigs", i, "left", std::to_string( placement.Left ) + "px" );
        inUi.ModelSetItemString( inModel, "gigs", i, "top", std::to_string( placement.Top ) + "px" );
        inUi.ModelSetItemString( inModel, "gigs", i, "width", std::to_string( placement.Width ) + "px" );
        inUi.ModelSetItemString( inModel, "gigs", i, "height", std::to_string( placement.Height ) + "px" );
        inUi.ModelSetItemString( inModel, "gigs", i, "tilt", "rotate(" + std::to_string( print.Tilt ) + "deg)" );
        inUi.ModelSetItemNumber( inModel, "gigs", i, "locked", !card.Booked );
        inUi.ModelSetItemNumber( inModel, "gigs", i, "done", card.Finished );
    }
    if( count > 0 ) FillPoster( inUi, inModel, m_gigNav.RowAt() );
}


void Hideout::FillPoster( RmlUiCore& inUi, const char* inModel, int inIndex )
{
    const BoardRow& card = m_board[inIndex];
    m_wallSong = GigPreview::PosterSong( card.RadioTracks, card.NextSong, card.Finished, TrackRadio::GetInstance().GetCurrentTrackIndex() );
    const Print& print = Plate( card.Print );
    inUi.ModelSetString( inModel, "poster_name", card.Name );
    inUi.ModelSetString( inModel, "poster_kind", card.Story ? "set" : card.Gig ? "gig" : card.Audition ? "audition" : "campaign" );
    inUi.ModelSetString( inModel, "poster_print", Art( print ) );
    inUi.ModelSetString( inModel, "poster_light", std::string( "img/gigs/" ) + print.Venue + "Light.png" );
    inUi.ModelSetString( inModel, "poster_ink", print.Ink );
    inUi.ModelSetString( inModel, "poster_paper", print.Paper );
    inUi.ModelSetString( inModel, "poster_accent", print.Accent );
    inUi.ModelSetString( inModel, "poster_description", card.Description );
    inUi.ModelSetString( inModel, "poster_edition", card.Edition + "   /   " + Number( inIndex + 1 ) );
    inUi.ModelSetString( inModel, "poster_detail", card.Detail );
    inUi.ModelSetString( inModel, "poster_state", card.State );
    inUi.ModelSetString( inModel, "poster_need", card.Need );
    inUi.ModelSetString( inModel, "poster_id", card.Story ? card.Story->Id : "" );
    inUi.ModelSetNumber( inModel, "poster_play", card.GetCampaign || ( card.Gig && !card.Setlist.empty() ) );
    inUi.ModelSetNumber( inModel, "poster_can_mark", card.Booked && std::any_of( card.Songs.begin(), card.Songs.end(), []( const GigSong& line ) { return !line.Beaten; } ) );
    inUi.ModelSetNumber( inModel, "poster_skip", card.Audition && card.Audition->Optional );
    inUi.ModelSetNumber( inModel, "poster_long", card.Description.size() > 255 );
    const bool debug = DebugAllowed() && card.Story && !card.Songs.empty() && card.Setlist.size() == card.Songs.size()
        && std::find( card.Setlist.begin(), card.Setlist.end(), -1 ) == card.Setlist.end();
    inUi.ModelSetNumber( inModel, "poster_debug", debug );
    const int count = static_cast<int>( card.Songs.size() );
    inUi.ModelSetListCount( inModel, "gig_songs", count );
    for( int i = 0; i < count; ++i )
    {
        const GigSong& song = card.Songs[i];
        inUi.ModelSetItemNumber( inModel, "gig_songs", i, "index", i );
        inUi.ModelSetItemString( inModel, "gig_songs", i, "number", Number( i + 1 ) );
        inUi.ModelSetItemString( inModel, "gig_songs", i, "title", song.Title );
        inUi.ModelSetItemString( inModel, "gig_songs", i, "artist", song.Artist );
        inUi.ModelSetItemString( inModel, "gig_songs", i, "state", song.State );
        inUi.ModelSetItemString( inModel, "gig_songs", i, "detail", song.Detail );
        inUi.ModelSetItemString( inModel, "gig_songs", i, "play", song.Play );
        inUi.ModelSetItemString( inModel, "gig_songs", i, "percent", song.Percent );
        inUi.ModelSetItemString( inModel, "gig_songs", i, "grade", song.Grade );
        inUi.ModelSetItemNumber( inModel, "gig_songs", i, "open", song.Open );
        inUi.ModelSetItemNumber( inModel, "gig_songs", i, "beaten", song.Beaten );
        inUi.ModelSetItemNumber( inModel, "gig_songs", i, "practise", song.Practise );
    }
    const int candidates = card.Audition ? static_cast<int>( card.Audition->Candidates.size() ) : 0;
    inUi.ModelSetListCount( inModel, "gig_candidates", candidates );
    for( int i = 0; i < candidates; ++i )
    {
        const auto& person = card.Audition->Candidates[i];
        inUi.ModelSetItemNumber( inModel, "gig_candidates", i, "index", i );
        inUi.ModelSetItemString( inModel, "gig_candidates", i, "name", person.Name );
        inUi.ModelSetItemString( inModel, "gig_candidates", i, "leans", person.Leans );
        inUi.ModelSetItemString( inModel, "gig_candidates", i, "description", person.Description );
        inUi.ModelSetItemString( inModel, "gig_candidates", i, "pitch", person.Pitch );
    }
}
