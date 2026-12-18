/**
 * @file OverlayLayerStackTests.cpp
 * @brief Composition order and index rebasing of the overlay layers.
 */

#include <Tests/UnitTest.hpp>

#include <OverlayLayerStack.hpp>

namespace Lumen
{

namespace
{

    /** @brief A layer of InQuadCount quads, each marked by the x position of its vertices: InMarker + quad. */
    UI::FOverlayLayer
    MakeLayer ( const FStringView InName, const Int32 InOrder, const Float32 InMarker, const UInt32 InQuadCount )
    {
        UI::FOverlayLayer Layer;
        Layer.Name  = FString( InName );
        Layer.Order = InOrder;
        for ( UInt32 Quad = 0U; Quad < InQuadCount; ++Quad )
        {
            const UInt32 First = static_cast<UInt32>( Layer.Frame.Vertices.size() );
            for ( UInt32 Corner = 0U; Corner < 4U; ++Corner )
            {
                Layer.Frame.Vertices.push_back( { { InMarker + static_cast<Float32>( Quad ), 0.0F }, {}, {} } );
            }
            for ( const UInt32 Offset : { 0U, 1U, 2U, 2U, 1U, 3U } )
            {
                Layer.Frame.Indices.push_back( First + Offset );
            }
        }
        Layer.Frame.Draws.push_back( { .FirstIndex = 0U, .IndexCount = InQuadCount * 6U } );
        return Layer;
    }

