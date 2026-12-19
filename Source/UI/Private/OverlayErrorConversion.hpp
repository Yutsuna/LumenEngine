/**
 * @file OverlayErrorConversion.hpp
 * @brief Cross-layer error conversion from the overlay's own error types into FRuntimeError.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <Errors/RuntimeError.hpp>

#include <Templates/Expected.hpp>

#include <UI/FontAtlas.hpp>

namespace Lumen
{

namespace UI
{

    /** @brief A failed bake is an initialization failure; the file or size that caused it stays in the message. */
    [[nodiscard]] Runtime::FRuntimeError ConvertError ( Lumen::Internal::TErrorTag<Runtime::FRuntimeError> LUMEN_UNUSED InTag,
                                                        FFontAtlasError &&InError ) noexcept;

} // namespace UI

} // namespace Lumen
