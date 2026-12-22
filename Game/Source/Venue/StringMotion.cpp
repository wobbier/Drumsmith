#include "Venue/StringMotion.h"
#include "Venue/VenueTiming.h"
#include <algorithm>
#include <cmath>

namespace StringMotion
{
    using VenueTiming::Smooth;
    constexpr float kPi = 3.14159265f;

    static bool Idle( const std::string& inState )
    {
        return inState == "idle" || inState.rfind( "idle_", 0 ) == 0;
    }


    static void AddSolos( std::vector<TimedCueData>& ioStates, const std::vector<VenueData::SpanData>& inSolos )
    {
        if( inSolos.empty() || std::any_of( ioStates.begin(), ioStates.end(),
            []( const TimedCueData& cue ) { return cue.m_name == "play_solo"; } ) ) return;

        // Split playing intervals at the marker edges. Keep explicit rests
        // and resume the underlying state (which may have changed) at release.
        for( const auto& solo : inSolos )
        {
            if( solo.m_end <= solo.m_start ) continue;
            for( float t : { solo.m_start, solo.m_end } )
            {
                size_t i = 0;
                const auto* state = VenueTiming::CueAt( ioStates, t, &i );
                if( state && state->m_time != t )
                    ioStates.insert( ioStates.begin() + i + 1, TimedCueData{ t, state->m_name } );
            }
            for( auto& cue : ioStates )
            {
                if( cue.m_time >= solo.m_start && cue.m_time < solo.m_end && !Idle( cue.m_name ) )
                    cue.m_name = "play_solo";
            }
        }
    }


    void PrepareStates( std::vector<TimedCueData>& ioStates, const std::vector<VenueData::SpanData>* inSolos )
    {
        if( inSolos ) AddSolos( ioStates, *inSolos );
        // Consecutive sections of a solo share one walk out and back.
        ioStates.erase( std::unique( ioStates.begin(), ioStates.end(),
            []( const auto& a, const auto& b ) { return a.m_name == b.m_name; } ), ioStates.end() );
    }


    // A soft window keeps single notes entering and leaving the count from
    // jolting the body. Its area is 1.2 s. Count chords as one strum.
    static float Density( const std::vector<float>& inTimes, float t, float inFullRate )
    {
        constexpr float radius = 1.2f;
        float sum = 0.f;
        auto it = std::lower_bound( inTimes.begin(), inTimes.end(), t - radius );
        for( ; it != inTimes.end() && *it < t + radius; ++it )
            sum += Smooth( 1.f - std::abs( *it - t ) / radius );
        return std::min( sum / ( radius * inFullRate ), 1.f );
    }


    static float PowerAt( const Chart& chart, float t, float crowd )
    {
        const float drums = Density( chart.Drums, t, 10.f );
        const float strings = chart.GeneratedStrums ? drums : Density( chart.Strums, t, chart.Bass ? 6.f : 8.f );
        const float drive = chart.Drums.empty() ? strings : 0.55f * drums + 0.45f * strings;
        // Let the last chord ring without launching into a jump during a
        // break. A chart made of state cues alone has no rests to infer.
        const float playing = chart.Drums.empty() && chart.Strums.empty() ? 1.f : Smooth( drive / 0.14f );
        const float lift = 0.08f * Smooth( ( crowd - 0.65f ) / 0.45f );
        const auto power = [&]( const std::string& state ) {
            if( Idle( state ) ) return state == "idle_intense" ? 0.26f : 0.08f;
            if( state == "mellow" ) return 0.17f + 0.16f * drive;
            if( state == "play_solo" || VenueTiming::Contains( state, "intense" ) )
                return glm::mix( 0.32f, std::min( 1.f, 0.81f + 0.19f * drive + lift ), playing );
            return 0.15f + 0.76f * drive + lift;
        };

        // Start loading just before a change. Sampling in chart time makes
        // this identical on a seek, a held frame and a run at full speed.
        size_t i = 0;
        const auto* before = VenueTiming::CueAt( chart.States, t - 0.25f, &i );
        float result = before ? power( before->m_name ) : 0.08f;
        if( before ) ++i;
        for( ; i < chart.States.size() && chart.States[i].m_time <= t + 0.15f; ++i )
        {
            const auto& cue = chart.States[i];
            result = glm::mix( result, power( cue.m_name ), Smooth( ( t + 0.15f - cue.m_time ) / 0.4f ) );
        }
        return result;
    }


