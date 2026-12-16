/**
 * @file UnixPlatformFileSystem.cpp
 * @brief Unix platform file system implementation.
 */

#include <Filesystem/Unix/UnixPlatformFileSystem.hpp>

#if defined( LUMEN_PLATFORM_UNIX )

    #include <Filesystem/Directory.hpp>
    #include <Filesystem/Unix/UnixPlatformFileHandle.hpp>
    #include <Filesystem/Unix/UnixPlatformFileHelpers.hpp>

extern "C"
{
    #include <cerrno>
    #include <fcntl.h>
    #include <stdio.h>
    #include <sys/stat.h>
    #include <unistd.h>

    #if defined( LUMEN_PLATFORM_MACOS )
        #include <copyfile.h>
        #include <sys/clonefile.h>
    #endif
}

/**
 * Public
 */

Lumen::TExpected<Lumen::TUniquePtr<Lumen::Filesystem::IFileHandle>, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileSystem::OpenFile ( const FPath &InPath,
                                                   const EFileAccess InAccess,
                                                   const EFileMode InMode ) noexcept
{
    Int32 Flags = 0;
    if ( not HasAnyFlags( InAccess, EFileAccess::Write ) )
    {
        Flags |= O_RDONLY;
    }
    else if ( not HasAnyFlags( InAccess, EFileAccess::Read ) )
    {
        Flags |= O_WRONLY;
    }
    else
    {
        Flags |= O_RDWR;
    }

    switch ( InMode )
    {
    case EFileMode::OpenExisting:
        break;
    case EFileMode::CreateAlways:
        Flags |= O_CREAT | O_TRUNC;
        break;
    case EFileMode::OpenOrCreate:
        Flags |= O_CREAT;
        break;
    case EFileMode::Append:
        Flags |= O_CREAT | O_APPEND;
        break;
    }

    /** NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg,hicpp-vararg) */
    const Int32 Fd = ::open( InPath.ToCString(), Flags, 0666 );
    if ( Fd == -1 )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }

    /** NOLINTNEXTLINE(bugprone-unhandled-exception-at-new) */
    return TUniquePtr<IFileHandle>( new FPlatformFileHandle( Fd ) );
}

/* */

Lumen::Bool Lumen::Filesystem::FPlatformFileSystem::FileExists ( const FPath &InPath ) const noexcept
{
    struct stat St{};
    return ( ::stat( InPath.ToCString(), &St ) == 0 ) and S_ISREG( St.st_mode );
}

/* */

