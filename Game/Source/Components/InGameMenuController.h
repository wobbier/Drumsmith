#pragma once
#include <ECS/Component.h>
#include <ECS/ComponentDetail.h>
class InGameMenuController final : public Component<InGameMenuController>
{
public:
    InGameMenuController();
    void Update( float inDeltaTime );

private:
    void SetPaused( bool inPaused );
    // Ends the gig being played (CoreGame/GigSession.h) and goes home to the hideout.
    void LeaveGig();
    // Leaves the song for where it was started from: the library, the lessons after a practice
    // lesson, the main menu after the calibration. Song practice's pending request goes with it.
    void LeaveSong( bool inCalibration, bool inLesson );
    // The results' PRACTISE IT: ends the gig and plays the song again as song practice.
    void PractiseSong( int inTrackIndex );
    bool m_modelReady = false;
    bool m_paused = false;
    bool m_options = false;
    bool m_midiUnplugged = false;
    const char* m_focusTarget = nullptr;
    bool m_resultsFocused = false;   // the results screen got its opening focus
};
ME_REGISTER_COMPONENT( InGameMenuController )
