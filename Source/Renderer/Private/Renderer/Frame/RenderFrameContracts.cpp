/**
 * @file RenderFrameContracts.cpp
 * @brief Implements completeness checks of the compiled shader contracts.
 */

#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Renderer/Raster/RasterFrameParams.hpp>

#include <Algo/Any.hpp>

/**
 * Private
 */

namespace
{

static_assert( sizeof( Lumen::Raster::FRasterFrameParams ) == Lumen::FRenderRasterShaderSet::FrameBlockBytes,
               "The frame block contract of the raster programs must match its CPU mirror." );

} // namespace

/**
 * Public
 */

Lumen::Bool Lumen::FRenderShaderSet::IsComplete () const noexcept
{
    return not VertexBytecode.empty() and not PixelBytecode.empty();
}

/* */

Lumen::Bool Lumen::FRenderRasterShaderSet::IsComplete () const noexcept
{
    return not Algo::AnyOf( Programs, [] ( const FRenderShaderSet &InProgram ) noexcept -> Bool
    {
        return not InProgram.IsComplete();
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
