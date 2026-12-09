/**
 * @file ShaderForwardValidation.cpp
 * @brief Implements the built-in forward-pass shader interface validation.
 */

#include <Algo/ForEach.hpp>

#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <String/StringUtils.hpp>

/**
 * Private
 */

namespace
{

/** @brief Builds one validation failure naming the program under validation. */
inline Lumen::FShaderCompileError MakeForwardError ( const Lumen::FStringView InProgramName,
                                                     const Lumen::FStringView InMessage ) noexcept
{
    Lumen::FString Message = "Shader program '";
    Message += InProgramName;
    Message += "': ";
    Message += InMessage;
    return Lumen::MakeShaderError( Lumen::EShaderIssueCode::InvalidInput, Message );
}

/* */

/** @brief Builds a `<subject> ... reflected ...` validation failure from an allocation. */
inline Lumen::FShaderCompileError MakeMemberError ( const Lumen::FStringView InProgramName,
                                                    const Lumen::FStringView InMemberName,
                                                    const Lumen::TOptional<Lumen::FShaderParameterAllocation> &InAllocation,
                                                    const Lumen::UInt32 InExpectedOffset ) noexcept
{
    Lumen::FString Message = "LumenForward member '";
    Message += InMemberName;
    Message += "' must be mat4 at offset ";
    Message += Lumen::ToString( static_cast<Lumen::UInt64>( InExpectedOffset ) );
    Message += " with size 64";
    if ( InAllocation ) [[likely]]
    {
        Message += "; reflected ";
        Message += InAllocation->TypeName;
        Message += " at offset ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( InAllocation->Offset ) );
        Message += " with size ";
        Message += Lumen::ToString( static_cast<Lumen::UInt64>( InAllocation->Size ) );
    }
    else
    {
        Message += "; member is missing";
    }
    Message += '.';
    return MakeForwardError( InProgramName, Message );
}

/* */

/** @brief Finds one located interface attribute by location, or an empty value when undeclared. */
inline Lumen::TOptional<const Lumen::FShaderStageInterfaceAttribute *>
FindStageAttribute ( const Lumen::TVector<Lumen::FShaderStageInterfaceAttribute> &InAttributes,
                     const Lumen::TOptional<Lumen::UInt32> InLocation ) noexcept
{
    const Lumen::FShaderStageInterfaceAttribute *Found = Lumen::Algo::ForEachUntil(
        InAttributes, [InLocation] ( const Lumen::FShaderStageInterfaceAttribute &InAttribute ) noexcept -> Lumen::Bool
    {
        return InLocation and InAttribute.Location and *InAttribute.Location == *InLocation;
    } );
    return Found != nullptr ? Lumen::TOptional<const Lumen::FShaderStageInterfaceAttribute *>( Found )
                            : Lumen::TOptional<const Lumen::FShaderStageInterfaceAttribute *>{};
}

/* */

/** @brief One contracted `LumenForward` member and its std140 offset in bytes. */
struct FExpectedMember final
{
    Lumen::FStringView Name;
    Lumen::UInt32 Offset;
};

} // namespace

/**
 * Public
 */

