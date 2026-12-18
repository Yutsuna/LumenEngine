/**
 * @file ConsoleHandles.hpp
 * @brief Names ("#3") for the C++ objects a console command returned, so later commands can use them.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SlotStorage.hpp>

#include <Script/ScriptValue.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @class FConsoleHandleTable
     * @brief Keeps returned objects alive under short names until the user releases them.
     * @details A name is "#" and the slot number counted from 1, followed by ".generation" once the
     *          slot was reused, so a name never designates a later object than the one it was given for.
     */
    class FConsoleHandleTable final
    {
    public:

        /**
         * @brief Keeps every object node of InOutValue, at any depth, and replaces it with its name.
         * @return The name of InOutValue itself when it was an object node; empty otherwise.
         */
        [[nodiscard]] FString Stash ( Script::FValue &InOutValue ) noexcept;

        /** @brief Replaces every string node naming a kept object with that object, at any depth. */
        void Resolve ( Script::FValue &InOutValue ) const noexcept;

        /** @brief Forgets the object named InName; false when no kept object has that name. */
        [[nodiscard]] Bool Release ( FStringView InName ) noexcept;

        /** @brief Visits ( Name, TypeName ) in slot order. */
        template <typename TCallback> void ForEach ( TCallback &&InCallback ) const noexcept;

        [[nodiscard]] USize GetCount () const noexcept;

        /** @brief Forgets every kept object; the names given so far stay stale for good. */
        void Clear () noexcept;

    private:

        [[nodiscard]] static FString MakeName ( FSlotHandle InHandle ) noexcept;
        [[nodiscard]] static TOptional<FSlotHandle> ParseName ( FStringView InName ) noexcept;

        TSlotStorage<Script::FValue> Objects;
    };

} // namespace DevConsole

} // namespace Lumen

#include "Inline/ConsoleHandles.inl"
