/**
 * @file RenderGraphPassCuller.hpp
 * @brief Dead-pass elimination stage: keeps side effects, exported writers, and their producers.
 */

#pragma once

#include <Renderer/Graph/RenderGraphTypes.hpp>

namespace Lumen
{

class FRenderGraph;

/**
 * @class FPassCuller
 * @brief Marks every pass reachable from a side effect or an exported resource writer as active.
 * @details Reachability walks the dependency edges backwards from the kept seeds; every other
 *          pass is culled from the execution order.
 */
class FPassCuller final
{
public:

    explicit FPassCuller ( FRenderGraph &InGraph ) noexcept;

    [[nodiscard]] FRenderExpected Build () noexcept;

private:

    void ResetPassActivity () noexcept;
    void KeepPass ( UInt32 InOrdinal ) noexcept;
    void MarkSideEffectPasses () noexcept;
    void MarkExportedWriters () noexcept;
    [[nodiscard]] FRenderExpected ValidateExportedResources () const noexcept;
    void PropagateKeptDependencies () noexcept;
    void PublishPassActivity () noexcept;

    FRenderGraph &Graph;
};

} // namespace Lumen
