/**
 * @file TemporalState.hpp
 * @brief What temporal anti-aliasing carries from one image to the next: the jitter and where everything was.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Matrix.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <Renderer/Lighting/ShadingParams.hpp>
#include <Rendering/RenderRecords.hpp>
#include <Templates/Map.hpp>

namespace Lumen
{

namespace Raster
{

    /** Images the history takes turns in: one is read while the other is written. */
    inline constexpr UInt32 HistoryImageCount = 2U;

    /**
     * @struct FTemporalFrame
     * @brief How one image is shifted, and what it reuses of the one before.
     */
    struct FTemporalFrame final
    {
        Maths::FMat4x4f Jitter = Maths::FMat4x4f::Identity(); /**< Clip space shift of this image. */
        /** Unshifted camera of the image in the history; this camera when there is none. */
        Maths::FMat4x4f PreviousViewProjection = Maths::FMat4x4f::Identity();
        Bool bHistoryValid                     = false;
        UInt32 HistoryIndex                    = 0U; /**< History image this frame writes; the other one is read. */
    };

    /**
     * @class FTemporalState
     * @brief Follows the camera and the objects between the images that were submitted.
     * @details A frame is begun, recorded, then committed once submitted: a frame that fails in between leaves the
     *          state as it was.
     */
    class FTemporalState final
    {
    public:

        /** @brief Forgets the history: after new targets, or images drawn by another technique. */
        void Reset () noexcept;

        /**
         * @brief Plans the next image. A camera cut discards the history.
         * @param InViewProjection Unshifted world to clip space of this image.
         * @param InSettings Positions inside a pixel the images go through (Halton bases 2 and 3), and what a cut is.
         * @param InExtent Extent the image is shaded at.
         */
        [[nodiscard]] FTemporalFrame Begin ( const Maths::FMat4x4f &InViewProjection,
                                             const Lighting::FCameraParams &InCamera,
                                             const FTaaSettings &InSettings,
                                             const RHI::FRHIExtent3D &InExtent ) noexcept;

        /** @brief Records where an object of the begun image is, and returns where it was: InWorld for a new one. */
        [[nodiscard]] Maths::FMat4x4f TrackWorld ( FRenderProxyId InProxyId, const Maths::FMat4x4f &InWorld ) noexcept;

        /** @brief Records that the begun image was submitted; does nothing when none was begun. */
        void Commit () noexcept;

    private:

        Maths::FMat4x4f PreviousViewProjection = Maths::FMat4x4f::Identity();
        Maths::FMat4x4f PendingViewProjection  = Maths::FMat4x4f::Identity();
        Lighting::FCameraParams PreviousCamera{};
        Lighting::FCameraParams PendingCamera{};
        TMap<UInt64, Maths::FMat4x4f> PreviousWorlds;
        TMap<UInt64, Maths::FMat4x4f> PendingWorlds;

        UInt32 ImageCount  = 0U; /**< Images submitted: where the jitter sequence stands, and which history is next. */
        Bool bHistoryValid = false;
        Bool bFramePending = false;
    };

} // namespace Raster

} // namespace Lumen