    Cue Sample( const Chart& chart, float t, double beat, float crowd )
    {
        Cue cue;
        cue.Bass = chart.Bass;
        cue.Beat = beat;
        cue.Power = PowerAt( chart, t, crowd );
        size_t i = 0;
        const auto* state = VenueTiming::CueAt( chart.States, t, &i );
        cue.Idle = !state || Idle( state->m_name );
        const size_t after = VenueTiming::After( chart.Strums, t );
        if( !cue.Idle && after )
        {
            const float since = t - chart.Strums[after - 1];
            cue.Attack = Smooth( since / 0.055f ) * Smooth( ( 0.23f - since ) / 0.175f );
        }

        // Start the windup one beat early. A shared phrase clock lets them
        // hit a downbeat together even when they play different subdivisions.
        const int phrase = static_cast<int>( std::floor( ( beat + 1. ) / 8. ) );
        const int start = phrase * 8 - 1;
        cue.Phase = static_cast<float>( beat - start );
        cue.Gesture = static_cast<Move>( ( static_cast<unsigned>( phrase ) + chart.Drums.size() ) % 4 );
        const auto timeAt = [&]( int b ) { return VenueTiming::BeatTime( chart.Beats, chart.Bpm, b ); };
        const float from = timeAt( start ), to = timeAt( start + 8 );
        const float hit = timeAt( start + 3 );
        cue.JumpTime = t - hit;
        constexpr float walkTime = 1.45f;
        const float end = i + 1 < chart.States.size() ? std::min( chart.EndTime, chart.States[i + 1].m_time ) : chart.EndTime;
        if( state && state->m_name == "play_solo" )
        {
            const float inside = std::min( t - state->m_time, end - t );
            cue.Solo = Smooth( inside / 0.42f );
            if( end - state->m_time >= 2.f * walkTime + 0.6f )
                cue.Walk = std::clamp( inside / walkTime, 0.f, 1.f );
        }
        // Only plant a boot off its mark if the whole move fits. Sample the
        // stride at the accent, independent of the crowd and the current frame.
        const float margin = cue.Solo > 0.f ? walkTime : 0.f;
        if( !cue.Idle && state->m_time + margin <= from && end - margin >= to && to - from >= 1.8f
            && hit - from >= 0.32f && to - hit >= 0.89f )
        {
            cue.Stride = Smooth( ( PowerAt( chart, hit, 0.f ) - 0.36f ) / 0.51f );
            for( const auto& line : chart.Singalong )
            {
                if( line.m_start > to + 0.4f ) break;
                if( line.m_member == ( chart.Bass ? VenueData::Bass : VenueData::Guitar ) && line.m_end >= from - 0.4f )
                {
                    cue.Stride = 0.f;
                    break;
                }
            }
        }
        return cue;
    }


    // A sole moves only while the boot is in the air. The knee follows the toe.
    static float Step( Performer::Leg& leg, glm::vec3 mark, float yaw, float progress, float height )
    {
        const float u = Smooth( progress );
        const float swing = 4.f * u * ( 1.f - u );
        leg.Target = glm::mix( leg.Target, mark, u );
        leg.Target.y += height * swing;
        leg.Yaw = glm::mix( leg.Yaw, yaw, u );
        leg.Toe += ( 14.f - 21.f * u ) * swing;
        return swing;
    }


    // Four footfalls around the backing stand, retraced on the way home.
    // Go to the fretting side so the headstock clears the stand first.
    static void WalkOut( Performer::Pose& pose, float walk )
    {
        const float step = 4.f * walk;
        auto& left = pose.Legs[0];
        auto& right = pose.Legs[1];
        float weight = Step( left, { -0.66f, 0.f, 0.23f }, -42.f, step, 0.105f );
        weight -= Step( right, { -0.29f, 0.f, 0.32f }, -20.f, step - 1.f, 0.09f );
        weight += Step( left, { -0.91f, 0.f, 1.16f }, -19.f, step - 2.f, 0.14f );
        weight -= Step( right, { -0.31f, 0.f, 0.92f }, 20.f, step - 3.f, 0.12f );
        const float turn = Smooth( step / 1.4f ) * Smooth( ( 4.f - step ) / 2.1f );
        pose.Offset.x = -0.61f * Smooth( step / 2.8f );
        pose.Offset.z = 0.25f * Smooth( step / 2.f ) + 0.79f * Smooth( ( step - 1.65f ) / 2.35f );
        pose.Heading = -32.f * turn;
        pose.HeadTurn += 17.f * turn;
        pose.Thrown.x += 0.052f * weight;
        pose.Turn += 7.f * weight;
    }


