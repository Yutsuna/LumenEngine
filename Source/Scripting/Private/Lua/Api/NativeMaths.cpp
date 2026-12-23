/**
 * @file NativeMaths.cpp
 * @brief Binding table of Lumen.Maths onto the real Lumen::Maths C++ functions.
 */

#include <Lua/Api/NativeMaths.hpp>

#include <Lua/Api/NativeBind.hpp>

#include <Maths/Matrix.hpp>
#include <Maths/Scalar.hpp>
#include <Maths/Vec.hpp>

#include <array>

/**
 * Private
 */

namespace
{

using Lumen::Bool;
using Lumen::Float32;
using Lumen::Maths::FMat4x4f;
using Lumen::Maths::FVec2f;
using Lumen::Maths::FVec3f;
using Lumen::Maths::FVec4f;

const auto Bindings = std::to_array( {
    Lumen::Lua::Bind<+[] ( const Float32 X, const Float32 Y ) noexcept -> FVec2f
{
    return { X, Y };
}>( "Vec2" ),
    Lumen::Lua::Bind<+[] ( const Float32 X, const Float32 Y, const Float32 Z ) noexcept -> FVec3f
{
    return { X, Y, Z };
}>( "Vec3" ),
    Lumen::Lua::Bind<+[] ( const Float32 X, const Float32 Y, const Float32 Z, const Float32 W ) noexcept -> FVec4f
{
    return { X, Y, Z, W };
}>( "Vec4" ),
    Lumen::Lua::Bind<+[] ( const FVec3f &Left, const FVec3f &Right ) noexcept -> FVec3f
{
    return Left + Right;
}>( "Add" ),
    Lumen::Lua::Bind<+[] ( const FVec3f &Left, const FVec3f &Right ) noexcept -> FVec3f
{
    return Left - Right;
}>( "Sub" ),
    Lumen::Lua::Bind<+[] ( const FVec3f &Vector, const Float32 Factor ) noexcept -> FVec3f
{
    return Vector * Factor;
}>( "ScaleVector" ),
    Lumen::Lua::Bind<&FVec3f::Dot>( "Dot" ),
    Lumen::Lua::Bind<&FVec3f::Cross>( "Cross" ),
    Lumen::Lua::Bind<&FVec3f::Length>( "Length" ),
    Lumen::Lua::Bind<&FVec3f::LengthSquared>( "LengthSquared" ),
    Lumen::Lua::Bind<&FVec3f::Normalize>( "Normalize" ),
    Lumen::Lua::Bind<&FVec3f::NormalizeOr>( "NormalizeOr" ),
    Lumen::Lua::Bind<&FVec3f::IsFinite>( "IsFinite" ),
    Lumen::Lua::Bind<&FMat4x4f::Identity>( "Identity" ),
    Lumen::Lua::Bind<&FMat4x4f::Translate>( "Translate" ),
    Lumen::Lua::Bind<&FMat4x4f::Scale>( "Scale" ),
    Lumen::Lua::Bind<+[] ( const FMat4x4f &Left, const FMat4x4f &Right ) noexcept -> FMat4x4f
{
    return Left * Right;
}>( "Multiply" ),
    Lumen::Lua::Bind<&FMat4x4f::RotateX>( "RotateX" ),
    Lumen::Lua::Bind<&FMat4x4f::RotateY>( "RotateY" ),
    Lumen::Lua::Bind<&FMat4x4f::RotateZ>( "RotateZ" ),
    Lumen::Lua::Bind<&FMat4x4f::Perspective>( "Perspective" ),
    Lumen::Lua::Bind<&FMat4x4f::Orthographic>( "Orthographic" ),
    Lumen::Lua::Bind<&FMat4x4f::LookAt>( "LookAt" ),
    Lumen::Lua::Bind<&Lumen::Maths::TransformPoint<Float32>>( "TransformPoint" ),
    Lumen::Lua::Bind<&Lumen::Maths::TransformDirection<Float32>>( "TransformDirection" ),
    Lumen::Lua::Bind<&Lumen::Maths::TransformNormal<Float32>>( "TransformNormal" ),
    Lumen::Lua::Bind<&Lumen::Maths::Determinant3<Float32>>( "Determinant3" ),
    Lumen::Lua::Bind<&Lumen::Maths::Clamp<Float32>>( "Clamp" ),
    Lumen::Lua::Bind<&Lumen::Maths::Min<Float32>>( "Min" ),
    Lumen::Lua::Bind<&Lumen::Maths::Max<Float32>>( "Max" ),
    Lumen::Lua::Bind<&Lumen::Maths::Abs<Float32>>( "Abs" ),
    Lumen::Lua::Bind<&Lumen::Maths::Floor<Float32>>( "Floor" ),
    Lumen::Lua::Bind<&Lumen::Maths::Ceil<Float32>>( "Ceil" ),
    Lumen::Lua::Bind<&Lumen::Maths::Sqrt<Float32>>( "Sqrt" ),
    Lumen::Lua::Bind<&Lumen::Maths::Sin<Float32>>( "Sin" ),
    Lumen::Lua::Bind<&Lumen::Maths::Cos<Float32>>( "Cos" ),
    Lumen::Lua::Bind<&Lumen::Maths::Tan<Float32>>( "Tan" ),
    Lumen::Lua::Bind<&Lumen::Maths::Atan2<Float32>>( "Atan2" ),
    Lumen::Lua::Bind<&Lumen::Maths::Exp<Float32>>( "Exp" ),
    Lumen::Lua::Bind<&Lumen::Maths::WrapAngle<Float32>>( "WrapAngle" ),
    Lumen::Lua::Bind<+[] ( const Float32 Left, const Float32 Right ) noexcept -> Bool
{
    return Lumen::Maths::IsEqual( Left, Right );
}>( "IsEqual" ),
} );

} // namespace

/**
 * Public
 */

void Lumen::Lua::InstallNativeMaths ( lua_State *const InState, const Int32 InLumenTableIndex ) noexcept
{
    InstallNativeLibrary( InState, InLumenTableIndex, Bindings, "Maths" );

    const Int32 LumenIndex = lua_absindex( InState, InLumenTableIndex );
    lua_getfield( InState, LumenIndex, "Maths" );
    lua_pushnumber( InState, static_cast<lua_Number>( Lumen::Maths::Pi<Float32> ) );
    lua_setfield( InState, -2, "Pi" );
    lua_pushnumber( InState, static_cast<lua_Number>( Lumen::Maths::TwoPi<Float32> ) );
    lua_setfield( InState, -2, "TwoPi" );
    lua_pushnumber( InState, static_cast<lua_Number>( Lumen::Maths::HalfPi<Float32> ) );
    lua_setfield( InState, -2, "HalfPi" );
    lua_pushnumber( InState, static_cast<lua_Number>( Lumen::Maths::DegToRad<Float32> ) );
    lua_setfield( InState, -2, "DegToRad" );
    lua_pushnumber( InState, static_cast<lua_Number>( Lumen::Maths::RadToDeg<Float32> ) );
    lua_setfield( InState, -2, "RadToDeg" );
    lua_pop( InState, 1 );
}
