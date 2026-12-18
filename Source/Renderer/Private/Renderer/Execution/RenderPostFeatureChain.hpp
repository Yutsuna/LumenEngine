/**
 * @file RenderPostFeatureChain.hpp
 * @brief Ordered post features recorded after the frame's main content.
 */

#pragma once

#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RendererError.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @class FRenderPostFeatureChain
 * @brief Render-thread-only list of post features sorted by order (ties keep insertion order).
 */
class FRenderPostFeatureChain final
{
public:

    /** @brief Initializes then inserts a feature; a duplicate name or an Initialize failure leaves the chain unchanged. */
    [[nodiscard]] TExpected<void, FRendererError>
    Add ( IRenderFeatureHost &InHost, FRenderPostFeature InFeature, const FRenderExtent3D &InExtent ) noexcept;

    /** @brief Removes the feature named InName; returns false when none matches. */
    [[nodiscard]] Bool Remove ( FStringView InName ) noexcept;

    /** @brief Forwards the new extent to every feature; the first failure is returned after all were notified. */
    [[nodiscard]] TExpected<void, FRendererError> Resize ( const FRenderExtent3D &InExtent ) noexcept;

    /** @brief Records every feature in order; the first failure stops the chain and names the feature. */
    [[nodiscard]] TExpected<void, FRendererError> Record ( const FRenderFrameExtensionContext &InContext ) noexcept;

    /** @brief Notifies every feature that the frame was submitted. */
    void Commit ( UInt64 InTimelineValue, FRenderFrameStatus &InOutStatus ) noexcept;

    [[nodiscard]] Bool IsEmpty () const noexcept;
    [[nodiscard]] USize GetCount () const noexcept;

private:

    TVector<FRenderPostFeature> Features;
};

} // namespace Lumen
