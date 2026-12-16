/**
 * @file WindowsPlatformFileSystem.cpp
 * @brief Windows platform file system implementation.
 */

#include <Filesystem/Windows/WindowsPlatformFileSystem.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )

    #include <Filesystem/Directory.hpp>
    #include <Filesystem/Windows/WindowsPlatformFileHandle.hpp>
    #include <Filesystem/Windows/WindowsPlatformFileHelpers.hpp>

    #include <Memory/UniquePtr.hpp>

/**
 * Public
 */

Lumen::TExpected<Lumen::TUniquePtr<Lumen::Filesystem::IFileHandle>, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileSystem::OpenFile ( const FPath &InPath,
                                                   const EFileAccess InAccess,
                                                   const EFileMode InMode ) noexcept
{
    DWORD DesiredAccess = 0;
    if ( HasAnyFlags( InAccess, EFileAccess::Read ) )
    {
        DesiredAccess |= GENERIC_READ;
    }
    if ( HasAnyFlags( InAccess, EFileAccess::Write ) )
    {
        DesiredAccess |= GENERIC_WRITE;
    }

    DWORD Disposition = OPEN_EXISTING;
    switch ( InMode )
    {
    case EFileMode::OpenExisting:
        Disposition = OPEN_EXISTING;
        break;
    case EFileMode::CreateAlways:
        Disposition = CREATE_ALWAYS;
        break;
    case EFileMode::OpenOrCreate:
    case EFileMode::Append:
        Disposition = OPEN_ALWAYS;
        break;
    }

    const std::wstring Wide = Internal::Utf8ToWide( InPath.ToString() );
    HANDLE Handle = ::CreateFileW( Wide.c_str(), DesiredAccess, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, Disposition,
                                   FILE_ATTRIBUTE_NORMAL, nullptr );

    if ( Handle == INVALID_HANDLE_VALUE )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
    }

    auto FileHandle = MakeUnique<FPlatformFileHandle>( Handle );
    if ( InMode == EFileMode::Append )
    {
        ( void )FileHandle->Seek( 0, ESeekOrigin::End );
    }

    return TUniquePtr<IFileHandle>( FileHandle.Release() );
}

/* */

Lumen::Bool Lumen::Filesystem::FPlatformFileSystem::FileExists ( const FPath &InPath ) const noexcept
{
    const DWORD Attr = ::GetFileAttributesW( Internal::Utf8ToWide( InPath.ToString() ).c_str() );
    return ( Attr != INVALID_FILE_ATTRIBUTES ) and ( ( Attr & FILE_ATTRIBUTE_DIRECTORY ) == 0U );
}

/* */

Lumen::Bool Lumen::Filesystem::FPlatformFileSystem::DirectoryExists ( const FPath &InPath ) const noexcept
{
    const DWORD Attr = ::GetFileAttributesW( Internal::Utf8ToWide( InPath.ToString() ).c_str() );
    return ( Attr != INVALID_FILE_ATTRIBUTES ) and ( ( Attr & FILE_ATTRIBUTE_DIRECTORY ) != 0U );
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileSystem::DeleteFile ( const FPath &InPath ) noexcept
{
    if ( ::DeleteFileW( Internal::Utf8ToWide( InPath.ToString() ).c_str() ) == 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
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

    if ( ::RemoveDirectoryW( Internal::Utf8ToWide( InPath.ToString() ).c_str() ) == 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
Lumen::Filesystem::FPlatformFileSystem::CreateDirectory ( const FPath &InPath ) noexcept
{
    if ( ::CreateDirectoryW( Internal::Utf8ToWide( InPath.ToString() ).c_str(), nullptr ) == 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError>
    Lumen::Filesystem::FPlatformFileSystem::CreateDirectories /**< NOLINT(misc-no-recursion) */
    ( const FPath &InPath ) noexcept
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
    if ( ::CopyFileExW( Internal::Utf8ToWide( InSource.ToString() ).c_str(),
                        Internal::Utf8ToWide( InDestination.ToString() ).c_str(), nullptr, nullptr, nullptr,
                        bOverwrite ? 0 : COPY_FILE_FAIL_IF_EXISTS ) == 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Filesystem::FPlatformFileSystem::MoveFile (
    const FPath &InSource, const FPath &InDestination, const Bool bOverwrite ) noexcept
{
    DWORD Flags = MOVEFILE_COPY_ALLOWED;
    if ( bOverwrite )
    {
        Flags |= MOVEFILE_REPLACE_EXISTING;
    }

    if ( ::MoveFileExW( Internal::Utf8ToWide( InSource.ToString() ).c_str(),
                        Internal::Utf8ToWide( InDestination.ToString() ).c_str(), Flags ) == 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
    }
    return {};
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
    WIN32_FILE_ATTRIBUTE_DATA Data;
    if ( ::GetFileAttributesExW( Internal::Utf8ToWide( InPath.ToString() ).c_str(), GetFileExInfoStandard, &Data ) == 0 )
    {
        return MakeUnexpected( Internal::MapPlatformError( ::GetLastError() ) );
    }

    FFileStat Stat;
    Stat.bExists      = true;
    Stat.bIsDirectory = ( Data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) != 0;
    Stat.bIsReadOnly  = ( Data.dwFileAttributes & FILE_ATTRIBUTE_READONLY ) != 0;
    Stat.FileSize     = ( static_cast<UInt64>( Data.nFileSizeHigh ) << 32U ) | static_cast<UInt64>( Data.nFileSizeLow );

    ULARGE_INTEGER Time;
    Time.LowPart          = Data.ftLastWriteTime.dwLowDateTime;
    Time.HighPart         = Data.ftLastWriteTime.dwHighDateTime;
    Stat.LastModifiedTime = ( Time.QuadPart - 116444736000000000ULL ) / 10000ULL;
    return Stat;
}

#endif
