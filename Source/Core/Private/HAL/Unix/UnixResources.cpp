/**
 * @file UnixResources.cpp
 * @brief Linux and macOS queries of FPlatformResources.
 */

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_UNIX )

    #include <HAL/Generic/GenericTime.hpp>
    #include <HAL/PlatformResources.hpp>

    #if defined( LUMEN_PLATFORM_LINUX )
        #include <String/StringView.hpp>
        #include <String/TextScanner.hpp>

        #include <Templates/Array.hpp>
    #endif

extern "C"
{
    #include <time.h>
    #include <unistd.h>

    #if defined( LUMEN_PLATFORM_LINUX )
        #include <fcntl.h>
    #elif defined( LUMEN_PLATFORM_MACOS )
        #include <mach/mach.h>
    #endif
}

/**
 * Private
 */

namespace
{

/** @return A strictly positive sysconf value; empty when the system does not know InName. */
Lumen::TOptional<Lumen::UInt64> QuerySystemValue ( const Lumen::Int32 InName ) noexcept
{
    const Lumen::Int64 Value = ::sysconf( InName );
    if ( Value <= 0 ) [[unlikely]]
    {
        return {};
    }
    return Lumen::TOptional<Lumen::UInt64>( static_cast<Lumen::UInt64>( Value ) );
}

} // namespace

/* */

Lumen::TOptional<Lumen::Float64> Lumen::HAL::FPlatformResources::QueryProcessCpuSeconds () noexcept
{
    timespec Time{};
    if ( ::clock_gettime( CLOCK_PROCESS_CPUTIME_ID, &Time ) != 0 ) [[unlikely]]
    {
        return {};
    }
    const FDuration Consumed( static_cast<Int64>( Time.tv_sec ) * FGenericPlatformTime::NanosecondsPerSecond +
                              static_cast<Int64>( Time.tv_nsec ) );
    return TOptional<Float64>( Consumed.ToSeconds() );
}

/* */

    #if defined( LUMEN_PLATFORM_LINUX )

Lumen::TOptional<Lumen::UInt64> Lumen::HAL::FPlatformResources::QueryProcessBytes () noexcept
{
    /**
     * INFO: procfs reports a file size of zero, so FFile would read nothing: the kernel hands the whole line to one read.
     *       The line starts with the total size, then the resident size, both in pages.
     */

    const Int32 Descriptor = ::open( "/proc/self/statm", O_RDONLY | O_CLOEXEC );
    if ( Descriptor < 0 ) [[unlikely]]
    {
        return {};
    }
    TArray<AnsiChar, 128ULL> Buffer{};
    const ISize Length = ::read( Descriptor, Buffer.data(), Buffer.size() );
    static_cast<void>( ::close( Descriptor ) );
    if ( Length <= 0 ) [[unlikely]]
    {
        return {};
    }

    const FStringView Line( Buffer.data(), static_cast<USize>( Length ) );
    USize Offset = 0ULL;
    LUMEN_TRY_OPTIONAL( ReadUnsigned<UInt64>( Line, Offset ) );
    LUMEN_OPTIONAL( ResidentPages, ReadUnsigned<UInt64>( Line, Offset ) );
    LUMEN_OPTIONAL( PageBytes, QuerySystemValue( _SC_PAGESIZE ) );
    return TOptional<UInt64>( ResidentPages * PageBytes );
}

    #elif defined( LUMEN_PLATFORM_MACOS )

Lumen::TOptional<Lumen::UInt64> Lumen::HAL::FPlatformResources::QueryProcessBytes () noexcept
{
    mach_task_basic_info Info{};
    mach_msg_type_number_t Count = MACH_TASK_BASIC_INFO_COUNT;
    if ( ::task_info( mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>( &Info ), &Count ) != KERN_SUCCESS )
        [[unlikely]]
    {
        return {};
    }
    return TOptional<UInt64>( static_cast<UInt64>( Info.resident_size ) );
}

    #endif

/* */

Lumen::TOptional<Lumen::UInt64> Lumen::HAL::FPlatformResources::QuerySystemTotalBytes () noexcept
{
    LUMEN_OPTIONAL( PageCount, QuerySystemValue( _SC_PHYS_PAGES ) );
    LUMEN_OPTIONAL( PageBytes, QuerySystemValue( _SC_PAGESIZE ) );
    return TOptional<UInt64>( PageCount * PageBytes );
}

#endif
