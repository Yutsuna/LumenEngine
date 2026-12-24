/**
 * @file DebugCapture.cpp
 * @brief Statistics recorded for a while, then summed up in one JSON file.
 */

#include <Debug/DebugCapture.hpp>

#include <Algo/ForEach.hpp>
#include <Filesystem/Directory.hpp>
#include <Filesystem/File.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Statistics.hpp>
#include <Meta/Reflection.hpp>
#include <Parser/ParserJSON.hpp>
#include <Script/ScriptMarshal.hpp>
#include <String/StringUtils.hpp>

#include <format>
#include <utility>

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogDebugCapture, "DebugCapture" );

/* */

Lumen::Script::TScriptResult<void> ValidateCapture ( const Lumen::FDebugCaptureRequest &InRequest,
                                                     const Lumen::Float64 InPeriod ) noexcept
{
    constexpr auto InvalidArguments = Lumen::Script::EScriptErrorCode::InvalidArguments;
    if ( not Lumen::IsPlainName( InRequest.Name ) ) [[unlikely]]
    {
        return Lumen::Script::MakeScriptFailure(
            InvalidArguments,
            std::format( "A capture name is made of letters, digits, '_' and '-' (got '{}').", InRequest.Name ) );
    }

    /**
     * INFO: Written so that a NaN is refused: it compares false.
     */
    if ( not( InPeriod > 0.0 and InRequest.Seconds >= InPeriod and InRequest.Seconds <= Lumen::MaxDebugCaptureSeconds ) )
        [[unlikely]]
    {
        return Lumen::Script::MakeScriptFailure(
            InvalidArguments, std::format( "A capture lasts from one period to {} seconds (got {} s, one sample every {} s).",
                                           Lumen::MaxDebugCaptureSeconds, InRequest.Seconds, InPeriod ) );
    }
    if ( InRequest.Seconds / InPeriod > static_cast<Lumen::Float64>( Lumen::MaxDebugCaptureSamples ) ) [[unlikely]]
    {
        return Lumen::Script::MakeScriptFailure(
            InvalidArguments,
            std::format( "A capture keeps {} samples at most: {} s need a period of {} s or more (got {}).",
                         Lumen::MaxDebugCaptureSamples, InRequest.Seconds,
                         InRequest.Seconds / static_cast<Lumen::Float64>( Lumen::MaxDebugCaptureSamples ), InPeriod ) );
    }
    return {};
}

/* */

/** @return The numbers of a series, without its gaps; empty for a series of texts. */
Lumen::TVector<Lumen::Float64> CollectNumbers ( const Lumen::Script::FValue &InSeries ) noexcept
{
    Lumen::TVector<Lumen::Float64> Numbers;
    Numbers.reserve( InSeries.Items.size() );
    Lumen::Algo::ForEach( InSeries.Items,
                          [] ( const Lumen::Script::FValue &InValue ) noexcept -> Lumen::Bool
    {
        return InValue.Kind != Lumen::Parser::EValueKind::Null;
    }, [&Numbers] ( const Lumen::Script::FValue &InValue ) noexcept
    {
        Lumen::Float64 Number = 0.0;
        if ( Lumen::Parser::Deserialize( InValue, Number ) )
        {
            Numbers.push_back( Number );
        }
    } );
    return Numbers;
}

} // namespace

/**
 * Public
 */

Lumen::Script::TScriptResult<Lumen::Runtime::Internal::FDebugCapture> Lumen::Runtime::Internal::FDebugCapture::Start (
    const FDebugCaptureRequest &InRequest, const Float64 InDefaultPeriod, const Filesystem::FPath &InDirectory ) noexcept
{
    const Float64 Period = InRequest.Period.ValueOr( InDefaultPeriod );
    LUMEN_TRY( ValidateCapture( InRequest, Period ) );

    FDebugCapture Capture( InRequest, Period, InDirectory );
    TExpected<void, Filesystem::EFileError> Written = Filesystem::FDirectory::CreateDirectories( InDirectory );
    if ( Written )
    {
        Written = Capture.Write();
    }
    if ( not Written ) [[unlikely]]
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::Unavailable,
            std::format( "Cannot write '{}': {}.", Capture.File, Meta::EnumName( Written.Error() ) ) );
    }
    return Capture;
}

