/**
 * @file ShaderReflection.cpp
 * @brief Coordinates GLSL layout, sampler and uniform-block reflection.
 */

#include <Core/CoreDefinitions.hpp>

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
                                                                    TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    /**
     * INFO: Strip comments and map output lines back to original source locations
     */

    const FString Sanitized = StripCStyleComments( InSource );
    const FStringView Source( Sanitized );
    const FShaderLineMap LineMap = BuildLineMap( InPreprocessed, OutDiagnostics );

    /**
     * INFO: Scan the source for layout-qualified uniform declarations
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
         * INFO: Uniform blocks are reflected with their member layout
         */

        const USize Brace = SkipWhitespace( Source, Declaration->Offset );
        if ( Brace < Source.size() and Source[Brace] == '{' )
        {
            LUMEN_TRY_EXPECT_ERROR( ReflectUniformBlock( Source, Brace, *Declaration, State, OutParameters, OutResources ) );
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
            LUMEN_TRY_EXPECT_ERROR(
                ReflectSampler( Name, *Declaration, Source, LineMap, InFlags, State, OutResources, OutDiagnostics ) );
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
        const TOptional<UInt32> Slot = ParseShaderBindingSlot( Qualifier );

        /**
         * INFO: Only uniform declarations are reflected
         */

        USize Offset = SkipWhitespace( InSource, Close + 1U );
        constexpr FStringView UniformKeyword{ "uniform" };
        const FStringView Following = InSource.substr( Offset );

        const Bool bIsUniform = Following.starts_with( UniformKeyword );
        const Bool bIsType    = Following.size() > UniformKeyword.size();

        if ( not bIsUniform or ( bIsType and IsIdentifierContinuation( Following[UniformKeyword.size()] ) ) )
        {
            InOutState.Cursor = Close + 1U;
            continue;
        }

        Offset += UniformKeyword.size();

        /**
         * INFO: Read the shader type name after the uniform keyword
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

    LUMEN_EXPECT( BlockEnd, ReflectShaderUniformBlock( InSource, InBrace, InDeclaration.Type, InOutState.BufferIndex,
                                                       OutParameters, OutResources ) );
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

    LUMEN_TRY_EXPECT_ERROR(
        RecordShaderSamplerBinding( InName, InDeclaration.Slot, Location, InFlags, OutResources, OutDiagnostics ) );
    return {};
}
