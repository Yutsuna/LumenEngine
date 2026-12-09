/**
 * @file RenderIds.hpp
 * @brief Strong, non-owning identifiers crossing the Scene rendering boundary.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <SceneExport.hpp>

#include <Concepts/TriviallyCopyable.hpp>

#include <compare>

namespace Lumen
{

/**
 * @struct FRenderProxyId
 * @brief Identifies a render proxy without owning its Scene or renderer lifetime.
 */
struct SCENE_EXPORT FRenderProxyId final
{
    constexpr FRenderProxyId () noexcept = default;
    constexpr explicit FRenderProxyId ( UInt64 InValue ) noexcept;

    [[nodiscard]] constexpr Bool IsValid () const noexcept;
    [[nodiscard]] constexpr UInt64 GetValue () const noexcept;

    constexpr Bool operator==( const FRenderProxyId & ) const noexcept  = default;
    constexpr auto operator<=>( const FRenderProxyId & ) const noexcept = default;

private:

    UInt64 Value = 0ULL;
};

/**
 * @struct FRenderGeometryId
 * @brief Identifies engine-registered geometry content, never a native or RHI resource.
 * @details Distinct from FRenderMaterialId by type: a geometry identifier can never be
 *          assigned to a material slot. Allocated monotonically by the runtime asset registry.
 */
struct SCENE_EXPORT FRenderGeometryId final
{
    constexpr FRenderGeometryId () noexcept = default;
    constexpr explicit FRenderGeometryId ( UInt64 InValue ) noexcept;

    [[nodiscard]] constexpr Bool IsValid () const noexcept;
    [[nodiscard]] constexpr UInt64 GetValue () const noexcept;

    constexpr Bool operator==( const FRenderGeometryId & ) const noexcept  = default;
    constexpr auto operator<=>( const FRenderGeometryId & ) const noexcept = default;

private:

    UInt64 Value = 0ULL;
};

/**
 * @struct FRenderMaterialId
 * @brief Identifies engine-registered material content, never a native or RHI resource.
 * @details Distinct from FRenderGeometryId by type: a material identifier can never be
 *          assigned to a geometry slot. Allocated monotonically by the runtime asset registry.
 */
struct SCENE_EXPORT FRenderMaterialId final
{
    constexpr FRenderMaterialId () noexcept = default;
    constexpr explicit FRenderMaterialId ( UInt64 InValue ) noexcept;

    [[nodiscard]] constexpr Bool IsValid () const noexcept;
    [[nodiscard]] constexpr UInt64 GetValue () const noexcept;

    constexpr Bool operator==( const FRenderMaterialId & ) const noexcept  = default;
    constexpr auto operator<=>( const FRenderMaterialId & ) const noexcept = default;

private:

    UInt64 Value = 0ULL;
};

inline constexpr FRenderProxyId InvalidRenderProxyId{};
inline constexpr FRenderGeometryId InvalidRenderGeometryId{};
inline constexpr FRenderMaterialId InvalidRenderMaterialId{};

static_assert( Concepts::CTriviallyCopyable<FRenderProxyId>, "Render proxy IDs must remain trivial values." );
static_assert( Concepts::CTriviallyCopyable<FRenderGeometryId>, "Render geometry IDs must remain trivial values." );
static_assert( Concepts::CTriviallyCopyable<FRenderMaterialId>, "Render material IDs must remain trivial values." );
static_assert( sizeof( FRenderProxyId ) == sizeof( UInt64 ), "Render proxy IDs must not carry ownership or auxiliary state." );
static_assert( sizeof( FRenderGeometryId ) == sizeof( UInt64 ),
               "Render geometry IDs must not carry ownership or auxiliary state." );
static_assert( sizeof( FRenderMaterialId ) == sizeof( UInt64 ),
               "Render material IDs must not carry ownership or auxiliary state." );

} // namespace Lumen

#include "Inline/RenderIds.inl"
