/**
 * @file WindowsPlatformFileSystem.hpp
 * @brief Windows platform file system implementation.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )

    #include <Filesystem/IFileSystem.hpp>

namespace Lumen
{

namespace Filesystem
{

    /**
     * @class FPlatformFileSystem
     * @brief Represents the platform file system.
     */
    class FPlatformFileSystem final : public IFileSystem
    {
    public:

        ~FPlatformFileSystem () noexcept override = default;

        /* */

        [[nodiscard]] TExpected<TUniquePtr<IFileHandle>, EFileError>
        OpenFile ( const FPath &InPath, const EFileAccess InAccess, const EFileMode InMode ) noexcept override;

        /* */

        [[nodiscard]] Bool FileExists ( const FPath &InPath ) const noexcept override;

        /* */

        [[nodiscard]] Bool DirectoryExists ( const FPath &InPath ) const noexcept override;

        /* */

        TExpected<void, EFileError> DeleteFile ( const FPath &InPath ) noexcept override;

        /* */

        TExpected<void, EFileError> DeleteDirectory ( const FPath &InPath, const Bool bRecursive ) noexcept override;

        /* */

        TExpected<void, EFileError> CreateDirectory ( const FPath &InPath ) noexcept override;

        /* */

        TExpected<void, EFileError> CreateDirectories ( const FPath &InPath ) noexcept override; // NOLINT(misc-no-recursion)

        /* */

        TExpected<void, EFileError>
        CopyFile ( const FPath &InSource, const FPath &InDestination, const Bool bOverwrite ) noexcept override;

        /* */

        TExpected<void, EFileError>
        MoveFile ( const FPath &InSource, const FPath &InDestination, const Bool bOverwrite ) noexcept override;

        /* */

        [[nodiscard]] TExpected<void, EFileError>
        ForEachEntry ( const FPath &InPath,
                       const Bool bRecursive,
                       const TFunction<Bool( const FPath &, Bool )> &InCallback ) const noexcept override;

        /* */

        [[nodiscard]] TExpected<FFileStat, EFileError> GetStat ( const FPath &InPath ) const noexcept override;
    };

} // namespace Filesystem

} // namespace Lumen

#endif
