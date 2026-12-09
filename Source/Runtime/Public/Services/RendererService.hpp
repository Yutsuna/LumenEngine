/**
 * @file RendererService.hpp
 * @brief Renderer frame status and copyable render-session leases.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <RuntimeExport.hpp>
#include <Services/WorldService.hpp>

#include <Maths/Vec.hpp>
#include <Memory/SharedPtr.hpp>
#include <String/StringView.hpp>
#include <Templates/Expected.hpp>

#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>

namespace Lumen
{

namespace Runtime
{

    class FEngineAssetRegistry;
    class FEngineRendererModule;

    namespace Internal
    {
        struct FGeometryLeaseState;
        struct FMaterialLeaseState;
        struct FRenderSessionState;
    } // namespace Internal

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

/**
 * @struct FGeometryDesc
 * @brief Client-authored geometry for Renderer.CreateGeometry; carries no id.
 * @details The engine allocates the identifier and copies these borrowed spans before the
 *          request returns. A successful reply means "validated, copied, lease created" —
 *          not "uploaded": device visibility is guaranteed from the first frame recorded
 *          after the ordered creation is drained on the render thread.
 */
struct RUNTIME_EXPORT FGeometryDesc final
{
    TSpan<const Maths::FVec3f> Positions;
    TSpan<const Maths::FVec3f> Colors{};
    TSpan<const UInt32> Indices;

    /** @return InvalidDesc with the shared span requirements when the shapes are malformed. */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
};

/**
 * @struct FMaterialDesc
 * @brief Client-authored material for Renderer.CreateMaterial.
 * @details The shader name is resolved in the calling module's own scope (a name containing
 *          '/' is fully qualified), exactly like Shader.Load; the resolved name, the shared
 *          immutable shader set and the culling are copied before the request returns.
 */
struct RUNTIME_EXPORT FMaterialDesc final
{
    FStringView Shader;
    ERenderCullMode Cull = ERenderCullMode::Back;

    /** @return InvalidDesc when the shader name is empty or the culling value is undefined. */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
};

/**
 * @class FGeometryHandle
 * @brief Copyable lease on one engine-registered geometry.
 * @details Copying retains the asset; the last release retires it and the provider performs
 *          the costly removal (registry erase, ordered renderer release) on its drain points.
 *          The handle carries no operations and no provider pointer.
 */
class RUNTIME_EXPORT FGeometryHandle final
{
public:

    FGeometryHandle () noexcept = default;
    FGeometryHandle ( const FGeometryHandle &InOther ) noexcept;
    FGeometryHandle ( FGeometryHandle &&InOther ) noexcept;
    FGeometryHandle &operator=( const FGeometryHandle &InOther ) noexcept;
    FGeometryHandle &operator=( FGeometryHandle &&InOther ) noexcept;
    ~FGeometryHandle () noexcept;

    void Reset () noexcept;
    [[nodiscard]] Bool IsValid () const noexcept;
    [[nodiscard]] FRenderGeometryId GetId () const noexcept;

private:

    explicit FGeometryHandle ( TSharedPtr<Runtime::Internal::FGeometryLeaseState> InState ) noexcept;

private:

    TSharedPtr<Runtime::Internal::FGeometryLeaseState> State;
    friend class Runtime::FEngineAssetRegistry;
    friend class Runtime::FEngineRendererModule;
};

/**
 * @class FMaterialHandle
 * @brief Copyable lease on one engine-registered material; same lifetime contract as FGeometryHandle.
 */
class RUNTIME_EXPORT FMaterialHandle final
{
public:

    FMaterialHandle () noexcept = default;
    FMaterialHandle ( const FMaterialHandle &InOther ) noexcept;
    FMaterialHandle ( FMaterialHandle &&InOther ) noexcept;
    FMaterialHandle &operator=( const FMaterialHandle &InOther ) noexcept;
    FMaterialHandle &operator=( FMaterialHandle &&InOther ) noexcept;
    ~FMaterialHandle () noexcept;

    void Reset () noexcept;
    [[nodiscard]] Bool IsValid () const noexcept;
    [[nodiscard]] FRenderMaterialId GetId () const noexcept;

private:

    explicit FMaterialHandle ( TSharedPtr<Runtime::Internal::FMaterialLeaseState> InState ) noexcept;

private:

    TSharedPtr<Runtime::Internal::FMaterialLeaseState> State;
    friend class Runtime::FEngineAssetRegistry;
    friend class Runtime::FEngineRendererModule;
};

using FOpenSessionResult    = TExpected<FRenderSession, FRendererError>;
using FCreateGeometryResult = TExpected<FGeometryHandle, FRendererError>;
using FCreateMaterialResult = TExpected<FMaterialHandle, FRendererError>;
using FResizeResult         = TExpected<void, FRendererError>;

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
         * @brief Request topic creating session-independent geometry; the reply lease keeps it alive.
         * @details Before a session opens, live assets are replayed into the new session; after it
         *          opens, creation is queued as an ordered renderer command. Unregistering is never
         *          offered: releasing the last lease retires the asset.
         */
        inline constexpr Runtime::TBusRequestTopic<FGeometryDesc, FCreateGeometryResult> CreateGeometry{
            .Name = "Renderer.CreateGeometry",
        };

        /**
         * @brief Request topic creating a material from a scoped shader name and authored culling.
         * @details The shader is resolved eagerly in the caller's scope; an unknown program fails
         *          this request naming the scoped key, before any identifier is allocated.
         */
        inline constexpr Runtime::TBusRequestTopic<FMaterialDesc, FCreateMaterialResult> CreateMaterial{
            .Name = "Renderer.CreateMaterial",
        };

        /** @brief Published when a dynamic (post-open) asset creation fails on the render thread. */
        inline constexpr Runtime::TBusEventTopic<FRenderAssetFailure> AssetFailed{
            .Name = "Renderer.AssetFailed",
        };

        /** @brief Request topic for resizing the render session. */
        inline constexpr Runtime::TBusRequestTopic<FRenderExtent3D, FResizeResult> Resize{
            .Name = "Renderer.Resize",
        };

    } // namespace Renderer

} // namespace Topics

} // namespace Lumen
