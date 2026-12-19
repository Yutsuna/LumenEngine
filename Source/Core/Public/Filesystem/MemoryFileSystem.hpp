/**
 * @file MemoryFileSystem.hpp
 * @brief In-memory implementation of IFileSystem for virtual files and tests.
 */

#pragma once

#include <CoreExport.hpp>
#include <Filesystem/FileTypes.hpp>
#include <Filesystem/IFileSystem.hpp>
#include <HAL/PlatformMutex.hpp>
#include <Templates/Map.hpp>
#include <Templates/Vector.hpp>

// windows.h (pulled in by the platform mutex header) defines these as Win32 macros.
#if defined( DeleteFile )
    #undef DeleteFile
#endif
#if defined( CreateDirectory )
    #undef CreateDirectory
#endif
#if defined( CopyFile )
    #undef CopyFile
#endif
#if defined( MoveFile )
    #undef MoveFile
#endif

namespace Lumen
{

namespace Filesystem
{

    /**
     * @class FMemoryFileSystem
     * @brief In-memory IFileSystem: virtual files with the same contract as the platform filesystem.
     * @details Directories are implicit: one exists for enumeration while a file lies under it. LastModifiedTime is
     *          a revision counter advanced by AddFile, not a timestamp.
     */
    class CORE_EXPORT FMemoryFileSystem final : public IFileSystem
    {
    public:

        /** @brief Adds or replaces one in-memory file. */
        TExpected<void, EFileError> AddFile ( FStringView InPath, FStringView InContent ) noexcept;

        [[nodiscard]] TExpected<TUniquePtr<IFileHandle>, EFileError>
        OpenFile ( const FPath &InPath, EFileAccess InAccess, EFileMode InMode ) noexcept override;

        [[nodiscard]] Bool FileExists ( const FPath &InPath ) const noexcept override;
        [[nodiscard]] Bool DirectoryExists ( const FPath &InPath ) const noexcept override;

        TExpected<void, EFileError> DeleteFile ( const FPath &InPath ) noexcept override;
        TExpected<void, EFileError> DeleteDirectory ( const FPath &InPath, Bool bRecursive = false ) noexcept override;

        TExpected<void, EFileError> CreateDirectory ( const FPath &InPath ) noexcept override;
        TExpected<void, EFileError> CreateDirectories ( const FPath &InPath ) noexcept override;

        TExpected<void, EFileError>
        CopyFile ( const FPath &InSource, const FPath &InDestination, Bool bOverwrite = true ) noexcept override;
        TExpected<void, EFileError>
        MoveFile ( const FPath &InSource, const FPath &InDestination, Bool bOverwrite = true ) noexcept override;

        [[nodiscard]] TExpected<FFileStat, EFileError> GetStat ( const FPath &InPath ) const noexcept override;

        [[nodiscard]] TExpected<void, EFileError>
        ForEachEntry ( const FPath &InPath,
                       Bool bRecursive,
                       const TFunction<Bool( const FPath &, Bool )> &InCallback ) const noexcept override;

    private:

        struct FEntry final
        {
            TVector<Byte> Data;
            UInt64 LastModified = 0ULL;
        };

        mutable HAL::FPlatformSharedMutex Mutex;
        TMap<FString, FEntry> Files;
        UInt64 Revision = 0ULL; ///< Only access under Mutex.
    };

} // namespace Filesystem

} // namespace Lumen
