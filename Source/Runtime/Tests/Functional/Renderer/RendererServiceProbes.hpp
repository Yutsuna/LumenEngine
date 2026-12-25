/**
 * @file RendererServiceProbes.hpp
 * @brief Headless configuration, world, mesh and frame pump shared by the tests of the renderer services.
 */

#pragma once

#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <HAL/PlatformTime.hpp>
#include <Tests/UnitTest.hpp>

#include <utility>

namespace Lumen
{

namespace Tests
{

    /** @brief Configuration of a small headless session. */
    [[nodiscard]] inline Runtime::FEngineConfig MakeHeadlessConfig () noexcept
    {
        Runtime::FEngineConfig Config;
        Config.RenderingConfig.WindowWidth  = 64U;
        Config.RenderingConfig.WindowHeight = 64U;
        return Config;
    }

    /** @brief Creates a world whose rendering is extracted, with room for InMeshCapacity meshes. */
    [[nodiscard]] inline FWorldOwner CreateRenderWorld ( Runtime::FEngineBus &InBus, const USize InMeshCapacity = 8ULL )
    {
        FWorldDesc Desc;
        Desc.MaxActors = 8ULL;
        Desc.Rendering.Emplace( FWorldRenderDesc{
            .TransformCapacity = 8ULL, .MeshCapacity = InMeshCapacity, .CameraCapacity = 2ULL, .LightCapacity = 2ULL } );
        TExpected<Runtime::TRuntimeResult<FWorldOwner>, Runtime::EBusError> Created =
            InBus.Request( Topics::World::Create, Desc );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }

    /** @brief A single valid triangle. */
    [[nodiscard]] inline FGeometryDesc MakeTriangleGeometry () noexcept
    {
        static constexpr Maths::FVec3f Positions[] = {
            Maths::FVec3f( 0.0F, 0.62F, 0.0F ),
            Maths::FVec3f( -0.62F, -0.45F, 0.0F ),
            Maths::FVec3f( 0.62F, -0.45F, 0.0F ),
        };
        static constexpr UInt32 Indices[] = { 0U, 1U, 2U };
        return { .Positions = { Positions }, .Indices = { Indices } };
    }

    /** @brief Creates one valid geometry and returns its lease. */
    [[nodiscard]] inline FGeometryHandle CreateGeometry ( Runtime::FEngineBus &InBus )
    {
        auto Created = InBus.Request( Topics::Renderer::CreateGeometry, MakeTriangleGeometry() );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }

    /** @brief Asks the renderer provider to open a session, which it may refuse. */
    [[nodiscard]] inline FOpenSessionResult RequestSession ( Runtime::FEngineBus &InBus, const FRenderSessionDesc &InDesc )
    {
        auto Opened = InBus.Request( Topics::Renderer::OpenSession, InDesc );
        LUMEN_CHECK_HAS_VALUE( Opened );
        return std::move( *Opened );
    }

    /** @brief Opens a session, and fails the test with the reason when it is refused. */
    [[nodiscard]] inline FRenderSession OpenSession ( Runtime::FEngineBus &InBus, const FRenderSessionDesc &InDesc )
    {
        FOpenSessionResult Opened = RequestSession( InBus, InDesc );
        LUMEN_CHECK_MSG( Opened.HasValue(), Opened ? FString{} : Opened.Error().Message );
        return std::move( *Opened );
    }

    /** @brief Declares the frame events that the engine loop, absent here, would publish. */
    inline void AdvertiseFrames ( Runtime::FEngineBus &InBus )
    {
        InBus.Advertise( Topics::Frame::Update, "Test" );
        InBus.Advertise( Topics::Frame::PreRender, "Test" );
    }

    /** @brief Publishes the events of one frame of the engine loop. */
    inline void PumpFrame ( Runtime::FEngineBus &InBus ) noexcept
    {
        InBus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{ .DeltaSeconds = 1.0 / 60.0 } );
        InBus.Publish( Topics::Frame::PreRender, Runtime::FBusFrameTick{} );
    }

    /** @brief Pumps frames until InCondition holds, for a bounded time. */
    template <typename TCondition>
    [[nodiscard]] Bool PumpUntil ( Runtime::FEngineBus &InBus, const TCondition &InCondition ) noexcept
    {
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + 20.0;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            PumpFrame( InBus );
            if ( InCondition() )
            {
                return true;
            }
            HAL::FPlatformTime::Sleep( 0.002 );
        }
        return false;
    }

} // namespace Tests

} // namespace Lumen
