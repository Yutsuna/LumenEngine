/**
 * @file WindowsPlatformFileHandle.cpp
 * @brief Implementation of FWindowsPlatformFileHandle
 */

#include <Filesystem/Windows/WindowsPlatformFileHandle.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )

    #include <Filesystem/Windows/WindowsPlatformFileHelpers.hpp>

    #include <Maths/Scalar.hpp>

    #include <limits>

/**
 * Public
 */

Lumen::Filesystem::FPlatformFileHandle::FPlatformFileHandle ( HANDLE InHandle ) noexcept : FileHandle( InHandle )
{
    /* */
}

/* */

Lumen::Filesystem::FPlatformFileHandle::~FPlatformFileHandle () noexcept
{
    Unmap();
    if ( FileHandle != INVALID_HANDLE_VALUE )
    {
        ::CloseHandle( FileHandle );
    }
}

/* */

Lumen::TExpected<Lumen::USize, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileHandle::Read ( TSpan<Byte> OutBuffer ) noexcept
{
    if ( FileHandle == INVALID_HANDLE_VALUE or OutBuffer.empty() )
    {
        return static_cast<USize>( 0 );
    }

    DWORD BytesRead    = 0;
    const DWORD ToRead = static_cast<DWORD>( Maths::Min<USize>( OutBuffer.size(), std::numeric_limits<DWORD>::max() ) );
    if ( ::ReadFile( FileHandle, OutBuffer.data(), ToRead, &BytesRead, nullptr ) == 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
    }

    return static_cast<USize>( BytesRead );
}

/* */

Lumen::TExpected<Lumen::USize, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileHandle::Write ( TSpan<const Byte> InBuffer ) noexcept
{
    if ( FileHandle == INVALID_HANDLE_VALUE or InBuffer.empty() )
    {
        return static_cast<USize>( 0 );
    }

    DWORD BytesWritten  = 0;
    const DWORD ToWrite = static_cast<DWORD>( Maths::Min<USize>( InBuffer.size(), std::numeric_limits<DWORD>::max() ) );
    if ( ::WriteFile( FileHandle, InBuffer.data(), ToWrite, &BytesWritten, nullptr ) == 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
    }

    return static_cast<USize>( BytesWritten );
}

/* */

Lumen::TExpected<Lumen::Int64, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileHandle::Seek ( const Int64 Offset, const ESeekOrigin Origin ) noexcept
{
    if ( FileHandle == INVALID_HANDLE_VALUE )
    {
        return MakeUnexpected( EFileError::InvalidHandle );
    }

    DWORD Method = FILE_BEGIN;
    if ( Origin == ESeekOrigin::Current )
    {
        Method = FILE_CURRENT;
    }
    else if ( Origin == ESeekOrigin::End )
    {
        Method = FILE_END;
    }

    LARGE_INTEGER Distance;
    LARGE_INTEGER Result;
    Distance.QuadPart = Offset;
    if ( ::SetFilePointerEx( FileHandle, Distance, &Result, Method ) == 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
    }

    return static_cast<Int64>( Result.QuadPart );
}

/* */

Lumen::Int64 Lumen::Filesystem::FPlatformFileHandle::Tell () const noexcept
{
    if ( FileHandle == INVALID_HANDLE_VALUE )
    {
        return -1;
    }

    LARGE_INTEGER Zero;
    Zero.QuadPart = 0;
    LARGE_INTEGER Result;
    if ( ::SetFilePointerEx( FileHandle, Zero, &Result, FILE_CURRENT ) == 0 )
    {
        return -1;
    }

    return static_cast<Int64>( Result.QuadPart );
}

/* */

Lumen::UInt64 Lumen::Filesystem::FPlatformFileHandle::Size () const noexcept
{
    if ( FileHandle == INVALID_HANDLE_VALUE )
    {
        return 0;
    }

    LARGE_INTEGER FileSize;
    if ( ::GetFileSizeEx( FileHandle, &FileSize ) == 0 )
    {
        return 0;
    }

    return static_cast<UInt64>( FileSize.QuadPart );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FPlatformFileHandle::Flush () noexcept
{
    if ( FileHandle == INVALID_HANDLE_VALUE )
    {
        return MakeUnexpected( EFileError::InvalidHandle );
    }

    if ( ::FlushFileBuffers( FileHandle ) == 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
    }

    return {};
}

/* */

Lumen::TSpan<const Lumen::Byte> Lumen::Filesystem::FPlatformFileHandle::Map () noexcept
{
    if ( MappedData != nullptr )
    {
        return { MappedData, MappedSize };
    }

    MappedSize = static_cast<USize>( Size() );
    if ( MappedSize == 0 )
    {
        return {};
    }

    MappingHandle = ::CreateFileMappingW( FileHandle, nullptr, PAGE_READONLY, 0, 0, nullptr );
    if ( MappingHandle == nullptr )
    {
        return {};
    }

    MappedData = static_cast<Byte *>( ::MapViewOfFile( MappingHandle, FILE_MAP_READ, 0, 0, 0 ) );
    if ( MappedData == nullptr )
    {
        ::CloseHandle( MappingHandle );
        MappingHandle = nullptr;
        return {};
    }

    return { MappedData, MappedSize };
}

/* */

void Lumen::Filesystem::FPlatformFileHandle::Unmap () noexcept
{
    if ( MappedData != nullptr )
    {
        ::UnmapViewOfFile( MappedData );
        MappedData = nullptr;
        MappedSize = 0;
    }

    if ( MappingHandle != nullptr )
    {
        ::CloseHandle( MappingHandle );
        MappingHandle = nullptr;
    }
}

#endif
