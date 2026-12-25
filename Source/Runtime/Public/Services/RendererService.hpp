/**
 * @file RendererService.hpp
 * @brief Renderer frame status and copyable render-session leases.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <RuntimeExport.hpp>
#include <Services/RendererAssetHandles.hpp>
#include <Services/WorldService.hpp>

#include <Maths/Vec.hpp>
#include <Memory/SharedPtr.hpp>
#include <Parser/ParserPatch.hpp>
#include <String/StringView.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {
        struct FRenderSessionState;
        struct FPostFeatureLeaseState;
    } // namespace Internal

} // namespace Runtime

/**
 * @class FRenderPostFeatureHandle
 * @brief Copyable lease on one registered post feature; the last release removes it from the frame.
 * @details Registered post features outlive render sessions: each session opened afterwards starts with them,
 *          and the renderer initializes them again on the new device. The handle carries no operations.
 */
class RUNTIME_EXPORT FRenderPostFeatureHandle final
{
public:

    FRenderPostFeatureHandle () noexcept = default;
    FRenderPostFeatureHandle ( const FRenderPostFeatureHandle &InOther ) noexcept;
    FRenderPostFeatureHandle ( FRenderPostFeatureHandle &&InOther ) noexcept;
    FRenderPostFeatureHandle &operator=( const FRenderPostFeatureHandle &InOther ) noexcept;
    FRenderPostFeatureHandle &operator=( FRenderPostFeatureHandle &&InOther ) noexcept;
    ~FRenderPostFeatureHandle () noexcept;

    void Reset () noexcept;
    [[nodiscard]] Bool IsValid () const noexcept;
    [[nodiscard]] FStringView GetName () const noexcept;

private:

    explicit FRenderPostFeatureHandle ( TSharedPtr<Runtime::Internal::FPostFeatureLeaseState> InState ) noexcept;

private:

    TSharedPtr<Runtime::Internal::FPostFeatureLeaseState> State;
    friend class Runtime::FEngineRendererModule;
};

/**
 * @struct FRenderSessionDesc
 * @brief Inputs for one renderer session sharing its source world's lifetime.
 * @details Proxy capacity derives from the world's mesh capacity and asset capacity and readback
 *          policy come from FRenderingConfig: a session descriptor carries no capacities.
 */
struct RUNTIME_EXPORT FRenderSessionDesc
{
    FWorldHandle World;
    TSharedPtr<IRenderFeature> Feature{};
    ERenderTechnique Technique = ERenderTechnique::Raster;

    /** Settings the session starts with, whole; empty = the configured ones (`FRenderingConfig::Settings`). */
    TOptional<FRenderSettings> Settings{};

    /**
     * Techniques the session may switch to while it runs (`Renderer.SetTechnique`); `Technique` is always
     * allowed, so the default keeps the session on it. Honored only while
     * `FRenderingConfig::bAllowLiveTechniqueSwitch` is set. Allowing path tracing makes the open resolve
     * the path tracing shader set (failing by name without it) and keeps CPU copies of the geometry.
     */
    ERenderTechniqueMask AllowedTechniques = ERenderTechniqueMask::None;

    /** @return InvalidDesc when the technique or the allowed mask is undefined or a setting leaves its range. */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
};

/**
 * @struct FRenderPostFeatureDesc
 * @brief Payload of Renderer.AddPostFeature: a feature recorded after every frame's main content.
 * @details Native-only (the feature is a C++ object). Names are unique among live post features; equal orders
 *          keep registration order.
 */
struct RUNTIME_EXPORT FRenderPostFeatureDesc final
{
    FString Name;
    Int32 Order = 0;
    TSharedPtr<IRenderFeature> Feature{};

    /** @return InvalidDesc for an empty name or a null feature. */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
};

/**
 * @struct FRenderTechniqueRequest
 * @brief Payload of Renderer.SetTechnique: the technique to run, with the settings of the session.
 */
struct RUNTIME_EXPORT FRenderTechniqueRequest final
{
    ERenderTechnique Technique = ERenderTechnique::Raster;
};

/**
 * @struct FRenderTechniqueState
 * @brief Payload of Renderer.TechniqueChanged: the technique in effect and what the session allows.
 * @details The technique is the render thread's (`FRenderFrameStatus::Technique`), so it lags a request by
 *          a frame. With no session open only `bSessionOpen` (false) is meaningful.
 */
struct RUNTIME_EXPORT FRenderTechniqueState final
{
    Bool bSessionOpen          = false;
    ERenderTechnique Technique = ERenderTechnique::Raster;
    Bool bAllowsRaster         = false;
    Bool bAllowsPathTracing    = false;

    /** @return Whether the open session may run InTechnique. */
    [[nodiscard]] constexpr Bool Allows ( const ERenderTechnique InTechnique ) const noexcept
    {
        return bSessionOpen and ( InTechnique == ERenderTechnique::Raster ? bAllowsRaster : bAllowsPathTracing );
    }

    friend constexpr Bool operator==( const FRenderTechniqueState &, const FRenderTechniqueState & ) noexcept = default;
};

/**
 * @struct FRenderTechniqueQuery
 * @brief Payload of Renderer.GetTechnique.
 */
struct FRenderTechniqueQuery final
{
    /* */
};

/**
 * @struct FRenderSettingsQuery
 * @brief Payload of Renderer.GetSettings.
 */
struct FRenderSettingsQuery final
{
    /* */
};

/**
 * @struct FRenderSettingsState
 * @brief What Renderer.GetSettings answers: the requested settings, and what the renderer applies of them.
 */
struct FRenderSettingsState final : FRenderSettings
{
    /**
     * Anti-aliasing of the last rendered image: AntiAliasing.Method where the technique can apply it, else None. It lags a
     * change by a frame, is None before the first one, and SetSettings ignores it.
     */
    EAntiAliasingMethod ActiveAntiAliasing = EAntiAliasingMethod::None;

    friend constexpr Bool operator==( const FRenderSettingsState &, const FRenderSettingsState & ) noexcept = default;
};

/**
 * Payload of Renderer.SetSettings: only the settings it names change. It is read against what GetSettings answers, so that
 * the whole of an answer can be given back.
 */
using FRenderSettingsPatch = Parser::TPatch<FRenderSettingsState>;

using FSetTechniqueResult = TExpected<FRenderTechniqueState, FRendererError>;
using FSetSettingsResult  = TExpected<FRenderSettings, FRendererError>;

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
 *          request returns. A successful reply means "validated, copied, lease created";
 *          not "uploaded": device visibility is guaranteed from the first frame recorded
 *          after the ordered creation is drained on the render thread. Normals is optional:
 *          empty means no authored normals (the path tracing pass derives face normals);
 *          otherwise one finite, non-degenerate normal per position, validated through the
 *          shared `FRenderGeometrySpans` core and copied into the lease state.
 */
struct RUNTIME_EXPORT FGeometryDesc final
{
    TSpan<const Maths::FVec3f> Positions;
    TSpan<const Maths::FVec3f> Colors{};
    TSpan<const Maths::FVec3f> Normals{};
    TSpan<const UInt32> Indices;

    /** @return InvalidDesc with the shared span requirements when the shapes are malformed. */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
};

/**
 * @enum EPrimitiveShape
 * @brief Procedural geometry kinds the engine generates on request.
 */
enum class EPrimitiveShape : UInt8
{
    Plane,
    Box,
    Sphere,
    Cylinder,
};

/**
 * @struct FPrimitiveDesc
 * @brief Engine-generated primitive: a shape and its bounding-box dimensions.
 * @details The generated geometry is centred on the origin (the plane lies in the XZ
 *          plane, its Size.Y is ignored) with smoothed normals where the shape is round
 *          and counter-clockwise winding seen from outside. Identical descriptors are
 *          memoized by the renderer provider: a repeated request returns the same lease
 *          without consuming a registry identifier.
 */
struct RUNTIME_EXPORT FPrimitiveDesc final
{
    EPrimitiveShape Shape = EPrimitiveShape::Sphere;
    Maths::FVec3f Size    = { 1.0F, 1.0F, 1.0F }; /**< Bounding box dimensions. */

    /** @return InvalidDesc when the shape is undefined or a dimension is non-finite, negative, zero for its shape, or above the
     * supported bound. */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
};

/**
 * @struct FMaterialDesc
 * @brief Client-authored material for Renderer.CreateMaterial.
 * @details Strict XOR: exactly one of `Shader` and `Surface` is authored. A shader name is resolved
 *          in the calling module's own scope (a name containing '/' is fully qualified), exactly
 *          like Shader.Load; the resolved name, shared immutable shader set and culling are copied
 *          before the request returns. A data-only surface needs no shader service at all: it is
 *          consumed by the path tracing pass and falls back to the default raster pipeline.
 */
struct RUNTIME_EXPORT FMaterialDesc final
{
    FStringView Shader;
    TOptional<FSurfaceDesc> Surface{};
    ERenderCullMode Cull = ERenderCullMode::Back;

    /** @return InvalidDesc when the shader/surface XOR is violated, a surface is invalid or culling is undefined. */
    [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
};

using FOpenSessionResult    = TExpected<FRenderSession, FRendererError>;
using FCreateGeometryResult = TExpected<FGeometryHandle, FRendererError>;
using FCreateMaterialResult = TExpected<FMaterialHandle, FRendererError>;
using FResizeResult         = TExpected<void, FRendererError>;
using FAddPostFeatureResult = TExpected<FRenderPostFeatureHandle, FRendererError>;

namespace Topics
{

    namespace Renderer
    {

