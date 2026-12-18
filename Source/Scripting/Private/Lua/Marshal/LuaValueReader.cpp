/**
 * @file LuaValueReader.cpp
 * @brief Lua values off the stack, as script values.
 */

#include <Lua/Marshal/LuaValueReader.hpp>

#include <Lua/Marshal/LuaBox.hpp>
#include <Lua/Marshal/LuaFunction.hpp>

#include <Maths/Scalar.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

constexpr Lumen::Int32 MaxNesting = 64;

/** INFO: Below this magnitude a float with an integral value is exact as an integer. */
constexpr lua_Number IntegralLimit = 9.0e18;

/**
 * @struct FTableShape
 * @brief What the keys of a table say it is.
 */
struct FTableShape
{
    Lumen::USize Count        = 0ULL;
    Lumen::USize IntegerKeys  = 0ULL;
    Lumen::USize StringKeys   = 0ULL;
    lua_Integer HighestKey    = 0;
    Lumen::Bool bPositiveOnly = true;

    /** @brief Keys 1..N and nothing else. */
    [[nodiscard]] Lumen::Bool IsSequence () const noexcept
    {
        return IntegerKeys == Count and bPositiveOnly and static_cast<Lumen::USize>( HighestKey ) == Count;
    }

    [[nodiscard]] Lumen::Bool IsRecord () const noexcept
    {
        return StringKeys == Count;
    }
};

/* */

/** @brief Walks the keys of the table at InIndex (absolute) once. */
FTableShape ShapeOf ( lua_State *const InState, const Lumen::Int32 InIndex ) noexcept
{
    FTableShape Shape;
    lua_pushnil( InState );
    while ( lua_next( InState, InIndex ) != 0 )
    {
        ++Shape.Count;
        if ( lua_type( InState, -2 ) == LUA_TNUMBER and lua_isinteger( InState, -2 ) != 0 )
        {
            const lua_Integer Key = lua_tointeger( InState, -2 );
            ++Shape.IntegerKeys;
            Shape.HighestKey    = Lumen::Maths::Max( Shape.HighestKey, Key );
            Shape.bPositiveOnly = Shape.bPositiveOnly and Key >= 1;
        }
        else if ( lua_type( InState, -2 ) == LUA_TSTRING )
        {
            ++Shape.StringKeys;
        }
        lua_pop( InState, 1 );
    }
    return Shape;
}

/* */

/** @brief A signed integer node. */
Lumen::Script::FValue MakeSigned ( const lua_Integer InInteger ) noexcept
{
    const Lumen::Bool bNegative = InInteger < 0;
    const auto Bits             = static_cast<Lumen::UInt64>( InInteger );
    return Lumen::Script::FValue::MakeInteger( bNegative ? 0ULL - Bits : Bits, bNegative );
}

/* */

Lumen::Script::FValue ReadNumber ( lua_State *const InState, const Lumen::Int32 InIndex ) noexcept
{
    if ( lua_isinteger( InState, InIndex ) != 0 )
    {
        return MakeSigned( lua_tointeger( InState, InIndex ) );
    }

    const lua_Number Real = lua_tonumber( InState, InIndex );
    if ( Lumen::Maths::IsFinite( Real ) and Lumen::Maths::Abs( Real ) < IntegralLimit )
    {
        const auto Whole = static_cast<lua_Integer>( Real );
        if ( static_cast<lua_Number>( Whole ) == Real )
        {
            return MakeSigned( Whole );
        }
    }
    return Lumen::Script::FValue::MakeFloat( Real );
}

/**
 * @class FLuaValueReader
 * @brief One reading: where it is in the value, for the diagnostics, and how strict it is.
 */
class FLuaValueReader final
{
public:

    FLuaValueReader ( lua_State *const InState, const Lumen::Lua::EReadMode InMode ) noexcept : State( InState ), Mode( InMode )
    {
        /* */
    }

    [[nodiscard]] Lumen::Script::TScriptResult<Lumen::Script::FValue> Read ( const Lumen::Int32 InIndex ) noexcept
    {
        return ReadAt( lua_absindex( State, InIndex ), 0 );
    }

private:

    /**
     * @class FScopedPath
     * @brief Names the member being read while it is read.
     */
    class FScopedPath final
    {
    public:

