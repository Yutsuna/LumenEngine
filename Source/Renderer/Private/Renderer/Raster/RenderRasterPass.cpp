/**
 * @file RenderRasterPass.cpp
 * @brief Implements the raster pass of the Surface materials.
 */

#include <Renderer/Raster/RenderRasterPass.hpp>

#include <Algo/Any.hpp>
#include <Algo/Sort.hpp>
#include <Core/EnumFlags.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Matrix.hpp>
#include <Memory/Span.hpp>
#include <String/StringUtils.hpp>

#include <RHI/Bindings/RHIBindingWrite.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Types/RHIClearValue.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RendererAssets.hpp>
#include <Renderer/Frame/RenderAssetRegistry.hpp>
#include <Renderer/Frame/RenderSceneDepth.hpp>
#include <Renderer/Lighting/CameraParams.hpp>
#include <Renderer/Lighting/EnvironmentParams.hpp>
#include <Renderer/Lighting/SurfaceParams.hpp>

#include <cstddef>
#include <utility>

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogRenderRasterPass, "RenderRasterPass" );

/** @brief Side of the octahedral map of the average sky: the sky varies slowly from one normal to the next. */
constexpr Lumen::UInt32 SkyIrradianceSide = 32U;

/** @brief Rows of the emitter texture: centre and radius, then radiance, as the surfaces read them. */
constexpr Lumen::UInt32 EmitterLightRows = 2U;

/* */

/** @brief Extent and layers of the shadow maps InSettings ask for: one texel when there are none. */
Lumen::RHI::FRHITextureDesc MakeShadowMapsDesc ( const Lumen::FShadowSettings &InSettings ) noexcept
{
    const Lumen::UInt32 Side         = InSettings.bEnabled ? InSettings.Resolution : 1U;
    Lumen::RHI::FRHITextureDesc Desc = Lumen::MakeAttachmentDesc( { Side, Side, 1U }, Lumen::RHI::ERHIFormat::D32Float );
    Desc.LayerCount                  = InSettings.bEnabled ? InSettings.Cascades : 1U;
    return Desc;
}

/* */

/** @brief Draws the members of the block that change with each draw: World and Surface. */
Lumen::RHI::FRHIExpected SetDrawParams ( Lumen::RHI::IRHICommandList &InCommandList,
                                         const Lumen::Raster::FRasterFrameParams &InParams ) noexcept
{
    constexpr Lumen::UInt32 DrawOffset = static_cast<Lumen::UInt32>( offsetof( Lumen::Raster::FRasterFrameParams, World ) );
    return InCommandList.SetInlineConstants( Lumen::RHI::ERHIShaderStage::AllGraphics, DrawOffset,
                                             Lumen::AsBytes( &InParams, 1ULL ).subspan( DrawOffset ) );
}

/* */

Lumen::RHI::FRHIExpected DrawGeometry ( Lumen::RHI::IRHICommandList &InCommandList,
                                        const Lumen::FRenderGeometryAsset &InGeometry ) noexcept
{
    LUMEN_TRY( InCommandList.SetVertexBuffer( 0U, InGeometry.VertexBuffer, 0U ) );
    LUMEN_TRY( InCommandList.SetIndexBuffer( InGeometry.IndexBuffer, 0U, InGeometry.IndexFormat ) );
    return InCommandList.DrawIndexed( { .IndexCount = InGeometry.IndexCount } );
}

/* */

Lumen::RHI::FRHIExpected SetFrameParams ( Lumen::RHI::IRHICommandList &InCommandList,
                                          const Lumen::Raster::FRasterFrameParams &InParams ) noexcept
{
    return InCommandList.SetInlineConstants( Lumen::RHI::ERHIShaderStage::AllGraphics, 0U, Lumen::AsBytes( &InParams, 1ULL ) );
}

/* */

void SetAttachment ( Lumen::RHI::FRHIRenderingAttachment &OutAttachment,
                     const Lumen::TSharedRef<Lumen::RHI::IRHITextureView> &InView,
                     const Lumen::RHI::FRHIClearValue &InClear ) noexcept
{
    OutAttachment.View       = InView;
    OutAttachment.LoadOp     = Lumen::RHI::ERHIRenderingLoadOp::Clear;
    OutAttachment.StoreOp    = Lumen::RHI::ERHIRenderingStoreOp::Store;
    OutAttachment.ClearValue = InClear;
}

/* */

