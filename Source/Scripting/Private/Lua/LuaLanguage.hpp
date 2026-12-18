/**
 * @file LuaLanguage.hpp
 * @brief The Lua language: what the scripting layer registers.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Scripting/ScriptLanguage.hpp>

#include <Templates/Array.hpp>
#include <Templates/Function.hpp>

namespace Lumen
{

namespace Lua
{

    /**
     * @class FLuaLanguage
     * @brief Creates Lua contexts. Registered by the Scripting plugin under the name `Lua` and the extension `.lua`.
     */
    class FLuaLanguage final : public Scripting::IScriptLanguage
    {
    public:

        /** @brief Where `print` goes: the context name and the line. The default writes to the log. */
        using FOutputHandler = TFunction<void( FStringView InContext, FStringView InText )>;

        FLuaLanguage () noexcept;

    public:

        [[nodiscard]] FStringView GetName () const noexcept override;
        [[nodiscard]] TSpan<const FStringView> GetExtensions () const noexcept override;

        [[nodiscard]] Script::TScriptResult<TUniquePtr<Scripting::IScriptContext>>
        CreateContext ( const Scripting::FScriptContextDesc &InDesc ) noexcept override;

        /** @brief Replaces where `print` writes; an empty handler restores the log. */
        void SetOutputHandler ( FOutputHandler InHandler ) noexcept;

        /** @brief Delivers one line printed by a script. */
        void Print ( FStringView InContext, FStringView InText ) const noexcept;

    private:

        TArray<FStringView, 1U> Extensions;
        FOutputHandler Output;
    };

} // namespace Lua

} // namespace Lumen