        FScopedPath ( Lumen::FString &InPath, const Lumen::FStringView InMember, const Lumen::Bool bInIsIndex ) noexcept
            : Path( InPath ), Mark( InPath.size() )
        {
            if ( bInIsIndex )
            {
                Path += std::format( "[{}]", InMember );
            }
            else
            {
                Path += Path.empty() ? "" : ".";
                Path += InMember;
            }
        }

        ~FScopedPath () noexcept
        {
            Path.resize( Mark );
        }

        FScopedPath ( const FScopedPath & )           = delete;
        FScopedPath &operator=( const FScopedPath & ) = delete;

    private:

        Lumen::FString &Path;
        Lumen::USize Mark;
    };

    /* */

    [[nodiscard]] Lumen::Script::TScriptResult<Lumen::Script::FValue> Unreadable ( const Lumen::Script::EScriptErrorCode InCode,
                                                                                   const Lumen::FString &InReason ) const noexcept
    {
        if ( Mode == Lumen::Lua::EReadMode::Lenient )
        {
            return Lumen::Script::FValue::MakeString( "<" + InReason + ">" );
        }
        return Lumen::Script::MakeScriptFailure( InCode, Path.empty() ? InReason : Path + ": " + InReason );
    }

    /* */

    [[nodiscard]] Lumen::Script::TScriptResult<Lumen::Script::FValue> ReadAt ( const Lumen::Int32 InIndex,
                                                                               const Lumen::Int32 InDepth ) noexcept
    {
        if ( InDepth > MaxNesting )
        {
            return Unreadable( Lumen::Script::EScriptErrorCode::TypeMismatch,
                               "the value is nested too deep or refers to itself" );
        }

        switch ( lua_type( State, InIndex ) )
        {
        case LUA_TNIL:
        {
            return Lumen::Script::FValue::MakeNull();
        }
        case LUA_TBOOLEAN:
        {
            return Lumen::Script::FValue::MakeBool( lua_toboolean( State, InIndex ) != 0 );
        }
        case LUA_TNUMBER:
        {
            return ReadNumber( State, InIndex );
        }
        case LUA_TSTRING:
        {
            Lumen::USize Length         = 0U;
            const Lumen::AnsiChar *Text = lua_tolstring( State, InIndex, &Length );
            return Lumen::Script::FValue::MakeString( Lumen::FString( Text, Length ) );
        }
        case LUA_TTABLE:
        {
            return ReadTable( InIndex, InDepth );
        }
        case LUA_TFUNCTION:
        {
            return ReadFunction( InIndex );
        }
        case LUA_TUSERDATA:
        {
            return ReadBox( InIndex );
        }
        default:
        {
            return Unreadable( Lumen::Script::EScriptErrorCode::TypeMismatch,
                               Lumen::FString( "a " ) + lua_typename( State, lua_type( State, InIndex ) ) +
                                   " cannot be passed to the engine" );
        }
        }
    }

    /* */

    [[nodiscard]] Lumen::Script::TScriptResult<Lumen::Script::FValue> ReadFunction ( const Lumen::Int32 InIndex ) noexcept
    {
        const Lumen::TSharedPtr<Lumen::Lua::FLuaFunction> Function = Lumen::Lua::FLuaFunction::Capture( State, InIndex );
        if ( not Function )
        {
            return Unreadable( Lumen::Script::EScriptErrorCode::BudgetExceeded, "a function could not be kept: out of memory" );
        }
        return Lumen::Script::FValue::MakeOpaque( Lumen::StaticCastSharedPtr<Lumen::Parser::IParserOpaque>( Function ) );
    }

    /* */

    [[nodiscard]] Lumen::Script::TScriptResult<Lumen::Script::FValue> ReadBox ( const Lumen::Int32 InIndex ) const noexcept
    {
        if ( const Lumen::Lua::FOpaqueBox *const Box = Lumen::Lua::FindBox( State, InIndex ) )
        {
            return Lumen::Script::FValue::MakeOpaque( Box->Opaque );
        }
        return Unreadable( Lumen::Script::EScriptErrorCode::TypeMismatch, "a userdata cannot be passed to the engine" );
    }