/** @brief The set the display program reads an image and its depth through. */
Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet>, Lumen::FRendererError>
CreateDisplaySet ( Lumen::RHI::IRHIDevice &InDevice,
                   const Lumen::Raster::FRasterPipelines &InPipelines,
                   const Lumen::TSharedRef<Lumen::RHI::IRHITextureView> &InImage,
                   const Lumen::TSharedRef<Lumen::RHI::IRHITextureView> &InDepth,
                   const Lumen::TSharedRef<Lumen::RHI::IRHISampler> &InSampler ) noexcept
{
    const Lumen::RHI::FRHICombinedTextureSamplerBinding Textures[] = { { .View = InImage, .Sampler = InSampler },
                                                                       { .View = InDepth, .Sampler = InSampler } };
    return Lumen::CreateTextureSet( InDevice, InPipelines.GetBindingLayout( Lumen::ERenderRasterProgram::Display ), Textures );
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderRasterPass, Lumen::FRendererError>
Lumen::FRenderRasterPass::Create ( RHI::IRHIDevice &InDevice,
                                   const FRenderRasterShaderSet &InShaders,
                                   const FRenderSettings &InSettings,
                                   const RHI::FRHIExtent3D &InOutputExtent,
                                   const TOptional<Maths::FVec3f> &InInitialSkyOverride ) noexcept
{
    LUMEN_TRY( InSettings.Validate() );
    if ( not InOutputExtent.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Raster pass requires a valid output extent." );
    }

    LUMEN_EXPECT( CreatedPipelines, Raster::FRasterPipelines::Create( InDevice, InShaders ) );
    LUMEN_EXPECT( CreatedEnvironment, CreateEnvironmentResources( InDevice, CreatedPipelines ) );
    LUMEN_EXPECT( CreatedShadows, CreateShadowResources( InDevice, CreatedPipelines, CreatedEnvironment, InSettings.Shadows ) );
    const Raster::FSceneLayout Layout = MakeSceneLayout( InSettings.AntiAliasing );
    LUMEN_EXPECT( CreatedScenePipelines, CreatedPipelines.CreateScenePipelines( InDevice, Layout ) );
    LUMEN_EXPECT( CreatedTargets, CreateSizedTargets( InDevice, CreatedPipelines, CreatedEnvironment, InOutputExtent,
                                                      InSettings.Image.RenderScale, Layout ) );
    return FRenderRasterPass( InSettings, InInitialSkyOverride, std::move( CreatedPipelines ), std::move( CreatedEnvironment ),
                              std::move( CreatedShadows ), std::move( CreatedScenePipelines ), std::move( CreatedTargets ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderRasterPass::Resize ( RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InOutputExtent ) noexcept
{
    if ( not InOutputExtent.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Raster resize requires a valid extent." );
    }
    if ( not ReplacesSizedTargets( ScenePipelines.Layout, Settings.Image.RenderScale, InOutputExtent ) )
    {
        return {};
    }
    LUMEN_EXPECT( Resized, CreateSizedTargets( InDevice, Pipelines, EnvironmentResources, InOutputExtent,
                                               Settings.Image.RenderScale, ScenePipelines.Layout ) );
    Targets = std::move( Resized );
    Temporal.Reset();
    return {};
}

/* */

Lumen::Bool Lumen::FRenderRasterPass::ReplacesTargets ( const FRenderSettings &InSettings,
                                                        const RHI::FRHIExtent3D &InOutputExtent ) const noexcept
{
    return ReplacesShadowMaps( InSettings.Shadows ) or
           ReplacesSizedTargets( MakeSceneLayout( InSettings.AntiAliasing ), InSettings.Image.RenderScale, InOutputExtent );
}

/* */

Lumen::TExpected<Lumen::FRenderRasterPass::FSettingsChange, Lumen::FRendererError> Lumen::FRenderRasterPass::PrepareSettings (
    RHI::IRHIDevice &InDevice, const FRenderSettings &InSettings, const RHI::FRHIExtent3D &InOutputExtent ) const noexcept
{
    LUMEN_TRY( InSettings.Validate() );

    FSettingsChange Change{ .Settings = InSettings, .Shadows = {}, .ScenePipelines = {}, .Targets = {} };
    if ( ReplacesShadowMaps( InSettings.Shadows ) )
    {
        LUMEN_EXPECT( Created, CreateShadowResources( InDevice, Pipelines, EnvironmentResources, InSettings.Shadows ) );
        Change.Shadows.Emplace( std::move( Created ) );
    }

    const Raster::FSceneLayout Layout = MakeSceneLayout( InSettings.AntiAliasing );
    if ( Layout != ScenePipelines.Layout )
    {
        LUMEN_EXPECT( Created, Pipelines.CreateScenePipelines( InDevice, Layout ) );
        Change.ScenePipelines.Emplace( std::move( Created ) );
    }

    if ( ReplacesSizedTargets( Layout, InSettings.Image.RenderScale, InOutputExtent ) )
    {
        LUMEN_EXPECT( Created, CreateSizedTargets( InDevice, Pipelines, EnvironmentResources, InOutputExtent,
                                                   InSettings.Image.RenderScale, Layout ) );
        Change.Targets.Emplace( std::move( Created ) );
    }
    return Change;
}

/* */

void Lumen::FRenderRasterPass::CommitSettings ( FSettingsChange InChange ) noexcept
{
    Settings = InChange.Settings;
    if ( InChange.Shadows )
    {
        Shadows = std::move( *InChange.Shadows );
    }
    if ( InChange.ScenePipelines )
    {
        ScenePipelines = std::move( *InChange.ScenePipelines );
    }
    if ( InChange.Targets )
    {
        Targets = std::move( *InChange.Targets );
        Temporal.Reset();
    }
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError>
Lumen::FRenderRasterPass::Record ( RHI::IRHICommandList &InCommandList,
                                   RHI::IRHIDevice &InDevice,
                                   const FRenderFrameInput &InFrame,
                                   const FRendererAssets &InAssets,
                                   const FRenderEnvironment &InEnvironment ) noexcept
{
    PendingGeneration.Reset();
    PendingLights.Reset();
    LUMEN_TRY( Resize( InDevice, InFrame.Extent ) );

    LUMEN_TRY( GatherDraws( InFrame, InAssets ) );

    Raster::FRasterFrameParams Params    = BuildFrameParams( InFrame, InEnvironment );
    const Maths::FMat4x4f ViewProjection = Params.ViewProjection;
    const UInt32 HistoryIndex            = Targets.History ? ApplyTemporal( Params ) : 0U;
    const Raster::FShadowCascades Cascades =
        Raster::BuildShadowCascades( Params.Camera, Lighting::ExtractNearPlane( InFrame.Snapshot.FindActiveCamera() ),
                                     Params.Sun.Direction, Settings.Shadows );
    Params.Shadow = Cascades.Params;

    /**
     * INFO: Glass is drawn from the farthest to the nearest along the view; equal depths keep the order of the proxies.
     */
    const Maths::FVec3f Eye     = Params.Camera.Position;
    const Maths::FVec3f Forward = Params.Camera.Forward;
    GlassDraws.clear();
    for ( USize Index = 0ULL; Index < Draws.size(); ++Index )
    {
        if ( Draws[Index].IsGlass() )
        {
            GlassDraws.push_back( Index );
        }
    }
    Algo::Sort( GlassDraws, [this, &Eye, &Forward] ( const USize InLeft, const USize InRight ) noexcept -> Bool
    {
        const Float32 Left  = ( Draws[InLeft].GetCenter() - Eye ).Dot( Forward );
        const Float32 Right = ( Draws[InRight].GetCenter() - Eye ).Dot( Forward );
        return Left != Right ? Left > Right : InLeft < InRight;
    } );

    LUMEN_EXPECT( BakeDraws, RecordBakes( InCommandList, InEnvironment, Params ) );
    LUMEN_EXPECT( ShadowDraws, RecordShadows( InCommandList, Cascades, Params ) );
    LUMEN_EXPECT( SceneDraws, RecordScene( InCommandList, Params ) );
    LUMEN_EXPECT( FilterDraws, RecordAntiAliasing( InCommandList, Params, HistoryIndex ) );
    LUMEN_TRY( RecordDisplay( InCommandList, InFrame, Params,
                              Targets.History ? Targets.History->DisplaySets[HistoryIndex] : Targets.DisplaySet ) );

    /**
     * INFO: What is drawn over the image is rasterized at the centers of the pixels, unshifted. The depth TAA shifted, or
     *       the nearest sample of MSAA, would not agree with it: the surfaces then give it their depth again.
     */

    UInt32 DepthDraws          = 0U;
    const Bool bShaderMaterial = Algo::AnyOf( Draws, [] ( const FRasterDraw &InDraw ) noexcept -> Bool
    {
        return InDraw.IsShaded();
    } );
    if ( bShaderMaterial and ( Targets.Multisampled or Targets.History ) )
    {
        Params.ViewProjection = ViewProjection;
        LUMEN_EXPECT( Drawn, RecordOutputDepth( InCommandList, Params ) );
        DepthDraws = Drawn;
    }
    return BakeDraws + ShadowDraws + SceneDraws + FilterDraws + DepthDraws + 1U;
}

/* */

void Lumen::FRenderRasterPass::Commit () noexcept
{
    if ( PendingGeneration )
    {
        bCloudNoiseBaked = true;
        BakedGeneration.Emplace( *PendingGeneration );
        PendingGeneration.Reset();
    }
    if ( PendingLights )
    {
        BakedLights.Emplace( *PendingLights );
        PendingLights.Reset();
    }
    Temporal.Commit();
}

/* */

void Lumen::FRenderRasterPass::ResetHistory () noexcept
{
    Temporal.Reset();
}

/* */

void Lumen::FRenderRasterPass::SetUniformSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept
{
    UniformSkyOverride = InRadiance;
    BakedGeneration.Reset();
}

/* */

Lumen::TSharedPtr<Lumen::RHI::IRHITextureView> Lumen::FRenderRasterPass::GetSceneDepth () const noexcept
{
    return *Targets.OutputDepth.View;
}

/**
 * Private
 */

Lumen::Bool Lumen::FRenderRasterPass::FRasterDraw::IsShaded () const noexcept
{
    return Material != nullptr and Material->Shaders.IsValid();
}

/* */

Lumen::Maths::FVec3f Lumen::FRenderRasterPass::FRasterDraw::GetCenter () const noexcept
{
    return Maths::TransformPoint( World, Geometry->Bounds.Center() );
}

/* */

Lumen::FSurfaceDesc Lumen::FRenderRasterPass::FRasterDraw::GetSurface () const noexcept
{
    return Material != nullptr and Material->Surface ? *Material->Surface : FSurfaceDesc{};
}

/* */

Lumen::Bool Lumen::FRenderRasterPass::FRasterDraw::IsGlass () const noexcept
{
    return not IsShaded() and GetSurface().IsRefractive();
}

/* */

Lumen::ERenderCullMode Lumen::FRenderRasterPass::FRasterDraw::GetCull () const noexcept
{
    return Material != nullptr ? Material->Cull : ERenderCullMode::Back;
}

/* */

Lumen::Bool Lumen::FRenderRasterPass::ReplacesSizedTargets ( const Raster::FSceneLayout &InLayout,
                                                             const Float32 InRenderScale,
                                                             const RHI::FRHIExtent3D &InOutputExtent ) const noexcept
{
    return InLayout != ScenePipelines.Layout or InOutputExtent != Targets.OutputExtent or
           ComputeInternalExtent( InOutputExtent, InRenderScale ) != Targets.InternalExtent;
}

/* */

Lumen::Bool Lumen::FRenderRasterPass::ReplacesShadowMaps ( const FShadowSettings &InSettings ) const noexcept
{
    const RHI::FRHITextureDesc Wanted   = MakeShadowMapsDesc( InSettings );
    const RHI::FRHITextureDesc &Current = ( *Shadows.Maps.Texture )->GetDesc();
    return Wanted.Extent != Current.Extent or Wanted.LayerCount != Current.LayerCount;
}

/* */

Lumen::TExpected<Lumen::FRenderRasterPass::FEnvironmentResources, Lumen::FRendererError>
Lumen::FRenderRasterPass::CreateEnvironmentResources ( RHI::IRHIDevice &InDevice,
                                                       const Raster::FRasterPipelines &InPipelines ) noexcept
{
    LUMEN_EXPECT( CloudNoise, FRenderPassTarget::Create(
                                  InDevice, MakeAttachmentDesc( { Lighting::CloudNoiseSide, Lighting::CloudNoiseSide, 1U },
                                                                RHI::ERHIFormat::R8Unorm ) ) );
    LUMEN_EXPECT( Irradiance,
                  FRenderPassTarget::Create( InDevice, MakeAttachmentDesc( { SkyIrradianceSide, SkyIrradianceSide, 1U },
                                                                           RHI::ERHIFormat::RGBA16Float ) ) );
    LUMEN_EXPECT( Lights,
                  FRenderPassTarget::Create( InDevice, MakeAttachmentDesc( { Raster::MaxEmitterLights, EmitterLightRows, 1U },
                                                                           RHI::ERHIFormat::RGBA32Float ) ) );
    LUMEN_EXPECT( Nearest,
                  CreatePassSampler( InDevice, RHI::ERHISamplerFilter::Nearest, RHI::ERHISamplerAddressMode::ClampToEdge ) );
    LUMEN_EXPECT( Repeat, CreatePassSampler( InDevice, RHI::ERHISamplerFilter::Linear, RHI::ERHISamplerAddressMode::Repeat ) );
    LUMEN_EXPECT( Smooth,
                  CreatePassSampler( InDevice, RHI::ERHISamplerFilter::Linear, RHI::ERHISamplerAddressMode::ClampToEdge ) );

    /**
     * INFO: A point is lit where it is at least as near the sun as what the map holds.
     */
    LUMEN_EXPECT( Compare, CreatePassSampler( InDevice, RHI::ERHISamplerFilter::Linear, RHI::ERHISamplerAddressMode::ClampToEdge,
                                              TOptional<RHI::ERHICompareFunction>{ RHI::ERHICompareFunction::GreaterEqual } ) );

    const RHI::FRHICombinedTextureSamplerBinding Noise{ .View = *CloudNoise.View, .Sampler = Repeat };

    LUMEN_EXPECT( IrradianceSet, CreateTextureSet( InDevice, InPipelines.GetBindingLayout( ERenderRasterProgram::SkyIrradiance ),
                                                   { &Noise, 1ULL } ) );
    LUMEN_EXPECT( SkySet,
                  CreateTextureSet( InDevice, InPipelines.GetBindingLayout( ERenderRasterProgram::Sky ), { &Noise, 1ULL } ) );
    LUMEN_EXPECT( RefractionSet, CreateTextureSet( InDevice, InPipelines.GetBindingLayout( ERenderRasterProgram::Refraction ),
                                                   { &Noise, 1ULL } ) );

    return FEnvironmentResources{ .CloudNoise     = std::move( CloudNoise ),
                                  .SkyIrradiance  = std::move( Irradiance ),
                                  .EmitterLights  = std::move( Lights ),
                                  .IrradianceSet  = std::move( IrradianceSet ),
                                  .SkySet         = std::move( SkySet ),
                                  .RefractionSet  = std::move( RefractionSet ),
                                  .NearestSampler = std::move( Nearest ),
                                  .RepeatSampler  = std::move( Repeat ),
                                  .SmoothSampler  = std::move( Smooth ),
                                  .ShadowSampler  = std::move( Compare ) };
}

/* */

Lumen::TExpected<Lumen::FRenderRasterPass::FShadowResources, Lumen::FRendererError>
Lumen::FRenderRasterPass::CreateShadowResources ( RHI::IRHIDevice &InDevice,
                                                  const Raster::FRasterPipelines &InPipelines,
                                                  const FEnvironmentResources &InEnvironmentResources,
                                                  const FShadowSettings &InSettings ) noexcept
{
    const RHI::FRHITextureDesc Desc = MakeShadowMapsDesc( InSettings );
    LUMEN_EXPECT( Maps, FRenderPassTarget::Create( InDevice, Desc, RHI::ERHITextureViewType::Texture2DArray ) );

    TVector<TSharedRef<RHI::IRHITextureView>> Layers;
    if ( InSettings.bEnabled )
    {
        Layers.reserve( Desc.LayerCount );
        for ( UInt32 Layer = 0U; Layer < Desc.LayerCount; ++Layer )
        {
            RHI::FRHITextureViewDesc LayerDesc;
            LayerDesc.Texture         = *Maps.Texture;
            LayerDesc.Range.BaseLayer = Layer;
            LUMEN_EXPECT( View, InDevice.CreateTextureView( LayerDesc ) );
            Layers.push_back( std::move( View ) );
        }
    }

    const RHI::FRHICombinedTextureSamplerBinding Textures[] = {
        { .View = *InEnvironmentResources.CloudNoise.View, .Sampler = InEnvironmentResources.RepeatSampler },
        { .View = *InEnvironmentResources.SkyIrradiance.View, .Sampler = InEnvironmentResources.SmoothSampler },
        { .View = *Maps.View, .Sampler = InEnvironmentResources.ShadowSampler },
        { .View = *InEnvironmentResources.EmitterLights.View, .Sampler = InEnvironmentResources.NearestSampler },
    };
    LUMEN_EXPECT( SurfaceSet,
                  CreateTextureSet( InDevice, InPipelines.GetBindingLayout( ERenderRasterProgram::Surface ), Textures ) );

    return FShadowResources{ .Maps = std::move( Maps ), .Layers = std::move( Layers ), .SurfaceSet = std::move( SurfaceSet ) };
}

/* */

Lumen::Raster::FSceneLayout Lumen::FRenderRasterPass::MakeSceneLayout ( const FAntiAliasingSettings &InSettings ) noexcept
{
    return Raster::FSceneLayout{ .Samples   = InSettings.Method == EAntiAliasingMethod::MSAA
                                                  ? static_cast<RHI::ERHISampleCount>( InSettings.Samples )
                                                  : RHI::ERHISampleCount::Count1,
                                 .bVelocity = InSettings.Method == EAntiAliasingMethod::TAA };
}

/* */

Lumen::TExpected<Lumen::FRenderRasterPass::FSizedTargets, Lumen::FRendererError>
Lumen::FRenderRasterPass::CreateSizedTargets ( RHI::IRHIDevice &InDevice,
                                               const Raster::FRasterPipelines &InPipelines,
                                               const FEnvironmentResources &InEnvironmentResources,
                                               const RHI::FRHIExtent3D &InOutputExtent,
                                               const Float32 InRenderScale,
                                               const Raster::FSceneLayout &InLayout ) noexcept
{
    const RHI::FRHIExtent3D Internal = ComputeInternalExtent( InOutputExtent, InRenderScale );

    LUMEN_EXPECT( Color, FRenderPassTarget::Create( InDevice, MakeAttachmentDesc( Internal, RHI::ERHIFormat::RGBA16Float ) ) );
    LUMEN_EXPECT( Depth, FRenderPassTarget::Create( InDevice, MakeAttachmentDesc( Internal, RHI::ERHIFormat::D32Float ) ) );
    LUMEN_EXPECT( OutputDepth,
                  FRenderPassTarget::Create( InDevice, MakeAttachmentDesc( InOutputExtent, RHI::ERHIFormat::D32Float ) ) );

    LUMEN_EXPECT( DisplaySet,
                  CreateDisplaySet( InDevice, InPipelines, *Color.View, *Depth.View, InEnvironmentResources.NearestSampler ) );

    TOptional<FMultisampledTargets> Multisampled;
    if ( InLayout.Samples != RHI::ERHISampleCount::Count1 )
    {
        LUMEN_EXPECT( SampledColor,
                      FRenderPassTarget::Create(
                          InDevice, MakeAttachmentDesc( Internal, RHI::ERHIFormat::RGBA16Float, InLayout.Samples ) ) );
        LUMEN_EXPECT( SampledDepth, FRenderPassTarget::Create(
                                        InDevice, MakeAttachmentDesc( Internal, RHI::ERHIFormat::D32Float, InLayout.Samples ) ) );
        const RHI::FRHICombinedTextureSamplerBinding Samples[] = {
            { .View = *SampledColor.View, .Sampler = InEnvironmentResources.NearestSampler },
            { .View = *SampledDepth.View, .Sampler = InEnvironmentResources.NearestSampler } };
        LUMEN_EXPECT( ResolveSet, CreateTextureSet(
                                      InDevice, InPipelines.GetBindingLayout( ERenderRasterProgram::ResolveSamples ), Samples ) );
        Multisampled.Emplace( FMultisampledTargets{
            .Color = std::move( SampledColor ), .Depth = std::move( SampledDepth ), .ResolveSet = std::move( ResolveSet ) } );
    }

    TOptional<FHistoryTargets> History;
    if ( InLayout.bVelocity )
    {
        LUMEN_EXPECT( Created, CreateHistoryTargets( InDevice, InPipelines, InEnvironmentResources, Color, Depth ) );
        History.Emplace( std::move( Created ) );
    }

    return FSizedTargets{ .OutputExtent   = InOutputExtent,
                          .InternalExtent = Internal,
                          .Color          = std::move( Color ),
                          .Depth          = std::move( Depth ),
                          .OutputDepth    = std::move( OutputDepth ),
                          .DisplaySet     = std::move( DisplaySet ),
                          .Multisampled   = std::move( Multisampled ),
                          .History        = std::move( History ) };
}

/* */

Lumen::TExpected<Lumen::FRenderRasterPass::FHistoryTargets, Lumen::FRendererError>
Lumen::FRenderRasterPass::CreateHistoryTargets ( RHI::IRHIDevice &InDevice,
                                                 const Raster::FRasterPipelines &InPipelines,
                                                 const FEnvironmentResources &InEnvironmentResources,
                                                 const FRenderPassTarget &InColor,
                                                 const FRenderPassTarget &InDepth ) noexcept
{
    const RHI::FRHIExtent3D Extent = ( *InColor.Texture )->GetDesc().Extent;

    FHistoryTargets Result;
    LUMEN_EXPECT_INTO( Result.Velocity,
                       FRenderPassTarget::Create( InDevice, MakeAttachmentDesc( Extent, RHI::ERHIFormat::RG16Float ) ) );
    for ( FRenderPassTarget &Image : Result.Images )
    {
        LUMEN_EXPECT_INTO( Image,
                           FRenderPassTarget::Create( InDevice, MakeAttachmentDesc( Extent, RHI::ERHIFormat::RGBA16Float ) ) );
    }

    const TSharedRef<RHI::IRHISampler> &Nearest = InEnvironmentResources.NearestSampler;
    for ( USize Written = 0ULL; Written < Result.Images.size(); ++Written )
    {
        /**
         * INFO: The history is read between its pixels, where the point was: it alone is filtered.
         */
        const USize Read = ( Written + 1ULL ) % Raster::HistoryImageCount;

        const RHI::FRHICombinedTextureSamplerBinding Blended[] = {
            { .View = *InColor.View, .Sampler = Nearest },
            { .View = *Result.Images[Read].View, .Sampler = InEnvironmentResources.SmoothSampler },
            { .View = *Result.Velocity.View, .Sampler = Nearest },
            { .View = *InDepth.View, .Sampler = Nearest },
        };
        LUMEN_EXPECT( BlendSet,
                      CreateTextureSet( InDevice, InPipelines.GetBindingLayout( ERenderRasterProgram::Taa ), Blended ) );
        Result.BlendSets.push_back( std::move( BlendSet ) );

        LUMEN_EXPECT( DisplaySet,
                      CreateDisplaySet( InDevice, InPipelines, *Result.Images[Written].View, *InDepth.View, Nearest ) );
        Result.DisplaySets.push_back( std::move( DisplaySet ) );
    }
    return Result;
}

/* */

Lumen::FRenderRasterPass::FRenderRasterPass ( const FRenderSettings &InSettings,
                                              const TOptional<Maths::FVec3f> &InInitialSkyOverride,
                                              Raster::FRasterPipelines InPipelines,
                                              FEnvironmentResources InEnvironmentResources,
                                              FShadowResources InShadows,
                                              Raster::FScenePipelines InScenePipelines,
                                              FSizedTargets InTargets ) noexcept
    : Settings( InSettings ), UniformSkyOverride( InInitialSkyOverride ), Pipelines( std::move( InPipelines ) ),
      EnvironmentResources( std::move( InEnvironmentResources ) ), Shadows( std::move( InShadows ) ),
      ScenePipelines( std::move( InScenePipelines ) ), Targets( std::move( InTargets ) )
{
    /* */
}

/* */

Lumen::Raster::FRasterFrameParams
Lumen::FRenderRasterPass::BuildFrameParams ( const FRenderFrameInput &InFrame,
                                             const FRenderEnvironment &InEnvironment ) const noexcept
{
    const FRenderCameraRecord *Camera            = InFrame.Snapshot.FindActiveCamera();
    const Lighting::FEnvironmentParams EnvParams = Lighting::BuildEnvironmentParams( InEnvironment, UniformSkyOverride );
    const Float32 OutputAspect = static_cast<Float32>( InFrame.Extent.Width ) / static_cast<Float32>( InFrame.Extent.Height );

    const Maths::FMat4x4f View       = Camera != nullptr ? Camera->View : Maths::FMat4x4f::Identity();
    const Maths::FMat4x4f Projection = ToDeviceProjection( Camera != nullptr ? Camera->Projection : Maths::FMat4x4f::Identity() );

    return Raster::FRasterFrameParams{
        .ViewProjection = Projection * View,
        .Camera         = Lighting::ExtractCameraParams( Camera, OutputAspect ),
        .Sun            = EnvParams.Sun,
        .Sky            = EnvParams.Sky,
        .Clouds         = EnvParams.Clouds,
        .Resolve =
            {
                .InternalExtentX = static_cast<Float32>( Targets.InternalExtent.Width ),
                .InternalExtentY = static_cast<Float32>( Targets.InternalExtent.Height ),
                .RenderScale =
                    static_cast<Float32>( Targets.InternalExtent.Width ) / static_cast<Float32>( InFrame.Extent.Width ),
                .Exposure = Lighting::ResolveExposure( Settings.Image, EnvParams ),
            },
        .AntiAliasing =
            {
                .FxaaEdgeThreshold = Settings.AntiAliasing.Fxaa.EdgeThreshold,
                .FxaaSubpixel      = Settings.AntiAliasing.Fxaa.Subpixel,
                .TaaClampSigma     = Settings.AntiAliasing.Taa.ClampSigma,
            },
    };
}

/* */

Lumen::UInt32 Lumen::FRenderRasterPass::ApplyTemporal ( Raster::FRasterFrameParams &InOutParams ) noexcept
{
    const Raster::FTemporalFrame Frame =
        Temporal.Begin( InOutParams.ViewProjection, InOutParams.Camera, Settings.AntiAliasing.Taa, Targets.InternalExtent );

    /**
     * INFO: Both images carry the shift of this one, so the velocity between them is motion alone.
     */
    const Maths::FMat4x4f PreviousClipFromWorld = Frame.Jitter * Frame.PreviousViewProjection;
    InOutParams.ViewProjection                  = Frame.Jitter * InOutParams.ViewProjection;
    InOutParams.PreviousClipFromObject          = PreviousClipFromWorld;
    InOutParams.AntiAliasing.TaaBlend           = Frame.bHistoryValid ? Settings.AntiAliasing.Taa.Blend : 1.0F;

    for ( FRasterDraw &Draw : Draws )
    {
        Draw.PreviousWorld = Temporal.TrackWorld( Draw.ProxyId, Draw.World );
    }
    return Frame.HistoryIndex;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordFullscreen ( RHI::IRHICommandList &InCommandList,
                                             FRenderPassTarget &InOutTarget,
                                             const ERenderRasterProgram InProgram,
                                             const TOptional<TSharedRef<RHI::IRHIBindingSet>> &InBindingSet,
                                             const RHI::FRHIExtent3D &InExtent,
                                             Raster::FRasterFrameParams InParams,
                                             FRenderPassTarget *const InOutDepth ) noexcept
{
    InParams.Resolve.InternalExtentX = static_cast<Float32>( InExtent.Width );
    InParams.Resolve.InternalExtentY = static_cast<Float32>( InExtent.Height );
    return RecordFullscreenBlock( InCommandList, InOutTarget, InProgram, InBindingSet, InExtent, AsBytes( &InParams, 1ULL ),
                                  InOutDepth );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordFullscreenBlock ( RHI::IRHICommandList &InCommandList,
                                                  FRenderPassTarget &InOutTarget,
                                                  const ERenderRasterProgram InProgram,
                                                  const TOptional<TSharedRef<RHI::IRHIBindingSet>> &InBindingSet,
                                                  const RHI::FRHIExtent3D &InExtent,
                                                  const TSpan<const Byte> InConstants,
                                                  FRenderPassTarget *const InOutDepth ) noexcept
{
    Transitions.Queue( InOutTarget, RHI::ERHIResourceState::RenderTarget );
    if ( InOutDepth != nullptr )
    {
        Transitions.Queue( *InOutDepth, RHI::ERHIResourceState::DepthWrite );
    }
    LUMEN_TRY( Transitions.Record( InCommandList ) );

    RenderingDesc.Area = RHI::FRHIRect2D{ 0, 0, InExtent.Width, InExtent.Height };
    RenderingDesc.ColorAttachments.resize( 1ULL );
    SetAttachment( RenderingDesc.ColorAttachments.front(), *InOutTarget.View, RHI::FRHIColorClearValue{} );
    RenderingDesc.DepthStencilAttachment = {};
    if ( InOutDepth != nullptr )
    {
        SetAttachment( RenderingDesc.DepthStencilAttachment, *InOutDepth->View,
                       RHI::FRHIDepthStencilClearValue{ .Depth = SceneDepthClear } );
    }
    LUMEN_TRY( RecordFullscreenDraw( InCommandList, RenderingDesc, Pipelines.Get( InProgram ), InBindingSet, InConstants ) );

    Transitions.Queue( InOutTarget, RHI::ERHIResourceState::ShaderResource );
    if ( InOutDepth != nullptr )
    {
        Transitions.Queue( *InOutDepth, RHI::ERHIResourceState::ShaderResource );
    }
    LUMEN_TRY( Transitions.Record( InCommandList ) );
    return {};
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordBakes ( RHI::IRHICommandList &InCommandList,
                                        const FRenderEnvironment &InEnvironment,
                                        const Raster::FRasterFrameParams &InParams ) noexcept
{
    UInt32 DrawCount = 0U;
    if ( not bCloudNoiseBaked )
    {
        LUMEN_TRY( RecordFullscreen( InCommandList, EnvironmentResources.CloudNoise, ERenderRasterProgram::CloudNoise, {},
                                     { Lighting::CloudNoiseSide, Lighting::CloudNoiseSide, 1U }, InParams ) );
        ++DrawCount;
    }
    if ( not BakedGeneration or *BakedGeneration != InEnvironment.Generation )
    {
        LUMEN_TRY( RecordFullscreen( InCommandList, EnvironmentResources.SkyIrradiance, ERenderRasterProgram::SkyIrradiance,
                                     TOptional<TSharedRef<RHI::IRHIBindingSet>>{ EnvironmentResources.IrradianceSet },
                                     { SkyIrradianceSide, SkyIrradianceSide, 1U }, InParams ) );
        ++DrawCount;
    }
    PendingGeneration.Emplace( InEnvironment.Generation );

    const Raster::FEmitterLightParams Lights = Raster::SelectEmitterLights( Emitters );
    if ( not BakedLights or *BakedLights != Lights )
    {
        LUMEN_TRY( RecordFullscreenBlock( InCommandList, EnvironmentResources.EmitterLights, ERenderRasterProgram::EmitterLights,
                                          {}, { Raster::MaxEmitterLights, EmitterLightRows, 1U }, AsBytes( &Lights, 1ULL ) ) );
        PendingLights.Emplace( Lights );
        ++DrawCount;
    }
    return DrawCount;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderRasterPass::GatherDraws ( const FRenderFrameInput &InFrame,
                                                                                      const FRendererAssets &InAssets ) noexcept
{
    Draws.clear();
    Emitters.clear();
    for ( const FRenderProxyEntry &Proxy : InAssets.GetEntries() )
    {
        LUMEN_EXPECT( Transform, ResolveVisibleTransform( InFrame.Snapshot, Proxy ) );
        if ( not Transform )
        {
            continue;
        }

        const FRenderGeometryAsset *Asset = InAssets.FindAsset( Proxy.GeometryId );
        if ( Asset == nullptr ) [[unlikely]]
        {
            if ( not LastMissingGeometry or *LastMissingGeometry != Proxy.GeometryId )
            {
                LastMissingGeometry.Emplace( Proxy.GeometryId );
                LUMEN_LOG_WARNING( LogRenderRasterPass, "Visible proxy references unregistered geometry asset {}: draw skipped.",
                                   ToString( Proxy.GeometryId.GetValue() ) );
            }
            continue;
        }
        Draws.push_back( FRasterDraw{ .Geometry      = Asset,
                                      .Material      = InAssets.FindMaterial( Proxy.MaterialId ),
                                      .World         = Transform->WorldTransform,
                                      .PreviousWorld = Transform->WorldTransform,
                                      .ProxyId       = Proxy.ProxyId } );

        const FRasterDraw &Draw = Draws.back();
        if ( not Draw.IsShaded() )
        {
            const Maths::FVec3f Emitted = Lighting::ComputeEmittedRadiance( Lighting::PackSurface( Draw.GetSurface() ) );
            if ( Lighting::ComputeLuminance( Emitted ) > 0.0F )
            {
                Emitters.push_back( Raster::MakeEmitterSphere( Asset->Bounds, Draw.World, Emitted ) );
            }
        }
    }
    return {};
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordShadows ( RHI::IRHICommandList &InCommandList,
                                          const Raster::FShadowCascades &InCascades,
                                          const Raster::FRasterFrameParams &InParams ) noexcept
{
    UInt32 DrawCount = 0U;
    if ( InCascades.Count > 0U )
    {
        Transitions.Queue( Shadows.Maps, RHI::ERHIResourceState::DepthWrite );
        LUMEN_TRY( Transitions.Record( InCommandList ) );

        const RHI::FRHIExtent3D &Extent = ( *Shadows.Maps.Texture )->GetDesc().Extent;
        RenderingDesc.Area              = RHI::FRHIRect2D{ 0, 0, Extent.Width, Extent.Height };
        RenderingDesc.ColorAttachments.clear();

        Raster::FRasterFrameParams Params = InParams;
        for ( UInt32 Cascade = 0U; Cascade < InCascades.Count; ++Cascade )
        {
            Params.ViewProjection = InCascades.ViewProjections[Cascade];
            SetAttachment( RenderingDesc.DepthStencilAttachment, Shadows.Layers[Cascade],
                           RHI::FRHIDepthStencilClearValue{ .Depth = SceneDepthClear } );
            LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
            LUMEN_TRY( InCommandList.SetPipeline( Pipelines.Get( ERenderRasterProgram::Shadow ) ) );
            LUMEN_TRY( SetFrameParams( InCommandList, Params ) );
            for ( const FRasterDraw &Draw : Draws )
            {
                Params.World = Draw.World;
                LUMEN_TRY( SetDrawParams( InCommandList, Params ) );
                LUMEN_TRY( DrawGeometry( InCommandList, *Draw.Geometry ) );
                ++DrawCount;
            }
            LUMEN_TRY( InCommandList.EndRendering() );
        }
    }

    /** INFO: Also without shadows: the texel that stands for the maps is bound and must be readable. */
    Transitions.Queue( Shadows.Maps, RHI::ERHIResourceState::ShaderResource );
    LUMEN_TRY( Transitions.Record( InCommandList ) );
    return DrawCount;
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordScene ( RHI::IRHICommandList &InCommandList, const Raster::FRasterFrameParams &InParams ) noexcept
{
    FRenderPassTarget &Color = Targets.Multisampled ? Targets.Multisampled->Color : Targets.Color;
    FRenderPassTarget &Depth = Targets.Multisampled ? Targets.Multisampled->Depth : Targets.Depth;

    Transitions.Queue( Color, RHI::ERHIResourceState::RenderTarget );
    Transitions.Queue( Depth, RHI::ERHIResourceState::DepthWrite );
    if ( Targets.History )
    {
        Transitions.Queue( Targets.History->Velocity, RHI::ERHIResourceState::RenderTarget );
    }
    LUMEN_TRY( Transitions.Record( InCommandList ) );

    RenderingDesc.Area = RHI::FRHIRect2D{ 0, 0, Targets.InternalExtent.Width, Targets.InternalExtent.Height };
    RenderingDesc.ColorAttachments.resize( Targets.History ? 2ULL : 1ULL );
    SetAttachment( RenderingDesc.ColorAttachments.front(), *Color.View, RHI::FRHIColorClearValue{} );
    if ( Targets.History )
    {
        SetAttachment( RenderingDesc.ColorAttachments.back(), *Targets.History->Velocity.View, RHI::FRHIColorClearValue{} );
    }
    SetAttachment( RenderingDesc.DepthStencilAttachment, *Depth.View,
                   RHI::FRHIDepthStencilClearValue{ .Depth = SceneDepthClear } );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    LUMEN_EXPECT( DrawCount, RecordSurfaces( InCommandList, InParams ) );

    LUMEN_TRY( InCommandList.SetPipeline( ScenePipelines.Sky ) );
    LUMEN_TRY( InCommandList.SetBindingSet( 0U, EnvironmentResources.SkySet ) );
    LUMEN_TRY( SetFrameParams( InCommandList, InParams ) );
    LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = FullscreenTriangleVertexCount } ) );
    LUMEN_EXPECT( GlassDrawCount, RecordGlass( InCommandList, InParams ) );
    LUMEN_TRY( InCommandList.EndRendering() );

    Transitions.Queue( Color, RHI::ERHIResourceState::ShaderResource );
    Transitions.Queue( Depth, RHI::ERHIResourceState::ShaderResource );
    if ( Targets.History )
    {
        Transitions.Queue( Targets.History->Velocity, RHI::ERHIResourceState::ShaderResource );
    }
    LUMEN_TRY( Transitions.Record( InCommandList ) );
    return DrawCount + 1U + GlassDrawCount;
}

/* */

Lumen::Raster::FRasterFrameParams Lumen::FRenderRasterPass::MakeDrawParams ( const Raster::FRasterFrameParams &InParams,
                                                                             const FRasterDraw &InDraw ) noexcept
{
    Raster::FRasterFrameParams Params = InParams;
    Params.World                      = InDraw.World;
    Params.PreviousClipFromObject     = InParams.PreviousClipFromObject * InDraw.PreviousWorld;
    Params.Surface                    = Lighting::PackSurface( InDraw.GetSurface() );
    return Params;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordSurfaceDraw ( RHI::IRHICommandList &InCommandList,
                                              const TSharedRef<RHI::IRHIPipeline> &InPipeline,
                                              const TOptional<TSharedRef<RHI::IRHIBindingSet>> &InBindingSet,
                                              const Raster::FRasterFrameParams &InParams,
                                              const FRasterDraw &InDraw,
                                              const RHI::IRHIPipeline *&InOutBound ) noexcept
{
    const Raster::FRasterFrameParams Params = MakeDrawParams( InParams, InDraw );
    if ( InPipeline.Get() != InOutBound )
    {
        LUMEN_TRY( InCommandList.SetPipeline( InPipeline ) );
        if ( InBindingSet )
        {
            LUMEN_TRY( InCommandList.SetBindingSet( 0U, *InBindingSet ) );
        }
        LUMEN_TRY( SetFrameParams( InCommandList, Params ) );
        InOutBound = InPipeline.Get();
    }
    LUMEN_TRY( SetDrawParams( InCommandList, Params ) );
    LUMEN_TRY( DrawGeometry( InCommandList, *InDraw.Geometry ) );
    return {};
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordSurfaces ( RHI::IRHICommandList &InCommandList,
                                           const Raster::FRasterFrameParams &InParams ) noexcept
{
    UInt32 DrawCount                       = 0U;
    const RHI::IRHIPipeline *BoundPipeline = nullptr;
    const TOptional<TSharedRef<RHI::IRHIBindingSet>> Textures{ Shadows.SurfaceSet };

    for ( const FRasterDraw &Draw : Draws )
    {
        /**
         * INFO: A material that brings shaders is drawn over the displayed image instead, and glass after the sky.
         */

        if ( Draw.IsShaded() or Draw.IsGlass() )
        {
            continue;
        }
        LUMEN_TRY( RecordSurfaceDraw( InCommandList, ScenePipelines.Surface[static_cast<USize>( Draw.GetCull() )], Textures,
                                      InParams, Draw, BoundPipeline ) );
        ++DrawCount;
    }
    return DrawCount;
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordGlass ( RHI::IRHICommandList &InCommandList, const Raster::FRasterFrameParams &InParams ) noexcept
{
    UInt32 DrawCount                       = 0U;
    const RHI::IRHIPipeline *BoundPipeline = nullptr;
    const TOptional<TSharedRef<RHI::IRHIBindingSet>> Sky{ EnvironmentResources.RefractionSet };
    const TOptional<TSharedRef<RHI::IRHIBindingSet>> Textures{ Shadows.SurfaceSet };

    /**
     * INFO: Every bent sky first, so that the nearest glass chooses it; then each glass tints what lies behind it,
     *       farther glass included, and adds what it sends itself.
     */

    for ( const USize Index : GlassDraws )
    {
        const FRasterDraw &Draw = Draws[Index];
        const USize Cull        = static_cast<USize>( Draw.GetCull() );
        LUMEN_TRY(
            RecordSurfaceDraw( InCommandList, ScenePipelines.Glass[Cull].Refraction, Sky, InParams, Draw, BoundPipeline ) );
        ++DrawCount;
    }
    for ( const USize Index : GlassDraws )
    {
        const FRasterDraw &Draw              = Draws[Index];
        const Raster::FGlassPipelines &Glass = ScenePipelines.Glass[static_cast<USize>( Draw.GetCull() )];
        LUMEN_TRY( RecordSurfaceDraw( InCommandList, Glass.Transmission, {}, InParams, Draw, BoundPipeline ) );
        LUMEN_TRY( RecordSurfaceDraw( InCommandList, Glass.Reflection, Textures, InParams, Draw, BoundPipeline ) );
        DrawCount += 2U;
    }
    return DrawCount;
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError> Lumen::FRenderRasterPass::RecordAntiAliasing (
    RHI::IRHICommandList &InCommandList, const Raster::FRasterFrameParams &InParams, const UInt32 InHistoryIndex ) noexcept
{
    if ( Targets.Multisampled )
    {
        LUMEN_TRY( RecordFullscreen( InCommandList, Targets.Color, ERenderRasterProgram::ResolveSamples,
                                     TOptional<TSharedRef<RHI::IRHIBindingSet>>{ Targets.Multisampled->ResolveSet },
                                     Targets.InternalExtent, InParams, &Targets.Depth ) );
        return 1U;
    }
    if ( Targets.History )
    {
        /**
         * INFO: Queued with the barriers of the blend: the first frames read an image nothing has written yet.
         */
        Transitions.Queue( Targets.History->Images[( InHistoryIndex + 1U ) % Raster::HistoryImageCount],
                           RHI::ERHIResourceState::ShaderResource );
        LUMEN_TRY( RecordFullscreen( InCommandList, Targets.History->Images[InHistoryIndex], ERenderRasterProgram::Taa,
                                     TOptional<TSharedRef<RHI::IRHIBindingSet>>{ Targets.History->BlendSets[InHistoryIndex] },
                                     Targets.InternalExtent, InParams ) );
        return 1U;
    }
    return 0U;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordDisplay ( RHI::IRHICommandList &InCommandList,
                                          const FRenderFrameInput &InFrame,
                                          const Raster::FRasterFrameParams &InParams,
                                          const TSharedRef<RHI::IRHIBindingSet> &InSet ) noexcept
{
    Transitions.Queue( Targets.OutputDepth, RHI::ERHIResourceState::DepthWrite );
    LUMEN_TRY( Transitions.Record( InCommandList ) );

    LUMEN_EXPECT( Plan, BarrierCache.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::BeforePass, InCommandList ) );

    RenderingDesc.ColorAttachments.resize( 1ULL );
    SetRenderingTarget( RenderingDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    SetAttachment( RenderingDesc.DepthStencilAttachment, *Targets.OutputDepth.View,
                   RHI::FRHIDepthStencilClearValue{ .Depth = SceneDepthClear } );
    LUMEN_TRY( RecordFullscreenDraw( InCommandList, RenderingDesc, Pipelines.Get( ERenderRasterProgram::Display ),
                                     TOptional<TSharedRef<RHI::IRHIBindingSet>>{ InSet }, AsBytes( &InParams, 1ULL ) ) );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::AfterPass, InCommandList ) );
    return {};
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordOutputDepth ( RHI::IRHICommandList &InCommandList,
                                              const Raster::FRasterFrameParams &InParams ) noexcept
{
    RenderingDesc.Area = RHI::FRHIRect2D{ 0, 0, Targets.OutputExtent.Width, Targets.OutputExtent.Height };
    RenderingDesc.ColorAttachments.clear();
    SetAttachment( RenderingDesc.DepthStencilAttachment, *Targets.OutputDepth.View,
                   RHI::FRHIDepthStencilClearValue{ .Depth = SceneDepthClear } );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );

    UInt32 DrawCount                       = 0U;
    const RHI::IRHIPipeline *BoundPipeline = nullptr;
    for ( const FRasterDraw &Draw : Draws )
    {
        if ( Draw.IsShaded() or Draw.IsGlass() )
        {
            continue;
        }
        LUMEN_TRY(
            RecordSurfaceDraw( InCommandList, Pipelines.GetSurfaceDepth( Draw.GetCull() ), {}, InParams, Draw, BoundPipeline ) );
        ++DrawCount;
    }
    LUMEN_TRY( InCommandList.EndRendering() );
    return DrawCount;
}