    // Split kick on a strong guitar accent. Seconds keep the flight ballistic
    // even if the tempo changes between the windup and the landing.
    static float Jump( Performer::Pose& pose, float t )
    {
        constexpr float flight = 0.46f;
        const float air = std::clamp( t, 0.f, flight );
        const float height = 4.905f * air * ( flight - air );
        const float split = std::sin( kPi * air / flight );
        const float load = Smooth( ( t + 0.32f ) / 0.18f ) * Smooth( -t / 0.14f );
        const float land = Smooth( ( t - flight ) / 0.14f ) * Smooth( ( 0.89f - t ) / 0.29f );
        const float thrust = Smooth( ( t + 0.15f ) / 0.3f ) * Smooth( ( 0.59f - t ) / 0.31f );
        pose.Offset.y += height;
        pose.Crouch = glm::mix( pose.Crouch, 0.045f, thrust ) + 0.15f * load + 0.13f * land;
        pose.Thrown.z -= 0.09f * ( load + land );
        pose.Bow += 14.f * load + 13.f * land - 7.f * thrust;
        pose.Nod += 11.f * land - 17.f * thrust;
        pose.Turn += 19.f * thrust - 10.f * load;
        pose.Legs[0].Target += glm::vec3( -0.31f * split, height + 0.37f * split, 0.27f * split );
        pose.Legs[1].Target += glm::vec3( 0.29f * split, height + 0.29f * split, -0.32f * split );
        pose.Legs[0].Toe += 12.f * split;
        pose.Legs[1].Toe += 32.f * split;
        return 16.f * thrust - 8.f * load;
    }


    static float Footwork( Performer::Pose& pose, const Cue& cue )
    {
        for( int i = 0; i < 2; ++i )
        {
            const float s = i ? 1.f : -1.f;
            auto& leg = pose.Legs[i];
            leg.Reach = true;
            leg.Target = { s * ( cue.Bass ? 0.29f : 0.245f ), 0.f, -0.035f + s * ( cue.Bass ? 0.07f : -0.07f ) };
            leg.Yaw = s * 14.f;
        }
        if( cue.Walk > 0.f ) WalkOut( pose, cue.Walk );
        float lift = 0.f;
        if( cue.Stride > 0.f )
        {
            const float u = std::min( cue.Phase, 8.f - cue.Phase );
            const float plant = ( u - 0.25f ) / 1.12f;
            const float drive = Smooth( ( u - 1.1f ) / 1.05f ) * cue.Stride * ( 1.f - cue.AtMic );
            if( !cue.Bass && cue.Gesture == Move::Split && cue.Stride > 0.85f )
            {
                lift = Jump( pose, cue.JumpTime );
            }
            else
            {
                // Bass stamps the right boot down and sits into that knee.
                // Guitar leads with the left, driving up off the back toe.
                const int lead = cue.Bass ? 1 : 0;
                const float s = cue.Bass ? 1.f : -1.f;
                const bool forward = cue.Gesture == Move::Bend || cue.Gesture == Move::Split;
                auto& front = pose.Legs[lead];
                const glm::vec3 step( s * ( forward ? 0.16f : 0.29f ), 0.f, forward ? 0.33f : 0.05f );
                const float stomp = cue.Bass && cue.Gesture == Move::Split ? 0.29f : 0.105f;
                const float swing = Step( front, front.Target + step * cue.Stride, front.Yaw + s * 17.f * cue.Stride,
                    plant, stomp * cue.Stride );
                front.Toe *= cue.Stride;
                pose.Thrown.x += s * ( 0.15f * drive - 0.08f * swing * cue.Stride );
                pose.Thrown.z += ( forward ? 0.095f : 0.f ) * drive;
                pose.Crouch += ( cue.Bass ? 0.115f : 0.085f ) * drive;
                pose.Legs[1 - lead].Toe += ( cue.Bass ? 9.f : 18.f ) * drive;
            }
        }
        for( auto& leg : pose.Legs )
            leg.Pole = { 1.45f * std::sin( glm::radians( leg.Yaw ) ), 0.f, 1.f };
        return lift;
    }


