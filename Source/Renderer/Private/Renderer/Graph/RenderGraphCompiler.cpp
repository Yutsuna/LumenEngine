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

    LUMEN_TRY( FResourceDependencyBuilder( Graph ).Build() );
    LUMEN_TRY( FTopologicalSorter( Graph ).Run( false ) );
    LUMEN_TRY( FPassCuller( Graph ).Build() );
    LUMEN_TRY( FTopologicalSorter( Graph ).Run( true ) );
    LUMEN_TRY( FLifetimeBuilder( Graph ).Build() );
    LUMEN_TRY( FQueueSegmentBuilder( Graph ).Build() );
    LUMEN_TRY( FTransitionBuilder( Graph ).Build() );

    return FCompiledRenderGraph( std::move( Graph ) );
}
