/**
 * @file RenderSceneDepth.cpp
 * @brief Implements the conversion of camera projections to the reversed device depth.
 */

#include <Renderer/Frame/RenderSceneDepth.hpp>

/**
 * Public
 */

Lumen::Maths::FMat4x4f Lumen::ToDeviceProjection ( const Maths::FMat4x4f &InProjection ) noexcept
{
    constexpr USize DepthRow = 2ULL;
    constexpr USize WRow     = 3ULL;

    Maths::FMat4x4f Device = InProjection;
    for ( USize Column = 0ULL; Column < 4ULL; ++Column )
    {
        Device( DepthRow, Column ) = 0.5F * ( InProjection( WRow, Column ) - InProjection( DepthRow, Column ) );
    }
    return Device;
}
