/**
 * @file EmitterLights.hpp
 * @brief The emissive surfaces of a raster frame, lit from as sphere lights.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/Ray.hpp>
#include <Maths/Vec.hpp>
#include <Renderer/Raster/RasterFrameParams.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Raster
{

    /**
     * @struct FEmitterSphere
     * @brief The sphere light an emissive mesh stands for.
     */
    struct FEmitterSphere final
    {
        Maths::FVec3f Center{};
        Float32 Radius = 0.0F;
        Maths::FVec3f Radiance{}; /**< Radiance the surface emits. */
        UInt32 Arrival = 0U;      /**< Rank among the emitters of the frame, set by SelectEmitterLights. */
    };

    /**
     * @brief Sphere of a mesh from the box of its positions: centred on it, of radius half its largest side once
     *        transformed, so that turning the mesh does not change it.
     */
    [[nodiscard]] FEmitterSphere MakeEmitterSphere ( const Maths::FAabb3f &InBounds,
                                                     const Maths::FMat4x4f &InWorld,
                                                     const Maths::FVec3f &InRadiance ) noexcept;

    /**
     * @brief The MaxEmitterLights strongest emitters, strongest first; equal ones keep their order of arrival.
     * @details The strength of a sphere is its luminance times the square of its radius. An emitter of no strength is left
     *          out. InOutSpheres is reordered.
     */
    [[nodiscard]] FEmitterLightParams SelectEmitterLights ( TVector<FEmitterSphere> &InOutSpheres ) noexcept;

} // namespace Raster

} // namespace Lumen
