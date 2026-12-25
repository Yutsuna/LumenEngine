/**
 * @file RenderAssetRegistry.hpp
 * @brief Capacity-bounded registry of device-local geometry assets.
 */

#pragma once

#include <Renderer/Frame/RenderAssetTypes.hpp>

#include <Concepts/TriviallyCopyable.hpp>

#include <Maths/Ray.hpp>
#include <Maths/Vec.hpp>
#include <Memory/SharedPtr.hpp>

#include <Memory/Span.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Pipelines/RHIVertexLayout.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <RHI/Types/RHIError.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>
#include <cstddef>
#include <type_traits>

namespace Lumen
{

namespace RHI
{
    class IRHICommandList;
    class IRHIDevice;
    class IRHIQueue;
} // namespace RHI

/**
 * @struct FRenderGeometryVertex
 * @brief One interleaved vertex as uploaded at registration: position, color, then normal.
 * @details The single layout shared by the asset registry (upload) and the built-in raster
 *          passes (pipeline vertex layouts), so stride and attribute offsets cannot drift apart.
 */
struct FRenderGeometryVertex final
{
    Maths::FVec3f Position;
    Maths::FVec3f Color;
    Maths::FVec3f Normal;
};

static_assert( Concepts::CTriviallyCopyable<FRenderGeometryVertex>, "Uploaded vertices must be trivially copyable." );
static_assert( std::is_standard_layout_v<FRenderGeometryVertex>, "Uploaded vertices must be standard layout (offsetof-keyed)." );
static_assert( sizeof( FRenderGeometryVertex ) == 3U * sizeof( Maths::FVec3f ), "Uploaded vertices must not carry padding." );
static_assert( offsetof( FRenderGeometryVertex, Position ) == 0U, "Position must lead the uploaded vertex." );
static_assert( offsetof( FRenderGeometryVertex, Color ) == sizeof( Maths::FVec3f ), "Color must follow Position tightly." );
static_assert( offsetof( FRenderGeometryVertex, Normal ) == 2U * sizeof( Maths::FVec3f ), "Normal must follow Color tightly." );

/**
 * @enum ERenderGeometryAttribute
 * @brief Members of FRenderGeometryVertex a vertex stage may read; the value is the input location of the member.
 */
enum class ERenderGeometryAttribute : UInt32
{
    Position = 0U,
    Color    = 1U,
    Normal   = 2U,
};

/** @brief Vertex layout of a pipeline that reads these members of FRenderGeometryVertex. */
[[nodiscard]] RHI::FRHIVertexLayout MakeGeometryVertexLayout ( TSpan<const ERenderGeometryAttribute> InAttributes ) noexcept;

/**
 * @struct FRenderGeometryAsset
 * @brief Device-owned vertex and index buffers produced from a descriptor.
 * @details Private to Renderer: only the asset registry and the built-in passes consume it.
 */
struct FRenderGeometryAsset final
{
    FRenderGeometryId Id;
    TSharedRef<RHI::IRHIBuffer> VertexBuffer;
    TSharedRef<RHI::IRHIBuffer> IndexBuffer;
    UInt32 VertexCount               = 0U;
    UInt32 IndexCount                = 0U;
    RHI::ERHIIndexFormat IndexFormat = RHI::ERHIIndexFormat::Index32;
    /** Box of the positions in object space. */
    Maths::FAabb3f Bounds = Maths::FAabb3f::Empty();

    /**
     * @brief CPU-owned geometry data retained solely when the session technique is path tracing.
     * @details Raster sessions keep these vectors empty; path tracing consumes them during scene flattening.
     */
    TVector<Maths::FVec3f> Positions{};
    TVector<Maths::FVec3f> Normals{};
    TVector<UInt32> Indices{};
};

/** @brief Binds the buffers of a geometry and draws all of it with the pipeline in place. */
[[nodiscard]] TExpected<void, RHI::FRHIError> RecordGeometryDraw ( RHI::IRHICommandList &InCommandList,
                                                                   const FRenderGeometryAsset &InGeometry ) noexcept;

/**
 * @class FRenderAssetRegistry
 * @brief Creates and stores geometry buffers owned by the renderer.
 */
class FRenderAssetRegistry final
{
public:

    /** @brief Reserves storage for InCapacity assets; zero is a valid capacity. */
    explicit FRenderAssetRegistry ( USize InCapacity, Bool bInRetainCpuData = false ) noexcept;

public:

    FRenderAssetRegistry ( const FRenderAssetRegistry & )           = delete;
    FRenderAssetRegistry &operator=( const FRenderAssetRegistry & ) = delete;
    FRenderAssetRegistry ( FRenderAssetRegistry && )                = default;
    FRenderAssetRegistry &operator=( FRenderAssetRegistry && )      = default;
    ~FRenderAssetRegistry ()                                        = default;

public:

    /**
     * @brief Uploads and registers one geometry asset.
     * @param InDevice Portable device used as the sole factory for RHI objects.
     * @param InQueue Queue that executes the staging copies.
     * @param InDesc Borrowed CPU data, validated before any RHI work starts.
     * @return The underlying `FRHIError` unchanged: invalid-argument for a malformed or
     *         duplicate descriptor, out-of-memory when the registry is full, or the exact
     *         device/allocator/command/queue failure. Callers convert once at their boundary.
     */
    [[nodiscard]] TExpected<void, RHI::FRHIError>
    Register ( RHI::IRHIDevice &InDevice, RHI::IRHIQueue &InQueue, const FRenderGeometryAssetDesc &InDesc ) noexcept;

    /**
     * @brief Removes one geometry asset, releasing its buffers on the calling (render) thread.
     * @return True when an asset was erased, false when the id was not registered.
     */
    [[nodiscard]] Bool Unregister ( FRenderGeometryId InId ) noexcept;

    /** @return The asset with the given id, or null when it is not registered. */
    [[nodiscard]] const FRenderGeometryAsset *Find ( FRenderGeometryId InId ) const noexcept;

    /** @return Registered assets in ascending id order. */
    [[nodiscard]] TSpan<const FRenderGeometryAsset> GetAssets () const noexcept;

    /** @return Number of registered assets. */
    [[nodiscard]] USize GetSize () const noexcept;

    /** @return Reserved asset capacity. */
    [[nodiscard]] USize GetCapacity () const noexcept;

private:

    TVector<FRenderGeometryAsset> Assets;
    USize Capacity      = 0ULL;
    Bool bRetainCpuData = false;
};

} // namespace Lumen
