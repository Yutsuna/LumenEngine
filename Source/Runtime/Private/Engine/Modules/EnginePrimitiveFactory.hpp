/**
 * @file EnginePrimitiveFactory.hpp
 * @brief Procedural primitive geometry generation of the renderer provider.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Vec.hpp>
#include <Templates/Vector.hpp>

#include <Services/RendererService.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FGeneratedPrimitive
         * @brief Borrowed-span payload of one generated primitive (positions, smooth normals, indices).
         * @details Generation assumes a validated FPrimitiveDesc; winding is counter-clockwise
         *          seen from outside (the raster and path tracing front-face contract).
         */
        struct FGeneratedPrimitive final
        {
            TVector<Maths::FVec3f> Positions;
            TVector<Maths::FVec3f> Normals;
            TVector<UInt32> Indices;
        };

        /** @return The generated centred primitive mesh for one validated descriptor. */
        [[nodiscard]] FGeneratedPrimitive GeneratePrimitive ( const FPrimitiveDesc &InDesc ) noexcept;

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen
