/**
 * @file RendererAssetHandles.hpp
 * @brief Copyable engine-asset leases and the descriptive-spawn attachment data.
 * @details Low-level service header included at the top of both WorldService.hpp and
 *          RendererService.hpp, so neither service header depends on the other being included first.
 */

#pragma once

#include <RuntimeExport.hpp>

#include <Maths/Matrix.hpp>
#include <Memory/SharedPtr.hpp>
#include <Script/ScriptMarshal.hpp>
#include <Templates/Array.hpp>
#include <Templates/Optional.hpp>

#include <Rendering/RenderIds.hpp>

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

    } // namespace Internal

} // namespace Runtime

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

public:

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

/**
 * @struct FMeshAttachment
 * @brief Engine-asset leases bound to one actor's render proxy.
 * @details Data only: the world retains these handles, so an attached asset stays alive without
 *          any client-side lease. Geometry must be a valid handle; an invalid (default) material
 *          handle selects the render session's fallback material.
 */
struct RUNTIME_EXPORT FMeshAttachment final
{
    FGeometryHandle Geometry{};
    FMaterialHandle Material{};
};

/**
 * @struct FSpawnDesc
 * @brief Descriptive spawn: initial transform and optional mesh attachment, applied atomically.
 * @details The transform applies to spatial actor types only; a mesh attachment requires a spatial
 *          actor type. Both constraints are validated before any world mutation.
 */
struct RUNTIME_EXPORT FSpawnDesc final
{
    Maths::FMat4x4f Transform = Maths::FMat4x4f::Identity();
    TOptional<FMeshAttachment> Mesh{};
};

} // namespace Lumen

namespace Lumen
{

namespace Script
{

    /** @brief A Geometry lease is a script object; dropping the last value releases it. */
    template <> struct TObjectTraits<Lumen::FGeometryHandle>
    {
        static constexpr FStringView Name = "Geometry";

        static constexpr TArray<FMethod, 3ULL> Methods{
            MakeMethod<Lumen::FGeometryHandle, &Lumen::FGeometryHandle::IsValid>( "IsValid" ),
            MakeMethod<Lumen::FGeometryHandle, &Lumen::FGeometryHandle::GetId>( "GetId" ),
            MakeMethod<Lumen::FGeometryHandle, &Lumen::FGeometryHandle::Reset>( "Reset" ),
        };
    };

    /* */

    /** @brief A Material lease is a script object; dropping the last value releases it. */
    template <> struct TObjectTraits<Lumen::FMaterialHandle>
    {
        static constexpr FStringView Name = "Material";

        static constexpr TArray<FMethod, 3ULL> Methods{
            MakeMethod<Lumen::FMaterialHandle, &Lumen::FMaterialHandle::IsValid>( "IsValid" ),
            MakeMethod<Lumen::FMaterialHandle, &Lumen::FMaterialHandle::GetId>( "GetId" ),
            MakeMethod<Lumen::FMaterialHandle, &Lumen::FMaterialHandle::Reset>( "Reset" ),
        };
    };

} // namespace Script

} // namespace Lumen
