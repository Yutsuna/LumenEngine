/**
 * @file StableStringArena.hpp
 * @brief Chunked kernel-lifetime storage for plugin names and diagnostics.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <LaunchExport.hpp>
#include <Memory/UniquePtr.hpp>
#include <String/StringView.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{
namespace Launch
{

    /**
     * @class FStableStringArena
     * @brief Interns strings without individual frees or pointer invalidation until kernel shutdown.
     */
    class LAUNCH_EXPORT FStableStringArena final : public FNonCopyable
    {
    public:

        [[nodiscard]] FStringView Intern ( FStringView InText ) noexcept;

    private:

        struct FChunk
        {
            TUniquePtr<AnsiChar[]> Storage;
            USize Capacity = 0ULL;
            USize Used     = 0ULL;
        };

    private:

        TVector<TUniquePtr<FChunk>> Chunks;
    };

} // namespace Launch
} // namespace Lumen
