/**
 * @file RenderSettings.cpp
 * @brief Validation of the render settings.
 */

#include <Renderer/Execution/RenderSettings.hpp>

#include <Maths/Scalar.hpp>
#include <RHI/Utilities/RHIAlignment.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>
#include <String/String.hpp>
#include <String/StringView.hpp>

#include <format>
#include <type_traits>

/**
 * Private
 */

namespace
{

/**
 * @struct TSettingRange
 * @brief Values a setting accepts; a bound marked open is excluded. NaN is never inside.
 */
template <typename TValue> struct TSettingRange final
{
    TValue Minimum;
    TValue Maximum;
    Lumen::Bool bOpenMinimum = false;
    Lumen::Bool bOpenMaximum = false;

    [[nodiscard]] constexpr Lumen::Bool Contains ( const TValue InValue ) const noexcept
    {
        return ( bOpenMinimum ? InValue > Minimum : InValue >= Minimum ) and
               ( bOpenMaximum ? InValue < Maximum : InValue <= Maximum );
    }

    [[nodiscard]] Lumen::FString ToString () const noexcept
    {
        return std::format( "{}{}, {}{}", bOpenMinimum ? '(' : '[', Minimum, Maximum, bOpenMaximum ? ')' : ']' );
    }
};

constexpr TSettingRange<Lumen::Float32> FinitePositive{
    .Minimum      = 0.0F,
    .Maximum      = Lumen::Maths::Infinity<Lumen::Float32>(),
    .bOpenMinimum = true,
    .bOpenMaximum = true,
};

/* */

/** @param InName Path of the setting, as a script or the configuration writes it. */
template <typename TValue>
Lumen::TExpected<void, Lumen::FRendererError> CheckRange ( const Lumen::FStringView InName,
                                                           const TValue InValue,
                                                           const TSettingRange<std::type_identity_t<TValue>> &InRange ) noexcept
{
    if ( not InRange.Contains( InValue ) ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       std::format( "{} is {}: it must be in {}.", InName, InValue, InRange.ToString() ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> CheckPowerOfTwo ( const Lumen::FStringView InName,
                                                                const Lumen::UInt32 InValue,
                                                                const TSettingRange<Lumen::UInt32> &InRange ) noexcept
{
    if ( not InRange.Contains( InValue ) or not Lumen::RHI::RHIIsPowerOfTwo( InValue ) ) [[unlikely]]
    {
        return Lumen::RendererFailure(
            Lumen::ERendererError::InvalidDesc,
            std::format( "{} is {}: it must be a power of two in {}.", InName, InValue, InRange.ToString() ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> CheckImage ( const Lumen::FImageSettings &InSettings ) noexcept
{
    LUMEN_TRY( CheckRange( "Image.RenderScale", InSettings.RenderScale, { 0.0F, 1.0F, true } ) );
    return CheckRange( "Image.Exposure", InSettings.Exposure, FinitePositive );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> CheckAntiAliasing ( const Lumen::FAntiAliasingSettings &InSettings ) noexcept
{
    switch ( InSettings.Method )
    {
    case Lumen::EAntiAliasingMethod::None:
    case Lumen::EAntiAliasingMethod::FXAA:
    case Lumen::EAntiAliasingMethod::MSAA:
    case Lumen::EAntiAliasingMethod::TAA:
        break;
    default:
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "AntiAliasing.Method is not a defined EAntiAliasingMethod value." );
    }
    LUMEN_TRY( CheckPowerOfTwo( "AntiAliasing.Samples", InSettings.Samples, { 2U, 16U } ) );
    LUMEN_TRY( CheckRange( "AntiAliasing.Fxaa.EdgeThreshold", InSettings.Fxaa.EdgeThreshold, { 0.03F, 0.5F } ) );
    LUMEN_TRY( CheckRange( "AntiAliasing.Fxaa.Subpixel", InSettings.Fxaa.Subpixel, { 0.0F, 1.0F } ) );
    LUMEN_TRY( CheckRange( "AntiAliasing.Taa.JitterSamples", InSettings.Taa.JitterSamples, { 2U, 32U } ) );
    LUMEN_TRY( CheckRange( "AntiAliasing.Taa.Blend", InSettings.Taa.Blend, { 0.0F, 1.0F, true } ) );
    LUMEN_TRY( CheckRange( "AntiAliasing.Taa.ClampSigma", InSettings.Taa.ClampSigma, { 0.5F, 4.0F } ) );
    LUMEN_TRY( CheckRange( "AntiAliasing.Taa.CutDistance", InSettings.Taa.CutDistance, FinitePositive ) );
    return CheckRange( "AntiAliasing.Taa.CutAngle", InSettings.Taa.CutAngle, { 0.0F, 180.0F, true } );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> CheckShadows ( const Lumen::FShadowSettings &InSettings ) noexcept
{
    LUMEN_TRY( CheckPowerOfTwo( "Shadows.Resolution", InSettings.Resolution, { 256U, 8192U } ) );
    LUMEN_TRY( CheckRange( "Shadows.Cascades", InSettings.Cascades, { 1U, Lumen::FShadowSettings::MaxCascades } ) );
    LUMEN_TRY( CheckRange( "Shadows.Distance", InSettings.Distance, FinitePositive ) );
    LUMEN_TRY( CheckRange( "Shadows.FilterRadius", InSettings.FilterRadius, { 0.0F, 4.0F } ) );
    return CheckRange( "Shadows.CloudHistory", InSettings.CloudHistory, { 1U, 64U } );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> CheckPathTracing ( const Lumen::FPathTracingDesc &InSettings ) noexcept
{
    using namespace Lumen::PathTracing;

    LUMEN_TRY( CheckRange( "PathTracing.MaxBounces", InSettings.MaxBounces, { 1U, MaxBouncesLimit } ) );
    LUMEN_TRY( CheckRange( "PathTracing.RussianRouletteDepth", InSettings.RussianRouletteDepth, { 0U, MaxBouncesLimit } ) );
    LUMEN_TRY( CheckRange( "PathTracing.MaxRadiance", InSettings.MaxRadiance, FinitePositive ) );
    LUMEN_TRY( CheckRange( "PathTracing.RayEpsilon", InSettings.RayEpsilon, { 0.0F, 0.1F, true } ) );
    LUMEN_TRY( CheckRange( "PathTracing.Regularization", InSettings.Regularization, { 0.0F, 1.0F } ) );
    LUMEN_TRY( CheckRange( "PathTracing.History.CameraLimit", InSettings.History.CameraLimit, { 1U, HistorySampleLimit } ) );
    LUMEN_TRY( CheckRange( "PathTracing.History.LightingLimit", InSettings.History.LightingLimit, { 1U, HistorySampleLimit } ) );
    LUMEN_TRY( CheckPowerOfTwo( "PathTracing.Denoise.PassCount", InSettings.Denoise.PassCount, { 2U, MaxCoarsePassCount } ) );
    LUMEN_TRY( CheckRange( "PathTracing.Denoise.LuminanceSigma", InSettings.Denoise.LuminanceSigma, FinitePositive ) );
    LUMEN_TRY( CheckRange( "PathTracing.Light.SunShare", InSettings.Light.SunShare, { 0.01F, 0.99F } ) );
    return CheckRange( "PathTracing.Light.Candidates", InSettings.Light.Candidates, { 1U, MaxLightCandidates } );
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderSettings::Validate () const noexcept
{
    LUMEN_TRY( CheckImage( Image ) );
    LUMEN_TRY( CheckAntiAliasing( AntiAliasing ) );
    LUMEN_TRY( CheckShadows( Shadows ) );
    return CheckPathTracing( PathTracing );
}

/* */

Lumen::FRendererError Lumen::ConvertError ( Internal::TErrorTag<FRendererError> LUMEN_UNUSED InTag,
                                            const Parser::FParserError &InError ) noexcept
{
    return FRendererError{ .Code = ERendererError::InvalidDesc, .Message = InError.ToString() };
}
