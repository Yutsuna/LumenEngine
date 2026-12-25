/**
 * @file ShaderReflection.cpp
 * @brief Coordinates GLSL layout, sampler, storage-buffer, stage-interface and uniform-block reflection.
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

/** @brief Whether InType is an image type: image2D, uimage2D, iimage3D... */
inline Lumen::Bool IsImageType ( const Lumen::FStringView InType ) noexcept
{
    return InType.starts_with( "image" ) or InType.starts_with( "uimage" ) or InType.starts_with( "iimage" );
}

/* */

inline Lumen::Bool IsIdentifierContinuation ( const Lumen::AnsiChar InCharacter ) noexcept
{
    return Lumen::IsAsciiIdentifierChar( InCharacter ) or Lumen::IsDecimalDigit( InCharacter );
}

/* */

Lumen::Bool StartsWithKeyword ( const Lumen::FStringView InText, const Lumen::FStringView InKeyword ) noexcept
{
    return InText.starts_with( InKeyword ) and
           ( InText.size() == InKeyword.size() or not IsIdentifierContinuation( InText[InKeyword.size()] ) );
}

/* */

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

/* */

void SkipBufferAccessQualifiers ( const Lumen::FStringView InSource,
                                  Lumen::USize &InOutOffset,
                                  Lumen::Bool &OutbReadOnly ) noexcept
{
    constexpr Lumen::FStringView MemoryQualifiers[] = { "readonly", "writeonly", "coherent", "volatile", "restrict" };
    OutbReadOnly                                    = false;

    while ( InOutOffset < InSource.size() )
    {
        const Lumen::FStringView Following = InSource.substr( InOutOffset );
        Lumen::Bool bMatched               = false;
        for ( const Lumen::FStringView Qualifier : MemoryQualifiers )
        {
            if ( StartsWithKeyword( Following, Qualifier ) )
            {
                if ( Qualifier == "readonly" )
                {
                    OutbReadOnly = true;
                }
                InOutOffset = Lumen::SkipWhitespace( InSource, InOutOffset + Qualifier.size() );
                bMatched    = true;
                break;
            }
        }
        if ( not bMatched )
        {
            break;
        }
    }
}

} // namespace

/**
 * Public
 */

Lumen::TVector<Lumen::FStringView> Lumen::FShaderReflectionParser::FindPragmaNames ( const FStringView InSource,
                                                                                     const FStringView InDirective ) noexcept
{
    /**
     * INFO: The driver ignores a pragma it does not know, so the declaration costs nothing in the compiled
     *       program. The directive must open its line: a mention inside a comment does not declare anything.
     */

    TVector<FStringView> Names;
    USize Cursor = InSource.find( InDirective );
    while ( Cursor != FStringView::npos )
    {
        const Bool bOpensLine = Cursor == 0U or InSource[Cursor - 1U] == '\n';
        USize Offset          = Cursor + InDirective.size();
        if ( bOpensLine and Offset < InSource.size() and ( InSource[Offset] == ' ' or InSource[Offset] == '\t' ) )
        {
            Offset                 = SkipWhitespace( InSource, Offset );
            const FStringView Name = ReadIdentifier( InSource, Offset );
            if ( not Name.empty() )
            {
                Names.push_back( Name );
            }
        }
        Cursor = InSource.find( InDirective, Offset );
    }
    return Names;
}

/* */

