/**
 * @file ShaderReflection.cpp
 * @brief Coordinates GLSL layout, sampler, stage-interface and uniform-block reflection.
 */

#include <Core/CoreDefinitions.hpp>

#include <limits>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>

#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

#include <ShaderCompiler/Parser/ShaderLineMap.hpp>
#include <ShaderCompiler/Parser/ShaderReflection.hpp>
#include <ShaderCompiler/Parser/ShaderReflectionParsing.hpp>
#include <ShaderCompiler/Parser/ShaderSamplerBinding.hpp>
#include <ShaderCompiler/Parser/ShaderUniformBlock.hpp>

/**
 * Private
 */

namespace
{

inline Lumen::Bool IsSamplerType ( const Lumen::FStringView InType ) noexcept
{
    return InType.contains( "sampler" );
}

/* */

inline Lumen::Bool IsIdentifierContinuation ( const Lumen::AnsiChar InCharacter ) noexcept
{
    return Lumen::IsAsciiIdentifierChar( InCharacter ) or Lumen::IsDecimalDigit( InCharacter );
}

/* */

/** @brief Tests whether InText starts with InKeyword as a whole identifier, not as a prefix. */
Lumen::Bool StartsWithKeyword ( const Lumen::FStringView InText, const Lumen::FStringView InKeyword ) noexcept
{
    return InText.starts_with( InKeyword ) and
           ( InText.size() == InKeyword.size() or not IsIdentifierContinuation( InText[InKeyword.size()] ) );
}

/* */

/** @brief Scans the sanitized source for a `void main (` declaration header. */
Lumen::Bool HasShaderEntryPoint ( const Lumen::FStringView InSource ) noexcept
{
    Lumen::USize Cursor = 0U;
    while ( true )
    {
        const Lumen::USize Void = InSource.find( "void", Cursor );
        if ( Void == Lumen::FStringView::npos )
        {
            return false;
        }

        const Lumen::Bool bTokenStart = Void == 0U or not IsIdentifierContinuation( InSource[Void - 1U] );
        Lumen::USize Offset           = Lumen::SkipWhitespace( InSource, Void + 4U );
        if ( not bTokenStart or Offset >= InSource.size() )
        {
            Cursor = Void + 4U;
            continue;
        }

        if ( Lumen::ReadIdentifier( InSource, Offset ) != "main" )
        {
            Cursor = Offset;
            continue;
        }

        Offset = Lumen::SkipWhitespace( InSource, Offset );
        if ( Offset < InSource.size() and InSource[Offset] == '(' )
        {
            return true;
        }
        Cursor = Offset;
    }
}

/* */

/**
 * @brief Records one stage-interface declaration, rejecting duplicated locations and names.
 * @details Unlocated declarations (empty InLocation) only participate in the name-duplicate
 *          check, since any number of driver-assigned slots may exist.
 */
Lumen::FShaderCompileStatus
RecordStageInterfaceAttribute ( const Lumen::Bool bIsInput,
                                const Lumen::TOptional<Lumen::UInt32> InLocation,
                                const Lumen::FStringView InType,
                                const Lumen::FStringView InName,
                                Lumen::TVector<Lumen::FShaderStageInterfaceAttribute> &OutInputs,
                                Lumen::TVector<Lumen::FShaderStageInterfaceAttribute> &OutOutputs ) noexcept
{
    Lumen::TVector<Lumen::FShaderStageInterfaceAttribute> &Target = bIsInput ? OutInputs : OutOutputs;
    const Lumen::Bool bDuplicate                                  = Lumen::Algo::AnyOf(
        Target, [&InLocation, &InName] ( const Lumen::FShaderStageInterfaceAttribute &InExisting ) noexcept -> Lumen::Bool
    {
        return InExisting.Name == InName or ( InLocation and InExisting.Location and *InExisting.Location == *InLocation );
    } );
    if ( bDuplicate ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( Lumen::MakeShaderError( Lumen::EShaderIssueCode::ReflectionFailed,
                                                              "Duplicate reflected stage-interface declaration: ", InName ) );
    }

    Lumen::FShaderStageInterfaceAttribute Attribute;
    Attribute.Location = InLocation;
    Attribute.TypeName = Lumen::FString( InType );
    Attribute.Name     = Lumen::FString( InName );
    Target.push_back( std::move( Attribute ) );
    return {};
}

/* */

/**
 * @brief Collects object-like `#define NAME <value>` values declared before InUpToPosition.
 * @details Leading whitespace before `#` is allowed (GLSL permits it); decimal and
 *          `0x` hexadecimal values are read, anything else (function-like macros,
 *          expressions) stays unresolved instead of guessing a slot.
 */
Lumen::TMap<Lumen::FString, Lumen::UInt32> CollectLayoutDefines ( const Lumen::FStringView InSource,
                                                                  const Lumen::USize InUpToPosition ) noexcept
{
    Lumen::TMap<Lumen::FString, Lumen::UInt32> Defines;
    Lumen::USize Cursor = 0U;
    while ( true )
    {
        const Lumen::USize Directive = InSource.find( "#define", Cursor );
        if ( Directive == Lumen::FStringView::npos or Directive + 7U > InSource.size() or Directive >= InUpToPosition )
        {
            return Defines;
        }
        Cursor = Directive + 7U;

        Lumen::USize LineStart = Directive;
        while ( LineStart > 0U and ( InSource[LineStart - 1U] == ' ' or InSource[LineStart - 1U] == '\t' ) )
        {
            --LineStart;
        }
        if ( LineStart > 0U and InSource[LineStart - 1U] != '\n' )
        {
            continue;
        }

        Lumen::USize Offset           = Lumen::SkipWhitespace( InSource, Cursor );
        const Lumen::FStringView Name = Lumen::ReadIdentifier( InSource, Offset );
        if ( Name.empty() )
        {
            continue;
        }

        const Lumen::USize ValueOffset = Lumen::SkipWhitespace( InSource, Offset );
        if ( ValueOffset + 1U < InSource.size() and InSource[ValueOffset] == '0' and
             ( InSource[ValueOffset + 1U] == 'x' or InSource[ValueOffset + 1U] == 'X' ) )
        {
            Lumen::UInt32 Value      = 0U;
            Lumen::USize DigitOffset = ValueOffset + 2U;
            while ( DigitOffset < InSource.size() )
            {
                const Lumen::AnsiChar Character = InSource[DigitOffset];
                Lumen::UInt32 Digit             = 0U;
                if ( Character >= '0' and Character <= '9' )
                {
                    Digit = static_cast<Lumen::UInt32>( Character - '0' );
                }
                else if ( Character >= 'a' and Character <= 'f' )
                {
                    Digit = static_cast<Lumen::UInt32>( Character - 'a' + 10 );
                }
                else if ( Character >= 'A' and Character <= 'F' )
                {
                    Digit = static_cast<Lumen::UInt32>( Character - 'A' + 10 );
                }
                else
                {
                    break;
                }
                if ( Value > ( std::numeric_limits<Lumen::UInt32>::max() - Digit ) / 16U )
                {
                    Value = std::numeric_limits<Lumen::UInt32>::max();
                    break;
                }
                Value = Value * 16U + Digit;
                ++DigitOffset;
            }
            if ( DigitOffset > ValueOffset + 2U )
            {
                Defines.insert_or_assign( Lumen::FString( Name ), Value );
            }
            continue;
        }

        if ( const Lumen::TOptional<Lumen::UInt32> Value = Lumen::ReadUnsigned<Lumen::UInt32>( InSource, Offset ) )
        {
            Defines.insert_or_assign( Lumen::FString( Name ), *Value );
        }
    }
}

/* */

/** @brief Advances the output-line counter once per source range, avoiding a rescan for every sampler. */
void AdvanceLine ( const Lumen::FStringView InSource,
                   const Lumen::USize InTarget,
                   Lumen::USize &InOutCursor,
                   Lumen::UInt32 &InOutLine ) noexcept
{
    Lumen::Algo::ForEach( InSource.substr( InOutCursor, InTarget - InOutCursor ),
                          [&InOutLine] ( const Lumen::AnsiChar InCharacter ) noexcept
    {
        if ( InCharacter == '\n' )
        {
            ++InOutLine;
        }
    } );
    InOutCursor = InTarget;
}

} // namespace

