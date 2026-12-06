/**
 * @file ShaderLineScanner.cpp
 * @brief Shader Line Scanner implementation.
 */

#include <ShaderCompiler/Parser/ShaderLineScanner.hpp>

/**
 * Public
 */

Lumen::FShaderLineScanner::FShaderLineScanner ( const FStringView InSource ) noexcept
    : Sanitized( StripCStyleComments( InSource ) ), Lines( InSource ), Directives( Sanitized )
{
    /* */
}

/* */

Lumen::Bool Lumen::FShaderLineScanner::AtEnd () const noexcept
{
    return Lines.AtEnd();
}

/* */

Lumen::FShaderLine Lumen::FShaderLineScanner::ReadLine () noexcept
{
    const FTextLine Original = Lines.ReadLine();
    const FTextLine Stripped = Directives.ReadLine();
    return { .Text = Original.Text, .Line = Original.Line, .Directive = ParseShaderDirective( Stripped.Text ) };
}
