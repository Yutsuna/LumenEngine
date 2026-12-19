/**
 * @file LuaApiAccess.cpp
 * @brief Reaching the engine API from inside a Lua function.
 */

#include <Lua/Api/LuaApiAccess.hpp>

#include <Lua/State/LuaState.hpp>

/**
 * Public
 */

Lumen::Script::TScriptResult<const Lumen::Scripting::FScriptApi *> Lumen::Lua::RequireApi ( lua_State *const InState ) noexcept
{
    const Scripting::FScriptApi *const Api = FLuaState::Of( InState ).GetHost().GetApi();
    if ( Api == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable,
                                          "the script API is not installed in this context." );
    }
    return Api;
}

/* */

Lumen::FStringView Lumen::Lua::StringAt ( lua_State *const InState, const Int32 InIndex ) noexcept
{
    USize Length               = 0U;
    const AnsiChar *const Text = lua_tolstring( InState, InIndex, &Length );
    return Text != nullptr ? FStringView( Text, Length ) : FStringView();
}
