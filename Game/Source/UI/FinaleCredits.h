#pragma once
#include "Cores/UI/RmlUiCore.h"
#include "Venue/CampaignFinale.h"
#include "Venue/FinaleAlbum.h"
#include "Venue/VenueTiming.h"

// All reveals follow the same playhead as the cameras. Crossing a cut, a seek
// or a pause never starts a second UI animation clock.
namespace FinaleCredits
{
    inline void Update( RmlUiCore& ui, const CampaignFinale::Frame& frame, bool playing, bool photosReady,
        double seconds, double lastNote, bool cleanCapture, const std::string& band )
    {
        constexpr auto model = "in_game";
        const auto* card = frame.Picture;
        const bool end = card && card->End;
        const double clearAt = cleanCapture ? 0.0 : lastNote + 0.24;
        const bool album = end && playing && photosReady && seconds >= clearAt;
        float alpha = frame.Opacity;
        if( album )
        {
            // The film has the whole last wide to lay out the photos. In game,
            // leave both highways clear through the final judgement window.
            const double start = std::max( clearAt, card->At );
            const double span = std::max( 1.45, card->At + card->Delay - start - 0.15 );
            const float t = static_cast<float>( ( seconds - start ) / span );
            const float shade = VenueTiming::Smooth( t / 0.46f );
            ui.ModelSetString( model, "album_shade", std::to_string( shade ) );
            constexpr const char* captions[] = { "first light", "made it!", "2 a.m.", "one more story", "the long way", "on the roof" };
            static_assert( std::size( captions ) + 1 == FinaleAlbum::Count );
            const int previous = ui.ModelGetListCount( model, "prints" );
            int count = 0;
            for( int i = 0; i < FinaleAlbum::Count; ++i )
            {
                const float arrived = VenueTiming::Smooth( ( t - 0.13f * i ) / 0.21f );
                if( arrived <= 0.f ) break;
                const bool group = i == FinaleAlbum::Count - 1;
                if( i >= previous )
                {
                    const std::string caption = group ? ( band.empty() ? "all of us" : band ) : captions[i];
                    ui.ModelSetItemString( model, "prints", i, "picture", FinaleAlbum::PrintPath( i ) );
                    ui.ModelSetItemString( model, "prints", i, "caption", caption );
                    ui.ModelSetItemNumber( model, "prints", i, "small", group && caption.size() > 18 );
                }
                ui.ModelSetItemString( model, "prints", i, "slide", "translateY(" + std::to_string( ( 1.f - arrived ) * ( group ? 9.f : -6.f ) ) + "vh)" );
                ++count;
            }
            ui.ModelSetListCount( model, "prints", count );
            // Let the centre print come to rest before the handwriting appears.
            alpha = std::min( alpha, VenueTiming::Smooth( static_cast<float>( ( seconds - start - span - 0.2 ) / 0.9 ) ) );
        }
        else if( ui.ModelGetListCount( model, "prints" ) ) ui.ModelSetListCount( model, "prints", 0 );
        const bool shown = playing && card && alpha > 0.f && ( !end || seconds >= clearAt );
        ui.ModelSetNumber( model, "album_shown", album );
        ui.ModelSetNumber( model, "finale_active", card != nullptr );
        ui.ModelSetNumber( model, "finale_shown", shown );
        if( !shown ) return;
        ui.ModelSetNumber( model, "finale_right", card->Right );
        ui.ModelSetNumber( model, "finale_end", end );
        ui.ModelSetNumber( model, "finale_long", card->Name.size() > 15 );
        ui.ModelSetString( model, "finale_label", card->Label );
        ui.ModelSetString( model, "finale_name", card->Name );
        ui.ModelSetString( model, "finale_alpha", std::to_string( alpha ) );
        const float rise = end ? 0.f : ( 1.f - alpha ) * ( frame.Progress < 0.5f ? 1.2f : -0.5f );
        ui.ModelSetString( model, "finale_lift", "translateY(" + std::to_string( rise ) + "vh)" );
    }
}
