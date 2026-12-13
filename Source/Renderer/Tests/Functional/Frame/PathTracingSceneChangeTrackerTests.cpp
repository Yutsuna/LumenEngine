/**
 * @file PathTracingSceneChangeTrackerTests.cpp
 * @brief Device-free coverage of the path tracing scene change tracker gating BVH rebuilds and history.
 */

#include <Renderer/PathTracing/Scene/PathTracingSceneChangeTracker.hpp>

#include <Tests/UnitTest.hpp>

#include <Templates/Array.hpp>

namespace Lumen
{

namespace
{

    /**
     * Private
     */

    using namespace PathTracing;

    /** @brief Snapshot with one mesh (transform 1) and one actor no mesh addresses, like a camera (transform 0). */
    struct FTrackedSnapshot final
    {
        TArray<FRenderTransformRecord, 2U> Transforms{
            FRenderTransformRecord{ .ProxyId = FRenderProxyId{ 1ULL } },
            FRenderTransformRecord{
                .ProxyId        = FRenderProxyId{ 2ULL },
                .WorldTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
            },
        };
        TArray<FRenderMeshRecord, 1U> Meshes{
            FRenderMeshRecord{
                .ProxyId        = FRenderProxyId{ 2ULL },
                .GeometryId     = FRenderGeometryId{ 1ULL },
                .MaterialId     = FRenderMaterialId{ 1ULL },
                .TransformIndex = 1ULL,
            },
        };

        [[nodiscard]] Bool Update ( FPTSceneChangeTracker &InOutTracker, const UInt64 InAssetRevision = 1ULL ) const noexcept
        {
            return InOutTracker.Update( Meshes, Transforms, InAssetRevision );
        }
    };

    /**
     * Public
     */

    LUMEN_TEST( FPTSceneChangeTracker, ReportsTheFirstSceneThenNothingWhileUnchanged )
    {
        FPTSceneChangeTracker Tracker;
        const FTrackedSnapshot Snapshot;
        LUMEN_CHECK_TRUE( Snapshot.Update( Tracker ) );
        LUMEN_CHECK_FALSE( Snapshot.Update( Tracker ) );
    }

    LUMEN_TEST( FPTSceneChangeTracker, IgnoresTransformsNoMeshAddresses )
    {
        /**
         * INFO: The camera actor's transform moves on every frame of an orbit: treating it as a scene change
         *       rebuilt the BVH and discarded the history each frame, leaving one sample per pixel in motion.
         */
        FPTSceneChangeTracker Tracker;
        FTrackedSnapshot Snapshot;
        LUMEN_CHECK_TRUE( Snapshot.Update( Tracker ) );

        Snapshot.Transforms[0].WorldTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 3.0F, 0.0F, 0.0F } );
        LUMEN_CHECK_FALSE( Snapshot.Update( Tracker ) );
    }

    LUMEN_TEST( FPTSceneChangeTracker, ReportsMeshTransformMaterialAndAssetChanges )
    {
        FPTSceneChangeTracker Tracker;
        FTrackedSnapshot Snapshot;
        LUMEN_CHECK_TRUE( Snapshot.Update( Tracker ) );

        Snapshot.Transforms[1].WorldTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 0.0F, 2.0F, 0.0F } );
        LUMEN_CHECK_TRUE( Snapshot.Update( Tracker ) );
        LUMEN_CHECK_FALSE( Snapshot.Update( Tracker ) );

        Snapshot.Transforms[1].Flags = ERenderTransformFlags::None;
        LUMEN_CHECK_TRUE( Snapshot.Update( Tracker ) );

        Snapshot.Meshes[0].MaterialId = FRenderMaterialId{ 2ULL };
        LUMEN_CHECK_TRUE( Snapshot.Update( Tracker ) );

        LUMEN_CHECK_TRUE( Snapshot.Update( Tracker, 2ULL ) );
        LUMEN_CHECK_FALSE( Snapshot.Update( Tracker, 2ULL ) );
    }

    LUMEN_TEST( FPTSceneChangeTracker, ReportsAMeshAddressingNoTransformOnEveryCall )
    {
        FPTSceneChangeTracker Tracker;
        FTrackedSnapshot Snapshot;
        Snapshot.Meshes[0].TransformIndex = 5ULL;
        LUMEN_CHECK_TRUE( Snapshot.Update( Tracker ) );
        LUMEN_CHECK_TRUE( Snapshot.Update( Tracker ) );
    }

} // namespace

} // namespace Lumen
