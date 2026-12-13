#pragma once
#include "JSON.h"
#include <functional>
#include <string>
#include <vector>

// The main menu's labels (Assets/UI/FrontEnd.json; Docs/UI-and-Menus.md -> The front-end menu):
// one short, fixed list of entries, the same order in every room. In a room each entry is a label
// floating over its prop (Hideout::MenuView) and Up and Down walk them in this order; with no room
// they are a plain list. MainMenuController owns one; the entry last on is kept for the life of
// the process, so coming back from another scene or a song lands on the label that was left.
class FrontEndMenu
{
public:
    static constexpr const char* kFile = "Assets/UI/FrontEnd.json";

    // What an entry does.
    enum class TargetKind { None = 0, Station, Scene, Action };
    struct Target
    {
        TargetKind Kind = TargetKind::None;
        // Station: the HideoutStation kind's name ("GigBoard"); Scene: the level; Action: its name.
        std::string Value;
        // Station: the kind (HideoutStation::Kind).
        int Number = -1;
    };
    struct Entry
    {
        std::string Id;
        std::string Label;
        std::string Hint;
        Target Primary;
        // What it does when no room loads (None: nothing, so it isn't listed then).
        Target Fallback;
        // The station (HideoutStation::Kind) whose spot carries the entry's label and light when
        // the room has one: "Prop" in the file, else the target's own station; -1 none (a corner
        // label).
        int Prop = -1;
    };

    // The actions an entry may name.
    static constexpr const char* kActions[] = { "library", "roster", "band_name", "radio", "settings", "quit" };

    // Reads kFile. False (and an empty list) when it is missing or has no entries.
    bool Load();
    // Reads a list. Entries that are broken (no label, no target, a station kind or action that
    // doesn't exist, an id used twice) are left out and said in outProblems. False when no entry
    // is left.
    bool Parse( const json& inRoot, std::vector<std::string>* outProblems = nullptr );
    const std::vector<Entry>& Entries() const { return m_entries; }

    // HideoutStation::Kind by its name, as the level files write it; -1 for none.
    static int StationKind( const std::string& inName );
    static const char* StationName( int inKind );

    // Whether a target can be done now: the controller answers (a station the room has, an
    // action with what it needs). inNoRoom: no room loaded, so fallbacks are used.
    using Works = std::function<bool( const Target& )>;
    // Works out the rows shown: the entries that work, in the file's order. An entry uses its
    // primary target when that works, otherwise (only with inNoRoom) its fallback; neither: it
    // isn't listed.
    void Refresh( const Works& inWorks, bool inNoRoom );

    // The rows shown (Refresh): indices into Entries().
    const std::vector<int>& Rows() const { return m_rows; }
    // The row to land on (the entry last on), an index into the rows shown; 0 when it isn't listed.
    int Row() const;
    // The row of an entry by its id; -1 when it isn't listed now.
    int RowOf( const std::string& inId ) const;
    // The entry a row shows, null when out of range.
    const Entry* RowEntry( int inRow ) const;
    // The target a row would run (its entry's primary or fallback), null when out of range.
    const Target* RowTarget( int inRow ) const;
    // The hint of the entry last on.
    std::string Hint() const;

    // The focus moved onto an entry (menu_focus): remembered. False when it isn't listed now.
    bool Focus( const std::string& inId );
    // An entry was picked (menu_pick; its label, clicked or accepted): remembered as the one to
    // come back to, and its target returned; null when it isn't listed now.
    const Target* Pick( const std::string& inId );
    // Puts the focus on an entry by id or label in any case ("gigs", "drum roll"); what comes
    // before a last '/' is ignored ("play/gigs"): --hideout-menu. False when no entry is called that.
    bool OpenPath( const std::string& inPath );

    // Kept for the life of the process: the entry last on, by id (so a label that comes and goes
    // with the room doesn't shift the others).
    struct Memory
    {
        std::string Entry;
    };
    static Memory& Remembered();
    // Forgets it (tests).
    static void Forget() { Remembered() = Memory(); }

private:
    std::vector<Entry> m_entries;
    std::vector<int> m_rows;
    // Per row: the target it runs (the entry's Primary or Fallback).
    std::vector<const Target*> m_targets;
};
