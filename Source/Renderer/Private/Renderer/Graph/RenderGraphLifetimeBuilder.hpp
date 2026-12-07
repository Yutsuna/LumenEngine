/**
 * @file RenderGraphLifetimeBuilder.hpp
 * @brief Lifetime and transient-request stage over the execution order.
 */

#pragma once

#include <Renderer/Graph/RenderGraphTypes.hpp>

namespace Lumen
{

class FRenderGraph;
class FRenderResource;

/**
 * @class FLifetimeBuilder
 * @brief Computes half-open resource lifetimes and the transient allocation requests.
 * @details A resource lifetime spans its first to its last access in execution order; active
 *          non-imported resources become requests of the transient batch.
 */
class FLifetimeBuilder final
{
public:

    explicit FLifetimeBuilder ( FRenderGraph &InGraph ) noexcept;

    [[nodiscard]] FRenderExpected Build () noexcept;

private:

    void ResetResources () noexcept;
    void ScanLifetimes () noexcept;
    void TouchPassAccesses ( const FRenderPass &InPass, USize InPosition ) noexcept;
    static void TouchResource ( FRenderResource &InOutResource, USize InPosition ) noexcept;
    [[nodiscard]] FRenderExpected CollectTransientRequests () noexcept;
    [[nodiscard]] FRenderExpected ValidateIdleImportedResource ( const FRenderResource &InResource ) const noexcept;

    FRenderGraph &Graph;
};

} // namespace Lumen
