/**
 * @file EngineConfig.hpp
 * @brief Global engine configuration consumed directly by Runtime.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Generic/GenericApplicationInput.hpp>

#include <HAL/PlatformTime.hpp>
#include <Parser/ParserValue.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <RuntimeExport.hpp>
#include <String/String.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @enum ERenderReadbackPolicy
 * @brief Selects readback by surface role instead of client-side device probes.
 */
enum class ERenderReadbackPolicy : UInt8
{
    None,
    WhenHeadless,
};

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

        /** @brief Settings a session starts with when it names none (`FRenderSessionDesc::Settings`). */
        FRenderSettings Settings{};

        ERenderReadbackPolicy Readback = ERenderReadbackPolicy::WhenHeadless;

        /** @brief Live CPU asset capacity of the global registry, enforced at session open. */
        USize AssetCapacity = 64ULL;

        /**
         * @brief Whether a session may switch technique while running (`FRenderSessionDesc::AllowedTechniques`).
         * @details Off keeps every session on its starting technique and spares the CPU geometry copies
         *          that path tracing needs to be switched to later.
         */
        Bool bAllowLiveTechniqueSwitch = true;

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
     * @struct FInputAxisBindingOverride
     * @brief Complete replacement direction bindings for one named axis action.
     * @details Entries (not a map) so the reflected configuration parser can carry them; the
     *          provider looks them up by action name at registration time (a cold path).
     */
    struct FInputAxisBindingOverride final
    {
        FString Name;
        TVector<EKeys::Type> Left;
        TVector<EKeys::Type> Right;
        TVector<EKeys::Type> Up;
        TVector<EKeys::Type> Down;
    };

    /**
     * @struct FInputButtonBindingOverride
     * @brief Complete replacement key set for one named button action.
     */
    struct FInputButtonBindingOverride final
    {
        FString Name;
        TVector<EKeys::Type> Keys;
    };

    /**
     * @struct FInputConfig
     * @brief Input settings.
     */
    struct FInputConfig final
    {
        Float32 MouseSensitivity = 1.0F;
        TVector<FInputAxisBindingOverride> AxisOverrides;
        TVector<FInputButtonBindingOverride> ButtonOverrides;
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
     * @struct FDebugConfig
     * @brief Debug statistics settings (Services/DebugService.hpp).
     */
    struct FDebugConfig final
    {
        Float64 SamplePeriod = 0.25; /**< Seconds each average covers, positive and finite. */
        UInt32 DisplayLevel  = 0U;   /**< Initial Debug.DisplayInfo level, 0 (hidden) to MaxDebugDisplayLevel. */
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
        FDebugConfig DebugConfig;

        /**
         * @brief One untyped section per plugin ("PluginConfigs.<Plugin>.<Field>"), read by the plugin itself.
         * @details Kept as parsed so Runtime needs no plugin type (see ReadPluginConfig).
         */
        Parser::FParserValue PluginConfigs;
    };

} // namespace Runtime

} // namespace Lumen