/**
 * Public
 */

Lumen::FShaderCompileStatus Lumen::FShaderReflectionParser::Parse ( const FStringView InSource,
                                                                    const FShaderPreprocessOutput &InPreprocessed,
                                                                    const ERenderShaderStage InStage LUMEN_MAYBE_UNUSED,
                                                                    const EShaderCompileFlags InFlags,
                                                                    FShaderParameterMap &OutParameters,
                                                                    FShaderResourceTable &OutResources,
                                                                    TVector<FShaderStageInterfaceAttribute> &OutInputs,
                                                                    TVector<FShaderStageInterfaceAttribute> &OutOutputs,
                                                                    Bool &OutHasEntryPoint,
                                                                    TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    /**
     * INFO: Strip comments and map output lines back to original source locations
     */

    const FString Sanitized = StripCStyleComments( InSource );
    const FStringView Source( Sanitized );
    const FShaderLineMap LineMap = BuildLineMap( InPreprocessed, OutDiagnostics );
    OutHasEntryPoint             = HasShaderEntryPoint( Source );

    /**
     * INFO: Scan the source for layout-qualified uniform and stage-interface declarations
     */

    FScanState State;

    while ( State.Cursor < Source.size() )
    {
        LUMEN_EXPECT( Declaration, FindNextLayoutDeclaration( Source, State ) );
        if ( not Declaration )
        {
            break;
        }

        /**
         * INFO: Located in/out declarations contribute stage-interface attributes
         */

        if ( Declaration->Kind != ELayoutKind::Uniform )
        {
            const FStringView Name = ReadIdentifier( Source, Declaration->Offset );
            if ( Name.empty() )
            {
                State.Cursor = Declaration->Offset;
                continue;
            }

            /**
             * INFO: Only the first declarator would be recorded, so multi-declarator and
             *       array interface declarations are rejected instead of silently dropping
             *       the trailing declarators the driver still assigns locations to.
             */

            const USize AfterName = SkipWhitespace( Source, Declaration->Offset );
            if ( AfterName < Source.size() and ( Source[AfterName] == ',' or Source[AfterName] == '[' ) )
            {
                return MakeUnexpected(
                    MakeShaderError( EShaderIssueCode::ReflectionFailed,
                                     "Multi-declarator and array stage-interface declarations are not reflected: ", Name ) );
            }
            /**
             * INFO: A layout qualifier without a location leaves the slot to the driver;
             *       record the declaration unlocated so the forward validator can reject
             *       it without failing generic compiles.
             */

            LUMEN_TRY( RecordStageInterfaceAttribute( Declaration->Kind == ELayoutKind::Input, Declaration->Location,
                                                      Declaration->Type, Name, OutInputs, OutOutputs ) );

            const USize Semicolon = Source.find( ';', Declaration->Offset );
            State.Cursor          = ( Semicolon == FStringView::npos ) ? Declaration->Offset : Semicolon + 1U;
            continue;
        }

        /**
         * INFO: Uniform blocks are reflected with their member layout
         */

        const USize Brace = SkipWhitespace( Source, Declaration->Offset );
        if ( Brace < Source.size() and Source[Brace] == '{' )
        {
            LUMEN_TRY( ReflectUniformBlock( Source, Brace, *Declaration, State, OutParameters, OutResources ) );
            continue;
        }

        /**
         * INFO: Plain uniform declarations contribute only samplers to the resource table
         */

        const FStringView Name = ReadIdentifier( Source, Declaration->Offset );
        if ( Name.empty() )
        {
            State.Cursor = Declaration->Offset;
            continue;
        }
        if ( IsSamplerType( Declaration->Type ) )
        {
            LUMEN_TRY( ReflectSampler( Name, *Declaration, Source, LineMap, InFlags, State, OutResources, OutDiagnostics ) );
        }

        /**
         * INFO: Skip past the declaration to resume scanning
         */

        const USize Semicolon = Source.find( ';', Declaration->Offset );
        State.Cursor          = ( Semicolon == FStringView::npos ) ? Declaration->Offset : Semicolon + 1U;
    }
    return {};
}

