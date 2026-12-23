/**
 * @file LuaStdTests.cpp
 * @brief Lumen.Maths is a native C++ library bound to Lumen::Maths: no script file is loaded.
 */

#include "LuaTestSupport.hpp"

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <Algo/Sort.hpp>

#include <Maths/Matrix.hpp>
#include <Maths/Scalar.hpp>
#include <Maths/Vec.hpp>

#include <String/StringUtils.hpp>

namespace Lumen
{

namespace
{

    [[nodiscard]] Maths::FMat4x4f RunMatrix ( const FStringView InSource )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        const TVector<Script::FValue> Values = Fixture.Run( InSource );
        LUMEN_CHECK_EQ( Values.size(), 1ULL );
        Script::FCallArena Arena;
        const auto Matrix = Script::FromValue<Maths::FMat4x4f>( Values[0], Arena );
        LUMEN_CHECK_MSG( Matrix.HasValue(), Matrix ? "" : Matrix.Error().Message.c_str() );
        return *Matrix;
    }

    [[nodiscard]] Maths::FVec3f RunVec3 ( const FStringView InSource )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        const TVector<Script::FValue> Values = Fixture.Run( InSource );
        LUMEN_CHECK_EQ( Values.size(), 1ULL );
        Script::FCallArena Arena;
        const auto Vector = Script::FromValue<Maths::FVec3f>( Values[0], Arena );
        LUMEN_CHECK_MSG( Vector.HasValue(), Vector ? "" : Vector.Error().Message.c_str() );
        return *Vector;
    }

    LUMEN_TEST( LuaStd, MatricesAreTheCPlusPlusOnesOfTheEngine )
    {
        const Maths::FVec3f MoveVector = { 1.0F, 2.0F, 3.0F };
        const Maths::FVec3f GrowVector = { 2.0F, 4.0F, 8.0F };
        const Maths::FMat4x4f Move     = Maths::FMat4x4f::Translate( MoveVector );
        const Maths::FMat4x4f Grow     = Maths::FMat4x4f::Scale( GrowVector );

        LUMEN_CHECK_TRUE( RunMatrix( "return Lumen.Maths.Identity()" ) == Maths::FMat4x4f::Identity() );
        LUMEN_CHECK_TRUE( RunMatrix( "return Lumen.Maths.Translate( { 1, 2, 3 } )" ) == Move );
        LUMEN_CHECK_TRUE( RunMatrix( "return Lumen.Maths.Scale( { 2, 4, 8 } )" ) == Grow );
        LUMEN_CHECK_TRUE( RunMatrix( "return Lumen.Maths.RotateX( 0.5 )" ) == Maths::FMat4x4f::RotateX( 0.5F ) );
        LUMEN_CHECK_TRUE( RunMatrix( "return Lumen.Maths.LookAt( {0, 0, 0}, {0, 0, -1}, {0, 1, 0} )" ) ==
                          Maths::FMat4x4f::LookAt( { 0.0F, 0.0F, 0.0F }, { 0.0F, 0.0F, -1.0F }, { 0.0F, 1.0F, 0.0F } ) );
        LUMEN_CHECK_TRUE( RunMatrix( "local M = Lumen.Maths\nreturn M.Multiply( M.Scale{2, 4, 8}, M.Translate{1, 2, 3} )" ) ==
                          Grow * Move );
    }

    LUMEN_TEST( LuaStd, VectorsAndScalarsComeFromTheCppMathsLibrary )
    {
        const Maths::FVec3f ExpectedNormal = Maths::FVec3f{ 3.0F, 0.0F, 4.0F }.Normalize();
        const Maths::FVec3f ExpectedPoint  = Maths::TransformPoint(
            Maths::FMat4x4f::Translate( Maths::FVec3f{ 5.0F, 6.0F, 7.0F } ), Maths::FVec3f{ 1.0F, 2.0F, 3.0F } );
        LUMEN_CHECK_TRUE( RunVec3( "return Lumen.Maths.Normalize( { 3, 0, 4 } )" ) == ExpectedNormal );
        LUMEN_CHECK_TRUE( RunVec3( "return Lumen.Maths.TransformPoint( Lumen.Maths.Translate{ 5, 6, 7 }, { 1, 2, 3 } )" ) ==
                          ExpectedPoint );

        Tests::FLuaFixture Fixture;
        Fixture.Make();
        const TVector<Script::FValue> Values = Fixture.Run( "local M = Lumen.Maths\nreturn rawget( Lumen, 'Maths' ) == M, M.Dot( "
                                                            "{ 1, 2, 3 }, { 4, 5, 6 } ), M.Clamp( 5, 0, 2 ), M.Pi" );
        LUMEN_CHECK_EQ( Values.size(), 4ULL );
        LUMEN_CHECK_TRUE( Values[0].Kind == Parser::EValueKind::Bool and Values[0].bBoolean );

        Script::FCallArena Arena;
        const auto DotValue = Script::FromValue<Float32>( Values[1], Arena );
        const auto Clamped  = Script::FromValue<Float32>( Values[2], Arena );
        const auto PiValue  = Script::FromValue<Float32>( Values[3], Arena );
        LUMEN_CHECK_HAS_VALUE( DotValue );
        LUMEN_CHECK_HAS_VALUE( Clamped );
        LUMEN_CHECK_HAS_VALUE( PiValue );
        LUMEN_CHECK_TRUE( Maths::IsEqual( *DotValue, 32.0F, 0.001F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( *Clamped, 2.0F, 0.001F ) );
        LUMEN_CHECK_TRUE( Maths::IsEqual( *PiValue, Maths::Pi<Float32>, 0.0001F ) );
    }

    LUMEN_TEST( LuaStd, LuaMetadataListsExactlyTheNativeMathsMembers )
    {
        const auto Directory = Filesystem::GetExecutableDirectory();
        LUMEN_CHECK_HAS_VALUE( Directory );
        const auto Text = Filesystem::FFile::ReadAllText( *Directory / "Lumen/Scripts/Std/Maths.lua" );
        LUMEN_CHECK_HAS_VALUE( Text );

        TVector<FString> Declared;
        USize Position = 0ULL;
        while ( Position <= Text->size() )
        {
            const USize Newline = Text->find( '\n', Position );
            FString Line        = Text->substr( Position, Newline == FString::npos ? FString::npos : Newline - Position );
            if ( Line.starts_with( "---@field " ) )
            {
                const FString Rest = Line.substr( 10U );
                Declared.push_back( Rest.substr( 0U, Rest.find( ' ' ) ) );
            }
            else if ( Line.starts_with( "function Maths." ) )
            {
                const FString Rest = Line.substr( 15U );
                Declared.push_back( Rest.substr( 0U, Rest.find( '(' ) ) );
            }
            if ( Newline == FString::npos )
            {
                break;
            }
            Position = Newline + 1ULL;
        }
        Algo::Sort( Declared, [] ( const FString &A, const FString &B ) noexcept
        {
            return A < B;
        } );

        Tests::FLuaFixture Fixture;
        Fixture.Make();
        const TVector<Script::FValue> Values = Fixture.Run(
            "local Keys = {} for Key, _ in pairs( Lumen.Maths ) do Keys[#Keys + 1] = Key end table.sort( Keys ) return Keys" );
        LUMEN_CHECK_EQ( Values.size(), 1ULL );

        TVector<FString> Live;
        for ( const Script::FValue &Item : Values[0].Items )
        {
            Live.push_back( Item.Text );
        }
        LUMEN_CHECK_MSG(
            Declared == Live,
            ( FString( "declared: " ) + JoinStrings( Declared, ", " ) + "\n" + "live: " + JoinStrings( Live, ", " ) ).c_str() );
    }

} // namespace

} // namespace Lumen
