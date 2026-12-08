/**
 * @file RenderAssetRegistry.hpp
 * @brief Capacity-bounded registry of device-local geometry assets.
 */

#pragma once

#include <Renderer/Frame/RenderAssetTypes.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <RHI/Types/RHIError.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHI
{
    class IRHIDevice;
    class IRHIQueue;
} // namespace RHI

/**
 * @struct FRenderGeometryAsset
 * @brief Device-owned vertex and index buffers produced from a descriptor.
 * @details Private to Renderer: only the asset registry and the forward pass consume it.
 */
struct FRenderGeometryAsset final
{
    FRenderAssetId Id;
    TSharedRef<RHI::IRHIBuffer> VertexBuffer;
    TSharedRef<RHI::IRHIBuffer> IndexBuffer;
    UInt32 VertexCount               = 0U;
    UInt32 IndexCount                = 0U;
    RHI::ERHIIndexFormat IndexFormat = RHI::ERHIIndexFormat::Index32;
};

/**
 * @class FRenderAssetRegistry
 * @brief Creates and stores geometry buffers owned by the renderer.
 */
class FRenderAssetRegistry final
{
public:

    /** @brief Reserves storage for InCapacity assets; zero is a valid capacity. */
    explicit FRenderAssetRegistry ( USize InCapacity ) noexcept;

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

    /** @return The asset with the given id, or null when it is not registered. */
    [[nodiscard]] const FRenderGeometryAsset *Find ( FRenderAssetId InId ) const noexcept;

    /** @return Registered assets in ascending id order. */
    [[nodiscard]] TSpan<const FRenderGeometryAsset> GetAssets () const noexcept;

    /** @return Number of registered assets. */
    [[nodiscard]] USize GetSize () const noexcept;

    /** @return Reserved asset capacity. */
    [[nodiscard]] USize GetCapacity () const noexcept;

private:

    TVector<FRenderGeometryAsset> Assets;
    USize Capacity = 0ULL;
};

} // namespace Lumen
