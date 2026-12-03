/**
 * @file LaunchEngineConfig.hpp
 * @brief Lumen Engine Configuration.
 */

#pragma once

#include <Launch/LaunchError.hpp>
#include <LaunchExport.hpp>

#include <Filesystem/Path.hpp>

namespace Lumen
{

namespace Launch
{

    /**
     * @struct FRenderingConfig
     * @brief Renderer Module Config
     */
    struct FLaunchRenderingConfig final
    {
        enum class ERenderingBackend : UInt8
        {
            Vulkan,
            OpenGL,
            Unknown,
        };

        ERenderingBackend Backend = ERenderingBackend::Unknown;

        Bool bVSync         = true;  /**< Whether to use vertical sync. */
        Bool bFullscreen    = false; /**< Whether to use fullscreen mode. */
        UInt32 WindowWidth  = 1920;  /**< Width of the window. */
        UInt32 WindowHeight = 1080;  /**< Height of the window. */
        UInt32 MaxFrameRate = 60;    /**< Maximum frame rate. 0 = unlimited */
        UInt32 RefreshRate  = 0;     /**< Refresh rate of the window. 0 = auto */

        UInt8 MSAA       = 4;     /**< Number of samples per pixel for MSAA. 0 = none */
        Bool bHDR        = false; /**< Whether to use HDR mode. */
        Bool bRayTracing = false; /**< Whether to use ray tracing. */

        FString AdapterName; /**< Name of the adapter to use. "" = auto */
    };

    /**
     * @struct FLaunchWindowConfig
     * @brief Configuration for the launch window.
     */
    struct FLaunchWindowConfig final
    {
        FString Title   = "Lumen Engine"; /**< Title of the window. */
        Int32 PosX      = -1;             /**< X position of the window. -1 = centered */
        Int32 PosY      = -1;             /**< Y position of the window. -1 = centered */
        Bool bResizable = true;           /**< Whether the window is resizable. */
        Bool bDecorated = true;           /**< Whether the window is decorated. */
    };

    /**
     * @struct FLaunchInputConfig
     * @brief Configuration for the launch input.
     */
    struct FLaunchInputConfig final
    {
        Float32 MouseSensitivity = 1.F;
    };

    /**
     * @struct FLaunchRuntimeConfig
     * @brief Configuration for the launch runtime.
     */
    struct FLaunchRuntimeConfig final
    {
        enum class EThreading : UInt8
        {
            Single,
            Multi,
            Auto,
        };
        EThreading ThreadingMode = EThreading::Auto;

        UInt32 WorkerThreads = 0;

        Bool bEnableProfiler  = false;
        Bool bEnableHotReload = true;

        FString LogFile = "STDERR"; /**< Log file to use. "STDERR" = stderr, "STDOUT" = stdout, "" = none */
    };

    /**
     * @struct FLaunchEngineConfig
     * @brief Configuration for the launch engine.
     */
    struct LAUNCH_EXPORT FLaunchEngineConfig
    {
        FLaunchWindowConfig WindowConfig;
        FLaunchInputConfig InputConfig;
        FLaunchRuntimeConfig RuntimeConfig;

        /** @brief Return the default configuration */
        static FLaunchEngineConfig Default () noexcept;

        /**
         * @brief Parse the configuration from a File.
         *
         * NOTE: Supported extensions: [ TODO ]
         */
        static TLaunchResult<FLaunchEngineConfig> FromFile ( const Filesystem::FPath &FilePath ) noexcept;

        /**
         * @brief Parse the configuration from the command line.
         *
         * NOTE: For schema of parameters: see --help
         */
        static TLaunchResult<FLaunchEngineConfig> FromCommandLine ( Int32 Argc, const AnsiChar *Argv[] ) noexcept;

    private:

        FLaunchEngineConfig () noexcept  = default;
        ~FLaunchEngineConfig () noexcept = default;
    };

} // namespace Launch

} // namespace Lumen
