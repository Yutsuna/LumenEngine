/**
 * @file ShaderSourceEmitter.cpp
 * @brief Implements expanded shader source emission.
 */

#include <String/StringUtils.hpp>

#include <ShaderCompiler/Parser/ShaderSourceEmitter.hpp>

/**
 * Public
 */

Lumen::FShaderSourceEmitter::FShaderSourceEmitter ( FString &InOutSource, const Bool bInLineDirectives ) noexcept
    : Source( InOutSource ), bLineDirectives( bInLineDirectives )
{
    /* */
}

/* */

void Lumen::FShaderSourceEmitter::EmitLine ( const FStringView InLine ) noexcept
{
    Source.append( InLine.data(), InLine.size() );
    Source.push_back( '\n' );
}

/* */

void Lumen::FShaderSourceEmitter::EmitBlankLine () noexcept
{
    Source.push_back( '\n' );
}

/* */

void Lumen::FShaderSourceEmitter::BeginSource ( const UInt32 InSourceId ) noexcept
{
    EmitLineDirective( 1U, InSourceId );
}

/* */

void Lumen::FShaderSourceEmitter::ResumeSource ( const UInt32 InSourceId, const UInt32 InLine ) noexcept
{
    EmitLineDirective( InLine, InSourceId );
}

/**
 * Private
 */

void Lumen::FShaderSourceEmitter::EmitLineDirective ( const UInt32 InLine, const UInt32 InSourceId ) noexcept
{
    if ( not bLineDirectives )
    {
        return;
    }
    Source += "#line ";
    Source += ToString( static_cast<UInt64>( InLine ) );
    Source += ' ';
    Source += ToString( static_cast<UInt64>( InSourceId ) );
    Source += '\n';
}