/* */

void Lumen::Runtime::Internal::FDebugCapture::Append ( const Float64 InSeconds, const Script::FValue &InFound ) noexcept
{
    for ( USize Index = 0ULL; Index < InFound.Keys.size(); ++Index )
    {
        Script::FValue *Series = Report.Series.Find( InFound.Keys[Index] );
        if ( Series == nullptr )
        {
            Report.Series.Append( InFound.Keys[Index], Script::FValue::MakeArray() );
            Series = &Report.Series.Items.back();
        }
        Series->Items.resize( Report.Seconds.size() ); /**< Null where the name was missing. */
        Series->Items.push_back( InFound.Items[Index] );
    }
    Report.Seconds.push_back( InSeconds );
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FDebugCapture::IsOver () const noexcept
{
    return not Report.Seconds.empty() and Report.Seconds.back() >= Duration;
}

/* */

Lumen::FDebugCaptureResult Lumen::Runtime::Internal::FDebugCapture::Finish () noexcept
{
    for ( USize Index = 0ULL; Index < Report.Series.Keys.size(); ++Index )
    {
        Script::FValue &Series = Report.Series.Items[Index];
        Series.Items.resize( Report.Seconds.size() );
        if ( TVector<Float64> Numbers = CollectNumbers( Series ); not Numbers.empty() )
        {
            Report.Summary.Append( Report.Series.Keys[Index],
                                   Script::ToValue( Maths::ComputeSampleStatistics( std::move( Numbers ) ) ) );
        }
    }

    FDebugCaptureResult Result{
        .Name = Report.Name, .File = {}, .SampleCount = Report.Seconds.size(), .Summary = Report.Summary };
    if ( const auto Written = Write() )
    {
        Result.File.Emplace( File.ToString() );
        LUMEN_LOG_DISPLAY( LogDebugCapture, "Capture '{}' finished: {} samples in '{}'.", Result.Name, Result.SampleCount, File );
    }
    else
    {
        LUMEN_LOG_ERROR( LogDebugCapture, "Capture '{}' is lost, cannot write '{}': {}.", Result.Name, File,
                         Meta::EnumName( Written.Error() ) );
    }
    return Result;
}

/* */

Lumen::Float64 Lumen::Runtime::Internal::FDebugCapture::GetPeriod () const noexcept
{
    return Report.Period;
}

/* */

const Lumen::FString &Lumen::Runtime::Internal::FDebugCapture::GetName () const noexcept
{
    return Report.Name;
}

/* */

const Lumen::FString &Lumen::Runtime::Internal::FDebugCapture::GetFile () const noexcept
{
    return File.ToString();
}

/* */

const Lumen::TVector<Lumen::FString> &Lumen::Runtime::Internal::FDebugCapture::GetPatterns () const noexcept
{
    return Patterns;
}

/**
 * Private
 */

Lumen::Runtime::Internal::FDebugCapture::FDebugCapture ( const FDebugCaptureRequest &InRequest,
                                                         const Float64 InPeriod,
                                                         const Filesystem::FPath &InDirectory ) noexcept
    : File( InDirectory / ( InRequest.Name + ".json" ) ), Patterns( InRequest.Names ), Duration( InRequest.Seconds ),
      Report{ .Name = InRequest.Name, .Period = InPeriod, .Seconds = {} }
{
    /* */
}

/* */

Lumen::TExpected<void, Lumen::Filesystem::EFileError> Lumen::Runtime::Internal::FDebugCapture::Write () const noexcept
{
    return Filesystem::FFile::WriteAllText( File, Parser::ToJSON( Report ) );
}
