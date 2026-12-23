/**
 * @file RenderFrameContracts.cpp
 * @brief Implements completeness checks of the compiled shader contracts.
 */

#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <Algo/Any.hpp>

/**
 * Public
 */

Lumen::Bool Lumen::FRenderPathTracingShaderSet::IsComplete () const noexcept
{
    return not VertexBytecode.empty() and not PresentPixelBytecode.empty() and
           not Algo::AnyOf( KernelBytecode, [] ( const TVector<Byte> &InBytecode ) noexcept -> Bool
    {
        return InBytecode.empty();
    } );
}
