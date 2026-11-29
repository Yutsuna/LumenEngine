/**
 * @file PluginHost.hpp
 * @brief Versioned dynamic-module loading with stable metadata and quiescent unloading.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <HAL/PlatformDynamicLibrary.hpp>
#include <Launch/ModuleManager.hpp>
#include <LaunchExport.hpp>
#include <Plugins/PluginManifest.hpp>
#include <Plugins/StableStringArena.hpp>

namespace Lumen
{
namespace Launch
{

    /**
     * @class FPluginHost
     * @brief Loads same-toolchain plugin manifests and unloads only after module quiescence.
     */
    class LAUNCH_EXPORT FPluginHost final : public FNonCopyable
    {
    public:

        explicit FPluginHost ( FModuleManager &InModules ) noexcept;
        ~FPluginHost () noexcept;

        [[nodiscard]] TLaunchResult<void> Load ( FStringView InPath ) noexcept;
        [[nodiscard]] TLaunchResult<void> Unload ( FStringView InName ) noexcept;
        void Shutdown () noexcept;
        [[nodiscard]] Bool IsLoaded ( FStringView InName ) const noexcept;
        [[nodiscard]] USize Num () const noexcept;

    private:

        struct FDescriptorStorage;
        struct FPluginRecord;

        [[nodiscard]] TLaunchResult<TUniquePtr<FDescriptorStorage>> CopyDescriptor ( const FModuleDescriptor &InSource ) noexcept;
        [[nodiscard]] TVector<FModuleDep> CopyDependencies ( TSpan<const FModuleDep> InSource ) noexcept;
        [[nodiscard]] FStringView Intern ( const AnsiChar *InText ) noexcept;
        [[nodiscard]] TUnexpected<FLaunchError> Failure ( ELaunchErrorCode InCode, FStringView InMessage ) noexcept;

    private:

        FModuleManager &Modules;
        FStableStringArena Strings;
        TVector<TUniquePtr<FPluginRecord>> Plugins;
    };

} // namespace Launch
} // namespace Lumen
