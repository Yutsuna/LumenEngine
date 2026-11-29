/**
 * @file RenderService.hpp
 * @brief Game-thread render sessions, status events and resize control.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <Delegates/MulticastDelegate.hpp>
#include <Execution/RenderFeature.hpp>
#include <Execution/RenderFrameTypes.hpp>
#include <Maths/Vec.hpp>
#include <RuntimeExport.hpp>
#include <Services/WorldService.hpp>

namespace Lumen
{

namespace Launch
{

    class FLaunchRendererModule;

    namespace Internal
    {
        struct FRenderSessionState;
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

        friend class FLaunchRendererModule;
    };

    /**
     * @class IRenderService
     * @brief Owns render sessions and publishes only game-thread callbacks.
     */
    class RUNTIME_EXPORT IRenderService
    {
    public:

        using FStatusEvent = TMulticastDelegate<const FRenderFrameStatus &>;
        using FResizeEvent = TMulticastDelegate<Maths::FVec2i>;

        virtual ~IRenderService () noexcept = default;

    public:

        [[nodiscard]] virtual TExpected<FRenderSession, ERendererError>
        OpenSession ( const FRenderSessionDesc &InDesc ) noexcept                                               = 0;
        [[nodiscard]] virtual Maths::FVec2i GetExtent () const noexcept                                         = 0;
        [[nodiscard]] virtual FStringView GetDeviceDescription () const noexcept                                = 0;
        [[nodiscard]] virtual TExpected<void, ERendererError> RequestResize ( Maths::FVec2i InExtent ) noexcept = 0;
        [[nodiscard]] virtual FStatusEvent &OnStatus () noexcept                                                = 0;
        [[nodiscard]] virtual FResizeEvent &OnResized () noexcept                                               = 0;
    };

} // namespace Launch

} // namespace Lumen
