#include "UI/FrontEndMenu.h"
#include "Components/Hideout/HideoutMarkers.h"
#include "CLog.h"
#include "File.h"
#include "Path.h"
#include <algorithm>
#include <cctype>
#include <iterator>

namespace
{
    // HideoutStation::Kind's names, as ME_REFLECT_ENUM in HideoutMarkers.cpp writes them in the
    // level files (a test checks the two agree).
    struct KindName
    {
        const char* Name;
        HideoutStation::Kind Kind;
    };
    constexpr KindName kKinds[] = {
        { "Kit", HideoutStation::Kind::Kit }, { "PracticePad", HideoutStation::Kind::PracticePad }, { "Radio", HideoutStation::Kind::Radio },
        { "Laptop", HideoutStation::Kind::Laptop }, { "TrophyWall", HideoutStation::Kind::TrophyWall }, { "Mixer", HideoutStation::Kind::Mixer },
        { "GigBoard", HideoutStation::Kind::GigBoard }, { "Door", HideoutStation::Kind::Door }, { "Wishlist", HideoutStation::Kind::Wishlist },
        { "Records", HideoutStation::Kind::Records }, { "Slots", HideoutStation::Kind::Slots }, { "Band", HideoutStation::Kind::Band },
        { "BandName", HideoutStation::Kind::BandName }, { "VocalTest", HideoutStation::Kind::VocalTest },
    };