    float Perform( Performer::Pose& pose, const Cue& cue )
    {
        const bool bass = cue.Bass;
        const bool canStep = !pose.Seated && !cue.Planted && !cue.PowerStance;
        const float power = cue.Power;
        const float solo = cue.Solo;
        const float beat = static_cast<float>( cue.Beat );
        // The knees catch the beat first. The head follows through later,
        // with the bass player's big swing running in half time.
        const float dip = 0.5f + 0.5f * std::cos( 2.f * kPi * ( beat - 0.09f ) );
        const float nod = std::cos( 2.f * kPi * ( beat - 0.18f ) );
        const float swing = std::cos( kPi * ( beat - 0.21f ) );
        const float sway = std::sin( 0.5f * kPi * beat + ( bass ? 1.35f : -0.42f ) );
        const float glance = std::sin( 0.125f * kPi * beat + ( bass ? 0.f : 2.f ) );
        const float punch = cue.Attack * power;
        const float strong = Smooth( ( power - 0.3f ) / 0.6f );
        const float accent = strong * Smooth( cue.Phase / 1.55f ) * Smooth( ( 8.f - cue.Phase ) / 1.8f );
        const float working = canStep || cue.PowerStance ? 1.f : 0.38f;
        const float show = accent * working;

        pose.Turn = ( bass ? 7.f : -8.f ) + ( 3.f + 11.f * power ) * sway + ( bass ? -4.f : 3.f ) * punch;
        pose.Side = ( bass ? 9.f : 6.f ) * sway * power;
        pose.Crouch = ( bass ? 0.095f : 0.065f ) * power + 0.057f * power * dip;
        pose.Lean = ( bass ? 6.f : 2.f ) + power * ( 8.f * dip + 3.f * swing ) - 13.f * solo;
        pose.Nod = -3.f + ( 2.f + 12.f * power ) * nod + strong * ( bass ? 19.f * swing : 8.f * nod ) + 4.f * punch;
        pose.HeadTurn = ( 22.f - 11.f * power ) * glance - 6.f * sway;
        pose.HeadTilt = ( bass ? -8.f : 7.f ) * power * sway;
        pose.Thrown.x = ( 0.025f + 0.085f * power ) * sway;
        pose.Thrown.z = -0.045f * dip * power;
        float lift = ( bass ? -5.f : 2.f ) * power + ( bass ? 5.f : 8.f ) * dip * power + 16.f * solo;

        switch( cue.Gesture )
        {
        case Move::Bend: // Guitar arches into a high bend. Bass answers with a low, outward sweep.
            pose.Lean += ( bass ? 9.f : -23.f ) * show;
            pose.Side += ( bass ? -12.f : 10.f ) * show;
            pose.Turn += ( bass ? 21.f : -13.f ) * show;
            pose.Nod = glm::mix( pose.Nod, bass ? 9.f + 18.f * swing : -17.f + 8.f * swing, show );
            pose.HeadTilt += ( bass ? 10.f : -14.f ) * show;
            lift += ( bass ? -9.f : 22.f ) * show;
            break;
        case Move::Whip: // A shared hair whip. Fold from the hips, then throw the head back.
        {
            const float fold = Smooth( ( cue.Phase - 1.f ) / 1.2f ) * Smooth( ( 4.9f - cue.Phase ) / 1.f );
            const float snap = Smooth( ( cue.Phase - 3.85f ) / 1.05f ) * Smooth( ( 7.f - cue.Phase ) / 1.5f );
            pose.Bow += ( 26.f * fold - 12.f * snap ) * show;
            pose.Thrown.z -= 0.13f * fold * show;
            pose.Nod += ( 23.f * fold - 26.f * snap ) * show;
            pose.HeadTilt += ( bass ? -1.f : 1.f ) * 14.f * show * swing;
            lift += ( -10.f * fold + 14.f * snap ) * show;
            break;
        }
        case Move::Split: // Stomp and punch the bass neck up under the guitarist's jump.
            pose.Turn += ( bass ? -24.f : 14.f ) * show;
            pose.Side += ( bass ? 12.f : -6.f ) * show;
            pose.Lean -= ( bass ? 16.f : 5.f ) * show;
            pose.HeadTurn -= 14.f * show;
            lift += ( bass ? 23.f : 4.f ) * show;
            break;
        case Move::Rock: // Rock from hip to hip, presenting the fretboard across the room.
            pose.Turn += ( bass ? -24.f : 25.f ) * show * sway;
            pose.Side += 9.f * show * sway;
            pose.Crouch += ( bass ? 0.10f : 0.055f ) * show;
            pose.HeadTurn += 16.f * show * sway;
            lift += ( 7.f + 10.f * sway ) * show;
            break;
        }

        if( canStep )
        {
            lift += Footwork( pose, cue );
        }
        else
        {
            pose.Legs[0].Spread = pose.Legs[1].Spread = cue.PowerStance ? 32.f : 13.f;
            pose.Thrown *= 0.4f;
            if( cue.PowerStance )
            {
                pose.Crouch += 0.115f;
                pose.Lean -= 10.f;
            }
        }
        // Leave the feet planted through a backing line. Keep a little of
        // the beat in the knees, neck and strings within reach of the grille.
        const float away = 1.f - cue.AtMic;
        pose.Thrown = glm::mix( pose.Thrown, glm::vec3( 0.f, 0.f, canStep ? 0.12f : 0.f ), cue.AtMic );
        const float atStand = ( cue.PowerStance ? 0.15f : 0.06f ) + 0.012f * power * ( dip - 0.5f );
        pose.Crouch = glm::mix( pose.Crouch, atStand, cue.AtMic );
        pose.Lean = glm::mix( pose.Lean, 10.f, cue.AtMic );
        pose.Nod = glm::mix( pose.Nod, -6.f + 4.f * power * nod, cue.AtMic );
        pose.HeadTurn *= away;
        pose.HeadTilt *= away;
        pose.Side *= away;
        pose.Turn *= away;
        pose.Bow *= away;
        return glm::mix( std::clamp( lift, -15.f, 38.f ), 5.f * power * dip, cue.AtMic );
    }
}
