/**
 * @file File.hpp
 * @brief Static helper facade for file operations.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>
#include <Filesystem/FileTypes.hpp>
#include <Filesystem/Path.hpp>
#include <Memory/Span.hpp>
#include <String/String.hpp>
#include <String/StringView.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Filesystem
{

    class IFileSystem;

    /**
     * @class FFile
     * @brief High-level monadic static utility facade for file I/O.
     */
    class CORE_EXPORT FFile
    {
    public:

        [[nodiscard]] static Bool Exists ( const FPath &InPath ) noexcept;

        [[nodiscard]] static TExpected<FString, EFileError> ReadAllText ( const FPath &InPath );
        [[nodiscard]] static TExpected<TVector<Byte>, EFileError> ReadAllBytes ( const FPath &InPath );

        /** @brief Reads text through an injected filesystem instead of the process-wide default. */
        [[nodiscard]] static TExpected<FString, EFileError> ReadAllText ( IFileSystem &InFileSystem, const FPath &InPath );
        /** @brief Reads bytes through an injected filesystem instead of the process-wide default. */
        [[nodiscard]] static TExpected<TVector<Byte>, EFileError> ReadAllBytes ( IFileSystem &InFileSystem, const FPath &InPath );
        /** @brief Writes text through an injected filesystem instead of the process-wide default. */
        static TExpected<void, EFileError>
        WriteAllText ( IFileSystem &InFileSystem, const FPath &InPath, FStringView InContent ) noexcept;

        static TExpected<void, EFileError> WriteAllText ( const FPath &InPath, FStringView InContent ) noexcept;
        static TExpected<void, EFileError> WriteAllBytes ( const FPath &InPath, TSpan<const Byte> InData ) noexcept;

        static TExpected<void, EFileError> Delete ( const FPath &InPath ) noexcept;
        static TExpected<void, EFileError>
        Copy ( const FPath &InSource, const FPath &InDestination, Bool bOverwrite = true ) noexcept;
        static TExpected<void, EFileError>
        Move ( const FPath &InSource, const FPath &InDestination, Bool bOverwrite = true ) noexcept;

        [[nodiscard]] static TExpected<UInt64, EFileError> GetSize ( const FPath &InPath ) noexcept;
    };

} // namespace Filesystem

} // namespace Lumen