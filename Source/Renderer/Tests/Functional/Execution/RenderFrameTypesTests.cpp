/**
 * @file RenderFrameTypesTests.cpp
 * @brief Tests for render executor value contracts.
 */

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Tests/UnitTest.hpp>

#include <Maths/Matrix.hpp>

#include <limits>

namespace Lumen
{

namespace
{

    /** @brief Exercises cross-layer propagation: an out-of-date RHI failure must reach the facade unchanged in kind. */
    [[nodiscard]] TExpected<void, FRendererError> FailThroughMacro () noexcept
    {
        const RHI::FRHIExpected Failed =
            MakeUnexpected( RHI::MakeRHIOutOfDate( RHI::ERHIErrorCondition::Presentation, "swapchain is out of date" ) );
        LUMEN_TRY( Failed );
        return {};
    }

} // namespace

LUMEN_TEST( FRenderCommand, MakeRenderCarriesFrameIdentity )
{
    constexpr FRenderFrameRequest Request{ .FrameIndex = 42ULL, .SnapshotSequence = 17ULL };
    constexpr FRenderCommand Command = FRenderCommand::MakeRender( Request );

    LUMEN_CHECK_EQ( Command.Type, ERenderCommandType::RenderLatest );
    LUMEN_CHECK_EQ( Command.Frame.FrameIndex, 42ULL );
    LUMEN_CHECK_EQ( Command.Frame.SnapshotSequence, 17ULL );
}

LUMEN_TEST( FRenderCommand, MakeResizeCarriesExtent )
{
    constexpr FRenderExtent3D Extent{ 1920U, 1080U, 1U };
    constexpr FRenderCommand Command = FRenderCommand::MakeResize( Extent );

    LUMEN_CHECK_EQ( Command.Type, ERenderCommandType::Resize );
    LUMEN_CHECK_EQ( Command.Extent.Width, 1920U );
    LUMEN_CHECK_EQ( Command.Extent.Height, 1080U );
    LUMEN_CHECK_EQ( Command.Extent.Depth, 1U );
    LUMEN_CHECK_EQ( Command.Frame.FrameIndex, 0ULL );
}

LUMEN_TEST( FRenderFrameStatus, DefaultsToIdleWithoutInFlightWork )
{
    constexpr FRenderFrameStatus Status;

    LUMEN_CHECK_EQ( Status.Result, ERenderFrameResult::Idle );
    LUMEN_CHECK_EQ( Status.LastConsumedSequence, 0ULL );
    LUMEN_CHECK_EQ( Status.LastSubmittedTimeline, 0ULL );
    LUMEN_CHECK_EQ( Status.DroppedSnapshotCount, 0ULL );
    LUMEN_CHECK_EQ( Status.RejectedCommandCount, 0ULL );
}

LUMEN_TEST( FRendererError, RendererFailureCarriesCodeAndMessage )
{
    const TUnexpected<FRendererError> Failure = RendererFailure( ERendererError::InvalidDesc, "bad desc" );

    LUMEN_CHECK_EQ( Failure.Error().Code, ERendererError::InvalidDesc );
    LUMEN_CHECK( Failure.Error().Message == FString( "bad desc" ) );
}

LUMEN_TEST( ConvertError, FRHIErrorKeepsMessageConditionAndNativeCode )
{
    const RHI::FRHIError Source{ RHI::ERHIErrorCode::BackendFailure, RHI::ERHIErrorCondition::Device, "device exploded",
                                 TOptional<Int64>( 42LL ) };
    const FRendererError Converted = ConvertError( Internal::TErrorTag<FRendererError>{}, Source );

    LUMEN_CHECK_EQ( Converted.Code, ERendererError::RHIError );
    LUMEN_CHECK( Converted.Message.find( "device exploded" ) != FString::npos );
    LUMEN_CHECK( Converted.Message.find( "[condition=" ) != FString::npos );
    LUMEN_CHECK( Converted.Message.find( "[native=42]" ) != FString::npos );
}

LUMEN_TEST( ConvertError, FRHIErrorCodeMappingIsExplicit )
{
    const auto CodeOf = [] ( const RHI::ERHIErrorCode InCode ) noexcept
    {
        return ConvertError( Internal::TErrorTag<FRendererError>{}, RHI::FRHIError{ InCode, RHI::ERHIErrorCondition::None, "x" } )
            .Code;
    };

    LUMEN_CHECK_EQ( CodeOf( RHI::ERHIErrorCode::InvalidArgument ), ERendererError::InvalidDesc );
    LUMEN_CHECK_EQ( CodeOf( RHI::ERHIErrorCode::ValidationFailed ), ERendererError::InvalidDesc );
    LUMEN_CHECK_EQ( CodeOf( RHI::ERHIErrorCode::Unsupported ), ERendererError::CapabilityUnsupported );
    LUMEN_CHECK_EQ( CodeOf( RHI::ERHIErrorCode::OutOfMemory ), ERendererError::CapacityExceeded );
    LUMEN_CHECK_EQ( CodeOf( RHI::ERHIErrorCode::OutOfDate ), ERendererError::SwapchainOutOfDate );
    LUMEN_CHECK_EQ( CodeOf( RHI::ERHIErrorCode::DeviceLost ), ERendererError::RHIError );
    LUMEN_CHECK_EQ( CodeOf( RHI::ERHIErrorCode::Timeout ), ERendererError::RHIError );
    LUMEN_CHECK_EQ( CodeOf( RHI::ERHIErrorCode::InternalFailure ), ERendererError::RHIError );
}

LUMEN_TEST( ConvertError, FRenderErrorKeepsCodeNameAndCoordinates )
{
    const FRenderError Source{
        .Code = ERenderErrorCode::ResourceCulled, .PassOrdinal = 2U, .ResourceIndex = 3U, .RelatedPassOrdinal = 5U };
    const FRendererError Converted = ConvertError( Internal::TErrorTag<FRendererError>{}, Source );

    LUMEN_CHECK_EQ( Converted.Code, ERendererError::GraphFailed );
    LUMEN_CHECK( Converted.Message.find( "ResourceCulled" ) != FString::npos );
    LUMEN_CHECK( Converted.Message.find( "resource=3" ) != FString::npos );
    LUMEN_CHECK( Converted.Message.find( "pass=2" ) != FString::npos );
}

LUMEN_TEST( ConvertError, RegistryAndExecutorCodesMapWithoutCollapsing )
{
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<FRendererError>{}, ERenderProxyError::InvalidDesc ).Code,
                    ERendererError::InvalidDesc );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<FRendererError>{}, ERenderProxyError::CapacityExceeded ).Code,
                    ERendererError::CapacityExceeded );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<FRendererError>{}, ERenderExecutorError::AlreadyRunning ).Code,
                    ERendererError::AlreadyRunning );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<FRendererError>{}, ERenderExecutorError::QueueFull ).Code,
                    ERendererError::QueueFull );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<FRendererError>{}, ERenderExecutorError::ThreadCreationFailed ).Code,
                    ERendererError::ExecutorFailed );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<ERenderExecutorError>{}, Thread::EMPSCQueueError::InvalidCapacity ),
                    ERenderExecutorError::InvalidCapacity );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<ERenderExecutorError>{}, Thread::EMPSCQueueError::AlreadyInitialized ),
                    ERenderExecutorError::InvalidCapacity );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<ERenderExecutorError>{}, Thread::EMPSCQueueError::NotInitialized ),
                    ERenderExecutorError::NotRunning );
    LUMEN_CHECK_EQ( ConvertError( Internal::TErrorTag<ERenderExecutorError>{}, Thread::EMPSCQueueError::OutOfMemory ),
                    ERenderExecutorError::QueueCreationFailed );
}

