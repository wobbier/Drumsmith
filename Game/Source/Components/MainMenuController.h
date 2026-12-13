#pragma once
#include <ECS/Component.h>
#include <ECS/ComponentDetail.h>
#include "UI/FrontEndMenu.h"
#include "Midi/KitBindGate.h"
#include <array>
#include <atomic>
#include <deque>
#include <memory>
#include <string>
#include <thread>
#include <vector>

class DLCMenuController;
class SlotMachineController;
class TrackListMenuController;
class TrackRadioUtils;
class Hideout;
class RmlUiCore;

// Drives Assets/UI/MainMenu.rml through the "main_menu" view model: the settings panel in tabs
// (game, sound and timing with the way into the delay calibration, venue, the drum kit's device and pad
// bindings, the DLC servers with a check of each), the radio widget, the front-end menu's labels
// (UI/FrontEndMenu.h: one per entry, over its prop in the room), and the hideout: the 3D room
// behind it all with a label over each station (Docs/Hideout-and-Progression.md).
class MainMenuController final
    : public Component<MainMenuController>
{
public:
    MainMenuController();
    virtual ~MainMenuController();

    void Update( float dt );
    // The song library's page in this scene (MenuCore finds it); null without one.
    void SetLibrary( TrackListMenuController* inLibrary ) { m_library = inLibrary; }
    // The song store on the room's laptop screen (MenuCore finds it); null without one.
    void SetStore( DLCMenuController* inStore ) { m_store = inStore; }
    // The slot machine on its cabinet's screen (MenuCore finds it); null without one.
    void SetSlots( SlotMachineController* inSlots ) { m_slots = inSlots; }

    virtual void OnSerialize( json& outJson ) final;
    virtual void OnDeserialize( const json& inJson ) final;

private:
    // The song library over the room, and back: the two documents swap and the camera flies.
    void SetLibraryOpen( bool inOpen );
    // The scene comes up at the library (TrackList.lvl: back from a song).
    bool m_startInLibrary = false;
    bool m_libraryOpen = false;
    TrackListMenuController* m_library = nullptr;
    // The song store on the laptop's screen and back: its page shows on the laptop (a UISurface)
    // while the menu's own document hides; closing flies back to the overview.
    void SetStoreOpen( bool inOpen );
    // "Download songs" from the library: the camera to the laptop, which opens the store; the
    // song store's own scene when the room has no laptop page.
    void GoToStore();
    bool m_storeOpen = false;
    // Hideout::Action::OpenDLC arrived: updates left to wait for MenuCore's SetStore.
    int m_storeWait = 0;
    DLCMenuController* m_store = nullptr;
    // The slot machine on its own screen and back, as the store on the laptop's: its page shows
    // on the cabinet (a UISurface) while the menu's own document hides.
    void SetSlotsOpen( bool inOpen );
    bool m_slotsOpen = false;
    // Hideout::Action::OpenSlots arrived: updates left to wait for MenuCore's SetSlots.
    int m_slotsWait = 0;
    SlotMachineController* m_slots = nullptr;
    void PopulateModel();
    void RefreshDevices();
    // The scene venues the Venue tab lists after the built-in rooms (VenueRegistry).
    void RefreshVenues();
    void ApplySettings( bool inSave );
    void OpenSettings( bool inOpen );
    // The drum kit rows: each pad's key and MIDI note, and capturing a new one.
    void RefreshPads();
    void UpdateKitBinding( float dt );
    void StopBinding();
    // The DLC server rows, and checking that a server has a catalogue (on a worker thread).
    void RefreshServers();
    void QueueServerCheck( const std::string& inServer );
    void PumpServerChecks();

    struct ServerCheck
    {
        std::string Url;
        std::thread Thread;
        std::atomic<bool> Finished{ false };
        bool Works = false;
        std::string Message;
    };
    // What the last check of a server said, for its row.
    struct ServerResult
    {
        std::string Url;
        int State = 0;   // 1 checking, 2 works, 3 doesn't
        std::string Message;
    };
    std::unique_ptr<ServerCheck> m_serverCheck;
    std::deque<std::string> m_serverChecks;
    std::vector<ServerResult> m_serverResults;

    // The front-end menu (Assets/UI/FrontEnd.json): its labels in the model every frame, a pick
    // run, and whether a target can be done here (a station this room has; without a room, the
    // entries' fallbacks).
    void UpdateMenu( RmlUiCore& inUi );
    // What the room shows for the menu (Hideout::MenuView): a label per entry, the focused one lit.
    void UpdateMenuView();
    // The keys or the kit moved the focus last (not the pointer): the room's camera turns toward
    // the focused label's prop. A pointer over a label gives the room back its overview.
    bool m_focusLed = false;
    bool m_menuShown = false;
    bool MenuWorks( const FrontEndMenu::Target& inTarget ) const;
    void RunMenuTarget( const FrontEndMenu::Target& inTarget, RmlUiCore& inUi );
    FrontEndMenu m_menu;
    // Hands the room the menu's label and hint for each station it names (Hideout::SetPanelLabels).
    void GivePanelLabels();
    // The settings panel's Room row's value.
    void UpdateSettingsLabels( RmlUiCore& inUi );

    std::unique_ptr<TrackRadioUtils> m_radioUtils;
    // The room behind the menu (Hideout/Hideout.h); the flat menu shows when it has none.
    std::unique_ptr<Hideout> m_hideout;
    bool m_hideoutTried = false;
    bool m_modelReady = false;

    // The pad being bound and to what (0 nothing, 1 a key, 2 a MIDI note).
    int m_bindPad = -1;
    int m_bindKind = 0;
    // Space and Enter also press the focused button: its click is ignored for this long after
    // one of them was bound.
    float m_bindIgnore = 0.f;
    bool m_kitDirty = false;
    // A bind from the kit: armed, its settle after the arming stroke, its time-out.
    KitBindGate m_kitGate;
    int m_midiGeneration = -1;
};

ME_REGISTER_COMPONENT( MainMenuController );