/**
 * Private
 */

Lumen::FShaderLineMap Lumen::FShaderReflectionParser::BuildLineMap ( const FShaderPreprocessOutput &InPreprocessed,
                                                                     TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    /**
     * INFO: Map output lines back through #line directives injected by the preprocessor
     */

    Bool bHasConditionals = false;
    const FShaderLineMap LineMap =
        FShaderLineMap::Build( InPreprocessed.Source, InPreprocessed.SourceStringTable, bHasConditionals );

    /**
     * INFO: Conditional directives are not evaluated; declarations in inactive branches may be reported
     */

    if ( bHasConditionals )
    {
        OutDiagnostics.push_back( MakeShaderDiagnostic(
            EShaderDiagnosticSeverity::Warning, EShaderIssueCode::ReflectionFailed,
            "Conditional directives are not evaluated by reflection; declarations in inactive branches may be reported.",
            FStringView(), 0U ) );
    }
    return LineMap;
}

/* */

Lumen::FShaderReflectionExpected<Lumen::TOptional<Lumen::FShaderReflectionParser::FLayoutDeclaration>>
Lumen::FShaderReflectionParser::FindNextLayoutDeclaration ( const FStringView InSource, FScanState &InOutState ) noexcept
{
    /**
     * INFO: Advance past rejected candidates until a valid layout qualifier is found
     */

    while ( InOutState.Cursor < InSource.size() )
    {
        const USize Layout = InSource.find( "layout", InOutState.Cursor );
        if ( Layout == FStringView::npos )
        {
            return TOptional<FLayoutDeclaration>();
        }

        /**
         * INFO: Reject "layout" appearing inside an identifier or not followed by a qualifier list
         */

        const Bool bTokenStart   = Layout == 0U or not IsIdentifierContinuation( InSource[Layout - 1U] );
        const USize AfterKeyword = SkipWhitespace( InSource, Layout + 6U );

        if ( not bTokenStart or AfterKeyword >= InSource.size() or InSource[AfterKeyword] != '(' )
        {
            InOutState.Cursor = Layout + 6U;
            continue;
        }

        const USize Close = InSource.find( ')', AfterKeyword );
        if ( Close == FStringView::npos )
        {
            return MakeUnexpected( MakeShaderError( EShaderIssueCode::ReflectionFailed, "Unterminated GLSL layout qualifier." ) );
        }

        const FStringView Qualifier( InSource.data() + AfterKeyword, Close - AfterKeyword + 1U );

        /**
         * INFO: Macro slots resolve against the defines visible at this declaration only,
         *       so a later redefinition cannot retroactively change an earlier slot.
         */

        const TMap<FString, UInt32> DefinesAtDeclaration = CollectLayoutDefines( InSource, Layout );
        const TOptional<UInt32> Slot                     = ParseShaderLayoutSlot( Qualifier, "binding", DefinesAtDeclaration );
        const TOptional<UInt32> Location                 = ParseShaderLayoutSlot( Qualifier, "location", DefinesAtDeclaration );

        /**
         * INFO: Classify the storage qualifier following the layout qualifier list
         */

        USize Offset                = SkipWhitespace( InSource, Close + 1U );
        const FStringView Following = InSource.substr( Offset );

        ELayoutKind Kind;
        FStringView Keyword;
        if ( StartsWithKeyword( Following, "uniform" ) )
        {
            Kind    = ELayoutKind::Uniform;
            Keyword = "uniform";
        }
        else if ( StartsWithKeyword( Following, "in" ) )
        {
            Kind    = ELayoutKind::Input;
            Keyword = "in";
        }
        else if ( StartsWithKeyword( Following, "out" ) )
        {
            Kind    = ELayoutKind::Output;
            Keyword = "out";
        }
        else
        {
            InOutState.Cursor = Close + 1U;
            continue;
        }

        Offset += Keyword.size();

        /**
         * INFO: Read the shader type name after the storage qualifier
         */

        const FStringView Type = ReadShaderTypeName( InSource, Offset );
        if ( Type.empty() )
        {
            InOutState.Cursor = Offset;
            continue;
        }

        FLayoutDeclaration Declaration = {
            .Position = Layout,
            .Offset   = Offset,
            .Type     = Type,
            .Slot     = Slot,
            .Location = Location,
            .Kind     = Kind,
        };

        return TOptional<FLayoutDeclaration>( Declaration );
    }

    return TOptional<FLayoutDeclaration>();
}

