/**
 * @file ShaderForwardValidation.cpp
 * @brief Implements the built-in forward-pass shader interface validation.
 */

#include <ShaderCompiler/ShaderProgramLoader.hpp>
#include <ShaderCompiler/ShaderStageContract.hpp>

#include <Algo/Any.hpp>
#include <Algo/Find.hpp>
#include <Templates/Array.hpp>

#include <cstddef>
#include <format>

/**
 * Private
 */

namespace
{

/** @brief Block the forward pass writes the camera and the object to; its size follows from the members checked. */
constexpr Lumen::FInlineBlockContract ForwardBlock{ .Name = "LumenForward", .Instance = "Frame" };

/**
 * @struct FForwardMember
 * @brief One matrix of the forward block and its std140 offset in bytes.
 */
struct FForwardMember final
{
    Lumen::FStringView Name;
    Lumen::USize Offset;
};

constexpr Lumen::TArray<FForwardMember, 3ULL> ForwardMembers{ {
    { .Name = "View", .Offset = offsetof( Lumen::FForwardInlineConstants, View ) },
    { .Name = "Projection", .Offset = offsetof( Lumen::FForwardInlineConstants, Projection ) },
    { .Name = "World", .Offset = offsetof( Lumen::FForwardInlineConstants, World ) },
} };

constexpr Lumen::USize ForwardMemberBytes = sizeof( Lumen::FForwardInlineConstants::View );

/* */

/**
 * @brief Checks the matrices a stage declares: their type and offset, and that all of them belong to its forward block.
 * @param bInRequired Whether the stage must declare them all.
 */
[[nodiscard]] Lumen::FShaderCompileStatus ValidateMembers ( const Lumen::FShaderProgramSubject &InSubject,
                                                            const Lumen::FStringView InStageLabel,
                                                            const Lumen::FShaderCompileOutput &InOutput,
                                                            const Lumen::Bool bInRequired ) noexcept
{
    for ( const FForwardMember &Expected : ForwardMembers )
    {
        const Lumen::TOptional<Lumen::FShaderParameterAllocation> Member = InOutput.ParameterMap.Find( Expected.Name );
        if ( not Member and not bInRequired )
        {
            continue;
        }
        if ( not Member or Member->TypeName != "mat4" or Member->Offset != Expected.Offset or Member->Size != ForwardMemberBytes )
            [[unlikely]]
        {
            const Lumen::FString Found =
                Member ? std::format( "reflected {} at offset {} with size {}", Member->TypeName, Member->Offset, Member->Size )
                       : Lumen::FString( "member is missing" );
            return Lumen::MakeUnexpected( MakeProgramError(
                InSubject, std::format( "{} `{}` member '{}' must be mat4 at offset {} with size {}; {}.", InStageLabel,
                                        ForwardBlock.Name, Expected.Name, Expected.Offset, ForwardMemberBytes, Found ) ) );
        }
        if ( Member->BufferIndex != InOutput.ResourceTable.InlineBlockBufferIndex ) [[unlikely]]
        {
            return Lumen::MakeUnexpected(
                MakeProgramError( InSubject, std::format( "{}: View, Projection and World must be members of one `{}` block.",
                                                          InStageLabel, ForwardBlock.Name ) ) );
        }
    }
    return {};
}

/* */

/** @return Null when no attribute declares InLocation. */
[[nodiscard]] const Lumen::FShaderStageInterfaceAttribute *
FindAttribute ( const Lumen::TVector<Lumen::FShaderStageInterfaceAttribute> &InAttributes,
                const Lumen::UInt32 InLocation ) noexcept
{
    return Lumen::Algo::FindIf( InAttributes,
                                [InLocation] ( const Lumen::FShaderStageInterfaceAttribute &InAttribute ) noexcept -> Lumen::Bool
    {
        return InAttribute.Location and *InAttribute.Location == InLocation;
    } );
}

} // namespace

/**
 * Public
 */

