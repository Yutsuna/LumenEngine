/**
 * @file ShaderReflectionParsing.cpp
 * @brief Implements shared GLSL reflection lexing.
 */

#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

#include <ShaderCompiler/Parser/ShaderReflectionParsing.hpp>

/**
 * Private
 */

namespace
{

Lumen::Bool IsPrecisionQualifier ( const Lumen::FStringView InType ) noexcept
{
    return InType == "highp" or InType == "mediump" or InType == "lowp";
}

Lumen::Bool IsIdentifierContinuation ( const Lumen::AnsiChar InCharacter ) noexcept
{
    return Lumen::IsAsciiIdentifierChar( InCharacter ) or Lumen::IsDecimalDigit( InCharacter );
}

} // namespace

/**
 * Public
 */

Lumen::FStringView Lumen::ReadShaderTypeName ( const FStringView InSource, USize &InOutOffset ) noexcept
{
    FStringView Type = ReadIdentifier( InSource, InOutOffset );
    while ( IsPrecisionQualifier( Type ) )
    {
        Type = ReadIdentifier( InSource, InOutOffset );
    }
    return Type;
}

/* */

Lumen::TOptional<Lumen::UInt32> Lumen::ParseShaderBindingSlot ( const FStringView InQualifier ) noexcept
{
    constexpr FStringView BindingName{ "binding" };
    USize SearchOffset = 0U;

    while ( SearchOffset < InQualifier.size() )
    {
        const USize Binding = InQualifier.find( BindingName, SearchOffset );
        if ( Binding == FStringView::npos )
        {
            return {};
        }
        SearchOffset = Binding + BindingName.size();

        const USize AfterName  = SearchOffset;
        const Bool bTokenStart = Binding == 0U or not IsIdentifierContinuation( InQualifier[Binding - 1U] );
        const Bool bTokenEnd   = AfterName >= InQualifier.size() or not IsIdentifierContinuation( InQualifier[AfterName] );
        if ( not bTokenStart or not bTokenEnd )
        {
            continue;
        }

        USize Offset = SkipWhitespace( InQualifier, AfterName );
        if ( Offset >= InQualifier.size() or InQualifier[Offset] != '=' )
        {
            return {};
        }
        ++Offset;
        const TOptional<UInt32> Slot = ReadUnsigned<UInt32>( InQualifier, Offset );
        if ( not Slot )
        {
            return {};
        }
        Offset = SkipWhitespace( InQualifier, Offset );
        if ( Offset < InQualifier.size() and InQualifier[Offset] != ',' and InQualifier[Offset] != ')' )
        {
            return {};
        }
        return Slot;
    }
    return {};
}
