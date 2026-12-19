/**
 * @file ParserArena.hpp
 * @brief Owns the temporaries borrowed by deserialized views.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Memory/UniquePtr.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @class FParserArena
     * @brief Typed storage with stable addresses, destroyed as a whole.
     * @details Set it on FDeserializeOptions::Arena to bind borrowed views; they die with the arena.
     */
    class FParserArena final : public FNonCopyable
    {
    public:

        /** @brief Value-initializes a new TValue that lives as long as the arena. */
        template <typename TValue> [[nodiscard]] TValue &Emplace () noexcept;

    private:

        struct IBlock
        {
            virtual ~IBlock () noexcept = default;
        };

        template <typename TValue> struct TBlock final : IBlock
        {
            TValue Value{};
        };

    private:

        TVector<TUniquePtr<IBlock>> Blocks;
    };

} // namespace Parser

} // namespace Lumen

#include "Inline/ParserArena.inl"
