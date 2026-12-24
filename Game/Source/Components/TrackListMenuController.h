#pragma once
#include <ECS/Component.h>
#include <ECS/ComponentDetail.h>
#include "CoreGame/RecordCollection.h"
#include "CoreGame/TrackList.h"
#include "UI/LibraryListNav.h"
#include <future>
#include <memory>
#include <string>
#include <vector>

class Entity;
class Hideout;
class RmlUiCore;

class TrackListMenuController final : public Component<TrackListMenuController>
{
public:
    TrackListMenuController();
    ~TrackListMenuController();

    // The page shares the menu's scene and room: MainMenuController drives it.
    // The list made and put on the room's shelf, once, as the scene comes up, so opening the
    // page costs nothing. inHideout is the room (it may have failed to load).
    void Prepare( Hideout& inHideout );
    // The page coming up, or going away.
    void Open();
    void Close();
    // A frame of the open page.
    void Update( float inDeltaTime );
    // The player asked to leave (Back, Escape) since the last call.
    bool TakeCloseRequest();
    // "Download songs": the player asked for the song store since the last call.
    bool TakeStoreRequest();

    // The scene entity the page's document is on.
    Entity* GetEntity() const;

private:
    // The Refresh button: TrackDatabase::Rescan, then the list again.
    void RefreshSongs( RmlUiCore& inUi );
    void PopulateModel();
    void SelectTrack( int inTrackIndex );
    void PreviewTrack( int inTrackIndex );
    // Starts the song; false when LaunchTrack refused it (it is previewed instead).
    bool PlayTrack( int inTrackIndex, bool inStartAtDrums = false );
    // The details panel's PRACTISE: song practice of the campaign's next-up song (Lock::NextUp).
    void PractiseTrack( int inTrackIndex );
    void ToggleFavorite( int inTrackIndex );
    void EditTrack( int inTrackIndex );
    // Dev builds: records a perfect run of the track (and beats it, a campaign song) without playing it.
    void MarkPerfect( int inTrackIndex );
    // The details panel's chart lines for a song with several charts (Docs/Songs-and-DLC.md →
    // Chart versions): which it has, which will play, that chart's notes and the player's best
    // on it, and the dev chips' slots.
    void ShowCharts( int inTrackIndex );
    // The search row's Charts button: the next chart preference (GameSettings::ChartPreference).
    void CycleChartPreference();
    // Dev builds: plays chart inSlot of the selected song (0 is its root) whatever the
    // preference says, and makes it the song's default.
    bool PlayChartSlot( int inSlot );
    void MakeDefaultChart( int inSlot );
    // Fills the details panel's recommendations (ChartAdvice) for the selected track.
    void ShowAdvice( int inTrackIndex );
    // Checks every song (TrackVerify) and looks every song up in the campaign once
    // (Progression::CampaignSongs): which are locked, and which is next up.
    void VerifyTracks();
    // Fills the details panel's issues and lock line for a track.
    void ShowVerification( int inTrackIndex );
    // What VerifyTracks found, by track index; made again when the library's size changes.
    struct Lock
    {
        int State = 0;          // 0 not a campaign song, 1 locked (radio only), 2 a campaign song that plays
        std::string Text;       // the details panel's line
        std::string Line;       // the row's line (a locked song's TrackRadioUtils::LockedLine)
        bool NextUp = false;    // the campaign's next song to beat: it can be practised
    };
    std::vector<TrackVerification> m_verification;
    std::vector<Lock> m_locks;
    // Dev builds' filter on the marks: 0 all, 1 errors and warnings, 2 errors, 3 warnings, 4 locked.
    int m_issueFilter = 0;
    bool m_modelReady = false;
    // The search box's text as last applied to the list, and whether only favorites are listed.
    std::string m_search;
    bool m_favoritesOnly = false;
    int m_selectedTrack = -1;
    int m_previewTrack = -1;
    float m_previewDelay = 0.f;
    // The song whose Remove is waiting for a yes.
    int m_confirmRemove = -1;
    int m_adviceTrack = -1;
    float m_adviceDelay = 0.f;
    // A chart being read for its advice, off the main thread (a chart can take 20 ms to parse).
    struct AdviceResult
    {
        std::vector<std::string> Advice;
        bool Authored = false;
    };
    std::future<AdviceResult> m_adviceJob;
    int m_adviceJobTrack = -1;
    // Takes a finished read into its track and shows it if that song is still selected.
    void CollectAdvice( bool inWait );