        /** @brief Published after each render frame completes. */
        inline constexpr Runtime::TBusEventTopic<FRenderFrameStatus> FrameCompleted{
            .Name = "Renderer.FrameCompleted",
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
         * @brief Request topic creating engine-generated primitive geometry.
         * @details Same lease contract as CreateGeometry: the reply keeps the asset alive and
         *          identical descriptors return the memoized lease (see FPrimitiveDesc).
         */
        inline constexpr Runtime::TBusRequestTopic<FPrimitiveDesc, FCreateGeometryResult> CreatePrimitive{
            .Name = "Renderer.CreatePrimitive",
        };

        /**
         * @brief Request topic creating a material from a scoped shader name and authored culling.
         * @details The shader is resolved eagerly in the caller's scope; an unknown program fails
         *          this request naming the scoped key, before any identifier is allocated.
         */
        inline constexpr Runtime::TBusRequestTopic<FMaterialDesc, FCreateMaterialResult> CreateMaterial{
            .Name = "Renderer.CreateMaterial",
        };

        /**
         * @brief Request topic registering a post feature; the reply lease keeps it in the frame.
         * @details With a session open the feature is added on the render thread before the next frame
         *          (an Initialize failure surfaces on AssetFailed); without one it is replayed at the next
         *          open. Releasing the last lease removes it.
         */
        inline constexpr Runtime::TBusRequestTopic<FRenderPostFeatureDesc, FAddPostFeatureResult> AddPostFeature{
            .Name = "Renderer.AddPostFeature",
        };

        /** @brief Published when a dynamic (post-open) asset creation fails on the render thread. */
        inline constexpr Runtime::TBusEventTopic<FRenderAssetFailure> AssetFailed{
            .Name = "Renderer.AssetFailed",
        };

        /** @brief Returns the latest technique state published by the open session. */
        inline constexpr Runtime::TBusRequestTopic<FRenderTechniqueQuery, FRenderTechniqueState> GetTechnique{
            .Name = "Renderer.GetTechnique",
        };

        /**
         * @brief Asks the open session to run another technique without recreating the device.
         * @details The provider validates synchronously and returns the accepted state or the refusal. The effective
         *          switch lands on the render thread and is observed through TechniqueChanged.
         */
        inline constexpr Runtime::TBusRequestTopic<FRenderTechniqueRequest, FSetTechniqueResult> SetTechnique{
            .Name = "Renderer.SetTechnique",
        };

        /**
         * @brief Technique in effect, published when it changes, and with `bSessionOpen` false when the session closes.
         */
        inline constexpr Runtime::TBusEventTopic<FRenderTechniqueState> TechniqueChanged{
            .Name      = "Renderer.TechniqueChanged",
            .Retention = Runtime::EBusTopicRetention::Latest,
        };

        /** @brief Returns the settings of the open session, or the configured ones when none is open. */
        inline constexpr Runtime::TBusRequestTopic<FRenderSettingsQuery, FRenderSettingsState> GetSettings{
            .Name = "Renderer.GetSettings",
        };

        /**
         * @brief Changes the settings of the open session it names, and keeps the others.
         * @details The provider validates the whole result synchronously and returns it, or refuses it naming the setting
         *          and its range. It shows from the next frame, and lasts across technique switches until the session closes.
         */
        inline constexpr Runtime::TBusRequestTopic<FRenderSettingsPatch, FSetSettingsResult> SetSettings{
            .Name = "Renderer.SetSettings",
        };

        /**
         * @brief The requested settings GetSettings returns, published when a session opens and each time they change
         *        afterwards.
         * @details It also changes when the session closes, back to the configured settings, and when the render thread
         *          could not apply a request, back to the previous ones (AssetFailed carries the reason).
         */
        inline constexpr Runtime::TBusEventTopic<FRenderSettings> SettingsChanged{
            .Name      = "Renderer.SettingsChanged",
            .Retention = Runtime::EBusTopicRetention::Latest,
        };

        /** @brief Request topic for resizing the render session. */
        inline constexpr Runtime::TBusRequestTopic<FRenderExtent3D, FResizeResult> Resize{
            .Name = "Renderer.Resize",
        };

    } // namespace Renderer

} // namespace Topics

} // namespace Lumen

namespace Lumen
{

namespace Script
{

    /** @brief A RenderSession lease is a script object; dropping the last value releases it. */
    template <> struct TObjectTraits<Lumen::FRenderSession>
    {
        static constexpr FStringView Name = "RenderSession";

        static constexpr TArray<FMethod, 2ULL> Methods{
            MakeMethod<Lumen::FRenderSession, &Lumen::FRenderSession::IsActive>( "IsActive" ),
            MakeMethod<Lumen::FRenderSession, &Lumen::FRenderSession::Reset>( "Reset" ),
        };
    };

} // namespace Script

} // namespace Lumen
