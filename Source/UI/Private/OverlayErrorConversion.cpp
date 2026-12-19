/**
 * @file OverlayErrorConversion.cpp
 * @brief Conversion of the overlay's font failures into FRuntimeError.
 */

#include <OverlayErrorConversion.hpp>

#include <Meta/Reflection.hpp>

#include <format>

/**
 * Public
 */

Lumen::Runtime::FRuntimeError Lumen::UI::ConvertError ( Lumen::Internal::TErrorTag<Runtime::FRuntimeError> LUMEN_UNUSED InTag,
                                                        FFontAtlasError &&InError ) noexcept
{
    const Bool bInvalid = InError.Code == EFontAtlasErrorCode::InvalidDesc;
    return Runtime::FRuntimeError{
        .Stage   = Runtime::ERuntimeStage::Init,
        .Code    = bInvalid ? Runtime::ERuntimeErrorCode::InvalidDesc : Runtime::ERuntimeErrorCode::ServiceUnavailable,
        .Message = std::format( "Overlay font ({}): {}", Meta::EnumName( InError.Code ), InError.Message ) };
}
