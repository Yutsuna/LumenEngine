/**
 * @file ShaderParsing.cpp
 * @brief Implements shared GLSL directive lexing.
 */

#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

#include <ShaderCompiler/Parser/ShaderParsing.hpp>

/**
 * Public
 */

Lumen::TOptional<Lumen::FShaderDirective> Lumen::ParseShaderDirective ( const FStringView InLine ) noexcept
{

    /**
     * INFO: Strip and remove the #
     */

    FStringView Text = StripParam( InLine );
    if ( Text.empty() or Text.front() != '#' )
    {
        return {};
    }

    Text.remove_prefix( 1U );
    Text = StripParam( Text );

    /**
     * INFO: Read the directive name and arguments
     */

    USize Offset           = 0U;
    const FStringView Name = ReadIdentifier( Text, Offset );

    if ( Name.empty() )
    {
        return {};
    }
    return TOptional<FShaderDirective>( FShaderDirective{ .Name = Name, .Arguments = StripParam( Text.substr( Offset ) ) } );
}

/* */

Lumen::Bool Lumen::IsShaderTrivia ( FStringView InText ) noexcept
{
    while ( true )
    {
        /**
         * INFO: Skip whitespace and comments
         */

        InText.remove_prefix( SkipWhitespace( InText ) );
        if ( InText.empty() or InText.starts_with( "//" ) )
        {
            return true;
        }

        /**
         * INFO: Skip comment blocks
         */

        if ( not InText.starts_with( "/*" ) )
        {
            return false;
        }

        const USize Close = InText.find( "*/", 2U );
        if ( Close == FStringView::npos )
        {
            return false;
        }

        InText.remove_prefix( Close + 2U );
    }
}

/* */

Lumen::TOptional<Lumen::FStringView> Lumen::ParseShaderInclude ( const FShaderDirective &InDirective ) noexcept
{
    if ( InDirective.Name != "include" or InDirective.Arguments.empty() )
    {
        return {};
    }

    /**
     * INFO: Parse include directive arguments
     *       #include ""
     *       #include <>
     */

    FStringView Arguments  = InDirective.Arguments;
    const AnsiChar Opening = Arguments.front();
    if ( Opening != '"' and Opening != '<' )
    {
        return {};
    }
    const AnsiChar Closing = Opening == '"' ? '"' : '>';
    Arguments.remove_prefix( 1U );

    /**
     * INFO: Might still have trailing comments after the closing quote
     */

    const USize End = Arguments.find( Closing );
    if ( End == FStringView::npos or not IsShaderTrivia( Arguments.substr( End + 1U ) ) )
    {
        return {};
    }

    return TOptional<FStringView>( Arguments.substr( 0U, End ) );
}

/* */

Lumen::Bool Lumen::IsShaderPragmaOnce ( const FShaderDirective &InDirective ) noexcept
{
    if ( InDirective.Name != "pragma" )
    {
        return false;
    }

    /**
     * INFO: Parse pragma once directive
     *       #pragma once
     */

    constexpr FStringView Once{ "once" };

    return InDirective.Arguments.starts_with( Once ) and IsShaderTrivia( InDirective.Arguments.substr( Once.size() ) );
}
