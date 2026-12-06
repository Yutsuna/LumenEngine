/**
 * @file ShaderLineMap.cpp
 * @brief Implements #line transition mapping.
 */

#include <algorithm>
#include <iterator>

#include <Core/CoreDefinitions.hpp>

#include <ShaderCompiler/Parser/ShaderLineMap.hpp>
#include <ShaderCompiler/Parser/ShaderLineScanner.hpp>
#include <ShaderCompiler/Parser/ShaderParsing.hpp>

/**
 * Private
 */

namespace
{

inline Lumen::Bool IsConditionalDirective ( const Lumen::FStringView InName ) noexcept
{
    return InName == "if" or InName == "ifdef" or InName == "ifndef" or InName == "elif" or InName == "else" or InName == "endif";
}

} // namespace

/**
 * Public
 */

Lumen::FShaderLineMap Lumen::FShaderLineMap::Build ( const FStringView InSource,
                                                     const TMap<UInt32, FString> &InSourceStrings,
                                                     Bool &OutbHasConditionals ) noexcept
{
    FShaderLineMap Map;
    OutbHasConditionals = false;
    Map.Entries.push_back( FEntry{ .OutputLine = 1U, .StartLine = 1U, .File = FString( "<prelude>" ) } );

    /**
     * INFO: Each valid #line opens a segment starting at the next physical line;
     *       lines between two directives are governed by the previous segment, so no per-line state is needed.
     */

    FShaderLineScanner Scanner( InSource );
    while ( not Scanner.AtEnd() )
    {
        const FShaderLine Line = Scanner.ReadLine();
        if ( not Line.Directive )
        {
            continue;
        }

        /**
         * INFO: Save the line number and source ID for later resolution.
         */

        const FShaderDirective &Directive = *Line.Directive;

        if ( IsConditionalDirective( Directive.Name ) )
        {
            OutbHasConditionals = true;
        }
        if ( Directive.Name != "line" )
        {
            continue;
        }

        USize Cursor                      = 0U;
        const TOptional<UInt32> StartLine = ReadUnsigned<UInt32>( Directive.Arguments, Cursor );
        const TOptional<UInt32> SourceId  = ReadUnsigned<UInt32>( Directive.Arguments, Cursor );

        if ( not StartLine or not SourceId )
        {
            continue;
        }

        /**
         * INFO: Find the source string for the given source ID.
         */

        const auto Found = InSourceStrings.find( *SourceId );
        Map.Entries.push_back( {
            .OutputLine = Line.Line + 1U,
            .StartLine  = *StartLine,
            .File       = Found != InSourceStrings.end() ? Found->second : FString( "<unknown>" ),
        } );
    }
    return Map;
}

/* */

Lumen::FShaderSourceLocation Lumen::FShaderLineMap::Resolve ( const UInt32 InOutputLine ) const noexcept
{
    const auto After = std::ranges::upper_bound( Entries, InOutputLine, {}, &FEntry::OutputLine );
    if ( After == Entries.begin() )
    {
        return {};
    }

    const FEntry &Entry = *std::prev( After );
    return { .File = Entry.File, .Line = Entry.StartLine + ( InOutputLine - Entry.OutputLine ) };
}
