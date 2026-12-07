/**
 * @file MemoryFileHandle.hpp
 * @brief Read/write handle over a snapshot of one in-memory file.
 */

#pragma once

#include <Filesystem/IFileHandle.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Filesystem
{

    /**
     * @class FMemoryFileHandle
     * @brief Read/write handle over a snapshot of one in-memory file.
     */
    class FMemoryFileHandle final : public IFileHandle
    {
    public:

        explicit FMemoryFileHandle ( TVector<Byte> InData ) noexcept;

    public:

        TExpected<USize, EFileError> Read ( const TSpan<Byte> OutBuffer ) noexcept override;

        /* */

        TExpected<USize, EFileError> Write ( const TSpan<const Byte> InBuffer ) noexcept override;

        /* */

        TExpected<Int64, EFileError> Seek ( const Int64 InOffset, const ESeekOrigin InOrigin ) noexcept override;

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

        TVector<Byte> Data;
        USize Cursor = 0U;
    };

} // namespace Filesystem

} // namespace Lumen
