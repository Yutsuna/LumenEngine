/**
 * @file LaunchWindowModule.hpp
 * @brief Owns a native window behind the renderer-neutral IWindowService contract.
 */

#pragma once

#include <RuntimeExport.hpp>

#include <Engine/LaunchEngineModule.hpp>
#include <Engine/Modules/LaunchApplicationModule.hpp>
#include <Services/WindowService.hpp>

namespace Lumen
{

namespace Launch
{

    /**
     * @class FLaunchWindowModule
     * @brief Owns the native window and unregisters its internal sink before releasing it.
     */
    class RUNTIME_EXPORT FLaunchWindowModule final : public TModule<FLaunchWindowModule>,
                                                     public IWindowService,
                                                     public IWindowEventSink
    {
    public:

        struct FDependencies
        {
            TRequiredService<FLaunchApplicationModule> Application;
        };
        using FProvides = TModuleList<IWindowService>;

        FDependencies Deps;

        [[nodiscard]] static Bool IsEnabled ( const FLaunchEngineConfig &InConfig ) noexcept;
        [[nodiscard]] TLaunchResult<void> Initialize () noexcept;
        ~FLaunchWindowModule () noexcept override;

        [[nodiscard]] Maths::FVec2i GetExtent () const noexcept override;
        [[nodiscard]] TOptional<FNativeWindowHandles> GetNativeHandles () const noexcept override;
        void SetTitle ( FStringView InTitle ) noexcept override;
        [[nodiscard]] FResizeEvent &OnResized () noexcept override;

        void OnWindowResized ( const FGenericWindow &InWindow ) noexcept override;

    private:

        TSharedPtr<FGenericWindow> Window;
        FSubscription WindowEventSubscription;
        FResizeEvent Resized{ 8ULL };
    };

} // namespace Launch

} // namespace Lumen
