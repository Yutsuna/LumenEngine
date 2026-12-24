/**
 * @file RenderFrameContracts.cpp
 * @brief Implements completeness checks of the compiled shader contracts.
 */

#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Renderer/Lighting/ShadingParams.hpp>

#include <Algo/Any.hpp>

/**
 * Private
 */

namespace
{

constexpr Lumen::USize DisplayProgram = static_cast<Lumen::USize>( Lumen::ERenderRasterProgram::Display );

static_assert( sizeof( Lumen::Lighting::FResolveParams ) ==
               Lumen::FRenderRasterShaderSet::ProgramContracts[DisplayProgram].InlineConstantBytes );

} // namespace

/**
 * Public
 */

Lumen::Bool Lumen::FRenderRasterShaderSet::IsComplete () const noexcept
{
    return not Algo::AnyOf( Programs, [] ( const FRenderShaderSet &InProgram ) noexcept -> Bool
    {
        return InProgram.VertexBytecode.empty() or InProgram.PixelBytecode.empty();
    } );
}

/* */

Lumen::Bool Lumen::FRenderPathTracingShaderSet::IsComplete () const noexcept
{
    return not VertexBytecode.empty() and not PresentPixelBytecode.empty() and
           not Algo::AnyOf( KernelBytecode, [] ( const TVector<Byte> &InBytecode ) noexcept -> Bool
    {
        return InBytecode.empty();
    } );
}
