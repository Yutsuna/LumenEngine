/**
 * @file LuaSandbox.cpp
 * @brief The environment a script runs in.
 */

#include <Lua/LuaSandbox.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <Lua/LuaContext.hpp>
#include <Lua/LuaLanguage.hpp>
#include <Lua/LuaValue.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief A script found by `require`. */
struct FModuleSource
{
    Lumen::FString Text;
    Lumen::FString ChunkName;
};

/* */

Lumen::Bool IsValidModuleName ( const Lumen::FStringView InName ) noexcept
{
    if ( InName.empty() or InName.front() == '.' or InName.back() == '.' )
    {
        return false;
    }
    Lumen::AnsiChar Previous = '\0';
    for ( const Lumen::AnsiChar Character : InName )
    {
        const Lumen::Bool bAllowed =
            Lumen::IsAlphaNumeric( Character ) or Character == '_' or Character == '-' or Character == '.';
        if ( not bAllowed or ( Character == '.' and Previous == '.' ) )
        {
            return false;
        }
        Previous = Character;
    }
    return true;
}

/* */

/** @brief Looks `InName` up as `<name>.lua` under each root of the context. */
Lumen::Script::TScriptResult<FModuleSource> ReadModule ( const Lumen::Lua::FLuaContext &InContext,
                                                         const Lumen::FStringView InName ) noexcept
{
    if ( not IsValidModuleName( InName ) )
    {
        return Lumen::MakeUnexpected( Lumen::Script::FScriptError{
            .Code = Lumen::Script::EScriptErrorCode::InvalidArguments,
            .Message =
                std::format( "'{}' is not a module name: use letters, digits, '_', '-' and '.' between names.", InName ) } );
    }

    const Lumen::FString Relative = Lumen::ReplaceAll( InName, ".", "/" ) + ".lua";

    Lumen::Filesystem::IFileSystem &FileSystem = InContext.GetFileSystem();
    for ( const Lumen::FString &Root : InContext.GetDesc().SearchRoots )
    {
        const Lumen::Filesystem::FPath Path = Lumen::Filesystem::FPath( Root ) / Relative;
        if ( not FileSystem.FileExists( Path ) )
        {
            continue;
        }
        auto Text = Lumen::Filesystem::FFile::ReadAllText( FileSystem, Path );
        if ( not Text )
        {
            return Lumen::MakeUnexpected( Lumen::Script::FScriptError{ .Code    = Lumen::Script::EScriptErrorCode::Unavailable,
                                                                       .Message = std::format( "'{}' cannot be read.", Path ) } );
        }
        return FModuleSource{ .Text = std::move( *Text ), .ChunkName = "@" + Path.ToString() };
    }

    return Lumen::MakeUnexpected( Lumen::Script::FScriptError{
        .Code    = Lumen::Script::EScriptErrorCode::UnknownName,
        .Message = std::format( "no script module '{}' in the search roots of '{}'.", InName, InContext.GetDesc().Name ) } );
}

/* */

/** @brief `print`: every argument as text, tab separated, to the output of the language. */
Lumen::Int32 Print ( lua_State *const InState ) noexcept
{
    const Lumen::Int32 Count = lua_gettop( InState );
    luaL_checkstack( InState, Count + 2, "too many arguments to print" );
    for ( Lumen::Int32 Index = 1; Index <= Count; ++Index )
    {
        luaL_tolstring( InState, Index, nullptr );
    }
    {
        Lumen::FString Line;
        for ( Lumen::Int32 Index = 1; Index <= Count; ++Index )
        {
            Lumen::USize Length         = 0U;
            const Lumen::AnsiChar *Text = lua_tolstring( InState, Count + Index, &Length );
            if ( Index > 1 )
            {
                Line += '\t';
            }
            Line.append( Text, Length );
        }
        const Lumen::Lua::FLuaContext &Context = Lumen::Lua::ContextOf( InState );
        Context.GetLanguage().Print( Context.GetDesc().Name, Line );
    }
    return 0;
}

/* */

/** @brief `load( chunk [, name [, mode [, env]]] )`: text chunks only, so no precompiled code runs. */
Lumen::Int32 Load ( lua_State *const InState ) noexcept
{
    if ( lua_type( InState, 1 ) != LUA_TSTRING )
    {
        lua_pushnil( InState );
        lua_pushstring( InState, "load accepts text chunks only." );
        return 2;
    }

    Lumen::USize Length               = 0U;
    const Lumen::AnsiChar *const Text = lua_tolstring( InState, 1, &Length );
    const Lumen::AnsiChar *const Name = luaL_optstring( InState, 2, Text );
    const Lumen::Bool bHasEnvironment = lua_isnone( InState, 4 ) == 0;

    if ( luaL_loadbufferx( InState, Text, Length, Name, "t" ) != LUA_OK )
    {
        lua_pushnil( InState );
        lua_insert( InState, -2 );
        return 2;
    }
    if ( bHasEnvironment )
    {
        lua_pushvalue( InState, 4 );
        if ( lua_setupvalue( InState, -2, 1 ) == nullptr )
        {
            lua_pop( InState, 1 );
        }
    }
    return 1;
}

/* */

