/**
 * @file ShaderReflection.cpp
 * @brief Implements GLSL binding and std140 uniform-block reflection.
 */

#include <Algo/Any.hpp>
#include <String/StringUtils.hpp>

#include <ShaderCompiler/ShaderReflection.hpp>

/**
 * Private
 */

namespace
{

/** @brief Name of the uniform block whose allocation becomes the backend's inline constants. */
constexpr Lumen::FStringView InlineConstantsBlockName{ "UniformBlock0" };

/** @brief Replaces comments by spaces while keeping newlines and offsets stable. */
Lumen::FString StripComments ( const Lumen::FStringView InSource ) noexcept
{
    Lumen::FString Result( InSource );
    Lumen::USize Index = 0U;
    while ( Index < Result.size() )
    {
        if ( Result[Index] == '/' and Index + 1U < Result.size() and Result[Index + 1U] == '/' )
        {
            while ( Index < Result.size() and Result[Index] != '\n' )
            {
                Result[Index] = ' ';
                ++Index;
            }
            continue;
        }
        if ( Result[Index] == '/' and Index + 1U < Result.size() and Result[Index + 1U] == '*' )
        {
            Result[Index]      = ' ';
            Result[Index + 1U] = ' ';
            Index += 2U;
            while ( Index < Result.size() )
            {
                if ( Result[Index] == '*' and Index + 1U < Result.size() and Result[Index + 1U] == '/' )
                {
                    Result[Index]      = ' ';
                    Result[Index + 1U] = ' ';
                    Index += 2U;
                    break;
                }
                if ( Result[Index] != '\n' )
                {
                    Result[Index] = ' ';
                }
                ++Index;
            }
            continue;
        }
        ++Index;
    }
    return Result;
}

/** @brief Returns the 1-based source line containing an offset. */
Lumen::UInt32 LineAt ( const Lumen::FStringView InSource, const Lumen::USize InOffset ) noexcept
{
    const Lumen::USize Limit = InOffset < InSource.size() ? InOffset : InSource.size();
    Lumen::UInt32 Line       = 1U;
    for ( Lumen::USize Index = 0U; Index < Limit; ++Index )
    {
        if ( InSource[Index] == '\n' )
        {
            ++Line;
        }
    }
    return Line;
}

Lumen::FStringView ReadIdentifier ( const Lumen::FStringView InSource, Lumen::USize &InOutOffset ) noexcept
{
    InOutOffset              = Lumen::SkipWhitespace( InSource, InOutOffset );
    const Lumen::USize Begin = InOutOffset;
    while ( InOutOffset < InSource.size() and Lumen::IsAsciiIdentifierChar( InSource[InOutOffset] ) )
    {
        ++InOutOffset;
    }
    return InSource.substr( Begin, InOutOffset - Begin );
}

Lumen::Bool IsSamplerType ( const Lumen::FStringView InType ) noexcept
{
    return InType.find( "sampler" ) != Lumen::FStringView::npos;
}

Lumen::Bool IsPrecisionQualifier ( const Lumen::FStringView InType ) noexcept
{
    return InType == "highp" or InType == "mediump" or InType == "lowp";
}

/** @brief Computes std140 alignment/size; OutSupported is false for structs and unknown types. */
void Std140Size ( const Lumen::FStringView InType,
                  Lumen::UInt32 &OutAlignment,
                  Lumen::UInt32 &OutSize,
                  Lumen::Bool &OutSupported ) noexcept
{
    OutAlignment = 4U;
    OutSize      = 4U;
    OutSupported = true;
    if ( InType == "float" or InType == "int" or InType == "uint" or InType == "bool" )
    {
        return;
    }
    if ( InType == "vec2" or InType == "ivec2" or InType == "uvec2" or InType == "bvec2" )
    {
        OutAlignment = 8U;
        OutSize      = 8U;
        return;
    }
    if ( InType == "vec3" or InType == "ivec3" or InType == "uvec3" or InType == "bvec3" )
    {
        OutAlignment = 16U;
        OutSize      = 12U;
        return;
    }
    if ( InType == "vec4" or InType == "ivec4" or InType == "uvec4" or InType == "bvec4" )
    {
        OutAlignment = 16U;
        OutSize      = 16U;
        return;
    }
    OutAlignment = 16U;
    OutSize      = 16U;
    if ( InType == "mat2" or InType == "mat2x2" )
    {
        OutSize = 32U;
    }
    else if ( InType == "mat3" or InType == "mat3x3" )
    {
        OutSize = 48U;
    }
    else if ( InType == "mat4" or InType == "mat4x4" )
    {
        OutSize = 64U;
    }
    else
    {
        OutSupported = false;
    }
}

Lumen::UInt32 AlignTo ( const Lumen::UInt32 InValue, const Lumen::UInt32 InAlignment ) noexcept
{
    return ( InValue + InAlignment - 1U ) / InAlignment * InAlignment;
}

Lumen::Bool ReadDecimal ( const Lumen::FStringView InText, Lumen::USize &InOutOffset, Lumen::UInt32 &OutValue ) noexcept;

/** @brief Reads a trailing "[N]" array declarator; a missing declarator yields an empty value. */
Lumen::TOptional<Lumen::UInt32> ParseArrayLength ( const Lumen::FStringView InStatement, Lumen::USize &InOutOffset ) noexcept
{
    InOutOffset = Lumen::SkipWhitespace( InStatement, InOutOffset );
    if ( InOutOffset >= InStatement.size() or InStatement[InOutOffset] != '[' )
    {
        return {};
    }
    ++InOutOffset;
    Lumen::UInt32 Value = 0U;
    if ( not ReadDecimal( InStatement, InOutOffset, Value ) )
    {
        return {};
    }
    InOutOffset = Lumen::SkipWhitespace( InStatement, InOutOffset );
    if ( InOutOffset >= InStatement.size() or InStatement[InOutOffset] != ']' or Value == 0U )
    {
        return {};
    }
    ++InOutOffset;
    return Lumen::TOptional<Lumen::UInt32>( Value );
}

/** @brief Reads one decimal UInt32 at InOutOffset, advancing it past the digits. */
Lumen::Bool ReadDecimal ( const Lumen::FStringView InText, Lumen::USize &InOutOffset, Lumen::UInt32 &OutValue ) noexcept
{
    const Lumen::USize Begin = Lumen::SkipWhitespace( InText, InOutOffset );
    if ( Begin >= InText.size() or not Lumen::IsDecimalDigit( InText[Begin] ) )
    {
        return false;
    }
    Lumen::UInt32 Value = 0U;
    Lumen::USize Offset = Begin;
    for ( ; Offset < InText.size() and Lumen::IsDecimalDigit( InText[Offset] ); ++Offset )
    {
        const Lumen::UInt32 Digit = static_cast<Lumen::UInt32>( InText[Offset] - '0' );
        if ( Value > ( static_cast<Lumen::UInt32>( -1 ) - Digit ) / 10U )
        {
            return false;
        }
        Value = Value * 10U + Digit;
    }
    InOutOffset = Offset;
    OutValue    = Value;
    return true;
}

/** @brief Parses one decimal UInt32, rejecting missing or overflowing digits. */
Lumen::TOptional<Lumen::UInt32> ParseDecimal ( const Lumen::FStringView InText ) noexcept
{
    Lumen::USize Offset = 0U;
    Lumen::UInt32 Value = 0U;
    return ReadDecimal( InText, Offset, Value ) ? Lumen::TOptional<Lumen::UInt32>( Value ) : Lumen::TOptional<Lumen::UInt32>();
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
    return ParseDecimal( InQualifier.substr( Equal + 1U ) );
}

/** @brief Maps one original source location back through the emitted #line directives. */
struct FSourceLocation final
{
    Lumen::FString File;
    Lumen::UInt32 Line       = 0U;
    Lumen::UInt32 OutputLine = 0U;
};

/** @brief Builds one entry per output line; #line directives themselves are not emitted as shader lines. */
Lumen::TVector<FSourceLocation> BuildLineMap ( const Lumen::FShaderPreprocessOutput &InPreprocessed ) noexcept
{
    Lumen::TVector<FSourceLocation> Map;
    const Lumen::FStringView Source( InPreprocessed.Source );
    Lumen::USize Offset      = 0U;
    Lumen::UInt32 OutputLine = 0U;
    Lumen::UInt32 NextLine   = 1U;
    Lumen::FString CurrentFile( "<prelude>" );

    while ( Offset < Source.size() )
    {
        ++OutputLine;
        const Lumen::USize Newline = Source.find( '\n', Offset );
        const Lumen::USize End     = ( Newline == Lumen::FStringView::npos ) ? Source.size() : Newline;
        const Lumen::FStringView Line( Source.data() + Offset, End - Offset );
        Offset = ( Newline == Lumen::FStringView::npos ) ? Source.size() : Newline + 1U;

        Lumen::FStringView Directive = Lumen::StripParam( Line );
        Lumen::Bool bLineDirective   = false;
        Lumen::UInt32 DirectiveLine  = 0U;
        Lumen::UInt32 SourceId       = 0U;
        if ( not Directive.empty() and Directive.front() == '#' )
        {
            Directive.remove_prefix( 1U );
            Directive = Lumen::StripParam( Directive );
            constexpr Lumen::FStringView Keyword{ "line" };
            if ( Directive.starts_with( Keyword ) )
            {
                Directive.remove_prefix( Keyword.size() );
                Lumen::USize Cursor     = 0U;
                Lumen::UInt32 LineValue = 0U;
                Lumen::UInt32 IdValue   = 0U;
                if ( ReadDecimal( Directive, Cursor, LineValue ) and ReadDecimal( Directive, Cursor, IdValue ) )
                {
                    DirectiveLine  = LineValue;
                    SourceId       = IdValue;
                    bLineDirective = true;
                }
            }
        }

        if ( bLineDirective )
        {
            NextLine         = DirectiveLine;
            const auto Found = InPreprocessed.SourceStringTable.find( SourceId );
            CurrentFile      = Found != InPreprocessed.SourceStringTable.end() ? Found->second : Lumen::FString( "<unknown>" );
        }
        else
        {
            Map.push_back( { CurrentFile, NextLine, OutputLine } );
            ++NextLine;
        }
    }
    return Map;
}

FSourceLocation ResolveLocation ( const Lumen::TVector<FSourceLocation> &InMap, const Lumen::UInt32 InOutputLine ) noexcept
{
    FSourceLocation Result;
    for ( const FSourceLocation &Entry : InMap )
    {
        if ( Entry.OutputLine > InOutputLine )
        {
            break;
        }
        Result = Entry;
    }
    return Result;
}

Lumen::Bool HasConditionalDirectives ( const Lumen::FStringView InSource ) noexcept
{
    const Lumen::FStringView Prefixes[] = { "#if", "#ifdef", "#ifndef", "#elif", "#else", "#endif" };
    Lumen::USize Offset                 = 0U;
    while ( Offset < InSource.size() )
    {
        const Lumen::USize Newline    = InSource.find( '\n', Offset );
        const Lumen::USize End        = ( Newline == Lumen::FStringView::npos ) ? InSource.size() : Newline;
        const Lumen::FStringView Line = Lumen::StripParam( InSource.substr( Offset, End - Offset ) );
        if ( Lumen::Algo::AnyOf( Prefixes, [&Line] ( const Lumen::FStringView InPrefix ) noexcept -> Lumen::Bool
        {
            return Line.starts_with( InPrefix ) and ( Line.size() == InPrefix.size() or Lumen::IsSpace( Line[InPrefix.size()] ) );
        } ) )
        {
            return true;
        }
        Offset = ( Newline == Lumen::FStringView::npos ) ? InSource.size() : Newline + 1U;
    }
    return false;
}

} // namespace

