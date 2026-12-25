/**
 * @file RenderSettingsTests.cpp
 * @brief Functional tests of the render settings: defaults, ranges, and what a document may change of them.
 */

#include <Renderer/Execution/RenderSettings.hpp>

#include <Parser/ParserJSON.hpp>
#include <Parser/ParserPatch.hpp>
#include <Tests/UnitTest.hpp>

#include <limits>

namespace Lumen
{

namespace
{

    /** @brief Applies the fields of a JSON object over the default settings. */
    [[nodiscard]] TExpected<FRenderSettings, FRendererError> ApplyFields ( const FStringView InFields )
    {
        LUMEN_EXPECT( Node, Parser::ReadJSON( InFields ) );
        Parser::TPatch<FRenderSettings> Patch;
        LUMEN_TRY( Parser::Deserialize( Node, Patch ) );
        LUMEN_EXPECT( Settings, Patch.ApplyTo( FRenderSettings{} ) );
        LUMEN_TRY( Settings.Validate() );
        return Settings;
    }

} // namespace

LUMEN_TEST( FRenderSettings, DefaultsAndEveryBoundAreAccepted )
{
    LUMEN_CHECK_HAS_VALUE( FRenderSettings{}.Validate() );

    for ( const FStringView Fields : {
              R"({ "Image": { "RenderScale": 0.01, "Exposure": 0.001 } })",
              R"({ "AntiAliasing": { "Method": "None", "Samples": 2 }, "Shadows": { "Resolution": 256, "FilterRadius": 0 } })",
              R"({ "Shadows": { "CloudHistory": 1 } })",
              R"({ "Shadows": { "CloudHistory": 64 } })",
              R"({ "AntiAliasing": { "Method": "FXAA", "Samples": 16 }, "Shadows": { "Resolution": 8192, "Cascades": 1 } })",
              R"({ "PathTracing": { "MaxBounces": 1, "TargetSamples": 0, "RussianRouletteDepth": 0, "Regularization": 0 } })",
              R"({ "PathTracing": { "MaxBounces": 32, "TargetSamples": 4294967295, "RayEpsilon": 0.1, "Regularization": 1 } })",
              R"({ "PathTracing": { "Denoise": { "PassCount": 2 }, "Light": { "SunShare": 0.01, "Candidates": 1 } } })",
              R"({ "PathTracing": { "History": { "CameraLimit": 1, "LightingLimit": 1024 }, "Light": { "Candidates": 32 } } })",
          } )
    {
        const TExpected<FRenderSettings, FRendererError> Applied = ApplyFields( Fields );
        LUMEN_CHECK_MSG( Applied.HasValue(), Applied ? FString{} : Applied.Error().Message );
    }
}

LUMEN_TEST( FRenderSettings, ARefusalNamesTheSettingAndItsRange )
{
    struct FRefusal final
    {
        FStringView Fields;
        FStringView Name;
        FStringView Range;
    };
    const FRefusal Refusals[] = {
        { R"({ "Image": { "RenderScale": 0 } })", "Image.RenderScale", "(0, 1]" },
        { R"({ "Image": { "RenderScale": 1.5 } })", "Image.RenderScale", "(0, 1]" },
        { R"({ "Image": { "Exposure": 0 } })", "Image.Exposure", "(0, inf)" },
        { R"({ "AntiAliasing": { "Samples": 3 } })", "AntiAliasing.Samples", "power of two in [2, 16]" },
        { R"({ "AntiAliasing": { "Samples": 32 } })", "AntiAliasing.Samples", "[2, 16]" },
        { R"({ "AntiAliasing": { "Fxaa": { "EdgeThreshold": 0.6 } } })", "AntiAliasing.Fxaa.EdgeThreshold", "[0.03, 0.5]" },
        { R"({ "AntiAliasing": { "Fxaa": { "Subpixel": -0.1 } } })", "AntiAliasing.Fxaa.Subpixel", "[0, 1]" },
        { R"({ "AntiAliasing": { "Taa": { "JitterSamples": 1 } } })", "AntiAliasing.Taa.JitterSamples", "[2, 32]" },
        { R"({ "AntiAliasing": { "Taa": { "Blend": 0 } } })", "AntiAliasing.Taa.Blend", "(0, 1]" },
        { R"({ "AntiAliasing": { "Taa": { "ClampSigma": 5 } } })", "AntiAliasing.Taa.ClampSigma", "[0.5, 4]" },
        { R"({ "AntiAliasing": { "Taa": { "CutDistance": 0 } } })", "AntiAliasing.Taa.CutDistance", "(0, inf)" },
        { R"({ "AntiAliasing": { "Taa": { "CutAngle": 181 } } })", "AntiAliasing.Taa.CutAngle", "(0, 180]" },
        { R"({ "Shadows": { "Resolution": 1000 } })", "Shadows.Resolution", "power of two in [256, 8192]" },
        { R"({ "Shadows": { "Cascades": 5 } })", "Shadows.Cascades", "[1, 4]" },
        { R"({ "Shadows": { "Distance": -1 } })", "Shadows.Distance", "(0, inf)" },
        { R"({ "Shadows": { "FilterRadius": 4.5 } })", "Shadows.FilterRadius", "[0, 4]" },
        { R"({ "Shadows": { "CloudHistory": 0 } })", "Shadows.CloudHistory", "[1, 64]" },
        { R"({ "PathTracing": { "MaxBounces": 0 } })", "PathTracing.MaxBounces", "[1, 32]" },
        { R"({ "PathTracing": { "MaxBounces": 33 } })", "PathTracing.MaxBounces", "[1, 32]" },
        { R"({ "PathTracing": { "RussianRouletteDepth": 33 } })", "PathTracing.RussianRouletteDepth", "[0, 32]" },
        { R"({ "PathTracing": { "MaxRadiance": 0 } })", "PathTracing.MaxRadiance", "(0, inf)" },
        { R"({ "PathTracing": { "RayEpsilon": 0 } })", "PathTracing.RayEpsilon", "(0, 0.1]" },
        { R"({ "PathTracing": { "Regularization": 1.1 } })", "PathTracing.Regularization", "[0, 1]" },
        { R"({ "PathTracing": { "History": { "CameraLimit": 0 } } })", "PathTracing.History.CameraLimit", "[1, 1024]" },
        { R"({ "PathTracing": { "History": { "LightingLimit": 1025 } } })", "PathTracing.History.LightingLimit", "[1, 1024]" },
        { R"({ "PathTracing": { "Denoise": { "PassCount": 3 } } })", "PathTracing.Denoise.PassCount", "power of two in [2, 4]" },
        { R"({ "PathTracing": { "Denoise": { "LuminanceSigma": 0 } } })", "PathTracing.Denoise.LuminanceSigma", "(0, inf)" },
        { R"({ "PathTracing": { "Light": { "SunShare": 1 } } })", "PathTracing.Light.SunShare", "[0.01, 0.99]" },
        { R"({ "PathTracing": { "Light": { "Candidates": 0 } } })", "PathTracing.Light.Candidates", "[1, 32]" },
    };
    for ( const FRefusal &Refusal : Refusals )
    {
        const TExpected<FRenderSettings, FRendererError> Applied = ApplyFields( Refusal.Fields );
        LUMEN_CHECK_MSG( not Applied.HasValue(), FString( Refusal.Fields ) );
        LUMEN_CHECK_EQ( Applied.Error().Code, ERendererError::InvalidDesc );
        LUMEN_CHECK_MSG( Applied.Error().Message.starts_with( Refusal.Name ), Applied.Error().Message );
        LUMEN_CHECK_MSG( Applied.Error().Message.contains( Refusal.Range ), Applied.Error().Message );
    }
}

LUMEN_TEST( FRenderSettings, NonFiniteValuesAndUndefinedMethodsAreRefused )
{
    for ( const Float32 Value : { std::numeric_limits<Float32>::quiet_NaN(), std::numeric_limits<Float32>::infinity() } )
    {
        LUMEN_CHECK_HAS_ERROR( FRenderSettings{ .Image = { .RenderScale = Value } }.Validate() );
        LUMEN_CHECK_HAS_ERROR( FRenderSettings{ .Image = { .Exposure = Value } }.Validate() );
        LUMEN_CHECK_HAS_ERROR( FRenderSettings{ .Shadows = { .Distance = Value } }.Validate() );
        LUMEN_CHECK_HAS_ERROR( FRenderSettings{ .PathTracing = { .MaxRadiance = Value } }.Validate() );
    }

    const FRenderSettings Undefined{ .AntiAliasing = { .Method = static_cast<EAntiAliasingMethod>( 9U ) } };
    const TExpected<void, FRendererError> Refused = Undefined.Validate();
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Refused.Error().Message.contains( "AntiAliasing.Method" ) );
}

LUMEN_TEST( FRenderSettings, ADocumentThatDoesNotFitBecomesARendererErrorWithThePathOfTheField )
{
    for ( const FStringView Fields :
          { R"({ "PathTracing": { "MaxBounce": 4 } })", R"({ "PathTracing": { "MaxBounces": "many" } })" } )
    {
        const TExpected<FRenderSettings, FRendererError> Applied = ApplyFields( Fields );
        LUMEN_CHECK_HAS_ERROR( Applied );
        LUMEN_CHECK_EQ( Applied.Error().Code, ERendererError::InvalidDesc );
        LUMEN_CHECK_MSG( Applied.Error().Message.contains( "PathTracing.MaxBounce" ), Applied.Error().Message );
    }
}

} // namespace Lumen
