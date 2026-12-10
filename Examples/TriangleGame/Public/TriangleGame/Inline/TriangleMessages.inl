/**
 * @file TriangleMessages.inl
 * @brief Triangle actor protocol inline implementation.
 */

#pragma once

#include <TriangleGame/TriangleMessages.hpp>

inline constexpr Lumen::Bool Lumen::TriangleGame::FSetSpin::IsValid () const noexcept
{
    return Lumen::Maths::Abs( Yaw ) <= 1.0F and Lumen::Maths::Abs( Pitch ) <= 1.0F;
}
