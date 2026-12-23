/**
 * @file WindowsResources.cpp
 * @brief Windows queries of FPlatformResources.
 */

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )

extern "C"
{
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>

    #include <psapi.h>
}

    #include <HAL/PlatformResources.hpp>

/**
 * Private
 */

namespace
{

/** 1 s = 1e7 units of 100 ns (FILETIME) */
constexpr Lumen::Float64 FileTimeUnitsPerSecond = 1.0e7;

/* */

inline Lumen::UInt64 ToUnits ( const FILETIME &InDuration ) noexcept
{
    return ( static_cast<Lumen::UInt64>( InDuration.dwHighDateTime ) << 32U ) |
           static_cast<Lumen::UInt64>( InDuration.dwLowDateTime );
}

} // namespace

/* */

Lumen::TOptional<Lumen::Float64> Lumen::HAL::FPlatformResources::QueryProcessCpuSeconds () noexcept
{
    FILETIME Creation{};
    FILETIME Exit{};
    FILETIME Kernel{};
    FILETIME User{};
    if ( ::GetProcessTimes( ::GetCurrentProcess(), &Creation, &Exit, &Kernel, &User ) == FALSE ) [[unlikely]]
    {
        return {};
    }
    return TOptional<Float64>( static_cast<Float64>( ToUnits( Kernel ) + ToUnits( User ) ) / FileTimeUnitsPerSecond );
}

/* */

Lumen::TOptional<Lumen::UInt64> Lumen::HAL::FPlatformResources::QueryProcessBytes () noexcept
{
    PROCESS_MEMORY_COUNTERS Counters{};
    if ( ::K32GetProcessMemoryInfo( ::GetCurrentProcess(), &Counters, sizeof( Counters ) ) == FALSE ) [[unlikely]]
    {
        return {};
    }
    return TOptional<UInt64>( static_cast<UInt64>( Counters.WorkingSetSize ) );
}

/* */

Lumen::TOptional<Lumen::UInt64> Lumen::HAL::FPlatformResources::QuerySystemTotalBytes () noexcept
{
    MEMORYSTATUSEX Status{};
    Status.dwLength = sizeof( Status );
    if ( ::GlobalMemoryStatusEx( &Status ) == FALSE ) [[unlikely]]
    {
        return {};
    }
    return TOptional<UInt64>( static_cast<UInt64>( Status.ullTotalPhys ) );
}

#endif
