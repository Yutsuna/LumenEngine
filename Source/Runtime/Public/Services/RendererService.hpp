/**
 * @file RendererService.hpp
 * @brief Renderer service contract as topics: retained state, status events, typed session/resize requests.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <Maths/Vec.hpp>
#include <Memory/SharedPtr.hpp>
#include <String/String.hpp>
#include <Templates/Expected.hpp>

#include <Engine/EngineBus.hpp>
#include <Services/WorldService.hpp>

#include <Execution/RenderFeature.hpp>
#include <Execution/RenderFrameTypes.hpp>

#include <RuntimeExport.hpp>

namespace Lumen
{

namespace Internal
{
    struct FRenderSessionState;
}

namespace Runtime
{
    class FEngineRendererModule;
}

/**
 * @enum ERenderReadbackPolicy
 * @brief Selects readback by surface role instead of client-side device capability probes.
 */
enum class ERenderReadbackPolicy : UInt8
{
    None,
    WhenHeadless,
};

/**
 * @struct FRenderSessionDesc
 * @brief Inputs for one renderer session sharing its source world's lifetime.
 *        Passed by const reference to the responder: pointers/views inside are valid only for the
 *        duration of the call; the responder copies the feature and the world lease it needs.
 */
struct RUNTIME_EXPORT FRenderSessionDesc
{
    const FWorldHandle *World = nullptr;
    TSharedPtr<IRenderFeature> Feature;
    ERenderReadbackPolicy Readback = ERenderReadbackPolicy::None;
};

/**
 * @class FRenderSession
 * @brief Move-only session handle; reset joins the render thread before releasing its world lease.
 */
class RUNTIME_EXPORT FRenderSession final : public FNonCopyable
{
public:

    FRenderSession () noexcept = default;
    FRenderSession ( FRenderSession &&InOther ) noexcept;
    FRenderSession &operator=( FRenderSession &&InOther ) noexcept;
    ~FRenderSession () noexcept;

public:

    void Reset () noexcept;
    [[nodiscard]] Bool IsActive () const noexcept;

private:

    explicit FRenderSession ( TSharedPtr<Internal::FRenderSessionState> InState ) noexcept;

private:

    TSharedPtr<Internal::FRenderSessionState> State;

    friend class Runtime::FEngineRendererModule;
};

/**
 * @struct FRendererState
 * @brief Retained device model; replaces GetExtent()/GetDeviceDescription(). Every resize is a new value.
 */
struct FRendererState
{
    Maths::FVec2i Extent{};
    FString DeviceDescription;
    FString Backend;
};

/** @brief Domain results carried as TReply: transport failures are EBusError, domain failures stay here. */
using FOpenSessionResult = TExpected<FRenderSession, ERendererError>;
using FResizeResult      = TExpected<void, ERendererError>;

namespace Topics
{

    /**
     * @namespace Renderer
     * @brief Renderer service topics. State is Latest (replayed to late subscribers, withdrawn on shutdown);
     *        Status is a per-frame event; OpenSession/Resize have exactly one responder, checked by Validate().
     */
    namespace Renderer
    {

        inline constexpr Runtime::TBusTopic<FRendererState> State{ .Name      = "Renderer.State",
                                                                   .Retention = Runtime::EBusTopicRetention::Latest };

        inline constexpr Runtime::TBusTopic<FRenderFrameStatus> Status{ .Name = "Renderer.Status" };

        inline constexpr Runtime::TBusRequestTopic<FRenderSessionDesc, FOpenSessionResult> OpenSession{
            .Name = "Renderer.OpenSession" };

        inline constexpr Runtime::TBusRequestTopic<Maths::FVec2i, FResizeResult> Resize{ .Name = "Renderer.Resize" };

    } // namespace Renderer

} // namespace Topics

} // namespace Lumen
