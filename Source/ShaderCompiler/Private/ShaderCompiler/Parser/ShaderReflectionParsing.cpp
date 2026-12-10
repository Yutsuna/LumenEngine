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

/**
 * @brief Tests whether one identifier is a declaration qualifier reflection skips.
 * @details Precision and interpolation/storage qualifiers precede the real type in
 *          `layout(...) in|out <qualifiers> <type> <name>;` declarations; without skipping
 *          them the qualifier itself would be recorded as the type name.
 */
Lumen::Bool IsSkippableTypeQualifier ( const Lumen::FStringView InType ) noexcept
{
    return InType == "highp" or InType == "mediump" or InType == "lowp" or InType == "flat" or InType == "smooth" or
           InType == "centroid" or InType == "noperspective" or InType == "patch" or InType == "sample" or InType == "invariant";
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
    while ( IsSkippableTypeQualifier( Type ) )
    {
        Type = ReadIdentifier( InSource, InOutOffset );
    }
    return Type;
}

/* */

Lumen::TOptional<Lumen::UInt32> Lumen::ParseShaderLayoutSlot ( const FStringView InQualifier,
                                                               const FStringView InKey,
                                                               const TMap<FString, UInt32> &InDefines ) noexcept
{
    USize SearchOffset = 0U;

    while ( SearchOffset < InQualifier.size() )
    {
        const USize KeyOffset = InQualifier.find( InKey, SearchOffset );
        if ( KeyOffset == FStringView::npos )
        {
            return {};
        }
        SearchOffset = KeyOffset + InKey.size();

        const USize AfterName  = SearchOffset;
        const Bool bTokenStart = KeyOffset == 0U or not IsIdentifierContinuation( InQualifier[KeyOffset - 1U] );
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
        TOptional<UInt32> Slot = ReadUnsigned<UInt32>( InQualifier, Offset );
        if ( not Slot )
        {
            const FStringView MacroName = ReadIdentifier( InQualifier, Offset );
            const auto Definition       = MacroName.empty() ? InDefines.end() : InDefines.find( FString( MacroName ) );
            if ( Definition == InDefines.end() )
            {
                return {};
            }
            Slot = TOptional<UInt32>( Definition->second );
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
