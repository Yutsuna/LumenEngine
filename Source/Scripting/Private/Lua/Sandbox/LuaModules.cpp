/**
 * @file LuaModules.cpp
 * @brief `require`, over the search roots of the context.
 */

#include <Lua/Sandbox/LuaModules.hpp>

#include <Algo/Any.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <Lua/Boundary/LuaFailure.hpp>
#include <Lua/State/LuaState.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

constexpr const Lumen::AnsiChar *LoadedModulesKey = "Lumen.Loaded";

/** @brief A script found by `require`. */
struct FModuleSource
{
    Lumen::FString Text;
    Lumen::FString ChunkName;
};

/* */

Lumen::Bool IsNameCharacter ( const Lumen::AnsiChar InCharacter ) noexcept
{
    return Lumen::IsAlphaNumeric( InCharacter ) or InCharacter == '_' or InCharacter == '-' or InCharacter == '.';
}

/* */

/** @brief Names are words joined by single dots: no empty part, so no `..` and no absolute path. */
Lumen::Bool IsValidModuleName ( const Lumen::FStringView InName ) noexcept
{
    if ( InName.empty() or InName.front() == '.' or InName.back() == '.' or InName.find( ".." ) != Lumen::FStringView::npos )
    {
        return false;
    }
    return not Lumen::Algo::AnyOf( InName, [] ( const Lumen::AnsiChar InCharacter ) noexcept -> Lumen::Bool
    {
        return not IsNameCharacter( InCharacter );
    } );
}

/* */

/** @brief Looks InName up as `<name>.lua` under each root of the host. */
Lumen::Script::TScriptResult<FModuleSource> ReadModule ( const Lumen::Lua::ILuaHost &InHost,
                                                         const Lumen::FStringView InName ) noexcept
{
    if ( not IsValidModuleName( InName ) )
    {
        return Lumen::Script::MakeScriptFailure(
            Lumen::Script::EScriptErrorCode::InvalidArguments,
            std::format( "'{}' is not a module name: use letters, digits, '_', '-' and '.' between names.", InName ) );
    }

    const Lumen::FString Relative              = Lumen::ReplaceAll( InName, ".", "/" ) + ".lua";
    Lumen::Filesystem::IFileSystem &FileSystem = InHost.GetFileSystem();
    for ( const Lumen::FString &Root : InHost.GetDesc().SearchRoots )
    {
        const Lumen::Filesystem::FPath Path = Lumen::Filesystem::FPath( Root ) / Relative;
        if ( not FileSystem.FileExists( Path ) )
        {
            continue;
        }
        auto Text = Lumen::Filesystem::FFile::ReadAllText( FileSystem, Path );
        if ( not Text )
        {
            return Lumen::Script::MakeScriptFailure( Lumen::Script::EScriptErrorCode::Unavailable,
                                                     std::format( "'{}' cannot be read.", Path ) );
        }
        return FModuleSource{ .Text = std::move( *Text ), .ChunkName = "@" + Path.ToString() };
    }

    return Lumen::Script::MakeScriptFailure(
        Lumen::Script::EScriptErrorCode::UnknownName,
        std::format( "no script module '{}' in the search roots of '{}'.", InName, InHost.GetDesc().Name ) );
}

} // namespace

/**
 * Public
 */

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

    /** INFO: The source is read and loaded in this scope, so it is gone before the module runs or anything is raised. */
    const Int32 Status = RunOrRaise<Int32>( InState, [&] () noexcept -> Script::TScriptResult<Int32>
    {
        LUMEN_EXPECT( Source, ReadModule( FLuaState::Of( InState ).GetHost(), FStringView( Name, NameLength ) ) );
        return luaL_loadbufferx( InState, Source.Text.data(), Source.Text.size(), Source.ChunkName.c_str(), "t" );
    } );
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

/* */

void Lumen::Lua::InstallModules ( lua_State *const InState ) noexcept
{
    lua_newtable( InState );
    lua_setfield( InState, LUA_REGISTRYINDEX, LoadedModulesKey );

    lua_pushcfunction( InState, Require );
    lua_setglobal( InState, "require" );
}
