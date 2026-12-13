/**
 * @file PathTracingBvhTreeBuilder.cpp
 * @brief Implements the depth-first BVH emission: range bounds, leaf packing and SAH-driven splits.
 */

#include <Renderer/PathTracing/Bvh/PathTracingBvhTreeBuilder.hpp>

#include <Renderer/PathTracing/Bvh/PathTracingBvhSah.hpp>

#include <Maths/Scalar.hpp>
#include <String/StringUtils.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

/**
 * INFO: Minimum node bounds padding, used to avoid degenerate node bounds.
 */
constexpr Lumen::Float32 MinNodeBoundsPadding = 1.0e-4F;

/**
 * INFO: Node bounds padding scale, used to avoid degenerate node bounds.
 */
constexpr Lumen::Float32 NodeBoundsPaddingScale = 1.0e-4F;

/**
 * INFO: Reset the order permutation and prime the explicit stack with the root range.
 */
inline void InitializeBuilder ( Lumen::TVector<Lumen::UInt32> &InOutOrder,
                                Lumen::TVector<Lumen::UInt32> &InOutSourceToOutput,
                                Lumen::TVector<Lumen::PathTracing::FPTBvhNodeRange> &InOutStack,
                                Lumen::UInt32 InWorkCount ) noexcept
{
    InOutOrder.reserve( InWorkCount );
    for ( Lumen::UInt32 Index = 0U; Index < InWorkCount; ++Index )
    {
        InOutOrder.push_back( Index );
    }
    InOutSourceToOutput.assign( InWorkCount, 0U );
    InOutStack.push_back( Lumen::PathTracing::FPTBvhNodeRange{ .NodeIndex = 0U, .Begin = 0U, .End = InWorkCount, .Depth = 0U } );
}

/**
 * INFO: Turn a range into an internal node: allocate the two child slots and return the left index.
 */
inline Lumen::UInt32 EmitInternalNode ( Lumen::PathTracing::FPTScene &InOutScene,
                                        Lumen::UInt32 InNodeIndex,
                                        Lumen::PathTracing::FPTBvhNode &InOutNode ) noexcept
{
    const Lumen::UInt32 LeftChildIndex = static_cast<Lumen::UInt32>( InOutScene.Nodes.size() );
    InOutNode.FirstChildOrTriangle     = LeftChildIndex;
    InOutNode.TriangleCount            = 0U;
    InOutScene.Nodes[InNodeIndex]      = InOutNode;
    InOutScene.Nodes.push_back( Lumen::PathTracing::FPTBvhNode{} );
    InOutScene.Nodes.push_back( Lumen::PathTracing::FPTBvhNode{} );
    return LeftChildIndex;
}

/**
 * INFO: Format the failure reported when a range exceeds the shader traversal depth bound.
 */
