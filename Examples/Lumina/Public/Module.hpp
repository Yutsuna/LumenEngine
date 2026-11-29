/**
 * @file Module.hpp
 * @brief Single Lumina application module composed only from service contracts.
 */

#pragma once

#include <Camera/OrbitController.hpp>
#include <Engine/LaunchEngineModule.hpp>
#include <Services/InputService.hpp>
#include <Services/RenderService.hpp>
#include <Services/WindowService.hpp>
#include <Services/WorldService.hpp>

namespace Lumen
{

/**
 * @class FLuminaModule
 * @brief Creates the orbital world and path-tracing session, without owning a frame hook.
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

    [[nodiscard]] Launch::TLaunchResult<void> Initialize () noexcept;

    void OnBound ( Launch::IInputService &InInput ) noexcept;
    void OnUnbound ( Launch::IInputService &InInput ) noexcept;

private:

    void OnMouseDown ( EMouseButton::Type InButton ) noexcept;
    void OnMouseUp ( EMouseButton::Type InButton ) noexcept;
    void OnMouseDoubleClick ( EMouseButton::Type InButton ) noexcept;
    void OnMouseMove ( Int32 InX, Int32 InY ) noexcept;
    void OnMouseWheel ( Int32 InDelta ) noexcept;
    void OnKeyDown ( EKeys::Type InKey, Bool bIsRepeated ) noexcept;
    void OnRenderStatus ( const FRenderFrameStatus &InStatus ) noexcept;
    void OnRenderResized ( Maths::FVec2i InExtent ) noexcept;
    void UpdateWindowTitle ( UInt64 InSampleCount ) noexcept;

private:

    FOrbitController Orbit;
    Launch::FWorldHandle World;
    Launch::FRenderSession Session;
    FSubscription StatusSubscription;
    FSubscription ResizeSubscription;
    TArray<FSubscription, 6ULL> InputSubscriptions;
    TOptional<UInt64> LastTitleSampleCount;
    Int32 LastMouseX = 0;
    Int32 LastMouseY = 0;
    Bool bDragging   = false;
};

} // namespace Lumen
