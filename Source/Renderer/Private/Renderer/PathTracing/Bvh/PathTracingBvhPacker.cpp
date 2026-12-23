/**
 * @file PathTracingBvhPacker.cpp
 * @brief Implements the conversion of a built BVH to its shader layout.
 */

#include <Renderer/PathTracing/Bvh/PathTracingBvhPacker.hpp>

#include <Algo/Any.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>

/**
 * Private
 */

namespace
{

/** @brief Reference to a leaf: its triangle count and its first triangle, packed beside the leaf bit. */
inline Lumen::UInt32 MakeLeafReference ( const Lumen::PathTracing::FPTBvhNode &InLeaf ) noexcept
{
    return Lumen::PathTracing::BvhLeafBit | ( InLeaf.TriangleCount << Lumen::PathTracing::BvhLeafCountShift ) |
           InLeaf.FirstChildOrTriangle;
}

/* */

/** @brief Whether the triangles of a leaf can be named by a child reference. */
inline Lumen::Bool FitsLeafReference ( const Lumen::PathTracing::FPTBvhNode &InNode ) noexcept
{
    return InNode.TriangleCount == 0U or ( InNode.TriangleCount <= Lumen::PathTracing::BvhLeafMaxTriangleCount and
                                           InNode.FirstChildOrTriangle <= Lumen::PathTracing::BvhLeafMaxFirstTriangle );
}

/* */

/** @brief Index each inner node has once the leaves are gone; meaningless for a leaf. */
Lumen::TVector<Lumen::UInt32> NumberInnerNodes ( const Lumen::TSpan<const Lumen::PathTracing::FPTBvhNode> InNodes ) noexcept
{
    Lumen::TVector<Lumen::UInt32> Numbers( InNodes.size(), 0U );
    Lumen::UInt32 InnerCount = 0U;
    for ( Lumen::USize Index = 0ULL; Index < InNodes.size(); ++Index )
    {
        if ( InNodes[Index].TriangleCount == 0U )
        {
            Numbers[Index] = InnerCount;
            ++InnerCount;
        }
    }
    return Numbers;
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::TVector<Lumen::PathTracing::FPTPackedBvhNode>, Lumen::FRendererError>
Lumen::PathTracing::PackBvhNodes ( const TSpan<const FPTBvhNode> InNodes ) noexcept
{
    const Bool bTooLarge = Algo::AnyOf( InNodes, [] ( const FPTBvhNode &InNode ) noexcept -> Bool
    {
        return not FitsLeafReference( InNode );
    } );
    if ( bTooLarge ) [[unlikely]]
    {
        return RendererFailure( ERendererError::CapacityExceeded,
                                "Path tracing BVH leaf holds too many triangles, or triangles past the addressable range." );
    }

    TVector<FPTPackedBvhNode> Packed;
    if ( InNodes.empty() )
    {
        return Packed;
    }
    if ( InNodes.front().TriangleCount > 0U )
    {
        const FPTBvhNode &Leaf = InNodes.front();
        Packed.push_back( FPTPackedBvhNode{
            .LeftMin    = Leaf.BoundsMin,
            .LeftChild  = MakeLeafReference( Leaf ),
            .LeftMax    = Leaf.BoundsMax,
            .RightChild = BvhLeafBit,
            .RightMin   = Leaf.BoundsMin,
            .RightMax   = Leaf.BoundsMin,
        } );
        return Packed;
    }

    const TVector<UInt32> Numbers = NumberInnerNodes( InNodes );
    const auto ReferenceTo        = [&InNodes, &Numbers] ( const UInt32 InIndex ) noexcept -> UInt32
    {
        const FPTBvhNode &Child = InNodes[InIndex];
        return Child.TriangleCount > 0U ? MakeLeafReference( Child ) : Numbers[InIndex];
    };

    Packed.reserve( ( InNodes.size() / 2ULL ) + 1ULL );

    for ( const FPTBvhNode &Node : InNodes )
    {
        if ( Node.TriangleCount > 0U )
        {
            continue;
        }

        const UInt32 LeftIndex  = Node.FirstChildOrTriangle;
        const FPTBvhNode &Left  = InNodes[LeftIndex];
        const FPTBvhNode &Right = InNodes[LeftIndex + 1U];

        Packed.push_back( FPTPackedBvhNode{
            .LeftMin    = Left.BoundsMin,
            .LeftChild  = ReferenceTo( LeftIndex ),
            .LeftMax    = Left.BoundsMax,
            .RightChild = ReferenceTo( LeftIndex + 1U ),
            .RightMin   = Right.BoundsMin,
            .RightMax   = Right.BoundsMax,
        } );
    }
    return Packed;
}