LUMEN_TEST( ConvertError, ExtensionBoundaryPreservesMessage )
{
    const RHI::FRHIError Source{ RHI::ERHIErrorCode::InvalidArgument, RHI::ERHIErrorCondition::Shader, "bad shader" };
    const FRenderExtensionError Extension = ConvertError( Internal::TErrorTag<FRenderExtensionError>{}, Source );

    LUMEN_CHECK_EQ( Extension.Code, ERenderExtensionErrorCode::InvalidDesc );
    LUMEN_CHECK( Extension.Message.find( "bad shader" ) != FString::npos );

    const FRendererError Back = ConvertError( Internal::TErrorTag<FRendererError>{}, Extension );
    LUMEN_CHECK_EQ( Back.Code, ERendererError::InvalidDesc );
    LUMEN_CHECK( Back.Message.find( "bad shader" ) != FString::npos );
}

LUMEN_TEST( FRendererError, MacroPropagationPreservesRHIOutOfDate )
{
    const TExpected<void, FRendererError> Result = FailThroughMacro();

    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_EQ( Result.Error().Code, ERendererError::SwapchainOutOfDate );
    LUMEN_CHECK( Result.Error().Message.find( "out of date" ) != FString::npos );
}

LUMEN_TEST( FRenderShaderSet, DefaultInlineConstantBlockSpansThreeMatrices )
{
    /** The forward inline constants contain View, Projection and World at fixed 64-byte intervals. */

    static_assert( sizeof( Maths::FMat4x4f ) == 64U );
    static_assert( FRenderShaderSet::ForwardPassInlineConstantBytes == 192U );
    static_assert( 3U * sizeof( Maths::FMat4x4f ) == FRenderShaderSet::ForwardPassInlineConstantBytes );

    const FRenderShaderSet Shaders;
    LUMEN_CHECK_EQ( Shaders.InlineConstantBytes, FRenderShaderSet::ForwardPassInlineConstantBytes );
}

