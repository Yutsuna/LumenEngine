/**
 * @file UnixPlatformFileHelpers.hpp
 * @brief Shared Unix platform helpers for the filesystem implementations.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_UNIX )

    #include <Filesystem/FileTypes.hpp>

extern "C"
{
    #include <cerrno>
}

namespace Lumen
{

namespace Filesystem
{

    namespace Internal
    {

        /** @brief Maps a platform error code to a Lumen file error. */
        [[nodiscard]] inline EFileError MapPlatformError ( const Int32 ErrorCode ) noexcept
        {
            switch ( ErrorCode )
            {
            case ENOENT:
                return EFileError::NotFound;
            case EACCES:
            case EPERM:
                return EFileError::AccessDenied;
            case EEXIST:
                return EFileError::AlreadyExists;
            case ENOSPC:
            case EDQUOT:
                return EFileError::DiskFull;
            case EBADF:
                return EFileError::InvalidHandle;
            case ENAMETOOLONG:
                return EFileError::PathTooLong;
            case EISDIR:
                return EFileError::IsADirectory;
            case ENOTDIR:
                return EFileError::NotADirectory;
            case EIO:
                return EFileError::IoError;
            default:
                return EFileError::Unknown;
            }
        }

    } // namespace Internal

} // namespace Filesystem

} // namespace Lumen

#endif
