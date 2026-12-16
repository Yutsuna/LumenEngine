/**
 * @file UnixPlatformFileHandle.hpp
 * @brief Unix platform file handle.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>

#if defined( LUMEN_PLATFORM_UNIX )

    #include <Filesystem/IFileHandle.hpp>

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

        explicit FPlatformFileHandle ( const Int32 InFd ) noexcept;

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

        Int32 FileDescriptor = -1;
        Byte *MappedData     = nullptr;
        USize MappedSize     = 0;
    };

} // namespace Filesystem

} // namespace Lumen

#endif
