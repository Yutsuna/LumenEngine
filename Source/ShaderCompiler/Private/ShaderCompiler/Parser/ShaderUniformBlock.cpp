/**
 * @file ShaderUniformBlock.cpp
 * @brief Implements checked std140 struct and uniform-block reflection.
 */

#include <limits>

#include <Core/CoreDefinitions.hpp>

#include <Maths/Scalar.hpp>
#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

#include <ShaderCompiler/Parser/ShaderReflectionParsing.hpp>
#include <ShaderCompiler/Parser/ShaderStd140.hpp>
#include <ShaderCompiler/Parser/ShaderUniformBlock.hpp>

/**
 * Private
 */

namespace
{

using FShaderArrayResult  = Lumen::TExpected<Lumen::TOptional<Lumen::UInt32>, Lumen::FShaderCompileError>;
using FShaderOffsetResult = Lumen::TExpected<Lumen::UInt32, Lumen::FShaderCompileError>;
using FShaderLayoutResult = Lumen::TExpected<Lumen::FStd140Layout, Lumen::FShaderCompileError>;

constexpr Lumen::FStringView DefaultInlineConstantsBlockName{ "LumenForward" };
constexpr Lumen::UInt32 Std140ArrayAlignment = 16U;

/* */

inline Lumen::Bool IsIdentifierContinuation ( const Lumen::AnsiChar InCharacter ) noexcept
{
    return Lumen::IsAsciiIdentifierChar( InCharacter ) or Lumen::IsDecimalDigit( InCharacter );
}

/* */

Lumen::FShaderCompileError MakeReflectionError ( const Lumen::FStringView InMessage,
                                                 const Lumen::FStringView InSubject = Lumen::FStringView() ) noexcept
{
    return Lumen::MakeShaderError( Lumen::EShaderIssueCode::ReflectionFailed, InMessage, InSubject );
}

/* */

FShaderArrayResult ParseArrayLength ( const Lumen::FStringView InStatement,
                                      Lumen::USize &InOutOffset,
                                      const Lumen::FStringView InMemberName ) noexcept
{
    InOutOffset = Lumen::SkipWhitespace( InStatement, InOutOffset );
    if ( InOutOffset >= InStatement.size() or InStatement[InOutOffset] != '[' )
    {
        return Lumen::TOptional<Lumen::UInt32>();
    }

    ++InOutOffset;
    const Lumen::TOptional<Lumen::UInt32> Length = Lumen::ReadUnsigned<Lumen::UInt32>( InStatement, InOutOffset );
    InOutOffset                                  = Lumen::SkipWhitespace( InStatement, InOutOffset );
    if ( not Length or *Length == 0U or InOutOffset >= InStatement.size() or InStatement[InOutOffset] != ']' )
    {
        return Lumen::MakeUnexpected( MakeReflectionError( "Malformed std140 array declarator for member: ", InMemberName ) );
    }

    ++InOutOffset;
    InOutOffset = Lumen::SkipWhitespace( InStatement, InOutOffset );
    if ( InOutOffset != InStatement.size() )
    {
        return Lumen::MakeUnexpected(
            MakeReflectionError( "Unsupported tokens after std140 array declarator for member: ", InMemberName ) );
    }
    return Lumen::TOptional<Lumen::UInt32>( *Length );
}

/* */

FShaderOffsetResult AlignOffset ( const Lumen::UInt32 InValue, const Lumen::UInt32 InAlignment ) noexcept
{
    constexpr Lumen::UInt32 Maximum = std::numeric_limits<Lumen::UInt32>::max();
    const Lumen::UInt32 Padding     = InAlignment - 1U;
    if ( InValue > Maximum - Padding )
    {
        return Lumen::MakeUnexpected( MakeReflectionError( "std140 uniform-block offset exceeds 32 bits." ) );
    }
    return ( InValue + Padding ) / InAlignment * InAlignment;
}

/* */

FShaderLayoutResult ResolveMemberLayout ( const Lumen::FStringView InType,
                                          const Lumen::TOptional<Lumen::UInt32> InArrayLength,
                                          const Lumen::TMap<Lumen::FString, Lumen::FStd140Layout> *InStructs ) noexcept
{
    Lumen::TOptional<Lumen::FStd140Layout> BaseLayout = Lumen::GetStd140Layout( InType );
    if ( not BaseLayout and InStructs != nullptr )
    {
        const auto Found = InStructs->find( Lumen::FString( InType ) );
        if ( Found != InStructs->end() )
        {
            BaseLayout.Emplace( Found->second );
        }
    }
    LUMEN_OPTIONAL_AS( Layout, BaseLayout, MakeReflectionError( "Unsupported std140 uniform member type: ", InType ) );

    if ( not InArrayLength )
    {
        return Layout;
    }

    Lumen::FStd140Layout ArrayLayout{ .Alignment = Std140ArrayAlignment,
                                      .Size      = ( Layout.Size + Std140ArrayAlignment - 1U ) / Std140ArrayAlignment *
                                                   Std140ArrayAlignment };
    constexpr Lumen::UInt32 Maximum = std::numeric_limits<Lumen::UInt32>::max();
    if ( *InArrayLength > Maximum / ArrayLayout.Size )
    {
        return Lumen::MakeUnexpected( MakeReflectionError( "std140 uniform member array exceeds 32 bits: ", InType ) );
    }
    ArrayLayout.Size *= *InArrayLength;
    return ArrayLayout;
}

/* */

Lumen::TOptional<Lumen::FStd140Layout>
ComputeStructStd140Layout ( const Lumen::FStringView InBody,
                            const Lumen::TMap<Lumen::FString, Lumen::FStd140Layout> &InStructs ) noexcept
{
    Lumen::UInt32 CurrentOffset = 0U;
    Lumen::UInt32 MaxAlignment  = 0U;
    Lumen::USize MemberOffset   = 0U;

    while ( MemberOffset < InBody.size() )
    {
        const Lumen::USize Semicolon = InBody.find( ';', MemberOffset );
        if ( Semicolon == Lumen::FStringView::npos )
        {
            break;
        }

        const Lumen::FStringView Statement( InBody.data() + MemberOffset, Semicolon - MemberOffset );
        Lumen::USize StatementOffset          = 0U;
        const Lumen::FStringView Type         = Lumen::ReadShaderTypeName( Statement, StatementOffset );
        const Lumen::FStringView MemberName   = Lumen::ReadIdentifier( Statement, StatementOffset );
        const Lumen::USize RemainingAfterName = Lumen::SkipWhitespace( Statement, StatementOffset );
        const Lumen::Bool bHasTrailingNonArrayTok =
            RemainingAfterName < Statement.size() and Statement[RemainingAfterName] != '[';

        if ( Type.empty() or MemberName.empty() or bHasTrailingNonArrayTok )
        {
            return {};
        }

        const FShaderArrayResult ArrayLength = ParseArrayLength( Statement, StatementOffset, MemberName );
        if ( not ArrayLength )
        {
            return {};
        }

        const FShaderLayoutResult Layout = ResolveMemberLayout( Type, *ArrayLength, &InStructs );
        if ( not Layout )
        {
            return {};
        }

        const FShaderOffsetResult AlignedOffset = AlignOffset( CurrentOffset, Layout->Alignment );
        if ( not AlignedOffset or Layout->Size > std::numeric_limits<Lumen::UInt32>::max() - *AlignedOffset )
        {
            return {};
        }

        CurrentOffset = *AlignedOffset + Layout->Size;
        MaxAlignment  = Lumen::Maths::Max( MaxAlignment, Layout->Alignment );
        MemberOffset  = Semicolon + 1U;
    }

    if ( CurrentOffset == 0U )
    {
        return {};
    }

    const Lumen::UInt32 StructAlignment   = Lumen::Maths::Max( MaxAlignment, Std140ArrayAlignment );
    const FShaderOffsetResult AlignedSize = AlignOffset( CurrentOffset, StructAlignment );
    if ( not AlignedSize )
    {
        return {};
    }

    return Lumen::TOptional<Lumen::FStd140Layout>( Lumen::FStd140Layout{ .Alignment = StructAlignment, .Size = *AlignedSize } );
}

} // namespace

