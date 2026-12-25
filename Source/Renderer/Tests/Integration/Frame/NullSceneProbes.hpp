/**
 * @file NullSceneProbes.hpp
 * @brief Device, session description and frame pump of the tests that run a renderer on the Null device.
 */

#pragma once

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <Device/RHIConformanceDeviceFactory.hpp>
#include <HAL/PlatformTime.hpp>
#include <Memory/SharedPtr.hpp>
#include <Meta/Reflection.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>
#include <Tests/UnitTest.hpp>

#include <format>

namespace Lumen
{

namespace Tests
{

    /** @brief Room for the few records of the scenes these tests publish. */
    inline constexpr FRenderSnapshotCapacities SmallSceneCapacities{
        .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 8ULL, .LightCapacity = 8ULL };

    /** @brief Creates a Null device, behind the RHI validation layer when asked. */
    [[nodiscard]] inline TSharedRef<RHI::IRHIDevice> MakeNullDevice ( const Bool bInValidation = false )
    {
        const auto Created = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice( bInValidation );
        LUMEN_CHECK_HAS_VALUE( Created );
        return *Created;
    }

    /** @brief Forward program of the Null device, which reads no bytecode: one byte per stage. */
    [[nodiscard]] inline FRenderShaderSet MakeNullShaders () noexcept
    {
        return FRenderShaderSet{ .VertexBytecode   = { Byte{ 1U } },
                                 .PixelBytecode    = { Byte{ 1U } },
                                 .VertexEntryPoint = "main",
                                 .PixelEntryPoint  = "main",
                                 .Format           = ERenderShaderFormat::Null };
    }

    /** @brief Description of a session that draws InStream into a square image of InSide pixels. */
    [[nodiscard]] inline FRendererDesc MakeNullDesc ( FRenderSnapshotStream &InStream, const UInt32 InSide = 64U )
    {
        FRendererDesc Desc;
        Desc.SnapshotStream  = &InStream;
        Desc.Extent          = { InSide, InSide, 1U };
        Desc.Backend         = ERendererBackend::Null;
        Desc.CommandCapacity = 64ULL;
        Desc.ProxyCapacity   = 32ULL;
        Desc.AssetCapacity   = 8ULL;
        return Desc;
    }

    /** @brief Requests one frame, again as long as the command queue is full. */
    inline void RequestFrame ( FRenderer &InRenderer, const UInt64 InFrameIndex = 1ULL )
    {
        const Float64 Deadline                  = HAL::FPlatformTime::Seconds() + 5.0;
        TExpected<void, FRendererError> Request = InRenderer.RequestRender( InFrameIndex );
        while ( not Request and Request.Error().Code == ERendererError::QueueFull and HAL::FPlatformTime::Seconds() < Deadline )
        {
            HAL::FPlatformTime::Sleep( 0.001 );
            Request = InRenderer.RequestRender( InFrameIndex );
        }
        LUMEN_CHECK_MSG( Request.HasValue(), Request ? FString{} : Request.Error().Message );
    }

    /**
     * @brief Waits until the published status satisfies InIsReached; fails the test with that status after a few seconds.
     * @tparam TIsReached Callable that takes the frame status and returns a Bool.
     */
    template <typename TIsReached> void WaitForStatus ( FRenderer &InRenderer, const TIsReached &InIsReached )
    {
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + 5.0;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            InRenderer.SwapStatusBuffers();
            if ( InIsReached( InRenderer.GetStatus() ) )
            {
                return;
            }
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        const FRenderFrameStatus &Status = InRenderer.GetStatus();
        LUMEN_CHECK_MSG( false,
                         std::format( "The renderer stopped at frame {}, timeline {}, with the result {}.",
                                      Status.LastConsumedFrame, Status.LastSubmittedTimeline, Meta::EnumName( Status.Result ) ) );
    }

    /** @brief Waits until a frame was submitted, or failed: the status then tells which. */
    inline void WaitForFrame ( FRenderer &InRenderer, const UInt64 InFrameIndex = 1ULL )
    {
        WaitForStatus( InRenderer, [InFrameIndex] ( const FRenderFrameStatus &InStatus ) noexcept -> Bool
        {
            return ( InStatus.LastConsumedFrame >= InFrameIndex and InStatus.LastSubmittedTimeline > 0ULL ) or
                   InStatus.Result == ERenderFrameResult::RHIError or InStatus.Result == ERenderFrameResult::GraphError or
                   InStatus.Result == ERenderFrameResult::CapacityExceeded or InStatus.Result == ERenderFrameResult::DeviceLost;
        } );
    }

    /** @brief Requests a frame and waits for it. */
    inline void RenderFrame ( FRenderer &InRenderer, const UInt64 InFrameIndex )
    {
        RequestFrame( InRenderer, InFrameIndex );
        WaitForFrame( InRenderer, InFrameIndex );
    }

} // namespace Tests

} // namespace Lumen
