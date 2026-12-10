/**
 * @file ExecutablePath.cpp
 * @brief Locates the running executable directory on each platform.
 */

#include <Filesystem/Path.hpp>

#include <Core/CoreDefinitions.hpp>

#include <Templates/Vector.hpp>

extern "C"
{
#if defined( LUMEN_PLATFORM_WINDOWS )
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
#elif defined( LUMEN_PLATFORM_LINUX )
    #include <unistd.h>
#elif defined( LUMEN_PLATFORM_MACOS )
    #include <mach-o/dyld.h>
#endif
}

/**
 * Public
 */

Lumen::TOptional<Lumen::Filesystem::FPath> Lumen::Filesystem::GetExecutableDirectory () noexcept
{
#if defined( LUMEN_PLATFORM_WINDOWS )

    TVector<WideChar> Buffer( MAX_PATH );
    while ( true )
    {
        const DWORD Length = GetModuleFileNameW( nullptr, Buffer.data(), static_cast<DWORD>( Buffer.size() ) );
        if ( Length == 0U )
        {
            return {};
        }
        if ( Length < Buffer.size() )
        {
            Buffer.resize( Length );
            break;
        }
        Buffer.resize( Buffer.size() * 2U );
    }

    const Int32 ByteCount =
        WideCharToMultiByte( CP_UTF8, 0U, Buffer.data(), static_cast<Int32>( Buffer.size() ), nullptr, 0, nullptr, nullptr );
    if ( ByteCount <= 0 )
    {
        return {};
    }

    FString ExecutablePath;
    ExecutablePath.resize( static_cast<USize>( ByteCount ) );
    const Int32 Written = WideCharToMultiByte( CP_UTF8, 0U, Buffer.data(), static_cast<Int32>( Buffer.size() ),
                                               ExecutablePath.data(), ByteCount, nullptr, nullptr );
    if ( Written != ByteCount )
    {
        return {};
    }
    return TOptional<FPath>( FPath( ExecutablePath ).GetParent() );

#elif defined( LUMEN_PLATFORM_LINUX )

    TVector<AnsiChar> Buffer( 256U );
    while ( true )
    {
        const ISize Length = static_cast<ISize>( readlink( "/proc/self/exe", Buffer.data(), Buffer.size() ) );
        if ( Length < 0 )
        {
            return {};
        }
        if ( static_cast<USize>( Length ) < Buffer.size() )
        {
            Buffer.resize( static_cast<USize>( Length ) );
            break;
        }
        Buffer.resize( Buffer.size() * 2U );
    }
    return TOptional<FPath>( FPath( FString( Buffer.data(), Buffer.size() ) ).GetParent() );

#elif defined( LUMEN_PLATFORM_MACOS )

    /**
     * INFO: The sizing call is expected to fail: a null buffer makes _NSGetExecutablePath
     *       report the required size instead of writing, so only the write-out call decides.
     */
    UInt32 BufferSize = 0U;
    static_cast<void>( _NSGetExecutablePath( nullptr, &BufferSize ) );
    if ( BufferSize == 0U )
    {
        return {};
    }
    TVector<AnsiChar> Buffer( BufferSize );
    if ( _NSGetExecutablePath( Buffer.data(), &BufferSize ) != 0 )
    {
        Buffer.resize( BufferSize );
        if ( _NSGetExecutablePath( Buffer.data(), &BufferSize ) != 0 )
        {
            return {};
        }
    }
    return TOptional<FPath>( FPath( FString( Buffer.data() ) ).GetParent() );

#else

    return {};

#endif
}
