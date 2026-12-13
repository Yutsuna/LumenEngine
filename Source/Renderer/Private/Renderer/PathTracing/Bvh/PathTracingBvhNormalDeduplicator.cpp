/**
 * @file PathTracingBvhNormalDeduplicator.cpp
 * @brief Implements the exact normal deduplication: keyed sort, unique sweep and index rewrite.
 */

#include <Renderer/PathTracing/Bvh/PathTracingBvhNormalDeduplicator.hpp>

#include <Algo/Sort.hpp>

/**
 * Public
 */

void Lumen::PathTracing::FPTBvhNormalDeduplicator::Deduplicate () noexcept
{
    TVector<FPTBvhKeyedNormal> Keyed;
    Keyed.reserve( Work.size() * 3ULL );
    for ( Lumen::USize TriangleIndex = 0ULL; TriangleIndex < Work.size(); ++TriangleIndex )
    {
        const FPTBvhTriangle &Triangle = Work[TriangleIndex];
        for ( Lumen::USize Corner = 0ULL; Corner < 3ULL; ++Corner )
        {
            Keyed.push_back( FPTBvhKeyedNormal{ .Key       = Triangle.NormalKey( Corner ),
                                                .FlatIndex = static_cast<Lumen::UInt32>( ( TriangleIndex * 3ULL ) + Corner ) } );
        }
    }

    /**
     * INFO: The flat index travels with its key through the sort; a key-only sort would scramble every corner.
     */

    Lumen::Algo::Sort( Keyed );

    TVector<Lumen::UInt32> FlatToUnique( Keyed.size() );
    TVector<FPTBvhNormalKey> UniqueKeys;
    UniqueKeys.reserve( Keyed.size() );

    for ( const FPTBvhKeyedNormal &Entry : Keyed )
    {
        if ( UniqueKeys.empty() or not( Entry.Key == UniqueKeys.back() ) )
        {
            UniqueKeys.push_back( Entry.Key );
            Normals.push_back( FPTPackedNormal{ .Normal = Entry.Key.ToNormal(), .Padding = 0.0F } );
        }
        FlatToUnique[Entry.FlatIndex] = static_cast<Lumen::UInt32>( UniqueKeys.size() - 1ULL );
    }

    for ( Lumen::USize Index = 0ULL; Index < Work.size(); ++Index )
    {
        for ( Lumen::USize Corner = 0ULL; Corner < 3ULL; ++Corner )
        {
            Work[Index].NormalKeys[Corner] = FlatToUnique[( Index * 3ULL ) + Corner];
        }
    }
}