Lumen::FShaderCompileStatus Lumen::FShaderReflectionParser::Parse ( const FStringView InSource,
                                                                    const FShaderPreprocessOutput &InPreprocessed,
                                                                    const ERenderShaderStage InStage,
                                                                    const EShaderCompileFlags InFlags,
                                                                    FShaderParameterMap &OutParameters,
                                                                    FShaderResourceTable &OutResources,
                                                                    TVector<FShaderDiagnostic> &OutDiagnostics ) noexcept
{
    static_cast<void>( InStage );

    const FString Sanitized = StripComments( InSource );
    const FStringView Source( Sanitized );
    const TVector<FSourceLocation> LineMap = BuildLineMap( InPreprocessed );
    USize Cursor                           = 0U;
    UInt32 BufferIndex                     = 0U;

    if ( HasConditionalDirectives( Source ) )
    {
        FShaderDiagnostic Diagnostic;
        Diagnostic.Code     = EShaderIssueCode::ReflectionFailed;
        Diagnostic.Severity = EShaderDiagnosticSeverity::Warning;
        Diagnostic.Message =
            "Conditional directives are not evaluated by reflection; declarations in inactive branches may be reported.";
        OutDiagnostics.push_back( std::move( Diagnostic ) );
    }

    while ( Cursor < Source.size() )
    {
        const USize Layout = Source.find( "layout", Cursor );
        if ( Layout == FStringView::npos )
        {
            break;
        }
        const Bool bTokenStart   = Layout == 0U or not Lumen::IsAsciiIdentifierChar( Source[Layout - 1U] );
        const USize AfterKeyword = Lumen::SkipWhitespace( Source, Layout + 6U );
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

        USize Offset = Lumen::SkipWhitespace( Source, Close + 1U );
        const FStringView Following( Source.data() + Offset, Source.size() - Offset );
        if ( not Following.starts_with( "uniform" ) )
        {
            Cursor = Close + 1U;
            continue;
        }
        Offset += 7U;

        FStringView First = ReadIdentifier( Source, Offset );
        while ( IsPrecisionQualifier( First ) )
        {
            First = ReadIdentifier( Source, Offset );
        }
        if ( First.empty() )
        {
            Cursor = Offset;
            continue;
        }

        const USize Brace = Lumen::SkipWhitespace( Source, Offset );
        if ( Brace < Source.size() and Source[Brace] == '{' )
        {
            const USize BlockEnd = Source.find( '}', Brace );
            if ( BlockEnd == FStringView::npos )
            {
                return MakeUnexpected(
                    MakeShaderError( EShaderIssueCode::ReflectionFailed, "Unterminated GLSL uniform block." ) );
            }
            const FStringView Block( Source.data() + Brace + 1U, BlockEnd - Brace - 1U );

            UInt32 CurrentOffset = 0U;
            USize MemberOffset   = 0U;
            while ( MemberOffset < Block.size() )
            {
                const USize Semicolon = Block.find( ';', MemberOffset );
                if ( Semicolon == FStringView::npos )
                {
                    break;
                }
                const FStringView Statement( Block.data() + MemberOffset, Semicolon - MemberOffset );
                USize StatementOffset = 0U;
                FStringView Type      = ReadIdentifier( Statement, StatementOffset );
                while ( IsPrecisionQualifier( Type ) )
                {
                    Type = ReadIdentifier( Statement, StatementOffset );
                }
                const FStringView MemberName = ReadIdentifier( Statement, StatementOffset );
                if ( not Type.empty() and not MemberName.empty() )
                {
                    UInt32 Alignment = 4U;
                    UInt32 Size      = 4U;
                    Bool bSupported  = false;
                    Std140Size( Type, Alignment, Size, bSupported );
                    const TOptional<UInt32> ArrayLength = ParseArrayLength( Statement, StatementOffset );
                    if ( not bSupported or ( ArrayLength and *ArrayLength > static_cast<UInt32>( -1 ) / 16U ) )
                    {
                        FString Message{ "Unsupported std140 uniform member type: " };
                        Message.append( Type.data(), Type.size() );
                        return MakeUnexpected( MakeShaderError( EShaderIssueCode::ReflectionFailed, Message ) );
                    }
                    if ( ArrayLength )
                    {
                        Alignment = 16U;
                        Size      = AlignTo( Size, 16U ) * *ArrayLength;
                    }
                    CurrentOffset = AlignTo( CurrentOffset, Alignment );

                    FShaderParameterAllocation Allocation;
                    Allocation.Name        = FString( MemberName );
                    Allocation.BufferIndex = BufferIndex;
                    Allocation.Offset      = CurrentOffset;
                    Allocation.Size        = Size;
                    Allocation.TypeName    = FString( Type );
                    if ( not OutParameters.Add( MemberName, Allocation ) )
                    {
                        FString Message{ "Duplicate reflected uniform member: " };
                        Message.append( MemberName.data(), MemberName.size() );
                        return MakeUnexpected( MakeShaderError( EShaderIssueCode::ReflectionFailed, Message ) );
                    }
                    CurrentOffset += Size;
                }
                MemberOffset = Semicolon + 1U;
            }
            if ( First == InlineConstantsBlockName )
            {
                OutResources.InlineConstantBytes = AlignTo( CurrentOffset, 16U );
            }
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
            const FSourceLocation Location = ResolveLocation( LineMap, LineAt( Source, Layout ) );
            if ( not Slot )
            {
                FString Message{ "Missing binding slot for sampler: " };
                Message.append( Second.data(), Second.size() );
                if ( HasAnyFlags( InFlags, EShaderCompileFlags::StrictMode ) )
                {
                    return MakeUnexpected( MakeShaderError( EShaderIssueCode::MissingBindingSlot, Message ) );
                }
                FShaderDiagnostic Diagnostic;
                Diagnostic.Code       = EShaderIssueCode::MissingBindingSlot;
                Diagnostic.Severity   = EShaderDiagnosticSeverity::Warning;
                Diagnostic.Message    = std::move( Message );
                Diagnostic.SourceFile = Location.File;
                Diagnostic.Line       = Location.Line;
                OutDiagnostics.push_back( std::move( Diagnostic ) );
            }
            else
            {
                FShaderResourceBinding Binding;
                Binding.Slot = *Slot;
                Binding.Name = FString( Second );
                OutResources.Bindings.push_back( std::move( Binding ) );
            }
        }
        const USize Semicolon = Source.find( ';', Offset );
        Cursor                = ( Semicolon == FStringView::npos ) ? Offset : Semicolon + 1U;
    }
    return {};
}
