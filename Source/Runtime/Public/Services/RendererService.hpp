/**
 * @file RendererService.hpp
 * @brief Renderer frame status and copyable render-session leases.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <RuntimeExport.hpp>
#include <Services/WorldService.hpp>

#include <Memory/SharedPtr.hpp>
#include <Templates/Expected.hpp>

#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>

namespace Lumen
{

namespace Runtime
{

    class FEngineRendererModule;

    namespace Internal
    {
        struct FRenderSessionState;
    }

} // namespace Runtime

/**
 * @enum ERenderReadbackPolicy
 * @brief Selects readback by surface role instead of client-side device probes.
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
    FWorldHandle World;
    TSharedPtr<IRenderFeature> Feature;
    FRenderShaderSet Shaders;
    USize ProxyCapacity            = 256ULL;
    USize AssetCapacity            = 64ULL;
    ERenderReadbackPolicy Readback = ERenderReadbackPolicy::None;
};

/**
 * @class FRenderSession
 * @brief Copyable session lease; the last release asks the provider to close without joining on the caller.
 */
class RUNTIME_EXPORT FRenderSession final
{
public:

    FRenderSession () noexcept = default;
    FRenderSession ( const FRenderSession &InOther ) noexcept;
    FRenderSession ( FRenderSession &&InOther ) noexcept;
    FRenderSession &operator=( const FRenderSession &InOther ) noexcept;
    FRenderSession &operator=( FRenderSession &&InOther ) noexcept;
    ~FRenderSession () noexcept;

    void Reset () noexcept;
    [[nodiscard]] Bool IsActive () const noexcept;

private:

    explicit FRenderSession ( TSharedPtr<Runtime::Internal::FRenderSessionState> InState ) noexcept;

private:

    TSharedPtr<Runtime::Internal::FRenderSessionState> State;
    friend class Runtime::FEngineRendererModule;
};

using FOpenSessionResult      = TExpected<FRenderSession, FRendererError>;
using FRegisterGeometryResult = TExpected<void, FRendererError>;
using FResizeResult           = TExpected<void, FRendererError>;

namespace Topics
{

    namespace Renderer
    {

        /** @brief Published after each render frame completes. */
        inline constexpr Runtime::TBusEventTopic<FRenderFrameStatus> Status{
            .Name = "Renderer.Status",
        };

        /** @brief Request topic for opening a render session. */
        inline constexpr Runtime::TBusRequestTopic<FRenderSessionDesc, FOpenSessionResult> OpenSession{
            .Name = "Renderer.OpenSession",
        };

        /**
         * @brief Request topic for registering geometry with the next render session.
         */
        inline constexpr Runtime::TBusRequestTopic<FRenderGeometryAssetDesc, FRegisterGeometryResult> RegisterGeometry{
            .Name = "Renderer.RegisterGeometry",
        };

        /** @brief Request topic for resizing the render session. */
        inline constexpr Runtime::TBusRequestTopic<FRenderExtent3D, FResizeResult> Resize{
            .Name = "Renderer.Resize",
        };

    } // namespace Renderer

} // namespace Topics

} // namespace Lumen