/**
 * INFO: pcall and xpcall are the standard ones, except that a failure is not swallowed once the instruction budget of
 *       the call is gone: otherwise `while true do pcall( function () while true do end end ) end` would catch every
 *       error the budget raises and run forever.
 */
Lumen::Int32 FinishProtected ( lua_State *const InState, const Lumen::Int32 InStatus, const lua_KContext InExtra ) noexcept
{
    if ( InStatus != LUA_OK and InStatus != LUA_YIELD )
    {
        if ( Lumen::Lua::ContextOf( InState ).GetBudget().bExhausted )
        {
            return lua_error( InState );
        }
        lua_pushboolean( InState, 0 );
        lua_pushvalue( InState, -2 );
        return 2;
    }
    return lua_gettop( InState ) - static_cast<Lumen::Int32>( InExtra );
}

/* */

Lumen::Int32 ProtectedCall ( lua_State *const InState ) noexcept
{
    luaL_checkany( InState, 1 );
    lua_pushboolean( InState, 1 );
    lua_insert( InState, 1 );
    const Lumen::Int32 Status = lua_pcallk( InState, lua_gettop( InState ) - 2, LUA_MULTRET, 0, 0, FinishProtected );
    return FinishProtected( InState, Status, 0 );
}

/* */

Lumen::Int32 ProtectedCallWithHandler ( lua_State *const InState ) noexcept
{
    const Lumen::Int32 Count = lua_gettop( InState );
    luaL_checktype( InState, 2, LUA_TFUNCTION );
    lua_pushboolean( InState, 1 );
    lua_pushvalue( InState, 1 );
    lua_rotate( InState, 3, 2 );
    const Lumen::Int32 Status = lua_pcallk( InState, Count - 2, LUA_MULTRET, 2, 2, FinishProtected );
    return FinishProtected( InState, Status, 2 );
}

/* */

void OpenLibrary ( lua_State *const InState, const Lumen::AnsiChar *const InName, const lua_CFunction InOpen ) noexcept
{
    luaL_requiref( InState, InName, InOpen, 1 );
    lua_pop( InState, 1 );
}

/* */

void RemoveGlobal ( lua_State *const InState, const Lumen::AnsiChar *const InName ) noexcept
{
    lua_pushnil( InState );
    lua_setglobal( InState, InName );
}

} // namespace

/**
 * Public
 */

Lumen::Int32 Lumen::Lua::OpenSandbox ( lua_State *const InState ) noexcept
{
    CreateRegistryTables( InState );
    CreateBoxMetatables( InState );

    OpenLibrary( InState, LUA_GNAME, luaopen_base );
    OpenLibrary( InState, LUA_TABLIBNAME, luaopen_table );
    OpenLibrary( InState, LUA_STRLIBNAME, luaopen_string );
    OpenLibrary( InState, LUA_MATHLIBNAME, luaopen_math );
    OpenLibrary( InState, LUA_UTF8LIBNAME, luaopen_utf8 );
    OpenLibrary( InState, LUA_COLIBNAME, luaopen_coroutine );

    RemoveGlobal( InState, "dofile" );
    RemoveGlobal( InState, "loadfile" );

    /**
     * INFO: Compiled chunks are bytecode the VM does not verify.
     */
    lua_getglobal( InState, LUA_STRLIBNAME );
    lua_pushnil( InState );
    lua_setfield( InState, -2, "dump" );
    lua_pop( InState, 1 );

    lua_pushcfunction( InState, ProtectedCall );
    lua_setglobal( InState, "pcall" );
    lua_pushcfunction( InState, ProtectedCallWithHandler );
    lua_setglobal( InState, "xpcall" );
    lua_pushcfunction( InState, ::Print );
    lua_setglobal( InState, "print" );
    lua_pushcfunction( InState, ::Load );
    lua_setglobal( InState, "load" );
    lua_pushcfunction( InState, Require );
    lua_setglobal( InState, "require" );
    return 0;
}

/* */

Lumen::Int32 Lumen::Lua::Require ( lua_State *const InState ) noexcept
{
    USize NameLength           = 0U;
    const AnsiChar *const Name = luaL_checklstring( InState, 1, &NameLength );
    lua_getfield( InState, LUA_REGISTRYINDEX, LoadedModulesKey );
    if ( lua_getfield( InState, 2, Name ) != LUA_TNIL )
    {
        return 1;
    }
    lua_pop( InState, 1 );

    FRaise Failure;
    Bool bFound  = false;
    Int32 Status = LUA_OK;
    {
        auto Source = ReadModule( ContextOf( InState ), FStringView( Name, NameLength ) );
        if ( Source )
        {
            bFound = true;
            Status = luaL_loadbufferx( InState, Source->Text.data(), Source->Text.size(), Source->ChunkName.c_str(), "t" );
        }
        else
        {
            Failure.Set( Source.Error() );
        }
    }
    if ( not bFound )
    {
        return Raise( InState, Failure );
    }
    if ( Status != LUA_OK )
    {
        return lua_error( InState );
    }

    lua_pushvalue( InState, 1 );
    lua_call( InState, 1, 1 );
    if ( lua_isnil( InState, -1 ) != 0 )
    {
        lua_pop( InState, 1 );
        lua_pushboolean( InState, 1 );
    }
    lua_pushvalue( InState, -1 );
    lua_setfield( InState, 2, Name );
    return 1;
}
