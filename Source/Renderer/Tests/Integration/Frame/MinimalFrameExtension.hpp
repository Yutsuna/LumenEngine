/**
 * @file MinimalFrameExtension.hpp
 * @brief Feature implementing only the pure hooks; Resize and Commit stay at their defaults.
 * @details Kept in its own translation unit: allocating this small type in a TU that also
 *          instantiates FFrameExtensionProbe makes GCC -O3 speculative devirtualization
 *          report a spurious -Warray-bounds on the intrusive reference controller.
 */

#pragma once

#include <Memory/SharedPtr.hpp>
#include <Renderer/Execution/RenderFeature.hpp>

namespace Lumen
{

/**
 * @class FMinimalFrameExtension
 * @brief Minimal feature used to lock the IRenderFeature Resize/Commit defaults.
 */
class FMinimalFrameExtension final : public IRenderFeature
{
public:

    FRenderExtensionExpected Initialize ( IRenderFeatureHost LUMEN_UNUSED &InHost,
                                          const FRenderExtent3D &InExtent ) noexcept override
    {
        static_cast<void>( InExtent );
        return {};
    }

    FRenderExtensionExpected Record ( const FRenderFrameExtensionContext &InContext ) noexcept override
    {
        static_cast<void>( InContext );
        ++RecordCount;
        return {};
    }

    UInt64 RecordCount = 0ULL;
};

/** @brief Allocates the minimal feature; see the file brief for why this stays out of the test TU. */
[[nodiscard]] TSharedPtr<FMinimalFrameExtension> MakeMinimalFrameExtension () noexcept;

} // namespace Lumen
