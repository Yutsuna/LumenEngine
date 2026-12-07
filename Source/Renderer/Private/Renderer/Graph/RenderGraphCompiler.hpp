/**
 * @file RenderGraphCompiler.hpp
 * @brief Orchestrates the deterministic CPU render graph compilation stages.
 */

#pragma once

#include <Renderer/Graph/CompiledRenderGraph.hpp>

namespace Lumen
{

/**
 * @class FRenderGraphCompiler
 * @brief Runs the compilation stages in their fixed pipeline order.
 * @details Each stage is a dedicated builder class under Graph/; this facade only sequences
 *          them: dependencies, topological order, culling, execution order, lifetimes,
 *          queue segments, then transitions.
 */
class FRenderGraphCompiler final
{
public:

    [[nodiscard]] static TExpected<FCompiledRenderGraph, FRenderError> Compile ( FRenderGraph &&InGraph ) noexcept;
};

} // namespace Lumen
