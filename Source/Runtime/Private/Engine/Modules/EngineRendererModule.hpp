/**
 * @file EngineRendererModule.hpp
 * @brief Renderer provider implementing sessions, resize and status through service topics.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Engine/Modules/EngineAssetRegistry.hpp>
#include <Engine/Modules/EnginePostFeatureLeaseState.hpp>
#include <Errors/RuntimeError.hpp>

#include <HAL/NativeWindowHandles.hpp>

#include <Maths/Vec.hpp>
#include <Memory/SharedPtr.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Pair.hpp>
#include <Templates/Vector.hpp>

#include <Renderer/Execution/Renderer.hpp>

#include <Services/EnvironmentService.hpp>
#include <Services/RendererService.hpp>
#include <Services/WindowService.hpp>

namespace Lumen
{

namespace Runtime
{

    class FEngineEnvironmentModule;
    class FEngineShaderModule;

    class FEngineRendererModule final : public FEngineModule
    {
    public:

        /**
         * @brief Builds the renderer provider, optionally wired to its two sibling providers.
         * @details The environment provider is pulled at session open (initial render state);
         *          the shader provider supplies the compiled path tracing shader set. Both
         *          pointers are non-owning and may be null in manual compositions: without the
         *          environment provider sessions keep the renderer default daylight, without
         *          the shader provider a path tracing session fails by name at open.
         */
        FEngineRendererModule ( FEngineBus &InBus,
                                const FEngineConfig &InConfig,
                                FEngineEnvironmentModule *InEnvironmentProvider = nullptr,
                                FEngineShaderModule *InShaderProvider           = nullptr ) noexcept;
        ~FEngineRendererModule () noexcept override;

    protected:

        [[nodiscard]] TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        static constexpr Float64 JoinWarningSeconds = 0.1;

        /** @brief Cap of the primitive memoization cache; beyond it, primitives are created uncached. */
        static constexpr USize MaxCachedPrimitives = 256ULL;

        void OnTickPreRender ( const FBusFrameTick &InTick ) noexcept;
        void OnWindowState ( const FNativeWindowHandles &InHandles ) noexcept;
        [[nodiscard]] FRenderTechniqueState OnGetTechnique ( const FBusRequestContext &InContext,
                                                             const FRenderTechniqueQuery &InQuery ) noexcept;
        [[nodiscard]] FSetTechniqueResult OnSetTechnique ( const FBusRequestContext &InContext,
                                                           const FRenderTechniqueRequest &InRequest ) noexcept;
        [[nodiscard]] FRenderSettingsState OnGetSettings ( const FBusRequestContext &InContext,
                                                           const FRenderSettingsQuery &InQuery ) noexcept;
        [[nodiscard]] FSetSettingsResult OnSetSettings ( const FBusRequestContext &InContext,
                                                         const FRenderSettingsPatch &InPatch ) noexcept;
        void OnEnvironmentRenderStateChanged ( const FEnvironmentRenderState &InState ) noexcept;
        [[nodiscard]] FOpenSessionResult OnOpenSession ( const FBusRequestContext &, const FRenderSessionDesc &InDesc ) noexcept;
        /** @brief Gives the renderer of InState the live assets and the environment of its world, then starts it. */
        [[nodiscard]] TExpected<void, FRendererError> StartSession ( Internal::FRenderSessionState &InState,
                                                                     const FRendererDesc &InDesc ) noexcept;
        [[nodiscard]] FCreateGeometryResult OnCreateGeometry ( const FBusRequestContext &, const FGeometryDesc &InDesc ) noexcept;
        [[nodiscard]] FCreateGeometryResult OnCreatePrimitive ( const FBusRequestContext &,
                                                                const FPrimitiveDesc &InDesc ) noexcept;
        void QueueCreatedGeometry ( const FGeometryHandle &InHandle ) noexcept;
        [[nodiscard]] FCreateMaterialResult OnCreateMaterial ( const FBusRequestContext &InContext,
                                                               const FMaterialDesc &InDesc ) noexcept;
        [[nodiscard]] FAddPostFeatureResult OnAddPostFeature ( const FBusRequestContext &,
                                                               const FRenderPostFeatureDesc &InDesc ) noexcept;
        [[nodiscard]] FResizeResult OnRequestResize ( const FBusRequestContext &, const FRenderExtent3D &InExtent ) noexcept;
        [[nodiscard]] FResizeResult FlushPendingResize ( Internal::FRenderSessionState &InState ) noexcept;
        void FlushPendingFrame ( Internal::FRenderSessionState &InState ) const noexcept;
        void PublishStatusIfChanged ( Internal::FRenderSessionState &InState ) noexcept;
        void DrainRetiredAssets () noexcept;
        /** @brief Erases retired post feature registrations and queues their removal while a session is open. */
        void DrainRetiredPostFeatures () noexcept;
        void PublishAssetFailures ( Internal::FRenderSessionState &InState ) noexcept;
        /** @brief Publishes the session's technique state when it differs from the last one published. */
        void PublishTechniqueIfChanged ( Internal::FRenderSessionState &InState, ERenderTechnique InEffective ) noexcept;
        /** @brief Publishes the settings when they differ from the last ones published. */
        void PublishSettingsIfChanged ( const FRenderSettings &InSettings ) noexcept;
        void CloseSession ( Internal::FRenderSessionState &InState ) noexcept;

    private:

        const FEngineConfig &Config;
        FEngineEnvironmentModule *EnvironmentProvider = nullptr;
        FEngineShaderModule *ShaderProvider           = nullptr;
        TOptional<FNativeWindowHandles> NativeWindow;
        FRenderExtent3D Extent;
        TSharedPtr<Internal::FRenderSessionState> ActiveSession;

        /** @brief Settings last published on Renderer.SettingsChanged; empty until a session opens. */
        TOptional<FRenderSettings> PublishedSettings;
        FEngineAssetRegistry AssetRegistry;
        TVector<TPair<FPrimitiveDesc, FGeometryHandle>> PrimitiveCache;

        /** @brief Live post feature registrations, in registration order; replayed into every session opened. */
        TVector<TSharedPtr<Internal::FPostFeatureLeaseState>> PostFeatures;
    };

} // namespace Runtime

} // namespace Lumen
