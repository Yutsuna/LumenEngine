/**
 * @file StringView.hpp
 * @brief FStringView class declaration
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <String/String.hpp>
#include <string_view>

namespace Lumen
{

/** TODO: Implement real FStringView */
using FStringView = std::string_view;

/**
 * @struct FStringViewHash
 * @brief Hash function for FStringView
 */
struct FStringViewHash
{
    using is_transparent = void;

    [[nodiscard]] Lumen::USize operator()( const Lumen::FStringView InName ) const noexcept;

    [[nodiscard]] Lumen::USize operator()( const Lumen::FString &InName ) const noexcept;
};

} // namespace Lumen

#include "Inline/StringView.inl"
