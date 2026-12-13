/**
 * @file TemporalAccumulation.inl
 * @brief Small O(1) inline state accessors and counters for temporal accumulation.
 */

#pragma once

#include <Renderer/PathTracing/TemporalAccumulation.hpp>

/**
 * Public
 */

inline void Lumen::PathTracing::FTemporalAccumulationState::Commit ( const Bool bInAccumulate,
                                                                     const Bool bInTracedSample ) noexcept
{
    if ( not bInTracedSample )
    {
        return;
    }
    LastWrittenIndex = WriteIndex;
    WriteIndex       = 1U - WriteIndex;
    ++RngSeedCounter;
    SampleCount = bInAccumulate ? ( SampleCount + 1U ) : 1U;
}

/* */

inline void Lumen::PathTracing::FTemporalAccumulationState::ForceReset () noexcept
{
    bForceReset = true;
    SampleCount = 0U;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FTemporalAccumulationState::GetSampleCount () const noexcept
{
    return SampleCount;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FTemporalAccumulationState::GetWriteIndex () const noexcept
{
    return WriteIndex;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FTemporalAccumulationState::GetReadIndex () const noexcept
{
    return 1U - WriteIndex;
}

/* */

inline Lumen::Bool Lumen::PathTracing::FTemporalAccumulationState::HasLightingChanged () const noexcept
{
    return bLightingChanged;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FTemporalAccumulationState::GetLastWrittenIndex () const noexcept
{
    return LastWrittenIndex;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FTemporalAccumulationState::GetRngSeedCounter () const noexcept
{
    return RngSeedCounter;
}
