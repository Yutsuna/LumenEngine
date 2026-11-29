/**
 * @file Module.hpp
 * @brief Lumina application module acting as a thin service composition root.
 */

#pragma once

#include <Engine/LaunchEngineModule.hpp>
#include <Memory/UniquePtr.hpp>
#include <Services/InputService.hpp>
#include <Services/RenderService.hpp>
#include <Services/WindowService.hpp>
#include <Services/WorldService.hpp>

namespace Lumen
{

class AOrbitCameraActor;
class FLuminaOrbitInputSubscriber;
class FLuminaRenderEventsSubscriber;
class FLuminaRenderSession;
class FLuminaWindowTitle;

/**
 * @class FLuminaModule
 * @brief Wires the orbital camera actor, subscribers and render session together.
 */
class FLuminaModule final : public Launch::TModule<FLuminaModule>
{
public:

    struct FDependencies
    {
        Launch::TRequiredService<Launch::IWorldService> Worlds;
        Launch::TRequiredService<Launch::IRenderService> Renderer;
        Launch::TObservedService<Launch::IInputService> Input;
        Launch::TOptionalService<Launch::IWindowService> Window;
    };

    FDependencies Deps;

    ~FLuminaModule () noexcept override;

    [[nodiscard]] Launch::TLaunchResult<void> Initialize () noexcept;

    void OnBound ( Launch::IInputService &InInput ) noexcept;
    void OnUnbound ( Launch::IInputService &InInput ) noexcept;

private:

    [[nodiscard]] Launch::TLaunchResult<void> CreateWorld () noexcept;
    [[nodiscard]] Launch::TLaunchResult<Float32> GetInitialAspectRatio () const noexcept;
    [[nodiscard]] Launch::TLaunchResult<void> CreateActors () noexcept;
    [[nodiscard]] Launch::TLaunchResult<void> CreatePresentation () noexcept;
    [[nodiscard]] Launch::TLaunchResult<void> OpenRenderSession () noexcept;
    [[nodiscard]] Launch::TLaunchResult<void> CreateSubscribers () noexcept;

private:

    Launch::FWorldHandle World;
    AOrbitCameraActor *Camera = nullptr;
    TUniquePtr<FLuminaWindowTitle> Title;
    TUniquePtr<FLuminaRenderSession> RenderSession;
    TUniquePtr<FLuminaRenderEventsSubscriber> RenderSubscriber;
    TUniquePtr<FLuminaOrbitInputSubscriber> InputSubscriber;
};

} // namespace Lumen
