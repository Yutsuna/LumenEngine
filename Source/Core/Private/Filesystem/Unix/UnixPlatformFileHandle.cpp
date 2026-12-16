/**
 * @file UnixPlatformFileHandle.cpp
 * @brief Implementation of FUnixPlatformFileHandle
 */

#include <Filesystem/Unix/UnixPlatformFileHandle.hpp>

#if defined( LUMEN_PLATFORM_UNIX )

    #include <Filesystem/Unix/UnixPlatformFileHelpers.hpp>

extern "C"
{
    #include <cerrno>
    #include <sys/mman.h>
    #include <sys/stat.h>
    #include <unistd.h>
}

/**
 * Public
 */

Lumen::Filesystem::FPlatformFileHandle::FPlatformFileHandle ( const Int32 InFd ) noexcept : FileDescriptor( InFd )
{
    /* */
}

/* */

Lumen::Filesystem::FPlatformFileHandle::~FPlatformFileHandle () noexcept
{
    Unmap();
    if ( FileDescriptor != -1 )
    {
        ::close( FileDescriptor );
    }
}

/* */

Lumen::TExpected<Lumen::USize, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileHandle::Read ( TSpan<Byte> OutBuffer ) noexcept
{
    if ( FileDescriptor == -1 or OutBuffer.empty() )
    {
        return static_cast<USize>( 0 );
    }

    const ISize Result = ::read( FileDescriptor, OutBuffer.data(), OutBuffer.size() );
    if ( Result < 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }

    return static_cast<USize>( Result );
}

/* */

Lumen::TExpected<Lumen::USize, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileHandle::Write ( TSpan<const Byte> InBuffer ) noexcept
{
    if ( FileDescriptor == -1 or InBuffer.empty() )
    {
        return static_cast<USize>( 0 );
    }

    const ISize Result = ::write( FileDescriptor, InBuffer.data(), InBuffer.size() );
    if ( Result < 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }

    return static_cast<USize>( Result );
}

/* */

Lumen::TExpected<Lumen::Int64, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileHandle::Seek ( const Int64 Offset, const ESeekOrigin Origin ) noexcept
{
    if ( FileDescriptor == -1 )
    {
        return MakeUnexpected( EFileError::InvalidHandle );
    }

    Int32 Whence = SEEK_SET;
    if ( Origin == ESeekOrigin::Current )
    {
        Whence = SEEK_CUR;
    }
    else if ( Origin == ESeekOrigin::End )
    {
        Whence = SEEK_END;
    }

    const off_t Result = ::lseek( FileDescriptor, static_cast<off_t>( Offset ), Whence );
    if ( Result == static_cast<off_t>( -1 ) )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }

    return static_cast<Int64>( Result );
}

/* */

Lumen::Int64 Lumen::Filesystem::FPlatformFileHandle::Tell () const noexcept
{
    if ( FileDescriptor == -1 )
    {
        return -1;
    }

    return static_cast<Int64>( ::lseek( FileDescriptor, 0, SEEK_CUR ) );
}

/* */

Lumen::UInt64 Lumen::Filesystem::FPlatformFileHandle::Size () const noexcept
{
    if ( FileDescriptor == -1 )
    {
        return 0;
    }

    struct stat St{};
    if ( ::fstat( FileDescriptor, &St ) != 0 )
    {
        return 0;
    }

    return static_cast<UInt64>( St.st_size );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FPlatformFileHandle::Flush () noexcept
{
    if ( FileDescriptor == -1 )
    {
        return MakeUnexpected( EFileError::InvalidHandle );
    }

    if ( ::fsync( FileDescriptor ) != 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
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

    void *Mem = ::mmap( nullptr, MappedSize, PROT_READ, MAP_PRIVATE, FileDescriptor, 0 );
    if ( Mem == MAP_FAILED )
    {
        return {};
    }

    MappedData = static_cast<Byte *>( Mem );
    return { MappedData, MappedSize };
}

/* */

void Lumen::Filesystem::FPlatformFileHandle::Unmap () noexcept
{
    if ( MappedData != nullptr )
    {
        ::munmap( MappedData, MappedSize );
        MappedData = nullptr;
        MappedSize = 0;
    }
}

#endif
