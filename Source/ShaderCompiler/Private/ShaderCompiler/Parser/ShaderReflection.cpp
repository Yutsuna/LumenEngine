/**
 * @file ShaderReflection.cpp
 * @brief Implements GLSL binding and std140 uniform-block reflection.
 */

#include <Core/CoreDefinitions.hpp>

#include <Algo/ForEach.hpp>

#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

#include <ShaderCompiler/Parser/ShaderLineMap.hpp>
#include <ShaderCompiler/Parser/ShaderParsing.hpp>
#include <ShaderCompiler/Parser/ShaderReflection.hpp>
#include <ShaderCompiler/Parser/ShaderStd140.hpp>

/**
 * Private
 */

namespace
{

/** @brief Name of the uniform block whose allocation becomes the backend's inline constants. */
constexpr Lumen::FStringView InlineConstantsBlockName{ "UniformBlock0" };

/** @brief Returns the 1-based source line containing an offset. */
Lumen::UInt32 LineAt ( const Lumen::FStringView InSource, const Lumen::USize InOffset ) noexcept
{
    const Lumen::USize Limit = InOffset < InSource.size() ? InOffset : InSource.size();
    Lumen::UInt32 Line       = 1U;
    Lumen::Algo::ForEach( Lumen::FStringView( InSource.data(), Limit ), [&Line] ( const Lumen::AnsiChar InChar ) noexcept
    {
        if ( InChar == '\n' )
        {
            ++Line;
        }
    } );
    return Line;
}

Lumen::Bool IsSamplerType ( const Lumen::FStringView InType ) noexcept
{
    return InType.contains( "sampler" );
}

Lumen::Bool IsPrecisionQualifier ( const Lumen::FStringView InType ) noexcept
{
    return InType == "highp" or InType == "mediump" or InType == "lowp";
}

/** @brief Reads a type name after any GLSL precision qualifiers. */
Lumen::FStringView ReadTypeName ( const Lumen::FStringView InSource, Lumen::USize &InOutOffset ) noexcept
{
    Lumen::FStringView Type = Lumen::ReadIdentifier( InSource, InOutOffset );
    while ( IsPrecisionQualifier( Type ) )
    {
        Type = Lumen::ReadIdentifier( InSource, InOutOffset );
    }
    return Type;
}

Lumen::UInt32 AlignTo ( const Lumen::UInt32 InValue, const Lumen::UInt32 InAlignment ) noexcept
{
    return ( InValue + InAlignment - 1U ) / InAlignment * InAlignment;
}

/** @brief Reads a trailing "[N]" array declarator; a missing declarator yields an empty value. */
Lumen::TOptional<Lumen::UInt32> ParseArrayLength ( const Lumen::FStringView InStatement, Lumen::USize &InOutOffset ) noexcept
{
    InOutOffset = Lumen::SkipWhitespace( InStatement, InOutOffset );
    if ( InOutOffset >= InStatement.size() or InStatement[InOutOffset] != '[' )
    {
        return {};
    }
    ++InOutOffset;
    const Lumen::TOptional<Lumen::UInt32> Value = Lumen::ReadUnsigned<Lumen::UInt32>( InStatement, InOutOffset );
    if ( not Value )
    {
        return {};
    }
    InOutOffset = Lumen::SkipWhitespace( InStatement, InOutOffset );
    if ( InOutOffset >= InStatement.size() or InStatement[InOutOffset] != ']' or *Value == 0U )
    {
        return {};
    }
    ++InOutOffset;
    return Value;
}

Lumen::TOptional<Lumen::UInt32> ParseBindingSlot ( const Lumen::FStringView InQualifier ) noexcept
{
    const Lumen::USize Binding = InQualifier.find( "binding" );
    if ( Binding == Lumen::FStringView::npos )
    {
        return {};
    }
    const Lumen::USize Equal = InQualifier.find( '=', Binding );
    if ( Equal == Lumen::FStringView::npos )
    {
        return {};
    }
    Lumen::USize Offset = 0U;
    return Lumen::ReadUnsigned<Lumen::UInt32>( InQualifier.substr( Equal + 1U ), Offset );
}

/** @brief Reflects one uniform block's members with std140 layout; returns the offset of the closing brace. */
Lumen::TExpected<Lumen::USize, Lumen::FShaderCompileError>
ParseUniformBlock ( const Lumen::FStringView InSource,
                    const Lumen::USize InBrace,
                    const Lumen::FStringView InBlockName,
                    const Lumen::UInt32 InBufferIndex,
                    Lumen::FShaderParameterMap &OutParameters,
                    Lumen::FShaderResourceTable &OutResources ) noexcept
{
    const Lumen::USize BlockEnd = InSource.find( '}', InBrace );
    if ( BlockEnd == Lumen::FStringView::npos )
    {
        return Lumen::MakeUnexpected(
            Lumen::MakeShaderError( Lumen::EShaderIssueCode::ReflectionFailed, "Unterminated GLSL uniform block." ) );
    }
    const Lumen::FStringView Block( InSource.data() + InBrace + 1U, BlockEnd - InBrace - 1U );

    Lumen::UInt32 CurrentOffset = 0U;
    Lumen::USize MemberOffset   = 0U;
    while ( MemberOffset < Block.size() )
    {
        const Lumen::USize Semicolon = Block.find( ';', MemberOffset );
        if ( Semicolon == Lumen::FStringView::npos )
        {
            break;
        }
        const Lumen::FStringView Statement( Block.data() + MemberOffset, Semicolon - MemberOffset );
        Lumen::USize StatementOffset        = 0U;
        const Lumen::FStringView Type       = ReadTypeName( Statement, StatementOffset );
        const Lumen::FStringView MemberName = Lumen::ReadIdentifier( Statement, StatementOffset );
        if ( not Type.empty() and not MemberName.empty() )
        {
            const Lumen::TOptional<Lumen::FStd140Layout> Std140 = Lumen::GetStd140Layout( Type );
            const Lumen::TOptional<Lumen::UInt32> ArrayLength   = ParseArrayLength( Statement, StatementOffset );
            if ( not Std140 or ( ArrayLength and *ArrayLength > static_cast<Lumen::UInt32>( -1 ) / 16U ) )
            {
                return Lumen::MakeUnexpected( Lumen::MakeShaderError( Lumen::EShaderIssueCode::ReflectionFailed,
                                                                      "Unsupported std140 uniform member type: ", Type ) );
            }
            Lumen::UInt32 Alignment = Std140->Alignment;
            Lumen::UInt32 Size      = Std140->Size;
            if ( ArrayLength )
            {
                Alignment = 16U;
                Size      = AlignTo( Size, 16U ) * *ArrayLength;
            }
            CurrentOffset = AlignTo( CurrentOffset, Alignment );

            Lumen::FShaderParameterAllocation Allocation;
            Allocation.Name        = Lumen::FString( MemberName );
            Allocation.BufferIndex = InBufferIndex;
            Allocation.Offset      = CurrentOffset;
            Allocation.Size        = Size;
            Allocation.TypeName    = Lumen::FString( Type );
            if ( not OutParameters.Add( MemberName, Allocation ) )
            {
                return Lumen::MakeUnexpected( Lumen::MakeShaderError( Lumen::EShaderIssueCode::ReflectionFailed,
                                                                      "Duplicate reflected uniform member: ", MemberName ) );
            }
            CurrentOffset += Size;
        }
        MemberOffset = Semicolon + 1U;
    }

    if ( InBlockName == InlineConstantsBlockName )
    {
        OutResources.InlineConstantBytes = AlignTo( CurrentOffset, 16U );
    }
    return BlockEnd;
}

/** @brief Records one sampler binding, or reports a missing slot (error in strict mode, warning otherwise). */
Lumen::FShaderCompileStatus RecordSamplerBinding ( const Lumen::FStringView InName,
                                                   const Lumen::TOptional<Lumen::UInt32> InSlot,
                                                   const Lumen::FShaderSourceLocation &InLocation,
                                                   const Lumen::EShaderCompileFlags InFlags,
                                                   Lumen::FShaderResourceTable &OutResources,
                                                   Lumen::TVector<Lumen::FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    if ( not InSlot )
    {
        Lumen::FString Message{ "Missing binding slot for sampler: " };
        Message.append( InName.data(), InName.size() );
        if ( Lumen::HasAnyFlags( InFlags, Lumen::EShaderCompileFlags::StrictMode ) )
        {
            return Lumen::MakeUnexpected( Lumen::MakeShaderError( Lumen::EShaderIssueCode::MissingBindingSlot, Message ) );
        }
        OutDiagnostics.push_back( Lumen::MakeShaderDiagnostic( Lumen::EShaderDiagnosticSeverity::Warning,
                                                               Lumen::EShaderIssueCode::MissingBindingSlot, Message,
                                                               InLocation.File, InLocation.Line ) );
        return {};
    }
    Lumen::FShaderResourceBinding Binding;
    Binding.Slot = *InSlot;
    Binding.Name = Lumen::FString( InName );
    OutResources.Bindings.push_back( std::move( Binding ) );
    return {};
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
    const FString Sanitized = StripCStyleComments( InSource );
    const FStringView Source( Sanitized );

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

    USize Cursor       = 0U;
    UInt32 BufferIndex = 0U;
    while ( Cursor < Source.size() )
    {
        const USize Layout = Source.find( "layout", Cursor );
        if ( Layout == FStringView::npos )
        {
            break;
        }
        const Bool bTokenStart   = Layout == 0U or not IsAsciiIdentifierChar( Source[Layout - 1U] );
        const USize AfterKeyword = SkipWhitespace( Source, Layout + 6U );
        if ( not bTokenStart or AfterKeyword >= Source.size() or Source[AfterKeyword] != '(' )
        {
            Cursor = Layout + 6U;
            continue;
        }
        const USize Close = Source.find( ')', AfterKeyword );
        if ( Close == FStringView::npos )
        {
            return MakeUnexpected( MakeShaderError( EShaderIssueCode::ReflectionFailed, "Unterminated GLSL layout qualifier." ) );
        }
        const FStringView Qualifier( Source.data() + AfterKeyword, Close - AfterKeyword + 1U );
        const TOptional<UInt32> Slot = ParseBindingSlot( Qualifier );

        USize Offset = SkipWhitespace( Source, Close + 1U );
        const FStringView Following( Source.data() + Offset, Source.size() - Offset );
        if ( not Following.starts_with( "uniform" ) )
        {
            Cursor = Close + 1U;
            continue;
        }
        Offset += 7U;

        const FStringView First = ReadTypeName( Source, Offset );
        if ( First.empty() )
        {
            Cursor = Offset;
            continue;
        }

        const USize Brace = SkipWhitespace( Source, Offset );
        if ( Brace < Source.size() and Source[Brace] == '{' )
        {
            LUMEN_EXPECT( BlockEnd, ParseUniformBlock( Source, Brace, First, BufferIndex, OutParameters, OutResources ) );
            ++BufferIndex;
            Cursor = BlockEnd + 1U;
            continue;
        }

        const FStringView Second = ReadIdentifier( Source, Offset );
        if ( Second.empty() )
        {
            Cursor = Offset;
            continue;
        }
        if ( IsSamplerType( First ) )
        {
            const FShaderSourceLocation Location = LineMap.Resolve( LineAt( Source, Layout ) );
            LUMEN_TRY_EXPECT_ERROR( RecordSamplerBinding( Second, Slot, Location, InFlags, OutResources, OutDiagnostics ) );
        }
        const USize Semicolon = Source.find( ';', Offset );
        Cursor                = ( Semicolon == FStringView::npos ) ? Offset : Semicolon + 1U;
    }
    return {};
}
