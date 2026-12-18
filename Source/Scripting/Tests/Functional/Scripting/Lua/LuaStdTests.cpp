/**
 * @file LuaStdTests.cpp
 * @brief The packaged standard library of scripts: what it makes is what the engine reads.
 */

#include "LuaTestSupport.hpp"

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <Maths/Matrix.hpp>

namespace Lumen
{

namespace
{

    /** @brief The matrix a chunk of the standard library returns, read as a payload of the engine would be. */
    [[nodiscard]] Maths::FMat4x4f RunMatrix ( const FStringView InSource )
    {
        Tests::FLuaFixture Fixture;
        const TOptional<Filesystem::FPath> Directory = Filesystem::GetExecutableDirectory();
        LUMEN_CHECK_HAS_VALUE( Directory );
        const auto Library = Filesystem::FFile::ReadAllText( *Directory / "Lumen/Scripts/Std/Maths.lua" );
        LUMEN_CHECK_HAS_VALUE( Library );
        LUMEN_CHECK_HAS_VALUE( Fixture.Files.AddFile( "Std/Maths.lua", *Library ) );
        Fixture.Make();

        const TVector<Script::FValue> Values = Fixture.Run( InSource );
        LUMEN_CHECK_EQ( Values.size(), 1ULL );
        Script::FCallArena Arena;
        const auto Matrix = Script::FromValue<Maths::FMat4x4f>( Values[0], Arena );
        LUMEN_CHECK_MSG( Matrix.HasValue(), Matrix ? "" : Matrix.Error().Message.c_str() );
        return *Matrix;
    }

    /* */

    LUMEN_TEST( LuaStd, MatricesAreTheOnesOfTheEngine )
    {
        const Maths::FMat4x4f Move = Maths::FMat4x4f::Translate( Maths::FVec3f{ 1.0F, 2.0F, 3.0F } );
        const Maths::FMat4x4f Grow = Maths::FMat4x4f::Scale( Maths::FVec3f{ 2.0F, 4.0F, 8.0F } );

        LUMEN_CHECK_TRUE( RunMatrix( "return Lumen.Maths.Identity()" ) == Maths::FMat4x4f::Identity() );
        LUMEN_CHECK_TRUE( RunMatrix( "return Lumen.Maths.Translate( 1, 2, 3 )" ) == Move );
        LUMEN_CHECK_TRUE( RunMatrix( "return Lumen.Maths.ScaleMatrix( 2, 4, 8 )" ) == Grow );

        constexpr FStringView MoveThenGrow =
            "local Maths = Lumen.Maths\nreturn Maths.Multiply( Maths.ScaleMatrix( 2, 4, 8 ), Maths.Translate( 1, 2, 3 ) )";
        LUMEN_CHECK_TRUE( RunMatrix( MoveThenGrow ) == Grow * Move );
    }

} // namespace

} // namespace Lumen