inline Lumen::TExpected<void, Lumen::FRendererError> MakeDepthExceededError ( Lumen::UInt32 InMaxDepth )
{
    Lumen::FString Message = "BVH depth exceeds the shader traversal bound of ";
    Message += Lumen::ToString( static_cast<Lumen::UInt64>( InMaxDepth ) );
    Message += '.';
    return Lumen::RendererFailure( Lumen::ERendererError::CapacityExceeded, std::move( Message ) );
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTBvhTreeBuilder::Build () noexcept
{
    /**
     * INFO: Start from the identity permutation; SourceToOutput is rewritten as leaves are emitted.
     */
    const Lumen::UInt32 WorkCount = static_cast<Lumen::UInt32>( Work.size() );
    InitializeBuilder( Order, SourceToOutput, Stack, WorkCount );

    Scene.Nodes.push_back( Lumen::PathTracing::FPTBvhNode{} );

    /**
     * INFO: Explicit stack instead of recursion: push the right child first so the left subtree emits first.
     */

    while ( not Stack.empty() )
    {

        /**
         * INFO: Stack back is the current range to process.
         */

        const FPTBvhNodeRange Range = Stack.back();
        Stack.pop_back();

        /**
         * INFO: Range is the current range to process.
         */

        const Lumen::UInt32 Count = Range.Count();
        LUMEN_ASSERT( Count > 0U );
        if ( Range.Depth > Options.MaxDepth ) [[unlikely]]
        {
            return MakeDepthExceededError( Options.MaxDepth );
        }

        /**
         * INFO: Bounds are computed from the range, and the node is emitted.
         */

        const Lumen::Maths::FAabb3f Bounds  = RangeBounds( Range );
        Lumen::PathTracing::FPTBvhNode Node = MakeNodeBounds( Bounds );
        Scene.Depth                         = Lumen::Maths::Max( Scene.Depth, Range.Depth + 1U );

        /**
         * INFO: If the count is below the leaf threshold or depth exceeds max depth, emit a leaf.
         */

        if ( Count <= Options.LeafTriangleCount or Range.Depth >= Options.MaxDepth )
        {
            EmitLeaf( Range, Node );
            continue;
        }

        /**
         * INFO: Splitter is used to split the range into left and right child ranges.
         */

        FPTBvhSahSplitter Splitter          = { TSpan<const FPTBvhTriangle>{ Work.data(), Work.size() },
                                                TSpan<UInt32>{ Order.data(), Order.size() }, Range.Begin, Range.End };
        const Lumen::UInt32 Middle          = Splitter.SplitMiddle();
        const Lumen::UInt32 LeftChildIndex  = EmitInternalNode( Scene, Range.NodeIndex, Node );
        const Lumen::UInt32 RightChildIndex = LeftChildIndex + 1U;
        LUMEN_ASSERT( RightChildIndex == LeftChildIndex + 1U );

        /**
         * INFO: Middle is the split point, and the left/right child ranges are pushed onto the stack.
         */

        Stack.push_back(
            FPTBvhNodeRange{ .NodeIndex = RightChildIndex, .Begin = Middle, .End = Range.End, .Depth = Range.Depth + 1U } );
        Stack.push_back(
            FPTBvhNodeRange{ .NodeIndex = LeftChildIndex, .Begin = Range.Begin, .End = Middle, .Depth = Range.Depth + 1U } );
    }
    return {};
}

/**
 * Private
 */

void Lumen::PathTracing::FPTBvhTreeBuilder::EmitLeaf ( const FPTBvhNodeRange &InRange, FPTBvhNode &InOutNode ) noexcept
{
    InOutNode.FirstChildOrTriangle = static_cast<Lumen::UInt32>( Scene.Triangles.size() );
    InOutNode.TriangleCount        = InRange.Count();
    Scene.Nodes[InRange.NodeIndex] = InOutNode;

    /**
     * INFO: Pack triangles in range order and record each source triangle's output position first.
     */

    for ( Lumen::UInt32 Index = InRange.Begin; Index < InRange.End; ++Index )
    {
        const Lumen::UInt32 SourceIndex = Order[Index];
        const FPTBvhTriangle &Triangle  = Work[SourceIndex];
        SourceToOutput[SourceIndex]     = static_cast<Lumen::UInt32>( Scene.Triangles.size() );
        Scene.Triangles.push_back( Triangle.Pack() );

        /**
         * INFO: Push normal indices for each corner of the triangle.
         */

        for ( Lumen::USize Corner = 0ULL; Corner < 3ULL; ++Corner )
        {
            Scene.NormalIndices.push_back( Triangle.NormalKeys[Corner] );
        }
    }
}

/* */

Lumen::Maths::FAabb3f Lumen::PathTracing::FPTBvhTreeBuilder::RangeBounds ( const FPTBvhNodeRange &InRange ) const noexcept
{
    /**
     * INFO: Accumulate the bounds of every triangle in the range, in emission order.
     */

    Lumen::Maths::FAabb3f Bounds = Lumen::Maths::FAabb3f::Empty();
    for ( Lumen::UInt32 Index = InRange.Begin; Index < InRange.End; ++Index )
    {
        Work[Order[Index]].ExtendBounds( Bounds );
    }
    return Bounds;
}

/* */

Lumen::PathTracing::FPTBvhNode
Lumen::PathTracing::FPTBvhTreeBuilder::MakeNodeBounds ( const Lumen::Maths::FAabb3f &InBounds ) noexcept
{
    /**
     * INFO: Pad proportionally with a floor so degenerate ranges keep a non-empty hittable box.
     */

    const Lumen::Maths::FVec3f Extent = InBounds.Extent();
    const Lumen::Maths::FVec3f Pad    = { Lumen::Maths::Max( MinNodeBoundsPadding, Extent.X * NodeBoundsPaddingScale ),
                                          Lumen::Maths::Max( MinNodeBoundsPadding, Extent.Y * NodeBoundsPaddingScale ),
                                          Lumen::Maths::Max( MinNodeBoundsPadding, Extent.Z * NodeBoundsPaddingScale ) };
    return Lumen::PathTracing::FPTBvhNode{ .BoundsMin = InBounds.Min - Pad, .BoundsMax = InBounds.Max + Pad };
}