Lumen::Bool Lumen::Filesystem::FPlatformFileSystem::DirectoryExists ( const FPath &InPath ) const noexcept
{
    struct stat St{};
    return ( ::stat( InPath.ToCString(), &St ) == 0 ) and S_ISDIR( St.st_mode );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileSystem::DeleteFile ( const FPath &InPath ) noexcept
{
    if ( ::unlink( InPath.ToCString() ) != 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileSystem::DeleteDirectory ( const FPath &InPath, const Bool bRecursive ) noexcept
{
    if ( not DirectoryExists( InPath ) )
    {
        return MakeUnexpected( EFileError::NotFound );
    }

    if ( bRecursive )
    {
        const auto Result =
            Internal::PlatformEnumerateEntries( InPath, false, [this] ( const FPath &Entry, const Bool bIsDir ) -> Bool
        {
            if ( bIsDir )
            {
                ( void )DeleteDirectory( Entry, true );
            }
            else
            {
                ( void )DeleteFile( Entry );
            }
            return true;
        } );

        if ( not Result )
        {
            return Result;
        }
    }

    if ( ::rmdir( InPath.ToCString() ) != 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileSystem::CreateDirectory ( const FPath &InPath ) noexcept
{
    if ( ::mkdir( InPath.ToCString(), 0755 ) != 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileSystem::CreateDirectories ( const FPath &InPath ) noexcept
{
    if ( DirectoryExists( InPath ) )
    {
        return {};
    }

    const FPath Parent = InPath.GetParent();
    if ( not Parent.IsEmpty() and not DirectoryExists( Parent ) )
    {
        const TExpected<void, EFileError> Res = CreateDirectories( Parent );
        if ( not Res )
        {
            return Res;
        }
    }

    TExpected<void, EFileError> Res = CreateDirectory( InPath );
    if ( not Res and Res.Error() == EFileError::AlreadyExists )
    {
        return {};
    }
    return Res;
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FPlatformFileSystem::CopyFile (
    const FPath &InSource, const FPath &InDestination, const Bool bOverwrite ) noexcept
{
    #if defined( LUMEN_PLATFORM_MACOS )
    /** macOS Fast path: clonefile APFS */
    if ( ::clonefile( InSource.ToCString(), InDestination.ToCString(), bOverwrite ? 0 : CLONE_NOFOLLOW ) == 0 )
    {
        return {};
    }
    /** Fallback standard */
    if ( ::copyfile( InSource.ToCString(), InDestination.ToCString(), nullptr,
                     COPYFILE_ALL | ( bOverwrite ? 0 : COPYFILE_EXCL ) ) != 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }
    return {};
    #else
    /**
     * INFO: Linux Fast path: copy_file_range
     */

    /** NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg,hicpp-vararg) */
    const Int32 SrcFd = ::open( InSource.ToCString(), O_RDONLY );
    if ( SrcFd == -1 )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }

    const Int32 DstFlags = O_WRONLY | O_CREAT | ( bOverwrite ? O_TRUNC : O_EXCL );

    /** NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg,hicpp-vararg) */
    const Int32 DstFd = ::open( InDestination.ToCString(), DstFlags, 0666 );
    if ( DstFd == -1 )
    {
        ::close( SrcFd );
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }

    struct stat St{};
    ::fstat( SrcFd, &St );
    USize Remaining = static_cast<USize>( St.st_size );

    while ( Remaining > 0 )
    {
        const ISize Copied = ::copy_file_range( SrcFd, nullptr, DstFd, nullptr, Remaining, 0 );
        if ( Copied <= 0 )
        {
            break;
        }
        Remaining -= static_cast<USize>( Copied );
    }

    ::close( SrcFd );
    ::close( DstFd );
    return {};
    #endif
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FPlatformFileSystem::MoveFile (
    const FPath &InSource, const FPath &InDestination, const Bool bOverwrite ) noexcept
{
    if ( not bOverwrite and FileExists( InDestination ) )
    {
        return MakeUnexpected( EFileError::AlreadyExists );
    }

    if ( ::rename( InSource.ToCString(), InDestination.ToCString() ) == 0 )
    {
        return {};
    }

    if ( errno == EXDEV )
    {
        auto CopyResult = CopyFile( InSource, InDestination, bOverwrite );
        if ( not CopyResult )
        {
            return CopyResult;
        }
        return DeleteFile( InSource );
    }

    return MakeUnexpected( Internal::MapPlatformError( errno ) );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FPlatformFileSystem::ForEachEntry (
    const FPath &InPath, const Bool bRecursive, const TFunction<Bool( const FPath &, Bool )> &InCallback ) const noexcept
{
    return Internal::PlatformEnumerateEntries( InPath, bRecursive, InCallback );
}

/* */

Lumen::TExpected<Lumen::Filesystem::FFileStat, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileSystem::GetStat ( const FPath &InPath ) const noexcept
{
    struct stat St{};
    if ( ::stat( InPath.ToCString(), &St ) != 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( errno ) );
    }

    FFileStat Stat;
    Stat.bExists      = true;
    Stat.bIsDirectory = S_ISDIR( St.st_mode );
    Stat.bIsReadOnly  = ( St.st_mode & S_IWUSR ) == 0;
    Stat.FileSize     = static_cast<UInt64>( St.st_size );
    #if defined( LUMEN_PLATFORM_MACOS )
    Stat.LastModifiedTime =
        static_cast<UInt64>( St.st_mtimespec.tv_sec ) * 1000ULL + static_cast<UInt64>( St.st_mtimespec.tv_nsec ) / 1000000ULL;
    #else
    Stat.LastModifiedTime =
        ( static_cast<UInt64>( St.st_mtim.tv_sec ) * 1000ULL ) + ( static_cast<UInt64>( St.st_mtim.tv_nsec ) / 1000000ULL );
    #endif
    return Stat;
}

#endif