    Float32 MarkerOfDraw ( const UI::FRenderOverlayFrame &InFrame, const USize InDraw )
    {
        return InFrame.Vertices[InFrame.Indices[InFrame.Draws[InDraw].FirstIndex]].Position.X;
    }

} // namespace

LUMEN_TEST( OverlayLayerStack, LayersCompositeByAscendingOrder )
{
    UI::FOverlayLayerStack Stack;
    Stack.Submit( MakeLayer( "Top", 10, 100.0F, 1U ) );
    Stack.Submit( MakeLayer( "Bottom", -5, 200.0F, 1U ) );
    Stack.Submit( MakeLayer( "Middle", 0, 300.0F, 1U ) );
    LUMEN_CHECK_EQ( Stack.GetCount(), 3ULL );

    UI::FRenderOverlayFrame Merged;
    Stack.Merge( Merged );
    LUMEN_CHECK_EQ( Merged.Draws.size(), 3ULL );
    LUMEN_CHECK_TRUE( MarkerOfDraw( Merged, 0ULL ) == 200.0F );
    LUMEN_CHECK_TRUE( MarkerOfDraw( Merged, 1ULL ) == 300.0F );
    LUMEN_CHECK_TRUE( MarkerOfDraw( Merged, 2ULL ) == 100.0F );
}

LUMEN_TEST( OverlayLayerStack, EqualOrdersKeepTheFirstSubmissionOrder )
{
    UI::FOverlayLayerStack Stack;
    Stack.Submit( MakeLayer( "First", 0, 1.0F, 1U ) );
    Stack.Submit( MakeLayer( "Second", 0, 2.0F, 1U ) );
    Stack.Submit( MakeLayer( "Third", 0, 3.0F, 1U ) );
    Stack.Submit( MakeLayer( "First", 0, 11.0F, 1U ) ); /** NOTE: Replaced in place: keeps its rank. */

    UI::FRenderOverlayFrame Merged;
    Stack.Merge( Merged );
    LUMEN_CHECK_TRUE( MarkerOfDraw( Merged, 0ULL ) == 11.0F );
    LUMEN_CHECK_TRUE( MarkerOfDraw( Merged, 1ULL ) == 2.0F );
    LUMEN_CHECK_TRUE( MarkerOfDraw( Merged, 2ULL ) == 3.0F );
}

LUMEN_TEST( OverlayLayerStack, MergingRebasesIndicesAndDraws )
{
    UI::FOverlayLayerStack Stack;
    Stack.Submit( MakeLayer( "A", 0, 10.0F, 2U ) );
    Stack.Submit( MakeLayer( "B", 1, 20.0F, 3U ) );

    UI::FRenderOverlayFrame Merged;
    Stack.Merge( Merged );

    LUMEN_CHECK_EQ( Merged.Vertices.size(), 20ULL );
    LUMEN_CHECK_EQ( Merged.Indices.size(), 30ULL );
    LUMEN_CHECK_EQ( Merged.Draws.size(), 2ULL );
    LUMEN_CHECK_EQ( Merged.Draws[0].FirstIndex, 0U );
    LUMEN_CHECK_EQ( Merged.Draws[0].IndexCount, 12U );
    LUMEN_CHECK_EQ( Merged.Draws[1].FirstIndex, 12U );
    LUMEN_CHECK_EQ( Merged.Draws[1].IndexCount, 18U );

    /**
     * INFO: Every draw reads only the vertices of its own layer.
     */
    for ( USize Draw = 0ULL; Draw < Merged.Draws.size(); ++Draw )
    {
        const Float32 Marker = MarkerOfDraw( Merged, Draw );
        for ( UInt32 Offset = 0U; Offset < Merged.Draws[Draw].IndexCount; ++Offset )
        {
            const UInt32 Index = Merged.Indices[Merged.Draws[Draw].FirstIndex + Offset];
            LUMEN_CHECK_TRUE( Index < Merged.Vertices.size() );
            LUMEN_CHECK_TRUE( Merged.Vertices[Index].Position.X >= Marker and Merged.Vertices[Index].Position.X < Marker + 3.0F );
        }
    }
    LUMEN_CHECK_EQ( Merged.Indices[12], 8U );
}

LUMEN_TEST( OverlayLayerStack, ReplacingAFrameAndChangingTheOrderRecomposes )
{
    UI::FOverlayLayerStack Stack;
    Stack.Submit( MakeLayer( "A", 0, 1.0F, 1U ) );
    Stack.Submit( MakeLayer( "B", 1, 2.0F, 1U ) );

    Stack.Submit( MakeLayer( "A", 2, 3.0F, 2U ) );
    LUMEN_CHECK_EQ( Stack.GetCount(), 2ULL );

    UI::FRenderOverlayFrame Merged;
    Stack.Merge( Merged );
    LUMEN_CHECK_EQ( Merged.Draws.size(), 2ULL );
    LUMEN_CHECK_TRUE( MarkerOfDraw( Merged, 0ULL ) == 2.0F );
    LUMEN_CHECK_TRUE( MarkerOfDraw( Merged, 1ULL ) == 3.0F );
    LUMEN_CHECK_EQ( Merged.Draws[1].IndexCount, 12U );
}

LUMEN_TEST( OverlayLayerStack, RemovingALayerDropsItsGeometry )
{
    UI::FOverlayLayerStack Stack;
    Stack.Submit( MakeLayer( "A", 0, 1.0F, 1U ) );
    Stack.Submit( MakeLayer( "B", 1, 2.0F, 1U ) );

    LUMEN_CHECK_TRUE( Stack.Remove( "A" ) );
    LUMEN_CHECK_FALSE( Stack.Remove( "A" ) );
    LUMEN_CHECK_FALSE( Stack.Remove( "Unknown" ) );
    LUMEN_CHECK_FALSE( Stack.IsEmpty() );

    UI::FRenderOverlayFrame Merged;
    Stack.Merge( Merged );
    LUMEN_CHECK_EQ( Merged.Draws.size(), 1ULL );
    LUMEN_CHECK_EQ( Merged.Indices[0], 0U );

    LUMEN_CHECK_TRUE( Stack.Remove( "B" ) );
    LUMEN_CHECK_TRUE( Stack.IsEmpty() );
    Stack.Merge( Merged );
    LUMEN_CHECK_TRUE( Merged.IsEmpty() );
    LUMEN_CHECK_TRUE( Merged.Vertices.empty() );
}

LUMEN_TEST( OverlayLayerStack, MergingKeepsTheCapacityOfTheDestination )
{
    UI::FOverlayLayerStack Stack;
    Stack.Submit( MakeLayer( "A", 0, 1.0F, 8U ) );

    UI::FRenderOverlayFrame Merged;
    Stack.Merge( Merged );
    const UI::FOverlayVertex *const Vertices = Merged.Vertices.data();
    const USize Capacity                     = Merged.Vertices.capacity();
    for ( UInt32 Repeat = 0U; Repeat < 4U; ++Repeat )
    {
        Stack.Merge( Merged );
    }
    LUMEN_CHECK_TRUE( Merged.Vertices.data() == Vertices );
    LUMEN_CHECK_EQ( Merged.Vertices.capacity(), Capacity );
}

LUMEN_TEST( OverlayLayerStack, LayersFromAnotherFontGenerationAreNotMerged )
{
    UI::FOverlayLayer Current = MakeLayer( "Current", 0, 10.0F, 1U );
    Current.FontGeneration    = 1ULL;
    UI::FOverlayLayerStack Stack;
    Stack.Submit( MakeLayer( "Outdated", -1, 20.0F, 1U ) );
    Stack.Submit( Current );

    UI::FRenderOverlayFrame Merged;
    Stack.Merge( Merged, 1ULL );
    LUMEN_CHECK_EQ( Merged.Draws.size(), 1ULL );
    LUMEN_CHECK_TRUE( MarkerOfDraw( Merged, 0ULL ) == 10.0F );
}

} // namespace Lumen