    std::string Lower( std::string inText )
    {
        std::transform( inText.begin(), inText.end(), inText.begin(), []( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
        return inText;
    }


    // An entry's (or a fallback's) target: exactly one of Station, Scene or Action.
    bool ReadTarget( const json& inJson, FrontEndMenu::Target& outTarget, std::string& outProblem )
    {
        int named = 0;
        if( inJson.contains( "Station" ) )
        {
            ++named;
            outTarget.Kind = FrontEndMenu::TargetKind::Station;
            outTarget.Value = inJson["Station"].is_string() ? inJson["Station"].get<std::string>() : std::string();
            outTarget.Number = FrontEndMenu::StationKind( outTarget.Value );
            if( outTarget.Number < 0 )
            {
                outProblem = "no station kind is called '" + outTarget.Value + "'";
                return false;
            }
        }
        if( inJson.contains( "Scene" ) )
        {
            ++named;
            outTarget.Kind = FrontEndMenu::TargetKind::Scene;
            outTarget.Value = inJson["Scene"].is_string() ? inJson["Scene"].get<std::string>() : std::string();
            if( outTarget.Value.empty() )
            {
                outProblem = "a scene needs its level's path";
                return false;
            }
        }
        if( inJson.contains( "Action" ) )
        {
            ++named;
            outTarget.Kind = FrontEndMenu::TargetKind::Action;
            outTarget.Value = inJson["Action"].is_string() ? inJson["Action"].get<std::string>() : std::string();
            if( std::find_if( std::begin( FrontEndMenu::kActions ), std::end( FrontEndMenu::kActions ), [&]( const char* a ) { return outTarget.Value == a; } ) == std::end( FrontEndMenu::kActions ) )
            {
                outProblem = "no action is called '" + outTarget.Value + "'";
                return false;
            }
        }
        if( named != 1 )
        {
            outProblem = named == 0 ? "it names no target (Station, Scene or Action)" : "it names more than one target";
            return false;
        }
        return true;
    }
}


FrontEndMenu::Memory& FrontEndMenu::Remembered()
{
    static Memory memory;
    return memory;
}


int FrontEndMenu::StationKind( const std::string& inName )
{
    for( const KindName& kind : kKinds )
    {
        if( inName == kind.Name )
        {
            return static_cast<int>( kind.Kind );
        }
    }
    return -1;
}


const char* FrontEndMenu::StationName( int inKind )
{
    for( const KindName& kind : kKinds )
    {
        if( static_cast<int>( kind.Kind ) == inKind )
        {
            return kind.Name;
        }
    }
    return "";
}


bool FrontEndMenu::Load()
{
    // Nothing shown is kept: the rows point into the list.
    m_entries.clear();
    m_rows.clear();
    m_targets.clear();
    const Path file( kFile );
    if( !file.Exists )
    {
        YIKES( std::string( "FrontEndMenu: no menu at " ) + kFile );
        return false;
    }
    const json root = json::parse( File( file ).Read(), nullptr, false );
    std::vector<std::string> problems;
    const bool read = Parse( root, &problems );
    for( const std::string& problem : problems )
    {
        YIKES( "FrontEndMenu: " + problem );
    }
    return read;
}


bool FrontEndMenu::Parse( const json& inRoot, std::vector<std::string>* outProblems )
{
    m_entries.clear();
    m_rows.clear();
    m_targets.clear();
    const auto problem = [outProblems]( const std::string& inText ) {
        if( outProblems ) outProblems->push_back( inText );
    };
    if( !inRoot.is_object() || !inRoot.contains( "Entries" ) || !inRoot["Entries"].is_array() )
    {
        problem( "the menu has no \"Entries\" list" );
        return false;
    }
    for( const json& row : inRoot["Entries"] )
    {
        if( !row.is_object() )
        {
            continue;
        }
        Entry item;
        item.Label = row.value( "Label", std::string() );
        item.Id = row.value( "Id", Lower( item.Label ) );
        item.Hint = row.value( "Hint", std::string() );
        std::string why;
        if( item.Label.empty() )
        {
            problem( "an entry has no label; skipped" );
            continue;
        }
        if( std::any_of( m_entries.begin(), m_entries.end(), [&item]( const Entry& inEntry ) { return inEntry.Id == item.Id; } ) )
        {
            problem( item.Id + ": that id is used twice; the second is skipped" );
            continue;
        }
        if( !ReadTarget( row, item.Primary, why ) )
        {
            problem( item.Id + ": " + why + "; skipped" );
            continue;
        }
        if( row.contains( "Fallback" ) && ( !row["Fallback"].is_object() || !ReadTarget( row["Fallback"], item.Fallback, why ) ) )
        {
            problem( item.Id + ": its fallback is broken (" + why + "); dropped" );
            item.Fallback = Target();
        }
        item.Prop = item.Primary.Kind == TargetKind::Station ? item.Primary.Number : -1;
        if( row.contains( "Prop" ) )
        {
            const std::string prop = row["Prop"].is_string() ? row["Prop"].get<std::string>() : std::string();
            if( StationKind( prop ) < 0 )
            {
                problem( item.Id + ": no station kind is called '" + prop + "'; Prop dropped" );
            }
            else
            {
                item.Prop = StationKind( prop );
            }
        }
        m_entries.push_back( std::move( item ) );
    }
    return !m_entries.empty();
}


void FrontEndMenu::Refresh( const Works& inWorks, bool inNoRoom )
{
    m_rows.clear();
    m_targets.clear();
    for( int e = 0; e < static_cast<int>( m_entries.size() ); ++e )
    {
        const Entry& entry = m_entries[e];
        const Target* target = nullptr;
        if( inWorks( entry.Primary ) )
        {
            target = &entry.Primary;
        }
        else if( inNoRoom && entry.Fallback.Kind != TargetKind::None && inWorks( entry.Fallback ) )
        {
            target = &entry.Fallback;
        }
        if( target )
        {
            m_rows.push_back( e );
            m_targets.push_back( target );
        }
    }
}


int FrontEndMenu::Row() const
{
    return std::max( RowOf( Remembered().Entry ), 0 );
}


int FrontEndMenu::RowOf( const std::string& inId ) const
{
    for( int row = 0; row < static_cast<int>( m_rows.size() ); ++row )
    {
        if( m_entries[m_rows[row]].Id == inId )
        {
            return row;
        }
    }
    return -1;
}


const FrontEndMenu::Entry* FrontEndMenu::RowEntry( int inRow ) const
{
    return inRow >= 0 && inRow < static_cast<int>( m_rows.size() ) ? &m_entries[m_rows[inRow]] : nullptr;
}


const FrontEndMenu::Target* FrontEndMenu::RowTarget( int inRow ) const
{
    return inRow >= 0 && inRow < static_cast<int>( m_targets.size() ) ? m_targets[inRow] : nullptr;
}


std::string FrontEndMenu::Hint() const
{
    const Entry* entry = RowEntry( Row() );
    return entry ? entry->Hint : std::string();
}


bool FrontEndMenu::Focus( const std::string& inId )
{
    if( RowOf( inId ) < 0 )
    {
        return false;
    }
    Remembered().Entry = inId;
    return true;
}


const FrontEndMenu::Target* FrontEndMenu::Pick( const std::string& inId )
{
    return Focus( inId ) ? RowTarget( RowOf( inId ) ) : nullptr;
}


bool FrontEndMenu::OpenPath( const std::string& inPath )
{
    const size_t slash = inPath.rfind( '/' );
    const std::string want = Lower( slash == std::string::npos ? inPath : inPath.substr( slash + 1 ) );
    for( const Entry& item : m_entries )
    {
        if( Lower( item.Id ) == want || Lower( item.Label ) == want )
        {
            Remembered().Entry = item.Id;
            return true;
        }
    }
    return false;
}
