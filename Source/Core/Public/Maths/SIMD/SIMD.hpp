/**
 * @file SIMD.hpp
 * @brief Declaration of SIMD utilities for mathematical operations.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#include <Maths/SIMD/SIMDTypes.hpp>

/**
 * Backend selection, unified on the LUMEN_ARCH_* macros from CoreDefinitions.hpp (the single source of truth
 * for the target architecture): x86-64 and SSE2-capable x86 take the SSE backend, AArch64 takes NEON, and
 * everything else (including x86 without SSE2) takes the portable generic backend. Defining
 * LUMEN_FORCE_GENERIC_SIMD forces the generic backend on any platform (used to compile-test the fallback).
 */
#if defined( LUMEN_FORCE_GENERIC_SIMD )
    #define LUMEN_SIMD_GENERIC 1
#elif defined( LUMEN_ARCH_X64 )
    #include <Maths/SIMD/Backend/SIMDSSE.hpp>
    #define LUMEN_SIMD_SSE 1
#elif defined( LUMEN_ARCH_X86 )
    #if defined( __SSE2__ ) || ( defined( _M_IX86_FP ) && _M_IX86_FP >= 2 )
        #include <Maths/SIMD/Backend/SIMDSSE.hpp>
        #define LUMEN_SIMD_SSE 1
    #else
        #define LUMEN_SIMD_GENERIC 1
    #endif
#elif defined( LUMEN_ARCH_ARM64 )
    #include <Maths/SIMD/Backend/SIMDNeon.hpp>
    #define LUMEN_SIMD_NEON 1
#else
    #define LUMEN_SIMD_GENERIC 1
#endif

namespace Lumen
{

namespace Maths
{

    namespace SIMD
    {

#if defined( LUMEN_SIMD_SSE )
        using FSimdFloat = FSSEFloat32x4;
#elif defined( LUMEN_SIMD_NEON )
        using FSimdFloat = FNeonFloat32x4;
#else
        using FSimdFloat = FGenericFloat32x4;
#endif

    } // namespace SIMD

} // namespace Maths

} // namespace Lumen
