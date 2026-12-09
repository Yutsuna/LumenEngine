/**
 * @file ForwardGlslTests.cpp
 * @brief Functional tests for the packaged Lumen/Forward.glsl shader header.
 */

#include <Tests/UnitTest.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>
#include <String/String.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

LUMEN_TEST( Shaders, ForwardHeaderIsPackagedBesideTheTestBinary )
{
    const TOptional<Filesystem::FPath> ExecutableDirectory = Filesystem::GetExecutableDirectory();
    LUMEN_CHECK( ExecutableDirectory );
    if ( not ExecutableDirectory )
    {
        return;
    }

    const TExpected<FString, Filesystem::EFileError> Text =
        Filesystem::FFile::ReadAllText( *ExecutableDirectory / "Forward.glsl" );
    LUMEN_CHECK( Text );
    if ( not Text )
    {
        return;
    }

    /**
     * INFO: The contract is pinned textually: define order, then block member
     *       order (the forward pass writes by byte offset), and no #version —
     *       the header is include-only, after the root shader's #version.
     */

    const USize Position   = Text->find( "LUMEN_ATTRIB_POSITION" );
    const USize Color      = Text->find( "LUMEN_ATTRIB_COLOR" );
    const USize View       = Text->find( "mat4 View" );
    const USize Projection = Text->find( "mat4 Projection" );
    const USize World      = Text->find( "mat4 World" );
    LUMEN_CHECK( Position != FString::npos and Position < Color );
    LUMEN_CHECK( View != FString::npos and View < Projection and Projection < World );
    LUMEN_CHECK_EQ( Text->find( "\n#version" ), FString::npos );
}

} // namespace Lumen
