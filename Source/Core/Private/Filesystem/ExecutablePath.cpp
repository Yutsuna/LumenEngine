/**
 * @file ExecutablePath.cpp
 * @brief Locates the running executable and its resources on each platform.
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
 * Private
 */

namespace
{

/** @brief Path of the running executable; empty when the platform cannot provide one. */
Lumen::TOptional<Lumen::Filesystem::FPath> FindExecutable () noexcept
{
#if defined( LUMEN_PLATFORM_WINDOWS )

    Lumen::TVector<Lumen::WideChar> Buffer( MAX_PATH );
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

    const Lumen::Int32 ByteCount = WideCharToMultiByte( CP_UTF8, 0U, Buffer.data(), static_cast<Lumen::Int32>( Buffer.size() ),
                                                        nullptr, 0, nullptr, nullptr );
    if ( ByteCount <= 0 )
    {
        return {};
    }

    Lumen::FString ExecutablePath;
    ExecutablePath.resize( static_cast<Lumen::USize>( ByteCount ) );
    const Lumen::Int32 Written = WideCharToMultiByte( CP_UTF8, 0U, Buffer.data(), static_cast<Lumen::Int32>( Buffer.size() ),
                                                      ExecutablePath.data(), ByteCount, nullptr, nullptr );
    if ( Written != ByteCount )
    {
        return {};
    }
    return Lumen::TOptional<Lumen::Filesystem::FPath>( Lumen::Filesystem::FPath( ExecutablePath ) );

#elif defined( LUMEN_PLATFORM_LINUX )

    Lumen::TVector<Lumen::AnsiChar> Buffer( 256U );
    while ( true )
    {
        const Lumen::ISize Length = static_cast<Lumen::ISize>( readlink( "/proc/self/exe", Buffer.data(), Buffer.size() ) );
        if ( Length < 0 )
        {
            return {};
        }
        if ( static_cast<Lumen::USize>( Length ) < Buffer.size() )
        {
            Buffer.resize( static_cast<Lumen::USize>( Length ) );
            break;
        }
        Buffer.resize( Buffer.size() * 2U );
    }
    return Lumen::TOptional<Lumen::Filesystem::FPath>(
        Lumen::Filesystem::FPath( Lumen::FString( Buffer.data(), Buffer.size() ) ) );

#elif defined( LUMEN_PLATFORM_MACOS )

    /**
     * INFO: The sizing call is expected to fail: a null buffer makes _NSGetExecutablePath
     *       report the required size instead of writing, so only the write-out call decides.
     */
    Lumen::UInt32 BufferSize = 0U;
    static_cast<void>( _NSGetExecutablePath( nullptr, &BufferSize ) );
    if ( BufferSize == 0U )
    {
        return {};
    }
    Lumen::TVector<Lumen::AnsiChar> Buffer( BufferSize );
    if ( _NSGetExecutablePath( Buffer.data(), &BufferSize ) != 0 )
    {
        Buffer.resize( BufferSize );
        if ( _NSGetExecutablePath( Buffer.data(), &BufferSize ) != 0 )
        {
            return {};
        }
    }
    return Lumen::TOptional<Lumen::Filesystem::FPath>( Lumen::Filesystem::FPath( Lumen::FString( Buffer.data() ) ) );

#else

    return {};

#endif
}

} // namespace

/**
 * Public
 */

Lumen::TOptional<Lumen::Filesystem::FPath> Lumen::Filesystem::GetExecutableDirectory () noexcept
{
    return FindExecutable().Transform( [] ( const FPath &InExecutable ) noexcept
    {
        return InExecutable.GetParent();
    } );
}

/* */

Lumen::TOptional<Lumen::Filesystem::FPath> Lumen::Filesystem::GetExecutableResourceDirectory () noexcept
{
    return FindExecutable().Transform( [] ( const FPath &InExecutable ) noexcept
    {
        return InExecutable.GetParent() / ( FString( InExecutable.GetStem() ) + LUMEN_RESOURCE_DIRECTORY_SUFFIX );
    } );
}