Lumen::FShaderCompileStatus Lumen::FShaderReflectionParser::Parse ( const FStringView InSource,
                                                                    const FShaderPreprocessOutput &InPreprocessed,
                                                                    const ERenderShaderStage InStage LUMEN_MAYBE_UNUSED,
                                                                    const EShaderCompileFlags InFlags,
                                                                    FShaderParameterMap &OutParameters,
                                                                    FShaderResourceTable &OutResources,
                                                                    TVector<FShaderStageInterfaceAttribute> &OutInputs,
                                                                    TVector<FShaderStageInterfaceAttribute> &OutOutputs,
                                                                    Bool &OutHasEntryPoint,
                                                                    TVector<FShaderDiagnostic> &OutDiagnostics,
                                                                    const FStringView InInlineBlockName ) noexcept
{
    const FString Sanitized = StripCStyleComments( InSource );
    const FStringView Source( Sanitized );
    const FShaderLineMap LineMap               = BuildLineMap( InPreprocessed, OutDiagnostics );
    const TMap<FString, FStd140Layout> Structs = CollectDeclaredStructLayouts( Source );
    OutHasEntryPoint                           = HasShaderEntryPoint( Source );

    FScanState State;
    while ( State.Cursor < Source.size() )
    {
        LUMEN_EXPECT( Declaration, FindNextLayoutDeclaration( Source, State ) );
        if ( not Declaration )
        {
            break;
        }

        if ( Declaration->Kind == ELayoutKind::Input or Declaration->Kind == ELayoutKind::Output )
        {
            const FStringView Name = ReadIdentifier( Source, Declaration->Offset );
            if ( Name.empty() )
            {
                State.Cursor = Declaration->Offset;
                continue;
            }

            const USize AfterName = SkipWhitespace( Source, Declaration->Offset );
            if ( AfterName < Source.size() and ( Source[AfterName] == ',' or Source[AfterName] == '[' ) )
            {
                return MakeUnexpected(
                    MakeShaderError( EShaderIssueCode::ReflectionFailed,
                                     "Multi-declarator and array stage-interface declarations are not reflected: ", Name ) );
            }

            LUMEN_TRY( RecordStageInterfaceAttribute( Declaration->Kind == ELayoutKind::Input, Declaration->Location,
                                                      Declaration->Type, Name, OutInputs, OutOutputs ) );

            const USize Semicolon = Source.find( ';', Declaration->Offset );
            State.Cursor          = ( Semicolon == FStringView::npos ) ? Declaration->Offset : Semicolon + 1U;
            continue;
        }

        const USize Brace = SkipWhitespace( Source, Declaration->Offset );
        if ( Declaration->Kind == ELayoutKind::StorageBuffer )
        {
            if ( Brace < Source.size() and Source[Brace] == '{' )
            {
                LUMEN_TRY(
                    ReflectStorageBuffer( Source, Brace, *Declaration, LineMap, InFlags, State, OutResources, OutDiagnostics ) );
                continue;
            }
            State.Cursor = Declaration->Offset;
            continue;
        }

        if ( Brace < Source.size() and Source[Brace] == '{' )
        {
            LUMEN_TRY( ReflectUniformBlock( Source, Brace, *Declaration, InInlineBlockName, Structs, State, OutParameters,
                                            OutResources ) );
            continue;
        }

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
        else if ( IsImageType( Declaration->Type ) )
        {
            LUMEN_TRY( ReflectStorageImage( Name, *Declaration, Source, LineMap, InFlags, State, OutResources, OutDiagnostics ) );
        }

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
    Bool bHasConditionals = false;
    const FShaderLineMap LineMap =
        FShaderLineMap::Build( InPreprocessed.Source, InPreprocessed.SourceStringTable, bHasConditionals );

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
    while ( InOutState.Cursor < InSource.size() )
    {
        const USize Layout = InSource.find( "layout", InOutState.Cursor );
        if ( Layout == FStringView::npos )
        {
            return TOptional<FLayoutDeclaration>();
        }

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
        const TMap<FString, UInt32> DefinesAtDeclaration = CollectLayoutDefines( InSource, Layout );
        const TOptional<UInt32> Slot                     = ParseShaderLayoutSlot( Qualifier, "binding", DefinesAtDeclaration );
        const TOptional<UInt32> Location                 = ParseShaderLayoutSlot( Qualifier, "location", DefinesAtDeclaration );

        USize Offset   = SkipWhitespace( InSource, Close + 1U );
        Bool bReadOnly = false;
        SkipBufferAccessQualifiers( InSource, Offset, bReadOnly );

        const FStringView Following = InSource.substr( Offset );
        ELayoutKind Kind;
        FStringView Keyword;
        if ( StartsWithKeyword( Following, "uniform" ) )
        {
            Kind    = ELayoutKind::Uniform;
            Keyword = "uniform";
        }
        else if ( StartsWithKeyword( Following, "buffer" ) )
        {
            Kind    = ELayoutKind::StorageBuffer;
            Keyword = "buffer";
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

        const FStringView Type = ReadShaderTypeName( InSource, Offset );
        if ( Type.empty() )
        {
            InOutState.Cursor = Offset;
            continue;
        }

        const FLayoutDeclaration Declaration = {
            .Position  = Layout,
            .Offset    = Offset,
            .Type      = Type,
            .Slot      = Slot,
            .Location  = Location,
            .Kind      = Kind,
            .bReadOnly = bReadOnly,
        };
        return TOptional<FLayoutDeclaration>( Declaration );
    }

    return TOptional<FLayoutDeclaration>();
}

/* */

Lumen::FShaderCompileStatus Lumen::FShaderReflectionParser::ReflectUniformBlock ( const FStringView InSource,
                                                                                  const USize InBrace,
                                                                                  const FLayoutDeclaration &InDeclaration,
                                                                                  const FStringView InInlineBlockName,
                                                                                  const TMap<FString, FStd140Layout> &InStructs,
                                                                                  FScanState &InOutState,
                                                                                  FShaderParameterMap &OutParameters,
                                                                                  FShaderResourceTable &OutResources ) noexcept
{
    LUMEN_EXPECT( BlockEnd,
                  ReflectShaderUniformBlock( InSource, InBrace, InDeclaration.Type, InDeclaration.Slot, InOutState.BufferIndex,
                                             OutParameters, OutResources, InInlineBlockName, &InStructs ) );
    ++InOutState.BufferIndex;
    InOutState.Cursor = BlockEnd + 1U;
    return {};
}

/* */

Lumen::FShaderSourceLocation Lumen::FShaderReflectionParser::Locate ( const FStringView InSource,
                                                                      const FLayoutDeclaration &InDeclaration,
                                                                      const FShaderLineMap &InLineMap,
                                                                      FScanState &InOutState ) noexcept
{
    AdvanceLine( InSource, InDeclaration.Position, InOutState.LineCursor, InOutState.OutputLine );
    return InLineMap.Resolve( InOutState.OutputLine );
}

/* */

Lumen::FShaderCompileStatus
Lumen::FShaderReflectionParser::ReflectStorageBuffer ( const FStringView InSource,
                                                       const USize InBrace,
                                                       const FLayoutDeclaration &InDeclaration,
                                                       const FShaderLineMap &InLineMap,
                                                       const EShaderCompileFlags InFlags,
                                                       FScanState &InOutState,
                                                       FShaderResourceTable &OutResources,
                                                       TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    const USize BlockEnd = InSource.find( '}', InBrace );
    if ( BlockEnd == FStringView::npos )
    {
        return MakeUnexpected( MakeShaderError( EShaderIssueCode::ReflectionFailed, "Unterminated GLSL storage buffer block." ) );
    }

    const FShaderSourceLocation Location = Locate( InSource, InDeclaration, InLineMap, InOutState );
    LUMEN_TRY( RecordShaderStorageBufferBinding( InDeclaration.Type, InDeclaration.Slot, InDeclaration.bReadOnly, Location,
                                                 InFlags, OutResources, OutDiagnostics ) );

    const USize Semicolon = InSource.find( ';', BlockEnd + 1U );
    InOutState.Cursor     = ( Semicolon == FStringView::npos ) ? BlockEnd + 1U : Semicolon + 1U;
    return {};
}

/* */

Lumen::FShaderCompileStatus
Lumen::FShaderReflectionParser::ReflectStorageImage ( const FStringView InName,
                                                      const FLayoutDeclaration &InDeclaration,
                                                      const FStringView InSource,
                                                      const FShaderLineMap &InLineMap,
                                                      const EShaderCompileFlags InFlags,
                                                      FScanState &InOutState,
                                                      FShaderResourceTable &OutResources,
                                                      TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    const FShaderSourceLocation Location = Locate( InSource, InDeclaration, InLineMap, InOutState );

    LUMEN_TRY( RecordShaderStorageImageBinding( InName, InDeclaration.Slot, InDeclaration.bReadOnly, Location, InFlags,
                                                OutResources, OutDiagnostics ) );
    return {};
}

/* */

Lumen::FShaderCompileStatus Lumen::FShaderReflectionParser::ReflectSampler ( const FStringView InName,
                                                                             const FLayoutDeclaration &InDeclaration,
                                                                             const FStringView InSource,
                                                                             const FShaderLineMap &InLineMap,
                                                                             const EShaderCompileFlags InFlags,
                                                                             FScanState &InOutState,
                                                                             FShaderResourceTable &OutResources,
                                                                             TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    const FShaderSourceLocation Location = Locate( InSource, InDeclaration, InLineMap, InOutState );

    LUMEN_TRY( RecordShaderSamplerBinding( InName, InDeclaration.Slot, Location, InFlags, OutResources, OutDiagnostics ) );
    return {};
}