/**
 * Public
 */

Lumen::TMap<Lumen::FString, Lumen::FStd140Layout> Lumen::CollectDeclaredStructLayouts ( const FStringView InSource ) noexcept
{
    TMap<FString, FStd140Layout> Structs;
    USize Cursor = 0ULL;

    while ( Cursor < InSource.size() )
    {
        const USize Keyword = InSource.find( "struct", Cursor );
        if ( Keyword == FStringView::npos )
        {
            break;
        }

        const Bool bTokenStart = Keyword == 0ULL or not IsIdentifierContinuation( InSource[Keyword - 1ULL] );
        const Bool bTokenEnd   = Keyword + 6ULL >= InSource.size() or not IsIdentifierContinuation( InSource[Keyword + 6ULL] );
        if ( not bTokenStart or not bTokenEnd )
        {
            Cursor = Keyword + 6ULL;
            continue;
        }

        USize Offset           = SkipWhitespace( InSource, Keyword + 6ULL );
        const FStringView Name = ReadIdentifier( InSource, Offset );
        const USize Brace      = SkipWhitespace( InSource, Offset );
        if ( Name.empty() or Brace >= InSource.size() or InSource[Brace] != '{' )
        {
            Cursor = Offset;
            continue;
        }

        const USize BlockEnd = InSource.find( '}', Brace );
        if ( BlockEnd == FStringView::npos )
        {
            break;
        }

        const USize AfterBrace = SkipWhitespace( InSource, BlockEnd + 1ULL );
        if ( AfterBrace < InSource.size() and InSource[AfterBrace] == ';' )
        {
            const FStringView Body( InSource.data() + Brace + 1ULL, BlockEnd - Brace - 1ULL );
            if ( const TOptional<FStd140Layout> Layout = ComputeStructStd140Layout( Body, Structs ) )
            {
                Structs.insert_or_assign( FString( Name ), *Layout );
            }
        }
        Cursor = BlockEnd + 1ULL;
    }

    return Structs;
}

