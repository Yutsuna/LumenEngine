/**
 * @file RenderGraphCompiler.cpp
 * @brief Sequences the render graph compilation stages.
 */

#include <Renderer/Graph/RenderGraphCompiler.hpp>

#include <Renderer/Graph/RenderGraphDependencyBuilder.hpp>
#include <Renderer/Graph/RenderGraphLifetimeBuilder.hpp>
#include <Renderer/Graph/RenderGraphPassCuller.hpp>
#include <Renderer/Graph/RenderGraphQueueSegmentBuilder.hpp>
#include <Renderer/Graph/RenderGraphTopologicalSorter.hpp>
#include <Renderer/Graph/RenderGraphTransitionBuilder.hpp>

/**
 * Public
 */

Lumen::TExpected<Lumen::FCompiledRenderGraph, Lumen::FRenderError>
Lumen::FRenderGraphCompiler::Compile ( FRenderGraph &&InGraph ) noexcept
{
    FRenderGraph Graph( std::move( InGraph ) );

    LUMEN_TRY_EXPECT_ERROR( FResourceDependencyBuilder( Graph ).Build() );
    LUMEN_TRY_EXPECT_ERROR( FTopologicalSorter( Graph ).Run( false ) );
    LUMEN_TRY_EXPECT_ERROR( FPassCuller( Graph ).Build() );
    LUMEN_TRY_EXPECT_ERROR( FTopologicalSorter( Graph ).Run( true ) );
    LUMEN_TRY_EXPECT_ERROR( FLifetimeBuilder( Graph ).Build() );
    LUMEN_TRY_EXPECT_ERROR( FQueueSegmentBuilder( Graph ).Build() );
    LUMEN_TRY_EXPECT_ERROR( FTransitionBuilder( Graph ).Build() );

    return FCompiledRenderGraph( std::move( Graph ) );
}