Lumen::FShaderCompileStatus Lumen::ValidateForwardShaderProgram ( const FStringView InProgramName,
                                                                  const FShaderCompileOutput &InVertex,
                                                                  const FShaderCompileOutput &InPixel ) noexcept
{
    /**
     * INFO: Entry points first: a stage without `main` cannot link whatever its interface says.
     */

    if ( InVertex.EntryPoint != "main" or not InVertex.bHasEntryPoint ) [[unlikely]]
    {
        return MakeUnexpected( MakeForwardError( InProgramName, "vertex shader must declare the `main` entry point." ) );
    }
    if ( InPixel.EntryPoint != "main" or not InPixel.bHasEntryPoint ) [[unlikely]]
    {
        return MakeUnexpected( MakeForwardError( InProgramName, "pixel shader must declare the `main` entry point." ) );
    }

    /**
     * INFO: The inline-constant block identity lives on the vertex stage, the only stage the
     *       forward pass binds constants for; the pixel stage may declare no block at all.
     */

    const FShaderResourceTable &VertexTable = InVertex.ResourceTable;
    if ( VertexTable.InlineBlockName != "LumenForward" ) [[unlikely]]
    {
        FString Message = "vertex shader must declare the `LumenForward` inline-constant block";
        if ( not VertexTable.InlineBlockName.empty() )
        {
            Message += "; reflected `";
            Message += VertexTable.InlineBlockName;
            Message += "`";
        }
        Message += ".";
        return MakeUnexpected( MakeForwardError( InProgramName, Message ) );
    }
    if ( VertexTable.InlineBlockInstance != "Frame" ) [[unlikely]]
    {
        FString Message = "`LumenForward` must be instanced as `Frame`";
        if ( not VertexTable.InlineBlockInstance.empty() )
        {
            Message += "; reflected instance `";
            Message += VertexTable.InlineBlockInstance;
            Message += '`';
        }
        Message += '.';
        return MakeUnexpected( MakeForwardError( InProgramName, Message ) );
    }
    if ( not VertexTable.InlineBlockBinding or *VertexTable.InlineBlockBinding != 0U ) [[unlikely]]
    {
        return MakeUnexpected( MakeForwardError( InProgramName, "`LumenForward` must declare `layout(binding = 0)`." ) );
    }

    /**
     * INFO: The three camera/object matrices must sit at their contracted offsets inside one block.
     */

    TOptional<FShaderParameterAllocation> View;
    TOptional<FShaderParameterAllocation> Projection;
    TOptional<FShaderParameterAllocation> World;
    constexpr FExpectedMember ExpectedMembers[] = {
        { .Name = "View", .Offset = 0U }, { .Name = "Projection", .Offset = 64U }, { .Name = "World", .Offset = 128U } };

    for ( const FExpectedMember &Expected : ExpectedMembers )
    {
        const TOptional<FShaderParameterAllocation> Allocation = InVertex.ParameterMap.Find( Expected.Name );
        const Bool bMatches =
            Allocation and Allocation->TypeName == "mat4" and Allocation->Offset == Expected.Offset and Allocation->Size == 64U;
        if ( not bMatches ) [[unlikely]]
        {
            return MakeUnexpected( MakeMemberError( InProgramName, Expected.Name, Allocation, Expected.Offset ) );
        }

        if ( Expected.Name == "View" )
        {
            View = Allocation;
        }
        else if ( Expected.Name == "Projection" )
        {
            Projection = Allocation;
        }
        else
        {
            World = Allocation;
        }
    }

    if ( Projection->BufferIndex != View->BufferIndex or World->BufferIndex != View->BufferIndex ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeForwardError( InProgramName, "View, Projection and World must be declared in one `LumenForward` block." ) );
    }
    if ( View->BufferIndex != VertexTable.InlineBlockBufferIndex ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeForwardError( InProgramName, "View, Projection and World must be members of the `LumenForward` block." ) );
    }

    /**
     * INFO: The pixel stage may declare no block at all, but when it declares any of the
     *       contracted members they must form the same block at the same offsets — a
     *       shifted or split pixel block would read constants the pass never wrote there.
     */

    TOptional<FShaderParameterAllocation> PixelFirstMember;
    for ( const FExpectedMember &Expected : ExpectedMembers )
    {
        const TOptional<FShaderParameterAllocation> Allocation = InPixel.ParameterMap.Find( Expected.Name );
        if ( not Allocation )
        {
            continue;
        }
        const Bool bMatches =
            Allocation->TypeName == "mat4" and Allocation->Offset == Expected.Offset and Allocation->Size == 64U;
        if ( not bMatches ) [[unlikely]]
        {
            return MakeUnexpected( MakeMemberError( InProgramName, Expected.Name, Allocation, Expected.Offset ) );
        }
        if ( not PixelFirstMember )
        {
            PixelFirstMember = Allocation;
        }
        else if ( Allocation->BufferIndex != PixelFirstMember->BufferIndex ) [[unlikely]]
        {
            return MakeUnexpected(
                MakeForwardError( InProgramName, "Pixel View, Projection and World must be declared in one block." ) );
        }
    }

    if ( PixelFirstMember ) [[unlikely]]
    {
        const FShaderResourceTable &PixelTable = InPixel.ResourceTable;
        const Bool bPixelIdentityMatches       = PixelTable.InlineBlockName == "LumenForward" and
                                                 PixelTable.InlineBlockInstance == "Frame" and PixelTable.InlineBlockBinding and
                                                 *PixelTable.InlineBlockBinding == 0U and
                                                 PixelFirstMember->BufferIndex == PixelTable.InlineBlockBufferIndex;
        if ( not bPixelIdentityMatches ) [[unlikely]]
        {
            return MakeUnexpected( MakeForwardError(
                InProgramName,
                "pixel `LumenForward` block must match the vertex block identity (binding 0, instance `Frame`)." ) );
        }
    }

    /**
     * INFO: The forward pipeline declares positions at location 0 and colors at location 1,
     *       both RGB32Float; any other located vertex input has no pipeline slot to feed it.
     */

    for ( const FShaderStageInterfaceAttribute &Attribute : InVertex.Inputs )
    {
        const Bool bIsForwardAttribute =
            Attribute.Location and ( *Attribute.Location == 0U or *Attribute.Location == 1U ) and Attribute.TypeName == "vec3";
        if ( not bIsForwardAttribute ) [[unlikely]]
        {
            FString Message = "vertex attribute `";
            Message += Attribute.Name;
            Message += "` at location ";
            Message += Attribute.Location ? ToString( static_cast<UInt64>( *Attribute.Location ) ) : FString( "unlocated" );
            Message += " (";
            Message += Attribute.TypeName;
            Message += ") is not part of the forward interface (locations 0 and 1, vec3).";
            return MakeUnexpected( MakeForwardError( InProgramName, Message ) );
        }
    }
    if ( not FindStageAttribute( InVertex.Inputs, TOptional<UInt32>( 0U ) ) or
         not FindStageAttribute( InVertex.Inputs, TOptional<UInt32>( 1U ) ) ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeForwardError( InProgramName, "vertex shader must declare location 0 and location 1 `vec3` attributes." ) );
    }

    /**
     * INFO: Every fragment input must continue a vertex output at the same location and type.
     */

    for ( const FShaderStageInterfaceAttribute &FragmentInput : InPixel.Inputs )
    {
        if ( not FragmentInput.Location ) [[unlikely]]
        {
            FString Message = "fragment input `";
            Message += FragmentInput.Name;
            Message += "` must declare a location.";
            return MakeUnexpected( MakeForwardError( InProgramName, Message ) );
        }

        const TOptional<const FShaderStageInterfaceAttribute *> MatchingOutput =
            FindStageAttribute( InVertex.Outputs, FragmentInput.Location );
        if ( not MatchingOutput ) [[unlikely]]
        {
            FString Message = "fragment input `";
            Message += FragmentInput.Name;
            Message += "` at location ";
            Message += ToString( static_cast<UInt64>( *FragmentInput.Location ) );
            Message += " has no matching vertex output.";
            return MakeUnexpected( MakeForwardError( InProgramName, Message ) );
        }
        if ( ( *MatchingOutput )->TypeName != FragmentInput.TypeName ) [[unlikely]]
        {
            FString Message = "fragment input `";
            Message += FragmentInput.Name;
            Message += "` (";
            Message += FragmentInput.TypeName;
            Message += ") does not match the vertex output type (";
            Message += ( *MatchingOutput )->TypeName;
            Message += ") at location ";
            Message += ToString( static_cast<UInt64>( *FragmentInput.Location ) );
            Message += ".";
            return MakeUnexpected( MakeForwardError( InProgramName, Message ) );
        }
    }

    return {};
}
