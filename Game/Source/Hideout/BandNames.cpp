#include "Hideout/BandNames.h"
#include "File.h"
#include "Path.h"
#include <algorithm>
#include <cctype>


namespace
{
    std::string Lower( std::string inText )
    {
        std::transform( inText.begin(), inText.end(), inText.begin(), []( unsigned char c ) { return static_cast<char>( std::tolower( c ) ); } );
        return inText;
    }


    std::string Trim( const std::string& inText )
    {
        const size_t first = inText.find_first_not_of( " \t\r\n" );
        return first == std::string::npos ? std::string() : inText.substr( first, inText.find_last_not_of( " \t\r\n" ) - first + 1 );
    }
}


std::vector<std::string> BandNames::Parse( const json& inRoot )
{
    std::vector<std::string> names;
    if( !inRoot.is_object() || !inRoot.contains( "BandNames" ) || !inRoot["BandNames"].is_array() )
    {
        return names;
    }
    for( const json& entry : inRoot["BandNames"] )
    {
        if( !entry.is_string() )
        {
            continue;
        }
        std::string name = Trim( entry.get<std::string>() );
        if( name.size() > kMaxLetters )
        {
            name = Trim( name.substr( 0, kMaxLetters ) );
        }
        const std::string key = Lower( name );
        if( !name.empty() && std::none_of( names.begin(), names.end(), [&key]( const std::string& inName ) { return Lower( inName ) == key; } ) )
        {
            names.push_back( name );
        }
    }
    return names;
}


const std::vector<std::string>& BandNames::All()
{
    static const std::vector<std::string> names = []() {
        const Path file( kFile );
        std::vector<std::string> read = file.Exists ? Parse( json::parse( File( file ).Read(), nullptr, false ) ) : std::vector<std::string>();
        if( read.empty() )
        {
            read = { "The Rimshots", "Paradiddle Riot", "Lawnmower Money" };
        }
        return read;
    }();
    return names;
}


std::string BandNames::Next( const std::vector<std::string>& inNames, const std::string& inCurrent, bool inThenNone )
{
    if( inNames.empty() )
    {
        return std::string();
    }
    const std::string key = Lower( Trim( inCurrent ) );
    for( size_t i = 0; i < inNames.size(); ++i )
    {
        if( Lower( inNames[i] ) == key )
        {
            if( i + 1 < inNames.size() )
            {
                return inNames[i + 1];
            }
            return inThenNone ? std::string() : inNames.front();
        }
    }
    return inNames.front();
}