/* */

Lumen::TExpected<Lumen::USize, Lumen::FShaderCompileError>
Lumen::ReflectShaderUniformBlock ( const FStringView InSource,
                                   const USize InBrace,
                                   const FStringView InBlockName,
                                   const TOptional<UInt32> InBinding,
                                   const UInt32 InBufferIndex,
                                   FShaderParameterMap &OutParameters,
                                   FShaderResourceTable &OutResources,
                                   const FStringView InInlineBlockName,
                                   const TMap<FString, FStd140Layout> *InStructs ) noexcept
{
    const USize BlockEnd = InSource.find( '}', InBrace );
    if ( BlockEnd == FStringView::npos )
    {
        return MakeUnexpected( MakeReflectionError( "Unterminated GLSL uniform block." ) );
    }

    const FStringView TargetInlineName = InInlineBlockName.empty() ? DefaultInlineConstantsBlockName : InInlineBlockName;
    if ( InBlockName == TargetInlineName and not OutResources.InlineBlockName.empty() )
    {
        return MakeUnexpected( MakeReflectionError( "Duplicate inline-constants uniform block: ", InBlockName ) );
    }
    const FStringView Block( InSource.data() + InBrace + 1U, BlockEnd - InBrace - 1U );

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
        USize StatementOffset        = 0U;
        const FStringView Type       = ReadShaderTypeName( Statement, StatementOffset );
        const FStringView MemberName = ReadIdentifier( Statement, StatementOffset );
        if ( not Type.empty() and not MemberName.empty() )
        {
            LUMEN_EXPECT( ArrayLength, ParseArrayLength( Statement, StatementOffset, MemberName ) );
            LUMEN_EXPECT( Layout, ResolveMemberLayout( Type, ArrayLength, InStructs ) );
            LUMEN_EXPECT( AlignedOffset, AlignOffset( CurrentOffset, Layout.Alignment ) );
            if ( Layout.Size > std::numeric_limits<UInt32>::max() - AlignedOffset )
            {
                return MakeUnexpected( MakeReflectionError( "std140 uniform-block size exceeds 32 bits: ", MemberName ) );
            }

            FShaderParameterAllocation Allocation;
            Allocation.Name        = FString( MemberName );
            Allocation.BufferIndex = InBufferIndex;
            Allocation.Offset      = AlignedOffset;
            Allocation.Size        = Layout.Size;
            Allocation.TypeName    = FString( Type );
            if ( not OutParameters.Add( MemberName, Allocation ) )
            {
                return MakeUnexpected( MakeReflectionError( "Duplicate reflected uniform member: ", MemberName ) );
            }
            CurrentOffset = AlignedOffset + Layout.Size;
        }
        MemberOffset = Semicolon + 1U;
    }

    LUMEN_EXPECT( BlockByteSize, AlignOffset( CurrentOffset, Std140ArrayAlignment ) );
    USize InstanceOffset           = BlockEnd + 1U;
    const FStringView InstanceName = ReadIdentifier( InSource, InstanceOffset );

    OutResources.UniformBlocks.push_back( FShaderUniformBlockBinding{
        .BufferIndex  = InBufferIndex,
        .Binding      = InBinding,
        .Name         = FString( InBlockName ),
        .InstanceName = FString( InstanceName ),
        .ByteSize     = BlockByteSize,
    } );

    if ( InBlockName == TargetInlineName )
    {
        OutResources.InlineConstantBytes    = BlockByteSize;
        OutResources.InlineBlockName        = FString( InBlockName );
        OutResources.InlineBlockInstance    = FString( InstanceName );
        OutResources.InlineBlockBinding     = InBinding;
        OutResources.InlineBlockBufferIndex = InBufferIndex;
    }
    return BlockEnd;
}
