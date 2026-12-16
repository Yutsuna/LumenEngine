/**
 * @file WindowsPlatformFileHandle.hpp
 * @brief Windows platform file handle.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )

    #include <Filesystem/IFileHandle.hpp>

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

    /**
     * @class FPlatformFileHandle
     * @brief Represents a platform file handle.
     */
    class FPlatformFileHandle final : public IFileHandle
    {
    public:

        explicit FPlatformFileHandle ( HANDLE InHandle ) noexcept;

        /* */

        ~FPlatformFileHandle () noexcept override;

        /* */

        [[nodiscard]] TExpected<USize, EFileError> Read ( TSpan<Byte> OutBuffer ) noexcept override;

        /* */

        [[nodiscard]] TExpected<USize, EFileError> Write ( TSpan<const Byte> InBuffer ) noexcept override;

        /* */

        [[nodiscard]] TExpected<Int64, EFileError> Seek ( const Int64 Offset, const ESeekOrigin Origin ) noexcept override;

        /* */

        [[nodiscard]] Int64 Tell () const noexcept override;

        /* */

        [[nodiscard]] UInt64 Size () const noexcept override;

        /* */

        TExpected<void, EFileError> Flush () noexcept override;

        /* */

        [[nodiscard]] TSpan<const Byte> Map () noexcept override;

        /* */

        void Unmap () noexcept override;

    private:

        HANDLE FileHandle    = INVALID_HANDLE_VALUE;
        HANDLE MappingHandle = nullptr;
        Byte *MappedData     = nullptr;
        USize MappedSize     = 0;
    };

} // namespace Filesystem

} // namespace Lumen

#endif
