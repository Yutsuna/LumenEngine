/**
 * @file LuminaError.hpp
 * @brief Lumina error helpers
 */

#pragma once

#include <Execution/RenderFeature.hpp>
#include <Launch/LaunchError.hpp>

namespace Lumen
{

inline constexpr Lumen::FStringView InvalidExtentMessage{ "Lumina received an invalid renderer extent" };
inline constexpr Lumen::FStringView SpawnFailureMessage{ "Lumina could not spawn its orbital camera actor" };
inline constexpr Lumen::FStringView CameraFailureMessage{ "Lumina could not initialize its orbital camera" };

/**
 * @brief Creates a Lumina render feature failure.
 * @param InMessage Human-readable failure description.
 */
[[nodiscard]] inline FRenderExtensionError MakeRenderError ( const FStringView InMessage ) noexcept
{
    return { .Code = ERenderExtensionErrorCode::RecordFailed, .Message = FString( InMessage ) };
}

/**
 * @brief Propagates a failed render graph declaration unchanged.
 * @param InResult Result returned by an IRenderFrameBuilder method.
 */
[[nodiscard]] inline FRenderExtensionExpected GraphError ( const FRenderExtensionExpected &InResult ) noexcept
{
    if ( not InResult )
    {
        return MakeUnexpected( InResult.Error() );
    }
    return {};
}

[[nodiscard]] inline Lumen::TUnexpected<Lumen::Launch::FLaunchError> LuminaFailure ( const Lumen::FStringView InMessage ) noexcept
{
    return Lumen::Launch::LaunchFailure( Lumen::Launch::ELaunchStage::Init, Lumen::Launch::ELaunchErrorCode::ModuleCreationFailed,
                                         InMessage );
}

template <typename TValue, typename TError>
[[nodiscard]] inline Lumen::Launch::TLaunchResult<TValue> ToLaunchResult ( Lumen::TExpected<TValue, TError> InResult,
                                                                           const Lumen::FStringView InMessage ) noexcept
{
    if ( not InResult ) [[unlikely]]
    {
        return LuminaFailure( InMessage );
    }
    if constexpr ( Lumen::Concepts::CIsVoid<TValue> )
    {
        return {};
    }
    else
    {
        return std::move( *InResult );
    }
}

} // namespace Lumen
