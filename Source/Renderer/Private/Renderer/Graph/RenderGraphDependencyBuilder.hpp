/**
 * @file RenderGraphDependencyBuilder.hpp
 * @brief Hazard analysis stage: derives pass dependencies from resource accesses.
 */

#pragma once

#include <Renderer/Graph/RenderGraphTypes.hpp>

namespace Lumen
{

class FRenderGraph;

/**
 * @class FResourceDependencyBuilder
 * @brief Builds the pass DAG from read/write hazards and state or queue changes.
 * @details Walks passes in declaration order, keeps the per-resource access history, and adds
 *          write-after-write, write-after-read, read-after-write, and state/queue-change edges.
 */
class FResourceDependencyBuilder final
{
public:

    explicit FResourceDependencyBuilder ( FRenderGraph &InGraph ) noexcept;

    [[nodiscard]] FRenderExpected Build () noexcept;

private:

    [[nodiscard]] FRenderExpected AddDependency ( UInt32 InBefore, UInt32 InAfter ) noexcept;
    [[nodiscard]] FRenderExpected AddPassAccesses ( FRenderPass &InPass ) noexcept;
    [[nodiscard]] FRenderExpected
    AddAccessDependency ( FRenderPass &InPass, const FRenderResourceAccess &InAccess, Bool bWrite ) noexcept;
    [[nodiscard]] FRenderExpected
    AddWriteDependencies ( const FRenderPass &InPass, UInt32 InFirstAccess, UInt32 InLastWriteAccess ) noexcept;
    [[nodiscard]] FRenderExpected AddReadDependency ( const FRenderPass &InPass,
                                                      const FRenderResourceAccess &InAccess,
                                                      const FRenderResource &InResource,
                                                      UInt32 InLastWriteAccess ) noexcept;
    [[nodiscard]] FRenderExpected AddStateChangeDependency ( const FRenderPass &InPass,
                                                             const FRenderResourceAccess &InAccess,
                                                             UInt32 InPreviousAccess ) noexcept;
    void AppendAccessNode ( const FRenderPass &InPass,
                            const FRenderResourceAccess &InAccess,
                            Bool bWrite,
                            UInt32 InPreviousAccess ) noexcept;

    FRenderGraph &Graph;
};

} // namespace Lumen
