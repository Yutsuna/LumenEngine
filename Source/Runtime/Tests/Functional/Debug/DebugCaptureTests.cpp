/**
 * @file DebugCaptureTests.cpp
 * @brief One capture without a clock: accepted requests, series with gaps, summary, and the file read back.
 */

#include <Debug/DebugCapture.hpp>

#include <Filesystem/Directory.hpp>
#include <Filesystem/File.hpp>
#include <Maths/Statistics.hpp>
#include <Parser/Parser.hpp>
#include <Script/ScriptMarshal.hpp>
#include <Templates/Pair.hpp>
#include <Tests/UnitTest.hpp>

#include <limits>

namespace Lumen
{

namespace
{

    using FCapture       = Runtime::Internal::FDebugCapture;
    using FCaptureReport = Runtime::Internal::FDebugCaptureReport;

    constexpr Float64 DefaultPeriod = 0.25;

    /** @brief A directory of its own next to the executable, not created yet, and removed with what a test put in it. */
    struct FCaptureDirectory final
    {
        FCaptureDirectory ()
        {
            const auto Executable = Filesystem::GetExecutableDirectory();
            LUMEN_CHECK_HAS_VALUE( Executable );
            Path = *Executable / "DebugCaptureTests";
            Remove();
        }

        ~FCaptureDirectory () noexcept
        {
            Remove();
        }

        void Remove () noexcept
        {
            if ( Filesystem::FDirectory::Exists( Path ) )
            {
                static_cast<void>( Filesystem::FDirectory::Delete( Path, true ) );
            }
        }

        [[nodiscard]] Script::TScriptResult<FCapture> Start ( const FDebugCaptureRequest &InRequest ) const
        {
            return FCapture::Start( InRequest, DefaultPeriod, Path );
        }

        Filesystem::FPath Path;
    };

    [[nodiscard]] FCaptureReport ReadReport ( const FDebugCaptureResult &InResult )
    {
        FCaptureReport Report;
        LUMEN_CHECK_HAS_VALUE( InResult.File );
        LUMEN_CHECK_HAS_VALUE( Parser::FromFile( Filesystem::FPath( *InResult.File ), Report ) );
        return Report;
    }

    [[nodiscard]] Script::FValue MakeFound ( const std::initializer_list<TPair<FStringView, Script::FValue>> InValues )
    {
        Script::FValue Found = Script::FValue::MakeObject();
        for ( const auto &[Name, Value] : InValues )
        {
            Found.Append( FString( Name ), Value );
        }
        return Found;
    }