LUMEN_TEST( FPathTracingDesc, ValidateRejectsOutOfRangeBudget )
{
    LUMEN_CHECK_HAS_VALUE( FPathTracingDesc{}.Validate() );

    FPathTracingDesc NoBounces;
    NoBounces.MaxBounces = 0U;
    LUMEN_CHECK_HAS_ERROR( NoBounces.Validate() );
    LUMEN_CHECK( NoBounces.Validate().Error().Message.find( "MaxBounces" ) != FString::npos );

    FPathTracingDesc TooManyBounces;
    TooManyBounces.MaxBounces = 33U;
    LUMEN_CHECK_HAS_ERROR( TooManyBounces.Validate() );

    FPathTracingDesc ZeroScale;
    ZeroScale.RenderScale = 0.0F;
    LUMEN_CHECK_HAS_ERROR( ZeroScale.Validate() );

    FPathTracingDesc BigScale;
    BigScale.RenderScale = 2.0F;
    LUMEN_CHECK_HAS_ERROR( BigScale.Validate() );

    FPathTracingDesc NanScale;
    NanScale.RenderScale = std::numeric_limits<Float32>::quiet_NaN();
    LUMEN_CHECK_HAS_ERROR( NanScale.Validate() );

    FPathTracingDesc ZeroExposure;
    ZeroExposure.Exposure = 0.0F;
    LUMEN_CHECK_HAS_ERROR( ZeroExposure.Validate() );

    FPathTracingDesc InfiniteExposure;
    InfiniteExposure.Exposure = std::numeric_limits<Float32>::infinity();
    LUMEN_CHECK_HAS_ERROR( InfiniteExposure.Validate() );

    FPathTracingDesc NoAccumulation;
    NoAccumulation.TargetSamples = 0U;
    NoAccumulation.bAccumulate   = false;
    LUMEN_CHECK_HAS_VALUE( NoAccumulation.Validate() );
}

