/**
 * @file ContentPackagingTests.cpp
 * @brief Functional tests for the engine resources packaged beside the test binary.
 */

#include <Tests/UnitTest.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <Parser/ParserTOML.hpp>
#include <Parser/ParserValue.hpp>

#include <String/String.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace
{

    /** @brief Resolves a packaged resource relative to the directory holding the test binary. */
    Filesystem::FPath PackagedPath ( const FStringView InRelativePath )
    {
        const TOptional<Filesystem::FPath> ExecutableDirectory = Filesystem::GetExecutableDirectory();
        LUMEN_CHECK( ExecutableDirectory );
        return *ExecutableDirectory / InRelativePath;
    }

    LUMEN_TEST( Content, FontIsPackagedAsTrueType )
    {
        const TExpected Bytes = Filesystem::FFile::ReadAllBytes( PackagedPath( "Lumen/Fonts/JetBrainsMono-Regular.ttf" ) );
        LUMEN_CHECK( Bytes );
        LUMEN_CHECK( Bytes->size() > 4U );

        /** INFO: sfnt version 1.0 (TrueType outlines): 00 01 00 00. */
        LUMEN_CHECK_EQ( static_cast<UInt32>( ( *Bytes )[0] ), 0x00U );
        LUMEN_CHECK_EQ( static_cast<UInt32>( ( *Bytes )[1] ), 0x01U );
        LUMEN_CHECK_EQ( static_cast<UInt32>( ( *Bytes )[2] ), 0x00U );
        LUMEN_CHECK_EQ( static_cast<UInt32>( ( *Bytes )[3] ), 0x00U );
    }

    LUMEN_TEST( Content, FontLicenseShipsBesideTheFont )
    {
        const TExpected Text = Filesystem::FFile::ReadAllText( PackagedPath( "Lumen/Fonts/OFL.txt" ) );
        LUMEN_CHECK( Text );
        LUMEN_CHECK( Text->find( "SIL Open Font License" ) != FString::npos );
    }

    LUMEN_TEST( Content, StandardLibraryMathsIsPackaged )
    {
        const TExpected Text = Filesystem::FFile::ReadAllText( PackagedPath( "Lumen/Scripts/Std/Maths.lua" ) );
        LUMEN_CHECK( Text );
        LUMEN_CHECK( Text->find( "function Maths.Translate" ) != FString::npos );
        LUMEN_CHECK( Text->find( "return Maths" ) != FString::npos );
    }

    LUMEN_TEST( Content, ModTemplateDescriptorParsesAndNamesItsEntry )
    {
        const TExpected Descriptor = Filesystem::FFile::ReadAllText( PackagedPath( "Lumen/ModTemplate/mod.toml" ) );
        LUMEN_CHECK( Descriptor );

        const Parser::TParseResult<Parser::FParserValue> Parsed = Parser::ReadTOML( *Descriptor );
        LUMEN_CHECK( Parsed );
        LUMEN_CHECK( Parsed->Find( "Name" ) != nullptr );
        LUMEN_CHECK( Parsed->Find( "Language" ) != nullptr );

        const TExpected Entry = Filesystem::FFile::ReadAllText( PackagedPath( "Lumen/ModTemplate/Main.lua" ) );
        LUMEN_CHECK( Entry );
        LUMEN_CHECK( Entry->find( "function OnLoad" ) != FString::npos );
    }

} // namespace

} // namespace Lumen