    [[nodiscard]] Script::EScriptErrorCode Refuse ( const FDebugCaptureRequest &InRequest )
    {
        const FCaptureDirectory Directory;
        const auto Refused = Directory.Start( InRequest );
        LUMEN_CHECK_HAS_ERROR( Refused );
        LUMEN_CHECK_FALSE( Filesystem::FDirectory::Exists( Directory.Path ) );
        return Refused.Error().Code;
    }

} // namespace

LUMEN_TEST( DebugCapture, ANameIsNeverAPath )
{
    for ( const FStringView Name : { "", "../x", "..", "a/b", "a\\b", "C:x", "/x", "a.json", "a b" } )
    {
        LUMEN_CHECK_EQ( Refuse( { .Name = FString( Name ) } ), Script::EScriptErrorCode::InvalidArguments );
    }
}

LUMEN_TEST( DebugCapture, DurationAndPeriodAreBounded )
{
    constexpr Float64 Infinity = std::numeric_limits<Float64>::infinity();
    constexpr Float64 NaN      = std::numeric_limits<Float64>::quiet_NaN();
    const auto Check           = [] ( const Float64 InSeconds, const TOptional<Float64> InPeriod )
    {
        LUMEN_CHECK_EQ( Refuse( { .Name = "Boss", .Seconds = InSeconds, .Period = InPeriod } ),
                        Script::EScriptErrorCode::InvalidArguments );
    };
    for ( const Float64 Seconds : { 0.0, -1.0, DefaultPeriod / 2.0, MaxDebugCaptureSeconds + 1.0, Infinity, NaN } )
    {
        Check( Seconds, {} );
    }
    for ( const Float64 Period :
          { 0.0, -1.0, 11.0, Infinity, NaN, 10.0 / static_cast<Float64>( MaxDebugCaptureSamples + 1ULL ) } )
    {
        Check( 10.0, TOptional<Float64>( Period ) );
    }

    const FCaptureDirectory Directory;
    const auto Longest = Directory.Start( { .Name = "Boss" } );
    LUMEN_CHECK_HAS_VALUE( Longest );
    LUMEN_CHECK_EQ( Longest->GetPeriod(), DefaultPeriod );
    LUMEN_CHECK_EQ( Longest->GetPatterns().size(), 1ULL );
    const auto Finest = Directory.Start( { .Name = "Boss", .Seconds = 6.0, .Period = TOptional<Float64>( 0.001 ) } );
    LUMEN_CHECK_HAS_VALUE( Finest );
    LUMEN_CHECK_EQ( Finest->GetPeriod(), 0.001 );
}

LUMEN_TEST( DebugCapture, TheFileReadsBackWithItsGapsAndItsSummary )
{
    const FCaptureDirectory Directory;
    auto Capture = Directory.Start( { .Name = "Boss", .Seconds = 1.0 } );
    LUMEN_CHECK_HAS_VALUE( Capture );
    LUMEN_CHECK_EQ( Capture->GetName(), FString( "Boss" ) );
    LUMEN_CHECK_EQ( Capture->GetFile(), ( Directory.Path / "Boss.json" ).ToString() );
    LUMEN_CHECK_TRUE( Filesystem::FFile::Exists( Filesystem::FPath( Capture->GetFile() ) ) );
    LUMEN_CHECK_FALSE( Capture->IsOver() );

    /** Frame.FrameRate has no value at first; Custom.Game.Enemies comes late, then leaves. */
    Capture->Append( 0.25,
                     MakeFound( { { "Frame.FrameRate", {} }, { "Load.Bottleneck", Script::ToValue( FString( "Gpu" ) ) } } ) );
    Capture->Append( 0.5, MakeFound( { { "Frame.FrameRate", Script::ToValue( 143.8 ) },
                                       { "Load.Bottleneck", Script::ToValue( FString( "Gpu" ) ) },
                                       { "Custom.Game.Enemies", Script::ToValue( 12 ) } } ) );
    LUMEN_CHECK_FALSE( Capture->IsOver() );
    Capture->Append( 1.01, MakeFound( { { "Frame.FrameRate", Script::ToValue( 141.2 ) },
                                        { "Load.Bottleneck", Script::ToValue( FString( "FrameCap" ) ) } } ) );
    LUMEN_CHECK_TRUE( Capture->IsOver() );

    const FDebugCaptureResult Result = Capture->Finish();
    LUMEN_CHECK_EQ( Result.Name, FString( "Boss" ) );
    LUMEN_CHECK_EQ( Result.SampleCount, 3ULL );
    LUMEN_CHECK_EQ( *Result.File, Capture->GetFile() );

    const FCaptureReport Report = ReadReport( Result );
    LUMEN_CHECK_EQ( Report.Name, FString( "Boss" ) );
    LUMEN_CHECK_EQ( Report.Period, DefaultPeriod );
    LUMEN_CHECK_EQ( Report.Seconds, ( TVector<Float64>{ 0.25, 0.5, 1.01 } ) );
    LUMEN_CHECK_EQ( Report.Series.Keys, ( TVector<FString>{ FString( "Frame.FrameRate" ), FString( "Load.Bottleneck" ),
                                                            FString( "Custom.Game.Enemies" ) } ) );

    constexpr Parser::FJSONOptions Compact{ .bPretty = false };
    LUMEN_CHECK_EQ( Parser::WriteJSON( Report.Series, Compact ),
                    FString( R"({"Frame.FrameRate":[null,143.8,141.2],"Load.Bottleneck":["Gpu","Gpu","FrameCap"],)"
                             R"("Custom.Game.Enemies":[null,12,null]})" ) );
    LUMEN_CHECK_EQ( Parser::WriteJSON( Report.Summary, Compact ), Parser::WriteJSON( Result.Summary, Compact ) );

    /** Texts have no summary, gaps do not count. */
    LUMEN_CHECK_EQ( Report.Summary.Keys, ( TVector<FString>{ FString( "Frame.FrameRate" ), FString( "Custom.Game.Enemies" ) } ) );
    Maths::FSampleStatistics FrameRate;
    LUMEN_CHECK_HAS_VALUE( Parser::Deserialize( *Report.Summary.Find( "Frame.FrameRate" ), FrameRate ) );
    LUMEN_CHECK_EQ( FrameRate.Min, 141.2 );
    LUMEN_CHECK_EQ( FrameRate.Max, 143.8 );
    LUMEN_CHECK_EQ( FrameRate.Mean, ( 143.8 + 141.2 ) / 2.0 );
    LUMEN_CHECK_EQ( FrameRate.P99, 143.8 );
}

LUMEN_TEST( DebugCapture, WithoutASampleTheFileIsEmptyButReadable )
{
    const FCaptureDirectory Directory;
    auto Capture = Directory.Start( { .Name = "Boss" } );
    LUMEN_CHECK_HAS_VALUE( Capture );
    const FDebugCaptureResult Result = Capture->Finish();
    LUMEN_CHECK_EQ( Result.SampleCount, 0ULL );

    const FCaptureReport Report = ReadReport( Result );
    LUMEN_CHECK_TRUE( Report.Seconds.empty() and Report.Series.Keys.empty() and Report.Summary.Keys.empty() );
}

LUMEN_TEST( DebugCapture, AFileNobodyCanWriteIsToldAtTheStartOrAtTheEnd )
{
    FCaptureDirectory Directory;
    auto Capture = Directory.Start( { .Name = "First" } );
    LUMEN_CHECK_HAS_VALUE( Capture );

    /** A file is not a directory. */
    const auto Refused = FCapture::Start( { .Name = "Second" }, DefaultPeriod, Filesystem::FPath( Capture->GetFile() ) );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_EQ( Refused.Error().Code, Script::EScriptErrorCode::Unavailable );

    Directory.Remove();
    Capture->Append( 1.0, MakeFound( { { "Frame.FrameRate", Script::ToValue( 60 ) } } ) );
    const FDebugCaptureResult Lost = Capture->Finish();
    LUMEN_CHECK_FALSE( Lost.File.HasValue() );
    LUMEN_CHECK_EQ( Lost.SampleCount, 1ULL );
    LUMEN_CHECK_TRUE( Lost.Summary.HasKey( "Frame.FrameRate" ) );
}

} // namespace Lumen
