/**
 * @file PlatformDynamicLibrary.hpp
 * @brief Portable dynamic-library loading with owned OS errors.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>
#include <CoreExport.hpp>
#include <String/String.hpp>
#include <String/StringView.hpp>
#include <Templates/Expected.hpp>

namespace Lumen
{

namespace HAL
{

    /**
     * @struct FDynamicLibraryError
     * @brief Owned diagnostic independent of the loaded library's lifetime.
     */
    struct CORE_EXPORT FDynamicLibraryError
    {
        FString Message;
    };

    /**
     * @class FPlatformDynamicLibrary
     * @brief Move-only native module handle. Callers must prove quiescence before Unload.
     */
    class CORE_EXPORT FPlatformDynamicLibrary final : public FNonCopyable
    {
    public:

        FPlatformDynamicLibrary () noexcept = default;
        FPlatformDynamicLibrary ( FPlatformDynamicLibrary &&InOther ) noexcept;
        FPlatformDynamicLibrary &operator=( FPlatformDynamicLibrary &&InOther ) noexcept;
        ~FPlatformDynamicLibrary () noexcept;

    public:

        [[nodiscard]] static TExpected<FPlatformDynamicLibrary, FDynamicLibraryError> Load ( FStringView InPath ) noexcept;
        [[nodiscard]] TExpected<void *, FDynamicLibraryError> GetSymbol ( FStringView InName ) const noexcept;
        void Unload () noexcept;
        [[nodiscard]] Bool IsValid () const noexcept;

    private:

        explicit FPlatformDynamicLibrary ( void *InHandle ) noexcept;

    private:

        void *Handle = nullptr;
    };

} // namespace HAL

} // namespace Lumen
