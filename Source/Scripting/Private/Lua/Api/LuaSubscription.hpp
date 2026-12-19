/**
 * @file LuaSubscription.hpp
 * @brief The handle a script gets when it subscribes to an event: a script object like any other.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/BusScriptCodec.hpp>

#include <Memory/SharedPtr.hpp>

#include <Script/ScriptValue.hpp>

#include <Templates/Array.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @struct FLuaSubscription
     * @brief A by-name event subscription; copies share it, and the last one to go disconnects it.
     */
    struct FLuaSubscription final
    {
        TSharedPtr<Runtime::FScriptSubscription> Held;

        /** @brief Disconnects from the event. */
        void Unsubscribe () noexcept
        {
            Held.Reset();
        }

        [[nodiscard]] Bool IsActive () const noexcept
        {
            return static_cast<Bool>( Held );
        }
    };

} // namespace Lua

namespace Script
{

    template <> struct TObjectTraits<Lua::FLuaSubscription>
    {
        static constexpr FStringView Name = "Subscription";

        static constexpr TArray<FMethod, 2U> Methods{ {
            MakeMethod<Lua::FLuaSubscription, &Lua::FLuaSubscription::Unsubscribe>( "Unsubscribe" ),
            MakeMethod<Lua::FLuaSubscription, &Lua::FLuaSubscription::IsActive>( "IsActive" ),
        } };
    };

} // namespace Script

} // namespace Lumen
