/**
 * @file LuaLanguage.cpp
 * @brief The Lua language.
 */

#include <Lua/LuaLanguage.hpp>

#include <Logging/Logger.hpp>

#include <Lua/Context/LuaContext.hpp>

LUMEN_LOG_DEFINE_CATEGORY( LogLua, "Lua" );

/**
 * Public
 */

Lumen::Lua::FLuaLanguage::FLuaLanguage () noexcept : Extensions{ FStringView( ".lua" ) }
{
    /* */
}

/* */

Lumen::FStringView Lumen::Lua::FLuaLanguage::GetName () const noexcept
{
    return "Lua";
}

/* */

Lumen::TSpan<const Lumen::FStringView> Lumen::Lua::FLuaLanguage::GetExtensions () const noexcept
{
    return Extensions;
}

/* */

Lumen::Script::TScriptResult<Lumen::TUniquePtr<Lumen::Scripting::IScriptContext>>
Lumen::Lua::FLuaLanguage::CreateContext ( const Scripting::FScriptContextDesc &InDesc ) noexcept
{
    TUniquePtr<FLuaContext> Context = MakeUnique<FLuaContext>( InDesc, *this );
    LUMEN_TRY( Context->Initialize() );
    return TUniquePtr<Scripting::IScriptContext>( std::move( Context ) );
}

/* */

void Lumen::Lua::FLuaLanguage::SetOutputHandler ( FOutputHandler InHandler ) noexcept
{
    Output = std::move( InHandler );
}

/* */

void Lumen::Lua::FLuaLanguage::Print ( const FStringView InContext, const FStringView InText ) const noexcept
{
    if ( Output )
    {
        Output( InContext, InText );
        return;
    }
    LUMEN_LOG_DISPLAY( LogLua, "[{}] {}", InContext, InText );
}
