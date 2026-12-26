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
    // The results' PRACTISE IT: ends the gig and plays the song again as song practice, with
    // the section the run went worst in preselected and the practice panel open before it starts.
    void PractiseSong( int inTrackIndex );

    // Song practice's panel (Docs/Gameplay-Note-Highway.md, Song practice): speed, the loop's
    // sections, pitch. Before the first pass (PracticeRequest::Setup) it opens over a paused song;
    // in the song it opens from the pause menu. The picks apply as the song resumes.
    void OpenPracticePanel( bool inSetup );
    void FillPracticePanel();
    void ApplyPracticePicks();
    bool m_practicePanel = false;
    bool m_practiceSetup = false;    // the run hasn't started: the panel's button is START
    bool m_practiceChecked = false;  // looked for a request that wants the panel first
    bool m_pickDirty = false;
    bool m_pickRestart = false;
    int m_pickSpeed = 100;
    int m_pickFirst = -1;
    int m_pickLast = -1;
    bool m_pickPitch = true;
    int m_focusSection = -1;         // the section preselected after a failed run (marked in the list)

    bool m_modelReady = false;
    bool m_paused = false;
    bool m_options = false;
    bool m_midiUnplugged = false;
    const char* m_focusTarget = nullptr;
    bool m_resultsFocused = false;   // the results screen got its opening focus
    bool m_confirmHeld = false;      // ignore key repeats carried into the album's Continue
};
ME_REGISTER_COMPONENT( InGameMenuController )
