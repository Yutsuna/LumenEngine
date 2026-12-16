/**
 * @file WindowsPlatformFileHelpers.hpp
 * @brief Shared Windows platform helpers for the filesystem implementations.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )

    #include <Filesystem/FileTypes.hpp>
    #include <String/String.hpp>
    #include <String/StringView.hpp>

    #include <string>

extern "C"
{
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
}

/** windows.h defines these as A/W aliases, which collide with the IFileSystem virtual methods. */
    #undef DeleteFile
    #undef CreateDirectory
    #undef CopyFile
    #undef MoveFile

namespace Lumen
{

namespace Filesystem
{

    namespace Internal
    {

        /** @brief Maps a platform error code to a Lumen file error. */
        [[nodiscard]] inline EFileError MapPlatformError ( const DWORD ErrorCode ) noexcept
        {
            switch ( ErrorCode )
            {
            case ERROR_FILE_NOT_FOUND:
            case ERROR_PATH_NOT_FOUND:
                return EFileError::NotFound;
            case ERROR_ACCESS_DENIED:
                return EFileError::AccessDenied;
            case ERROR_ALREADY_EXISTS:
            case ERROR_FILE_EXISTS:
                return EFileError::AlreadyExists;
            case ERROR_DISK_FULL:
            case ERROR_HANDLE_DISK_FULL:
                return EFileError::DiskFull;
            case ERROR_INVALID_HANDLE:
                return EFileError::InvalidHandle;
            case ERROR_FILENAME_EXCED_RANGE:
                return EFileError::PathTooLong;
            case ERROR_SHARING_VIOLATION:
            case ERROR_LOCK_VIOLATION:
                return EFileError::SharingViolation;
            case ERROR_DIRECTORY:
                return EFileError::NotADirectory;
            default:
                return EFileError::Unknown;
            }
        }

        /* */

        [[nodiscard]] inline std::wstring Utf8ToWide ( const FStringView InUtf8 )
        {
            if ( InUtf8.empty() )
            {
                return {};
            }

            const Int32 Required =
                ::MultiByteToWideChar( CP_UTF8, 0, InUtf8.data(), static_cast<Int32>( InUtf8.size() ), nullptr, 0 );
            std::wstring Result( static_cast<USize>( Required ), L'\0' );
            ::MultiByteToWideChar( CP_UTF8, 0, InUtf8.data(), static_cast<Int32>( InUtf8.size() ), Result.data(), Required );
            return Result;
        }

        /* */

        [[nodiscard]] inline FString WideToUtf8 ( const wchar_t *InWide )
        {
            if ( InWide == nullptr or *InWide == L'\0' )
            {
                return {};
            }

            const Int32 Required = ::WideCharToMultiByte( CP_UTF8, 0, InWide, -1, nullptr, 0, nullptr, nullptr );
            FString Result;
            Result.resize( static_cast<USize>( Required - 1 ) );
            ::WideCharToMultiByte( CP_UTF8, 0, InWide, -1, Result.data(), Required, nullptr, nullptr );
            return Result;
        }

    } // namespace Internal

} // namespace Filesystem

} // namespace Lumen

#endif
