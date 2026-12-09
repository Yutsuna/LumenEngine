/**
 * @file ShaderUniformBlock.cpp
 * @brief Implements checked std140 uniform-block reflection.
 */

#include <limits>

#include <Core/CoreDefinitions.hpp>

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

constexpr Lumen::FStringView InlineConstantsBlockName{ "LumenForward" };
constexpr Lumen::UInt32 Std140ArrayAlignment = 16U;

Lumen::FShaderCompileError MakeReflectionError ( const Lumen::FStringView InMessage,
                                                 const Lumen::FStringView InSubject = Lumen::FStringView() ) noexcept
{
    return Lumen::MakeShaderError( Lumen::EShaderIssueCode::ReflectionFailed, InMessage, InSubject );
}

/** @brief Distinguishes an absent array declarator from a malformed one. */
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

FShaderLayoutResult ResolveMemberLayout ( const Lumen::FStringView InType,
                                          const Lumen::TOptional<Lumen::UInt32> InArrayLength ) noexcept
{
    LUMEN_OPTIONAL_AS( Layout, Lumen::GetStd140Layout( InType ),
                       MakeReflectionError( "Unsupported std140 uniform member type: ", InType ) );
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

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::USize, Lumen::FShaderCompileError>
Lumen::ReflectShaderUniformBlock ( const FStringView InSource,
                                   const USize InBrace,
                                   const FStringView InBlockName,
                                   const TOptional<UInt32> InBinding,
                                   const UInt32 InBufferIndex,
                                   FShaderParameterMap &OutParameters,
                                   FShaderResourceTable &OutResources ) noexcept
{
    const USize BlockEnd = InSource.find( '}', InBrace );
    if ( BlockEnd == FStringView::npos )
    {
        return MakeUnexpected( MakeReflectionError( "Unterminated GLSL uniform block." ) );
    }

    if ( InBlockName == InlineConstantsBlockName and not OutResources.InlineBlockName.empty() )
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
            LUMEN_EXPECT( Layout, ResolveMemberLayout( Type, ArrayLength ) );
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

    if ( InBlockName == InlineConstantsBlockName )
    {
        LUMEN_EXPECT( InlineBytes, AlignOffset( CurrentOffset, Std140ArrayAlignment ) );
        USize InstanceOffset                = BlockEnd + 1U;
        const FStringView InstanceName      = ReadIdentifier( InSource, InstanceOffset );
        OutResources.InlineConstantBytes    = InlineBytes;
        OutResources.InlineBlockName        = FString( InBlockName );
        OutResources.InlineBlockInstance    = FString( InstanceName );
        OutResources.InlineBlockBinding     = InBinding;
        OutResources.InlineBlockBufferIndex = InBufferIndex;
    }
    return BlockEnd;
}
