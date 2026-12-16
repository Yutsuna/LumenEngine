/**
 * @file OwnedRegistry.hpp
 * @brief Name-keyed registry whose entries live as long as one of their owning modules.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>
#include <Core/NonMovable.hpp>
#include <Memory/UniquePtr.hpp>
#include <String/String.hpp>
#include <String/StringView.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @struct FOwnedCollision
     * @brief A registration refused because the name already holds a different entry.
     */
    struct FOwnedCollision final
    {
        FString Name;  /**< Spelling of the first registration. */
        FString Owner; /**< Oldest owner still holding the entry. */
    };

    /**
     * @struct TOwnedRegistration
     * @brief Outcome of an accepted registration.
     */
    template <typename TEntry> struct TOwnedRegistration final
    {
        TEntry *Entry = nullptr; /**< Stable until the last owner releases it. */
        Bool bCreated = false;   /**< False when an equivalent entry was shared. */
    };

    /**
     * @class TOwnedRegistry
     * @brief Entries shared between owning modules, removed when the last owner releases them.
     * @details Names compare case-insensitively and keep the first registration's spelling.
     *          Lookup is a linear scan: registries are wiring-scale, never per-frame hashes.
     *          A release inside a dispatch scope hides the entry at once and destroys it when
     *          the outermost scope closes, so held entry pointers stay valid meanwhile. Not
     *          thread-safe: confined to the game thread like the providers that own it.
     */
    template <typename TEntry> class TOwnedRegistry final : public FNonCopyable
    {
    public:

        /**
         * @class FDispatchScope
         * @brief Defers entry destruction while its owner walks or calls registered entries.
         */
        class FDispatchScope final : public FNonCopyable, public FNonMovable
        {
        public:

            explicit FDispatchScope ( TOwnedRegistry &InRegistry ) noexcept;
            ~FDispatchScope () noexcept;

        private:

            TOwnedRegistry &Registry;
        };

        TOwnedRegistry () noexcept = default;

        /**
         * @brief Adds InOwner to the entry named InName, creating it from InEntry when absent.
         * @param InEntry Moved from only when the entry is created.
         * @param InIsEquivalent ( StoredName, StoredEntry, InEntry ) -> Bool: may they be shared?
         */
        template <typename TEquivalent>
        [[nodiscard]] TExpected<TOwnedRegistration<TEntry>, FOwnedCollision>
        Register ( FStringView InName, FStringView InOwner, TEntry &&InEntry, TEquivalent &&InIsEquivalent ) noexcept;

        /**
         * @brief Drops InOwner from every entry, removing those left without owners.
         * @param InOnRemoved ( Name, Entry ) called once per removed entry.
         */
        template <typename TOnRemoved> void ReleaseOwner ( FStringView InOwner, TOnRemoved &&InOnRemoved ) noexcept;
        void ReleaseOwner ( FStringView InOwner ) noexcept;

        [[nodiscard]] TEntry *Find ( FStringView InName ) noexcept;

        /** @brief Visits ( Name, Entry ) in registration order; entries added meanwhile are not visited. */
        template <typename TCallback> void ForEach ( TCallback &&InCallback ) noexcept;

        /** @brief Removes every entry, whoever owns it. */
        void Clear () noexcept;

        [[nodiscard]] FDispatchScope BeginDispatch () noexcept;

    private:

        /**
         * INFO: A slot without owners is a tombstone awaiting the end of the outermost dispatch.
         */
        struct FSlot final
        {
            FString Name;
            TVector<FString> Owners;
            TEntry Entry;
        };

        [[nodiscard]] FSlot *FindSlot ( FStringView InName ) noexcept;
        /** @brief Visits the live slots under a dispatch scope. */
        template <typename TVisitor> void ForEachSlot ( TVisitor &&InVisitor ) noexcept;
        void Purge () noexcept;

        TVector<TUniquePtr<FSlot>> Slots; /**< Indirection keeps entry addresses stable. */
        UInt32 DispatchDepth = 0U;
    };

} // namespace Runtime

} // namespace Lumen

#include "Inline/OwnedRegistry.inl"