Lumen::FShaderCompileStatus Lumen::ValidateForwardShaderProgram ( const FStringView InProgramName,
                                                                  const FShaderCompileOutput &InVertex,
                                                                  const FShaderCompileOutput &InPixel ) noexcept
{
    const FShaderProgramSubject Subject{ .Kind = "Shader program", .Name = InProgramName };

    /**
     * INFO: Entry points first: a stage without `main` cannot link whatever its interface says.
     */

    LUMEN_TRY( ValidateStageEntryPoint( Subject, "vertex shader", InVertex, "main" ) );
    LUMEN_TRY( ValidateStageEntryPoint( Subject, "pixel shader", InPixel, "main" ) );

    /**
     * INFO: The block identity lives on the vertex stage, the only stage the forward pass binds constants for. The pixel
     *       stage may declare no block at all, but when it declares any of the matrices they must form the same block at
     *       the same offsets: a shifted or split pixel block would read constants the pass never wrote there.
     */

    LUMEN_TRY( ValidateStageInlineBlock( Subject, "vertex shader", InVertex, ForwardBlock ) );
    LUMEN_TRY( ValidateMembers( Subject, "vertex shader", InVertex, true ) );
    LUMEN_TRY( ValidateMembers( Subject, "pixel shader", InPixel, false ) );
    const Bool bPixelReadsBlock = Algo::AnyOf( ForwardMembers, [&InPixel] ( const FForwardMember &InMember ) noexcept -> Bool
    {
        return InPixel.ParameterMap.Find( InMember.Name ).HasValue();
    } );
    if ( bPixelReadsBlock )
    {
        LUMEN_TRY( ValidateStageInlineBlock( Subject, "pixel shader", InPixel, ForwardBlock ) );
    }

    /**
     * INFO: The forward pipeline declares positions at location 0 and colors at location 1,
     *       both RGB32Float; any other located vertex input has no pipeline slot to feed it.
     */

    for ( const FShaderStageInterfaceAttribute &Attribute : InVertex.Inputs )
    {
        if ( not Attribute.Location or *Attribute.Location > 1U or Attribute.TypeName != "vec3" ) [[unlikely]]
        {
            const FString Location = Attribute.Location ? std::format( "{}", *Attribute.Location ) : FString( "unlocated" );
            return MakeUnexpected( MakeProgramError(
                Subject, std::format( "vertex attribute `{}` at location {} ({}) is not part of the forward interface "
                                      "(locations 0 and 1, vec3).",
                                      Attribute.Name, Location, Attribute.TypeName ) ) );
        }
    }
    if ( FindAttribute( InVertex.Inputs, 0U ) == nullptr or FindAttribute( InVertex.Inputs, 1U ) == nullptr ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeProgramError( Subject, "vertex shader must declare location 0 and location 1 `vec3` attributes." ) );
    }

    /**
     * INFO: Every fragment input must continue a vertex output at the same location and type.
     */

    for ( const FShaderStageInterfaceAttribute &Input : InPixel.Inputs )
    {
        if ( not Input.Location ) [[unlikely]]
        {
            return MakeUnexpected(
                MakeProgramError( Subject, std::format( "fragment input `{}` must declare a location.", Input.Name ) ) );
        }
        const FShaderStageInterfaceAttribute *const Output = FindAttribute( InVertex.Outputs, *Input.Location );
        if ( Output == nullptr ) [[unlikely]]
        {
            return MakeUnexpected(
                MakeProgramError( Subject, std::format( "fragment input `{}` at location {} has no matching vertex output.",
                                                        Input.Name, *Input.Location ) ) );
        }
        if ( Output->TypeName != Input.TypeName ) [[unlikely]]
        {
            return MakeUnexpected( MakeProgramError(
                Subject, std::format( "fragment input `{}` ({}) does not match the vertex output type ({}) at location {}.",
                                      Input.Name, Input.TypeName, Output->TypeName, *Input.Location ) ) );
        }
    }

    return {};
}
