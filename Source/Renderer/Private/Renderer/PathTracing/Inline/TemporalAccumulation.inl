/**
 * @file TemporalAccumulation.inl
 * @brief Small O(1) inline accessors of the planning of path traced frames.
 */

#pragma once

#include <Maths/Scalar.hpp>
#include <Renderer/PathTracing/TemporalAccumulation.hpp>

/**
 * Public
 */

inline Lumen::UInt32 Lumen::PathTracing::FPTFramePlan::GetShownImageIndex () const noexcept
{
    const Bool bNewImage = Mode == EPTFrameMode::Moving or Mode == EPTFrameMode::Full;
    return bNewImage ? 1U - ImageIndex : ImageIndex;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FPTFramePlan::GetFirstSlot () const noexcept
{
    return bEverySlot ? 0U : Slot;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FPTFramePlan::GetSlotCount () const noexcept
{
    return bEverySlot ? SlotCount : 1U;
}

/* */

inline void Lumen::PathTracing::FTemporalAccumulationState::ForceReset () noexcept
{
    bHistoryValid = false;
    SlotSamples   = 0U;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FTemporalAccumulationState::GetSampleCount () const noexcept
{
    return SlotSamples / SlotCount;
}

/**
 * Private
 */

inline void Lumen::PathTracing::FTemporalAccumulationState::BoundSamples ( const UInt32 InSampleLimit ) noexcept
{
    /**
     * INFO: Compared in samples per pixel: a target close to the largest UInt32 would overflow once counted in slots.
     */
    if ( GetSampleCount() >= InSampleLimit )
    {
        SlotSamples = InSampleLimit * SlotCount;
    }
}
