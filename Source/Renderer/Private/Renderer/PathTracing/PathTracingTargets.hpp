/**
 * @file PathTracingTargets.hpp
 * @brief Per-pixel textures of the path tracer, the binding sets that expose them and their barriers.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Memory/Span.hpp>
#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Resources/IRHISampler.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <RHI/Types/RHIFormat.hpp>
#include <RHI/Types/RHIResourceState.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Templates/Array.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHIDevice;
    class IRHICommandList;

} // namespace RHI

namespace PathTracing
{

    /**
     * @enum EPTTarget
     * @brief Textures the kernels read and write.
     * @details All but the cloud noise hold one texel per pixel, the four slots side by side; the history holds two
     *          copies of each slot, one above the other.
     */
    enum class EPTTarget : USize
    {
        History = 0ULL, /**< Averages of each pixel, packed; reprojected from one copy to the other. */
        HistoryGuide,   /**< Surface each pixel of the history shows. */
        Albedo,         /**< Demodulation albedo of the surface each pixel shows, and what its look depends on. */
        FilterInput,    /**< Lighting before the denoiser: slots not traced by a frame keep theirs from earlier ones. */
        Filter0,        /**< Ping-pong of the wavelet passes. */
        Filter1,
        Lighting0, /**< Lighting of the image shown; the other one holds the image before. */
        Lighting1,
        Guide0, /**< Surface each pixel of those images shows. */
        Guide1,
        CloudNoise, /**< One period of the cloud noise, baked once and kept across resizes. */
        Count,
    };

    inline constexpr USize PTTargetCount = static_cast<USize>( EPTTarget::Count );

    /**
     * @enum EPTBindingSet
     * @brief The binding sets of the path tracer: they share one layout and differ by the textures they expose.
     * @details The digits name the image a set reads as the previous one; its guide output is the other image.
     */
    enum class EPTBindingSet : USize
    {
        Trace0 = 0ULL, /**< Reads an image, writes the denoiser input. */
        Trace1,
        Compose0, /**< Reads an image, writes the other one. */
        Compose1,
        InputToFilter0,
        InputToFilter1,
        Filter0ToFilter1,
        Filter1ToFilter0,
        Filter0ToLighting0,
        Filter0ToLighting1,
        CloudNoise, /**< Writes the cloud noise. */
        Count,
    };

    inline constexpr USize PTBindingSetCount = static_cast<USize>( EPTBindingSet::Count );

    /** @brief Second element of a pair of targets or binding sets when InIndex is odd, the first one otherwise. */
    template <typename EPair> [[nodiscard]] constexpr EPair SelectOfPair ( EPair InFirst, UInt32 InIndex ) noexcept;

    /** @brief Format of one target. */
    [[nodiscard]] RHI::ERHIFormat GetTargetFormat ( EPTTarget InTarget ) noexcept;

    /** Binding slots of the textures, then of the images, of the one layout every stage draws from. */
    inline constexpr UInt32 FirstTextureSlot = 0U;
    inline constexpr UInt32 FirstImageSlot   = FirstTextureSlot + FRenderPathTracingShaderSet::SampledTextureCount;

    /**
     * @struct FPTTargetLayout
     * @brief Binding layout and samplers the targets are exposed through.
     */
    struct FPTTargetLayout final
    {
        TSharedRef<RHI::IRHIBindingLayout> BindingLayout;
        TSharedRef<RHI::IRHISampler> NearestSampler;
        TSharedRef<RHI::IRHISampler> RepeatSampler; /**< Filters and repeats: for the cloud noise. */
    };

    /**
     * @class FPTAccumulationTargets
     * @brief Owns the per-pixel textures of the path tracer and every binding set that exposes them.
     */
    class FPTAccumulationTargets final
    {
    public:

        [[nodiscard]] static TExpected<FPTAccumulationTargets, FRendererError> Create ( RHI::IRHIDevice &InDevice,
                                                                                        const RHI::FRHIExtent3D &InOutputExtent,
                                                                                        Float32 InRenderScale,
                                                                                        FPTTargetLayout InLayout ) noexcept;

        FPTAccumulationTargets ( const FPTAccumulationTargets & )           = delete;
        FPTAccumulationTargets &operator=( const FPTAccumulationTargets & ) = delete;
        FPTAccumulationTargets ( FPTAccumulationTargets && )                = default;
        FPTAccumulationTargets &operator=( FPTAccumulationTargets && )      = default;
        ~FPTAccumulationTargets ()                                          = default;

    public:

        /** @brief Resizes every per-pixel target when the scaled extent changed; sets OutbResized true on rebuild. */
        [[nodiscard]] TExpected<void, FRendererError> Resize ( RHI::IRHIDevice &InDevice,
                                                               const RHI::FRHIExtent3D &InOutputExtent,
                                                               Float32 InRenderScale,
                                                               Bool &OutbResized ) noexcept;

        /**
         * @brief Orders the next command after what was recorded before it, in a single barrier.
         * @param InSampled Targets the command samples as textures.
         * @param InAccessed Targets the command reads or writes as images: a target already used as one gets a
         *        barrier again, since the state alone does not order two such accesses.
         */
        [[nodiscard]] TExpected<void, FRendererError> PrepareFor ( RHI::IRHICommandList &InCommandList,
                                                                   TSpan<const EPTTarget> InSampled,
                                                                   TSpan<const EPTTarget> InAccessed ) noexcept;

        [[nodiscard]] const RHI::FRHIExtent3D &GetInternalExtent () const noexcept;

        /** @brief Size in texels of one slot: one pixel of every block of the image. */
        [[nodiscard]] RHI::FRHIExtent3D GetSlotExtent () const noexcept;

        [[nodiscard]] const TSharedRef<RHI::IRHIBindingSet> &GetBindingSet ( EPTBindingSet InSet ) const noexcept;

    private:

        struct FTargetTexture final
        {
            TOptional<TSharedRef<RHI::IRHITexture>> Texture;
            TOptional<TSharedRef<RHI::IRHITextureView>> View;
            RHI::ERHIResourceState State = RHI::ERHIResourceState::Common;
        };

        struct FTargetStorage final
        {
            TArray<FTargetTexture, PTTargetCount> Textures{};
            TArray<TOptional<TSharedRef<RHI::IRHIBindingSet>>, PTBindingSetCount> BindingSets{};
        };

        FPTAccumulationTargets ( FPTTargetLayout InLayout, const RHI::FRHIExtent3D &InInternalExtent ) noexcept;

        [[nodiscard]] static RHI::FRHIExtent3D ComputeInternalExtent ( const RHI::FRHIExtent3D &InOutputExtent,
                                                                       Float32 InRenderScale ) noexcept;

        [[nodiscard]] static RHI::FRHIExtent3D ComputeSlotExtent ( const RHI::FRHIExtent3D &InInternalExtent ) noexcept;

        [[nodiscard]] static TExpected<FTargetTexture, FRendererError>
        CreateTarget ( RHI::IRHIDevice &InDevice, EPTTarget InTarget, const RHI::FRHIExtent3D &InExtent ) noexcept;

        /** @brief Creates every per-pixel target, then the binding sets around them and InCloudNoise. */
        [[nodiscard]] static TExpected<FTargetStorage, FRendererError> Allocate ( RHI::IRHIDevice &InDevice,
                                                                                  const RHI::FRHIExtent3D &InInternalExtent,
                                                                                  const FPTTargetLayout &InLayout,
                                                                                  FTargetTexture InCloudNoise ) noexcept;

        [[nodiscard]] static TExpected<void, FRendererError>
        CreateBindingSets ( RHI::IRHIDevice &InDevice, const FPTTargetLayout &InLayout, FTargetStorage &InOutStorage ) noexcept;

        /** @brief Queues the transition of one target for the barrier being built. */
        void QueueTransition ( EPTTarget InTarget, RHI::ERHIResourceState InAfter ) noexcept;

        FPTTargetLayout Layout;
        RHI::FRHIExtent3D InternalExtent{ 1U, 1U, 1U };
        FTargetStorage Storage{};
        TVector<RHI::FRHITransition> QueuedTransitions;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingTargets.inl"