LUMEN_TEST( FRenderEnvironment, ValidateRejectsNonFiniteAndOutOfRangeState )
{
    LUMEN_CHECK_HAS_VALUE( FRenderEnvironment{}.Validate() );

    FRenderEnvironment DegenerateSun;
    DegenerateSun.SunDirection = {};
    LUMEN_CHECK_HAS_ERROR( DegenerateSun.Validate() );
    LUMEN_CHECK( DegenerateSun.Validate().Error().Message.find( "direction" ) != FString::npos );

    FRenderEnvironment NonFiniteSun;
    NonFiniteSun.SunColor.X = std::numeric_limits<Float32>::quiet_NaN();
    LUMEN_CHECK_HAS_ERROR( NonFiniteSun.Validate() );
    LUMEN_CHECK( NonFiniteSun.Validate().Error().Message.find( "finite" ) != FString::npos );

    FRenderEnvironment NegativeSun;
    NegativeSun.SunColor.Z = -1.0F;
    LUMEN_CHECK_HAS_ERROR( NegativeSun.Validate() );

    FRenderEnvironment BadSolarRadius;
    BadSolarRadius.SunCosAngularRadius = 1.5F;
    LUMEN_CHECK_HAS_ERROR( BadSolarRadius.Validate() );

    FRenderEnvironment LowTurbidity;
    LowTurbidity.Turbidity = 0.5F;
    LUMEN_CHECK_HAS_ERROR( LowTurbidity.Validate() );

    FRenderEnvironment OvercastBeyondRange;
    OvercastBeyondRange.CloudCoverage = 1.5F;
    LUMEN_CHECK_HAS_ERROR( OvercastBeyondRange.Validate() );

    FRenderEnvironment FlatClouds;
    FlatClouds.CloudThickness = 0.0F;
    LUMEN_CHECK_HAS_ERROR( FlatClouds.Validate() );

    FRenderEnvironment NonFiniteOffset;
    NonFiniteOffset.CloudWindOffset = std::numeric_limits<Float32>::infinity();
    LUMEN_CHECK_HAS_ERROR( NonFiniteOffset.Validate() );
}

LUMEN_TEST( FRenderRect2D, EqualityAndValidity )
{
    constexpr FRenderRect2D Rect{ .X = 1, .Y = 2, .Width = 3U, .Height = 4U };
    constexpr FRenderRect2D Same{ .X = 1, .Y = 2, .Width = 3U, .Height = 4U };
    constexpr FRenderRect2D Different{ .X = 1, .Y = 2, .Width = 3U, .Height = 5U };

    static_assert( Rect == Same );
    static_assert( Rect != Different );
    static_assert( Rect.IsValid() );
    static_assert( not FRenderRect2D{ .X = 0, .Y = 0, .Width = 0U, .Height = 10U }.IsValid() );
    static_assert( not FRenderRect2D{ .X = 0, .Y = 0, .Width = 10U, .Height = 0U }.IsValid() );

    LUMEN_CHECK_TRUE( Rect == Same );
    LUMEN_CHECK_TRUE( Rect != Different );
    LUMEN_CHECK_TRUE( Rect.IsValid() );
}

LUMEN_TEST( FRenderRect2D, IntersectClampsAndReportsDisjointAsEmpty )
{
    constexpr FRenderRect2D First{ .X = 0, .Y = 0, .Width = 100U, .Height = 50U };
    constexpr FRenderRect2D Second{ .X = 25, .Y = 10, .Width = 100U, .Height = 100U };
    constexpr FRenderRect2D Overlap = First.Intersect( Second );
    static_assert( Overlap == FRenderRect2D{ .X = 25, .Y = 10, .Width = 75U, .Height = 40U } );

    constexpr FRenderRect2D Disjoint = First.Intersect( FRenderRect2D{ .X = 200, .Y = 0, .Width = 10U, .Height = 10U } );
    static_assert( Disjoint.X == 200 and Disjoint.Y == 0 );
    static_assert( Disjoint.Width == 0U and Disjoint.Height == 0U );
    static_assert( not Disjoint.IsValid() );

    constexpr FRenderRect2D Huge{ .X = -1000, .Y = -1000, .Width = Maths::MaxValue<UInt32>, .Height = Maths::MaxValue<UInt32> };
    constexpr FRenderRect2D HugeOverlap = Huge.Intersect( Huge );
    static_assert( HugeOverlap == Huge );
    LUMEN_CHECK_TRUE( Overlap.IsValid() );
    LUMEN_CHECK_FALSE( Disjoint.IsValid() );
}

} // namespace Lumen