/* */

Lumen::FShaderCompileStatus Lumen::FShaderReflectionParser::ReflectUniformBlock ( const FStringView InSource,
                                                                                  const USize InBrace,
                                                                                  const FLayoutDeclaration &InDeclaration,
                                                                                  FScanState &InOutState,
                                                                                  FShaderParameterMap &OutParameters,
                                                                                  FShaderResourceTable &OutResources ) noexcept
{
    /**
     * INFO: Reflect block members into the parameter map and resource table
     */

    LUMEN_EXPECT( BlockEnd, ReflectShaderUniformBlock( InSource, InBrace, InDeclaration.Type, InDeclaration.Slot,
                                                       InOutState.BufferIndex, OutParameters, OutResources ) );
    ++InOutState.BufferIndex;
    InOutState.Cursor = BlockEnd + 1U;
    return {};
}

Lumen::FShaderCompileStatus Lumen::FShaderReflectionParser::ReflectSampler ( const FStringView InName,
                                                                             const FLayoutDeclaration &InDeclaration,
                                                                             const FStringView InSource,
                                                                             const FShaderLineMap &InLineMap,
                                                                             const EShaderCompileFlags InFlags,
                                                                             FScanState &InOutState,
                                                                             FShaderResourceTable &OutResources,
                                                                             TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    /**
     * INFO: Advance the output-line counter once per source range, avoiding a rescan for every sampler
     */

    AdvanceLine( InSource, InDeclaration.Position, InOutState.LineCursor, InOutState.OutputLine );
    const FShaderSourceLocation Location = InLineMap.Resolve( InOutState.OutputLine );

    /**
     * INFO: Record the sampler binding, emitting a diagnostic on conflicting slots
     */

    LUMEN_TRY( RecordShaderSamplerBinding( InName, InDeclaration.Slot, Location, InFlags, OutResources, OutDiagnostics ) );
    return {};
}