    // The player's room behind the page, its shelf holding the list (the menu's Hideout;
    // Docs/Hideout-and-Progression.md → The library's shelf). The flat backdrop shows without one.
    Hideout* m_hideout = nullptr;
    // The room's tier and whether there is one, for the page's style.
    void ShowRoom();
    bool m_closeRequested = false;
    bool m_storeRequested = false;
    // The list as shown, by track index, and what each track is owned on (Progression::Collection),
    // made again when the library's size changes.
    std::vector<int> m_listed;
    std::vector<RecordFormat> m_formats;
    void UpdateFormats();
    // The list onto the room's shelf.
    void FillShelf();

    // The page holds a window of the list, not the list: a fixed pool of row elements, each
    // placed where its song is in the full run (Docs/UI-and-Menus.md → Song library). A song
    // is always on slot (its place mod the pool), so scrolling a row rebinds one element.
    struct ListedRow
    {
        int Track = -1;
        // Where the row starts in the run, in dp, and the heading over it (empty: none).
        float Top = 0.f;
        std::string Category;
    };
    std::vector<ListedRow> m_rows;
    // The row each slot shows (-1: none).
    std::vector<int> m_slotRows;
    // Lays the listed songs out as rows and empties every slot.
    void LayOutRows();
    // Binds the slots to the rows around where the list is scrolled to.
    void UpdateWindow();
    void BindSlot( int inSlot, int inRow );
    // The sharper cover in the details panel, asked for once the selection has settled.
    void ShowDetailArt( int inTrackIndex );

    // The page from the kit (Docs/UI-and-Menus.md → Song library → From the kit): the rows are a
    // list, Accept opens the song's card (the details panel as the active list), and the card's
    // LIST OPTIONS opens the options (SORT, FILTER, JUMP TO, CHARTS, REFRESH, GET SONGS).
    void OpenCard( int inTrackIndex );
    void CloseCard();
    void OpenOptions();
    void CloseOptions();
    void SetOptionsPage( int inPage );
    // One Back, innermost first (LibraryListNav::Back).
    void Back( RmlUiCore& inUi );
    bool m_cardOpen = false;
    bool m_optionsOpen = false;
    int m_optionsPage = 0;
    // Updates left before a freshly opened card / options list stops marking where it lands.
    int m_cardLand = 0;
    int m_optionsLand = 0;

    // The current sort's headings (JUMP TO, Left/Right), made again with the rows.
    std::vector<LibraryListNav::Heading> m_headings;
    void UpdateHeadings();
    // Marks the selected row's heading as JUMP TO's current one.
    void ShowCurrentHeading();
    // The listed row of a track, or -1.
    int RowOf( int inTrackIndex ) const;
    // The selected song becomes the first row of that heading's run, at the top of the view.
    void JumpToRow( int inRow );
    // Brings row inRow into view through the scroll-view's scroll-to (inJump: at the top; else
    // only if it is out of view), with the slots around it bound at once, so the list's focus
    // can follow it (the scroll-view moves the focus to the autofocus row).
    void RevealRow( int inRow, bool inJump );
    // While a reveal is on its way the window is bound around it, not the frame-old scroll.
    float m_anchorTop = -1.f;
    int m_anchorFrames = 0;
};

ME_REGISTER_COMPONENT( TrackListMenuController )
