#pragma once
#include <string>
#include <vector>

// The song library's navigation rules that need no UI (TrackListMenuController; Docs/UI-and-Menus.md
// → Song library → From the kit): the current sort's headings for JUMP TO and the Left/Right
// shortcut, and the order Back closes things in.
namespace LibraryListNav
{
    // One heading of the list as sorted: its name ("A", "1994") and the rows under it.
    struct Heading
    {
        std::string Name;
        int FirstRow = 0;
        int Rows = 0;
    };

    // The headings of a list whose rows carry their heading on the first row under it and an
    // empty string on the others (TrackListMenuController's ListedRow::Category). Rows before the
    // first heading belong to none. An unsorted list (no names at all) has no headings.
    std::vector<Heading> Headings( const std::vector<std::string>& inRowCategories );

    // The heading inRow is under, or -1.
    int HeadingOf( const std::vector<Heading>& inHeadings, int inRow );

    // Left/Right in the list: the first row of the previous (inStep < 0) or next heading from
    // inRow's, stopping at the ends (inRow itself when there is nowhere to go, or no headings).
    int StepHeading( const std::vector<Heading>& inHeadings, int inRow, int inStep );

    // What one Back closes, innermost first.
    enum class BackStep
    {
        OptionsPage,    // a LIST OPTIONS page (SORT, FILTER, JUMP TO) back to the options
        Options,        // the LIST OPTIONS panel
        ConfirmRemove,  // REMOVE's "are you sure"
        Card,           // the song's card, back to its row
        Search,         // the search text
        Close,          // the library itself
    };

    struct BackState
    {
        bool OptionsOpen = false;
        int OptionsPage = 0;
        bool ConfirmRemove = false;
        bool CardOpen = false;
        bool HasSearch = false;
    };

    BackStep Back( const BackState& inState );
}
