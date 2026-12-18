/**
 * @file ConsoleHistory.hpp
 * @brief Bounded list of the lines the console executed, optionally kept in a file.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Filesystem/FileTypes.hpp>
#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <Memory/Span.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @class FConsoleHistory
     * @brief Executed lines, oldest first, the oldest dropped beyond the capacity.
     */
    class FConsoleHistory final
    {
    public:

        explicit FConsoleHistory ( USize InCapacity ) noexcept;

        /** @brief Appends a line; blank lines and a repeat of the latest line are ignored. */
        void Add ( FStringView InLine ) noexcept;

        [[nodiscard]] TSpan<const FString> GetLines () const noexcept;

        /**
         * @brief Adds the lines of InFile, as a previous session left them.
         * @return Success also when the file does not exist yet; any other failure.
         */
        [[nodiscard]] TExpected<void, Filesystem::EFileError> Load ( Filesystem::IFileSystem &InFileSystem,
                                                                     const Filesystem::FPath &InFile ) noexcept;

        /** @brief Writes the lines to InFile, one per line; a line holding a line break is not written. */
        [[nodiscard]] TExpected<void, Filesystem::EFileError> Save ( Filesystem::IFileSystem &InFileSystem,
                                                                     const Filesystem::FPath &InFile ) const noexcept;

    private:

        TVector<FString> Lines;
        USize Capacity = 0ULL;
    };

} // namespace DevConsole

} // namespace Lumen
