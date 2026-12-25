/**
 * @file PathTracingBvhEmissiveExtractor.hpp
 * @brief Emissive triangle listing of the path tracing BVH builder, for power-proportional sampling.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/Span.hpp>
#include <Templates/Vector.hpp>

#include <Renderer/PathTracing/Bvh/PathTracingBvh.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhTriangle.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @class FPTBvhEmissiveExtractor
     * @brief Lists the emissive triangles with probabilities proportional to their emitted power.
     * @details Borrows the work triangles, their source-to-output mapping and the packed surfaces
     *          (no copies), and appends to the packed emissive output. Emitted power is area times
     *          emitted luminance; triangles that emit nothing are left out.
     */
    class FPTBvhEmissiveExtractor final
    {
    public:

        FPTBvhEmissiveExtractor ( TSpan<const FPTBvhTriangle> InWork,
                                  TSpan<const UInt32> InSourceToOutput,
                                  TSpan<const Lighting::FPackedSurface> InSurfaces,
                                  TVector<FPTPackedEmissive> &OutEmissives ) noexcept;

        FPTBvhEmissiveExtractor ( const FPTBvhEmissiveExtractor & )           = delete;
        FPTBvhEmissiveExtractor &operator=( const FPTBvhEmissiveExtractor & ) = delete;

        /**
         * @brief Appends every emissive triangle with its normalized probability and running sum (CDF).
         * @return The total emitted power, the normalisation the shaders use to evaluate the sampling density.
         */
        [[nodiscard]] Float32 Extract () noexcept;

    private:

        TSpan<const FPTBvhTriangle> Work;
        TSpan<const UInt32> SourceToOutput;
        TSpan<const Lighting::FPackedSurface> Surfaces;
        TVector<FPTPackedEmissive> &Emissives;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingBvhEmissiveExtractor.inl"
