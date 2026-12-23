/**
 * @file PathTracingFrameRecorder.inl
 * @brief Small O(1) inline members of the path tracing frame recorder.
 */

#pragma once

#include <Renderer/PathTracing/PathTracingFrameRecorder.hpp>

/**
 * Public
 */

inline const Lumen::PathTracing::FPTFrameParams &Lumen::PathTracing::FPTFrameRecorder::GetParams () const noexcept
{
    return Params;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FPTFrameRecorder::GetDispatchCount () const noexcept
{
    return DispatchCount;
}

/**
 * Private
 */

inline void Lumen::PathTracing::FPTFrameRecorder::SelectSlot ( const UInt32 InSlot ) noexcept
{
    Params.Slots.Slot     = static_cast<Int32>( InSlot );
    Params.Slots.NextCopy = Params.Slots.Copies[InSlot] ^ 1;
    bSlotParamsStale      = true;
}
