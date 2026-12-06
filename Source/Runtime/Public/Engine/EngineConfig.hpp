/**
 * @file EngineConfig.hpp
 * @brief Global engine configuration consumed directly by Runtime.
 */

#pragma once

#include <HAL/PlatformTime.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <RuntimeExport.hpp>
#include <String/String.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @struct FRenderingConfig
     * @brief Rendering and presentation settings.
     */
    struct FRenderingConfig final
    {
        ERendererBackend Backend = ERendererBackend::Auto;

        Bool bVSync         = true;
        Bool bFullscreen    = false;
        UInt32 WindowWidth  = 1920U;
        UInt32 WindowHeight = 1080U;
        UInt32 MaxFrameRate = 60U;
        UInt32 RefreshRate  = 0U;

        UInt8 MSAA       = 4U;
        Bool bHDR        = false;
        Bool bRayTracing = false;

        FString AdapterName;
    };

    /**
     * @struct FWindowConfig
     * @brief Native window settings.
     */
    struct FWindowConfig final
    {
        FString Title   = "Lumen Engine";
        Int32 PosX      = -1;
        Int32 PosY      = -1;
        Bool bResizable = true;
        Bool bDecorated = true;
    };

    /**
     * @struct FInputConfig
     * @brief Input settings.
     */
    struct FInputConfig final
    {
        Float32 MouseSensitivity = 1.0F;
    };

    /**
     * @struct FRuntimeConfig
     * @brief Execution, threading and diagnostic settings.
     */
    struct FRuntimeConfig final
    {
        enum class EThreading : UInt8
        {
            Single,
            Multi,
            Auto,
        };

        EThreading ThreadingMode = EThreading::Auto;
        UInt32 WorkerThreads     = 0U;
        Bool bEnableProfiler     = false;
        Bool bEnableHotReload    = true;
        FString LogFile          = "STDERR";
        Bool bHeadless           = false;
        UInt64 MaxFrames         = 0ULL;
        Float64 FixedStep        = HAL::FGenericPlatformTime::DefaultTickRate;
        Float64 MaxFrameTime     = HAL::FGenericPlatformTime::MaxTickRate;
    };

    /**
     * @struct FEngineConfig
     * @brief Single configuration object produced by Launch and consumed unchanged by Runtime.
     */
    struct RUNTIME_EXPORT FEngineConfig final
    {
        FRenderingConfig RenderingConfig;
        FWindowConfig WindowConfig;
        FInputConfig InputConfig;
        FRuntimeConfig RuntimeConfig;
    };

} // namespace Runtime

} // namespace Lumen
