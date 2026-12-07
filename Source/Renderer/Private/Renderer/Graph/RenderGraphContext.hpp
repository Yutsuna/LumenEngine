/**
 * @file RenderGraphContext.hpp
 * @brief Execution-time binding and RHI barrier materialization for a compiled graph.
 */

#pragma once

#include <Renderer/Graph/CompiledRenderGraph.hpp>

namespace Lumen
{

/**
 * @class FRenderGraphContext
 * @brief Owns one compiled graph and binds allocator-produced transients outside draw and dispatch records.
 * @details The context does not create RHI resources, record command lists, or own
 *          IRHITransientResourceAllocator. It moves the compiled plan in, so bindings and
 *          barriers can never outlive their metadata; it only adds binding fronts.
 */
class FRenderGraphContext final
{
public:

    /** @brief Takes ownership of a compiled graph; pass an rvalue so no temporary can dangle. */
    explicit FRenderGraphContext ( FCompiledRenderGraph &&InGraph ) noexcept;

    FRenderGraphContext ( const FRenderGraphContext & ) noexcept           = delete;
    FRenderGraphContext &operator=( const FRenderGraphContext & ) noexcept = delete;

    FRenderGraphContext ( FRenderGraphContext && ) noexcept           = default;
    FRenderGraphContext &operator=( FRenderGraphContext && ) noexcept = default;
    ~FRenderGraphContext () noexcept                                  = default;

public:

    /** @brief Binds a transient buffer resource to the graph. */
    [[nodiscard]] FRenderExpected BindTransient ( FRenderResourceHandle InResource,
                                                  TSharedRef<RHI::IRHIBuffer> InBuffer ) noexcept;

    /** @brief Binds a transient texture resource to the graph. */
    [[nodiscard]] FRenderExpected BindTransient ( FRenderResourceHandle InResource,
                                                  TSharedRef<RHI::IRHITexture> InTexture ) noexcept;

    /** @brief Retrieves the binding for a resource, if one exists. */
    [[nodiscard]] TExpected<FRenderResourceBinding, FRenderError>
    GetResourceBinding ( FRenderResourceHandle InResource ) const noexcept;

    /** @brief Resolves a transition by index, if one exists. */
    [[nodiscard]] TExpected<RHI::FRHITransition, FRenderError> ResolveTransition ( USize InTransitionIndex ) const noexcept;

private:

    FCompiledRenderGraph Graph;
    TVector<FRenderResourceBinding> Bindings;
};

} // namespace Lumen
