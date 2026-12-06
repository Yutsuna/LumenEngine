/**
 * @file ShaderStd140.hpp
 * @brief std140 alignment and size of supported GLSL scalar, vector and matrix types.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <String/StringView.hpp>

#include <Templates/Optional.hpp>

namespace Lumen
{

/**
 * @struct FStd140Layout
 * @brief std140 alignment and size of one type.
 */
struct FStd140Layout final
{
    UInt32 Alignment;
    UInt32 Size;
};

/**
 * @brief Returns the std140 layout of a supported type; structs and unknown types yield an empty value.
 */
[[nodiscard]] TOptional<FStd140Layout> GetStd140Layout ( FStringView InType ) noexcept;

} // namespace Lumen
