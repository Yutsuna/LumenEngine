/**
 * @file EnginePlugin.hpp
 * @brief Opt-in engine modules a game links in through its Meson 'Plugins' list.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/Span.hpp>
#include <Memory/UniquePtr.hpp>

#include <Parser/Parser.hpp>

#include <RuntimeExport.hpp>

#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <String/StringView.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @struct FEnginePluginDesc
     * @brief Engine-level module factory composed after the engine providers, before client modules.
     * @details Both views must outlive the registry (string literals).
     */
    struct FEnginePluginDesc final
    {
        FStringView Name;
        FStringView Dependencies{}; /**< Comma-separated plugin names that must start first; may be empty. */

        /** @brief Builds the module, named Name. A null result leaves the plugin out of this composition. */
        TUniquePtr<FEngineModule> ( *Create )( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept = nullptr;
    };

    /**
     * @brief Appends one plugin to the process-wide registry.
     * @details Confined to static initialization or the pre-Start game thread: it is not synchronized.
     *          Every Runtime composes the registry at Start, which validates names and dependencies.
     */
    RUNTIME_EXPORT void RegisterEnginePlugin ( const FEnginePluginDesc &InDesc ) noexcept;

    /** @brief Returns the registered plugins, in registration order. */
    [[nodiscard]] RUNTIME_EXPORT TSpan<const FEnginePluginDesc> GetEnginePlugins () noexcept;

    /** @brief Empties the registry; meant for tests that register their own plugins. */
    RUNTIME_EXPORT void ClearEnginePlugins () noexcept;

    /**
     * @struct FEnginePluginRegistrar
     * @brief Static-initialization registrar, retained by the whole-archive link of the plugin.
     */
    struct RUNTIME_EXPORT FEnginePluginRegistrar final
    {
        explicit FEnginePluginRegistrar ( const FEnginePluginDesc &InDesc ) noexcept;
    };

    /** @brief Default factory: TModule( Bus, Config ) when constructible that way, TModule( Bus ) otherwise. */
    template <typename TModule>
    [[nodiscard]] TUniquePtr<FEngineModule> CreateEnginePlugin ( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept;

    /**
     * @brief Overlays the plugin's PluginConfigs section onto InOutSection (absent keys keep their value).
     * @details The section name matches case-insensitively. Unknown keys inside it are errors;
     *          InOutSection may be partially written when one is reported.
     */
    template <typename TSection>
    [[nodiscard]] TRuntimeResult<void>
    ReadPluginConfig ( const FEngineConfig &InConfig, FStringView InPlugin, TSection &InOutSection ) noexcept;

    /**
     * @class TPluginSettings
     * @brief The settings of one plugin: read while its module is constructed, checked when it starts.
     * @details A constructor cannot fail, and the members of a module are built from its settings: the section is read
     *          here, and OnStartImpl begins with `LUMEN_TRY( Settings.GetStatus() )`.
     */
    template <typename TSection> class TPluginSettings final
    {
    public:

        /** @param InPlugin The name of the plugin, its module's. */
        TPluginSettings ( const FEngineConfig &InConfig, FStringView InPlugin ) noexcept;

        /** @brief Why the section could not be read, when it could not. */
        [[nodiscard]] const TRuntimeResult<void> &GetStatus () const noexcept;

        [[nodiscard]] const TSection &operator*() const noexcept;
        [[nodiscard]] const TSection *operator->() const noexcept;

    private:

        TSection Section;
        TRuntimeResult<void> Status;
    };

} // namespace Runtime

} // namespace Lumen

/**
 * @brief Registers ModuleType as the plugin of the current Meson module (Type 'Plugin').
 * @details Use once, at global scope, in one of the plugin's .cpp files.
 */
#define LUMEN_REGISTER_ENGINE_PLUGIN( ModuleType )                                                                               \
    namespace                                                                                                                    \
    {                                                                                                                            \
        const ::Lumen::Runtime::FEnginePluginRegistrar LumenEnginePluginRegistrar{                                               \
            { .Name         = LUMEN_MODULE_NAME,                                                                                 \
              .Dependencies = LUMEN_PLUGIN_DEPENDENCIES,                                                                         \
              .Create       = &::Lumen::Runtime::CreateEnginePlugin<ModuleType> } };                                             \
    }

#include "Inline/EnginePlugin.inl"
