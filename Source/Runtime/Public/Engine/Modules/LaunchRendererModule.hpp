/**
 * @file LaunchRendererModule.hpp
 * @brief Owns renderer sessions and composes world/window services without exposing RHI types.
 */

#pragma once

#include <RuntimeExport.hpp>

#include <Engine/LaunchEngineModule.hpp>
#include <Execution/RenderSurfaceDesc.hpp>
#include <Services/RenderService.hpp>
#include <Services/WindowService.hpp>

namespace Lumen
{

namespace Launch
{

    /**
     * @class FLaunchRendererModule
     * @brief Backend-neutral renderer provider; shutdown blocks until the render worker is joined.
     */
    class RUNTIME_EXPORT FLaunchRendererModule final : public TModule<FLaunchRendererModule>, public IRenderService
    {
    public:

        struct FDependencies
        {
            TRequiredService<IWorldService> Worlds;
            TObservedService<IWindowService> Window;
        };
        using FProvides = TModuleList<IRenderService>;

        static constexpr ETickPhase TickPhase       = ETickPhase::PreRender;
        static constexpr FStringView CliOptions[]   = { "renderer" };
        static constexpr Float64 JoinWarningSeconds = 0.1;

        FDependencies Deps;

        [[nodiscard]] TLaunchResult<void> Initialize () noexcept;
        ~FLaunchRendererModule () noexcept override;

        void OnBound ( IWindowService &InWindow ) noexcept;
        void OnUnbound ( IWindowService &InWindow ) noexcept;
        void Tick ( Float64 InDeltaSeconds, Float64 InAlpha ) noexcept override;

        [[nodiscard]] TExpected<FRenderSession, ERendererError>
        OpenSession ( const FRenderSessionDesc &InDesc ) noexcept override;
        [[nodiscard]] Maths::FVec2i GetExtent () const noexcept override;
        [[nodiscard]] FStringView GetDeviceDescription () const noexcept override;
        [[nodiscard]] TExpected<void, ERendererError> RequestResize ( Maths::FVec2i InExtent ) noexcept override;
        [[nodiscard]] FStatusEvent &OnStatus () noexcept override;
        [[nodiscard]] FResizeEvent &OnResized () noexcept override;

    private:

        void CloseSession ( Internal::FRenderSessionState &InState ) noexcept;
        void OnWindowResized ( Maths::FVec2i InExtent ) noexcept;

    private:

        FRenderSurfaceDesc Surface;
        FString Backend = "auto";
        TSharedPtr<Internal::FRenderSessionState> ActiveSession;
        FSubscription WindowResizeSubscription;
        FStatusEvent StatusEvents{ 8ULL };
        FResizeEvent ResizeEvents{ 8ULL };

        friend class FRenderSession;
    };

} // namespace Launch

} // namespace Lumen