    /* */

    [[nodiscard]] Lumen::Script::TScriptResult<Lumen::Script::FValue> ReadTable ( const Lumen::Int32 InIndex,
                                                                                  const Lumen::Int32 InDepth ) noexcept
    {
        if ( lua_checkstack( State, 4 ) == 0 )
        {
            return Unreadable( Lumen::Script::EScriptErrorCode::TypeMismatch, "the table is nested too deep" );
        }

        const FTableShape Shape = ShapeOf( State, InIndex );
        if ( Shape.Count == 0ULL )
        {
            return Lumen::Script::FValue::MakeObject();
        }
        if ( Shape.IsSequence() )
        {
            return ReadArray( InIndex, Shape.HighestKey, InDepth );
        }
        if ( Shape.IsRecord() )
        {
            return ReadRecord( InIndex, InDepth );
        }
        return Unreadable( Lumen::Script::EScriptErrorCode::TypeMismatch,
                           "a table mixes array and string keys, or has a key that is neither" );
    }

    /* */

    [[nodiscard]] Lumen::Script::TScriptResult<Lumen::Script::FValue>
    ReadArray ( const Lumen::Int32 InIndex, const lua_Integer InLength, const Lumen::Int32 InDepth ) noexcept
    {
        Lumen::Script::FValue Array = Lumen::Script::FValue::MakeArray();
        for ( lua_Integer Position = 1; Position <= InLength; ++Position )
        {
            lua_rawgeti( State, InIndex, Position );
            Lumen::Script::TScriptResult<Lumen::Script::FValue> Item = [&] () noexcept
            {
                const FScopedPath Member( Path, std::format( "{}", Position ), true );
                return ReadAt( lua_gettop( State ), InDepth + 1 );
            }();
            lua_pop( State, 1 );
            LUMEN_EXPECT( Element, std::move( Item ) );
            Array.Items.push_back( std::move( Element ) );
        }
        return Array;
    }

    /* */

    [[nodiscard]] Lumen::Script::TScriptResult<Lumen::Script::FValue> ReadRecord ( const Lumen::Int32 InIndex,
                                                                                   const Lumen::Int32 InDepth ) noexcept
    {
        Lumen::Script::FValue Record = Lumen::Script::FValue::MakeObject();
        lua_pushnil( State );
        while ( lua_next( State, InIndex ) != 0 )
        {
            Lumen::USize KeyLength         = 0U;
            const Lumen::AnsiChar *KeyText = lua_tolstring( State, -2, &KeyLength );
            const Lumen::FString Key( KeyText, KeyLength );

            Lumen::Script::TScriptResult<Lumen::Script::FValue> Member = [&] () noexcept
            {
                const FScopedPath Scope( Path, Key, false );
                return ReadAt( lua_gettop( State ), InDepth + 1 );
            }();
            if ( not Member )
            {
                lua_pop( State, 2 );
                return Member;
            }
            Record.Append( Key, std::move( *Member ) );
            lua_pop( State, 1 );
        }
        return Record;
    }

    /* */

    lua_State *State;
    Lumen::Lua::EReadMode Mode;
    Lumen::FString Path;
};

} // namespace

/**
 * Public
 */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Lua::ReadValue ( lua_State *const InState, const Int32 InIndex, const EReadMode InMode ) noexcept
{
    return FLuaValueReader( InState, InMode ).Read( InIndex );
}

/* */

Lumen::Script::TScriptResult<Lumen::TVector<Lumen::Script::FValue>> Lumen::Lua::ReadArguments ( lua_State *const InState,
                                                                                                const Int32 InFirst ) noexcept
{
    TVector<Script::FValue> Arguments;
    const Int32 Top = lua_gettop( InState );
    for ( Int32 Index = InFirst; Index <= Top; ++Index )
    {
        Script::TScriptResult<Script::FValue> Argument = ReadValue( InState, Index, EReadMode::Strict );
        if ( not Argument )
        {
            return Script::MakeScriptFailure( Argument.Error().Code,
                                              std::format( "argument {}: {}", Index - InFirst + 1, Argument.Error().Message ) );
        }
        Arguments.push_back( std::move( *Argument ) );
    }
    return Arguments;
}
