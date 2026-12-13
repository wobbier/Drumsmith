#include "UI/LibraryListNav.h"

#include <algorithm>


std::vector<LibraryListNav::Heading> LibraryListNav::Headings( const std::vector<std::string>& inRowCategories )
{
    std::vector<Heading> headings;
    for( int row = 0; row < static_cast<int>( inRowCategories.size() ); ++row )
    {
        const std::string& name = inRowCategories[static_cast<size_t>( row )];
        if( !name.empty() )
        {
            Heading heading;
            heading.Name = name;
            heading.FirstRow = row;
            headings.push_back( heading );
        }
        if( !headings.empty() )
        {
            ++headings.back().Rows;
        }
    }
    return headings;
}


int LibraryListNav::HeadingOf( const std::vector<Heading>& inHeadings, int inRow )
{
    for( int index = static_cast<int>( inHeadings.size() ) - 1; index >= 0; --index )
    {
        const Heading& heading = inHeadings[static_cast<size_t>( index )];
        if( inRow >= heading.FirstRow )
        {
            return inRow < heading.FirstRow + heading.Rows ? index : -1;
        }
    }
    return -1;
}


int LibraryListNav::StepHeading( const std::vector<Heading>& inHeadings, int inRow, int inStep )
{
    if( inHeadings.empty() || inStep == 0 )
    {
        return inRow;
    }
    const int current = HeadingOf( inHeadings, inRow );
    int target = 0;
    if( current < 0 )
    {
        // Above the first heading: forward goes to it, back stays.
        target = inStep > 0 && inRow < inHeadings.front().FirstRow ? 0 : -1;
    }
    else
    {
        target = current + ( inStep > 0 ? 1 : -1 );
    }
    if( target < 0 || target >= static_cast<int>( inHeadings.size() ) )
    {
        return inRow;
    }
    return inHeadings[static_cast<size_t>( target )].FirstRow;
}


LibraryListNav::BackStep LibraryListNav::Back( const BackState& inState )
{
    if( inState.OptionsOpen )
    {
        return inState.OptionsPage != 0 ? BackStep::OptionsPage : BackStep::Options;
    }
    if( inState.ConfirmRemove )
    {
        return BackStep::ConfirmRemove;
    }
    if( inState.CardOpen )
    {
        return BackStep::Card;
    }
    if( inState.HasSearch )
    {
        return BackStep::Search;
    }
    return BackStep::Close;
}
