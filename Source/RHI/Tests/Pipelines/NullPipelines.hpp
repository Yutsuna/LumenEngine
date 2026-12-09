/**
 * @file NullPipelines.hpp
 * @brief Declares Null pipeline layouts and pipelines.
 */

#pragma once

#include <RHI/Types/RHIObjectForward.hpp>

#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/IRHIPipelineLayout.hpp>
#include <RHI/Pipelines/RHIComputePipelineDesc.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIRasterizerState.hpp>

namespace Lumen
{

namespace RHI
{

    namespace Tests
    {

        /**
         * @class FNullPipelineLayout
         * @brief Immutable Null layout.
         */
        class FNullPipelineLayout final : public IRHIPipelineLayout
        {
        public:

            FNullPipelineLayout ( const FRHIPipelineLayoutDesc &InDesc, FRHIObjectId InId ) noexcept;
            LUMEN_RHI_OBJECT_DECLARATIONS;
            const FRHIPipelineLayoutDesc &GetDesc () const noexcept override;
            /** @return Hash of the ordered binding layouts. */
            [[nodiscard]] UInt64 GetHash () const noexcept;

        private:

            FRHIObjectBase Identity;
            FRHIPipelineLayoutDesc Desc;
        };

        /**
         * @class FNullPipeline
         * @brief Immutable Null graphics/compute pipeline.
         */
        class FNullPipeline final : public IRHIPipeline
        {
        public:

            FNullPipeline ( ERHIPipelineType InType,
                            FRHIPipelineCompatibility InCompatibility,
                            FRHIRasterizerState InRasterizer,
                            FRHIObjectId InId ) noexcept;
            LUMEN_RHI_OBJECT_DECLARATIONS;
            ERHIPipelineType GetType () const noexcept override;
            const FRHIPipelineCompatibility &GetCompatibility () const noexcept override;
            /** @return The rasterizer state retained at creation (graphics pipelines only). */
            [[nodiscard]] const FRHIRasterizerState &GetRasterizer () const noexcept;

        private:

            FRHIObjectBase Identity;
            ERHIPipelineType Type;
            FRHIPipelineCompatibility Compatibility;
            FRHIRasterizerState Rasterizer;
        };

    } // namespace Tests

} // namespace RHI

} // namespace Lumen
