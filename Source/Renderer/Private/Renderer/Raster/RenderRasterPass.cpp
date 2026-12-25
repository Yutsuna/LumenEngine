/**
 * @file RenderRasterPass.cpp
 * @brief Implements the raster pass of the Surface materials.
 */

#include <Renderer/Raster/RenderRasterPass.hpp>

#include <Core/EnumFlags.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Matrix.hpp>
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
    return InCommandList.SetInlineConstants(
        Lumen::RHI::ERHIShaderStage::AllGraphics, DrawOffset,
        { reinterpret_cast<const Lumen::Byte *>( &InParams ) + DrawOffset, sizeof( InParams ) - DrawOffset } );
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

/** @brief Creates a set of the layout of a program, one texture per unit, each with its sampler. */
Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet>, Lumen::FRendererError>
CreateTextureSet ( Lumen::RHI::IRHIDevice &InDevice,
                   const Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout> &InLayout,
                   const Lumen::TSpan<const Lumen::RHI::FRHICombinedTextureSamplerBinding> InTextures ) noexcept
{
    Lumen::TVector<Lumen::RHI::FRHIBindingWrite> Writes;
    Writes.reserve( InTextures.size() );
    for ( Lumen::USize Unit = 0ULL; Unit < InTextures.size(); ++Unit )
    {
        Writes.push_back(
            Lumen::RHI::FRHIBindingWrite{ .Slot = static_cast<Lumen::UInt32>( Unit ), .Resource = InTextures[Unit] } );
    }
    LUMEN_EXPECT( BindingSet, InDevice.CreateBindingSet( InLayout ) );
    LUMEN_TRY( BindingSet->Write( { Writes.data(), Writes.size() } ) );
    return BindingSet;
}

/* */

Lumen::RHI::FRHIExpected SetFrameParams ( Lumen::RHI::IRHICommandList &InCommandList,
                                          const Lumen::Raster::FRasterFrameParams &InParams ) noexcept
{
    return InCommandList.SetInlineConstants( Lumen::RHI::ERHIShaderStage::AllGraphics, 0U,
                                             { reinterpret_cast<const Lumen::Byte *>( &InParams ), sizeof( InParams ) } );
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
    LUMEN_EXPECT( CreatedTargets, CreateSizedTargets( InDevice, CreatedPipelines, CreatedEnvironment.NearestSampler,
                                                      InOutputExtent, InSettings.Image.RenderScale ) );
    return FRenderRasterPass( InSettings, InInitialSkyOverride, std::move( CreatedPipelines ), std::move( CreatedEnvironment ),
                              std::move( CreatedShadows ), std::move( CreatedTargets ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderRasterPass::Resize ( RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InOutputExtent ) noexcept
{
    if ( not InOutputExtent.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Raster resize requires a valid extent." );
    }
    if ( InOutputExtent == Targets.OutputExtent and
         ComputeInternalExtent( InOutputExtent, Settings.Image.RenderScale ) == Targets.InternalExtent )
    {
        return {};
    }
    LUMEN_EXPECT( Resized, CreateSizedTargets( InDevice, Pipelines, EnvironmentResources.NearestSampler, InOutputExtent,
                                               Settings.Image.RenderScale ) );
    Targets = std::move( Resized );
    return {};
}

/* */

Lumen::Bool Lumen::FRenderRasterPass::ReplacesShadowMaps ( const FRenderSettings &InSettings ) const noexcept
{
    const RHI::FRHITextureDesc Wanted   = MakeShadowMapsDesc( InSettings.Shadows );
    const RHI::FRHITextureDesc &Current = ( *Shadows.Maps.Texture )->GetDesc();
    return Wanted.Extent != Current.Extent or Wanted.LayerCount != Current.LayerCount;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderRasterPass::ApplySettings (
    RHI::IRHIDevice &InDevice, const FRenderSettings &InSettings, const RHI::FRHIExtent3D &InOutputExtent ) noexcept
{
    LUMEN_TRY( InSettings.Validate() );
    TOptional<FShadowResources> Replacement;
    if ( ReplacesShadowMaps( InSettings ) )
    {
        LUMEN_EXPECT( Created, CreateShadowResources( InDevice, Pipelines, EnvironmentResources, InSettings.Shadows ) );
        Replacement.Emplace( std::move( Created ) );
    }
    const FRenderSettings Previous          = Settings;
    Settings                                = InSettings;
    TExpected<void, FRendererError> Resized = Resize( InDevice, InOutputExtent );
    if ( not Resized ) [[unlikely]]
    {
        Settings = Previous;
    }
    else if ( Replacement )
    {
        Shadows = std::move( *Replacement );
    }
    return Resized;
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
    LUMEN_TRY( Resize( InDevice, InFrame.Extent ) );

    LUMEN_TRY( GatherDraws( InFrame, InAssets ) );

    Raster::FRasterFrameParams Params = BuildFrameParams( InFrame, InEnvironment );
    const Raster::FShadowCascades Cascades =
        Raster::BuildShadowCascades( Params.Camera, Lighting::ExtractNearPlane( InFrame.Snapshot.FindActiveCamera() ),
                                     Params.Sun.Direction, Settings.Shadows );
    Params.Shadow = Cascades.Params;

    LUMEN_EXPECT( BakeDraws, RecordBakes( InCommandList, InEnvironment, Params ) );
    LUMEN_EXPECT( ShadowDraws, RecordShadows( InCommandList, Cascades, Params ) );
    LUMEN_EXPECT( SceneDraws, RecordScene( InCommandList, Params ) );
    LUMEN_TRY( RecordDisplay( InCommandList, InFrame, Params ) );
    return BakeDraws + ShadowDraws + SceneDraws + 1U;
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
    LUMEN_EXPECT( Nearest,
                  CreatePassSampler( InDevice, RHI::ERHISamplerFilter::Nearest, RHI::ERHISamplerAddressMode::ClampToEdge ) );
    LUMEN_EXPECT( Repeat, CreatePassSampler( InDevice, RHI::ERHISamplerFilter::Linear, RHI::ERHISamplerAddressMode::Repeat ) );
    LUMEN_EXPECT( Smooth,
                  CreatePassSampler( InDevice, RHI::ERHISamplerFilter::Linear, RHI::ERHISamplerAddressMode::ClampToEdge ) );

    /** INFO: A point is lit where it is at least as near the sun as what the map holds. */
    LUMEN_EXPECT( Compare, CreatePassSampler( InDevice, RHI::ERHISamplerFilter::Linear, RHI::ERHISamplerAddressMode::ClampToEdge,
                                              TOptional<RHI::ERHICompareFunction>{ RHI::ERHICompareFunction::GreaterEqual } ) );

    const RHI::FRHICombinedTextureSamplerBinding Noise{ .View = *CloudNoise.View, .Sampler = Repeat };

    LUMEN_EXPECT( IrradianceSet, CreateTextureSet( InDevice, InPipelines.GetBindingLayout( ERenderRasterProgram::SkyIrradiance ),
                                                   { &Noise, 1ULL } ) );
    LUMEN_EXPECT( SkySet,
                  CreateTextureSet( InDevice, InPipelines.GetBindingLayout( ERenderRasterProgram::Sky ), { &Noise, 1ULL } ) );

    return FEnvironmentResources{ .CloudNoise     = std::move( CloudNoise ),
                                  .SkyIrradiance  = std::move( Irradiance ),
                                  .IrradianceSet  = std::move( IrradianceSet ),
                                  .SkySet         = std::move( SkySet ),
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
    };
    LUMEN_EXPECT( SurfaceSet, CreateTextureSet( InDevice, InPipelines.GetBindingLayout( ERenderRasterProgram::Surface ),
                                                { Textures, 3ULL } ) );

    return FShadowResources{ .Maps = std::move( Maps ), .Layers = std::move( Layers ), .SurfaceSet = std::move( SurfaceSet ) };
}

/* */

Lumen::TExpected<Lumen::FRenderRasterPass::FSizedTargets, Lumen::FRendererError>
Lumen::FRenderRasterPass::CreateSizedTargets ( RHI::IRHIDevice &InDevice,
                                               const Raster::FRasterPipelines &InPipelines,
                                               const TSharedRef<RHI::IRHISampler> &InSampler,
                                               const RHI::FRHIExtent3D &InOutputExtent,
                                               const Float32 InRenderScale ) noexcept
{
    const RHI::FRHIExtent3D Internal = ComputeInternalExtent( InOutputExtent, InRenderScale );

    LUMEN_EXPECT( Color, FRenderPassTarget::Create( InDevice, MakeAttachmentDesc( Internal, RHI::ERHIFormat::RGBA16Float ) ) );
    LUMEN_EXPECT( Depth, FRenderPassTarget::Create( InDevice, MakeAttachmentDesc( Internal, RHI::ERHIFormat::D32Float ) ) );
    LUMEN_EXPECT( OutputDepth,
                  FRenderPassTarget::Create( InDevice, MakeAttachmentDesc( InOutputExtent, RHI::ERHIFormat::D32Float ) ) );

    const RHI::FRHICombinedTextureSamplerBinding Textures[] = { { .View = *Color.View, .Sampler = InSampler },
                                                                { .View = *Depth.View, .Sampler = InSampler } };
    LUMEN_EXPECT( DisplaySet, CreateTextureSet( InDevice, InPipelines.GetBindingLayout( ERenderRasterProgram::Display ),
                                                { Textures, 2ULL } ) );

    return FSizedTargets{ .OutputExtent   = InOutputExtent,
                          .InternalExtent = Internal,
                          .Color          = std::move( Color ),
                          .Depth          = std::move( Depth ),
                          .OutputDepth    = std::move( OutputDepth ),
                          .DisplaySet     = std::move( DisplaySet ) };
}

/* */

Lumen::FRenderRasterPass::FRenderRasterPass ( const FRenderSettings &InSettings,
                                              const TOptional<Maths::FVec3f> &InInitialSkyOverride,
                                              Raster::FRasterPipelines InPipelines,
                                              FEnvironmentResources InEnvironmentResources,
                                              FShadowResources InShadows,
                                              FSizedTargets InTargets ) noexcept
    : Settings( InSettings ), UniformSkyOverride( InInitialSkyOverride ), Pipelines( std::move( InPipelines ) ),
      EnvironmentResources( std::move( InEnvironmentResources ) ), Shadows( std::move( InShadows ) ),
      Targets( std::move( InTargets ) )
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
    };
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordFullscreen ( RHI::IRHICommandList &InCommandList,
                                             FRenderPassTarget &InOutTarget,
                                             const ERenderRasterProgram InProgram,
                                             const TOptional<TSharedRef<RHI::IRHIBindingSet>> &InBindingSet,
                                             const RHI::FRHIExtent3D &InExtent,
                                             Raster::FRasterFrameParams InParams ) noexcept
{
    InParams.Resolve.InternalExtentX = static_cast<Float32>( InExtent.Width );
    InParams.Resolve.InternalExtentY = static_cast<Float32>( InExtent.Height );

    Transitions.Queue( InOutTarget, RHI::ERHIResourceState::RenderTarget );
    LUMEN_TRY( Transitions.Record( InCommandList ) );

    RenderingDesc.Area = RHI::FRHIRect2D{ 0, 0, InExtent.Width, InExtent.Height };
    RenderingDesc.ColorAttachments.resize( 1ULL );
    SetAttachment( RenderingDesc.ColorAttachments.front(), *InOutTarget.View, RHI::FRHIColorClearValue{} );
    RenderingDesc.DepthStencilAttachment = {};
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    LUMEN_TRY( InCommandList.SetPipeline( Pipelines.Get( InProgram ) ) );
    if ( InBindingSet )
    {
        LUMEN_TRY( InCommandList.SetBindingSet( 0U, *InBindingSet ) );
    }
    LUMEN_TRY( SetFrameParams( InCommandList, InParams ) );
    LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = FullscreenTriangleVertexCount } ) );
    LUMEN_TRY( InCommandList.EndRendering() );

    Transitions.Queue( InOutTarget, RHI::ERHIResourceState::ShaderResource );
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
    return DrawCount;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderRasterPass::GatherDraws ( const FRenderFrameInput &InFrame,
                                                                                      const FRendererAssets &InAssets ) noexcept
{
    Draws.clear();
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
        Draws.push_back( FRasterDraw{
            .Geometry = Asset, .Material = InAssets.FindMaterial( Proxy.MaterialId ), .World = Transform->WorldTransform } );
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
    Transitions.Queue( Targets.Color, RHI::ERHIResourceState::RenderTarget );
    Transitions.Queue( Targets.Depth, RHI::ERHIResourceState::DepthWrite );
    LUMEN_TRY( Transitions.Record( InCommandList ) );

    RenderingDesc.Area = RHI::FRHIRect2D{ 0, 0, Targets.InternalExtent.Width, Targets.InternalExtent.Height };
    RenderingDesc.ColorAttachments.resize( 1ULL );
    SetAttachment( RenderingDesc.ColorAttachments.front(), *Targets.Color.View, RHI::FRHIColorClearValue{} );
    SetAttachment( RenderingDesc.DepthStencilAttachment, *Targets.Depth.View,
                   RHI::FRHIDepthStencilClearValue{ .Depth = SceneDepthClear } );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    LUMEN_EXPECT( DrawCount, RecordSurfaces( InCommandList, InParams ) );

    LUMEN_TRY( InCommandList.SetPipeline( Pipelines.Get( ERenderRasterProgram::Sky ) ) );
    LUMEN_TRY( InCommandList.SetBindingSet( 0U, EnvironmentResources.SkySet ) );
    LUMEN_TRY( SetFrameParams( InCommandList, InParams ) );
    LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = FullscreenTriangleVertexCount } ) );
    LUMEN_TRY( InCommandList.EndRendering() );

    Transitions.Queue( Targets.Color, RHI::ERHIResourceState::ShaderResource );
    Transitions.Queue( Targets.Depth, RHI::ERHIResourceState::ShaderResource );
    LUMEN_TRY( Transitions.Record( InCommandList ) );
    return DrawCount + 1U;
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError>
Lumen::FRenderRasterPass::RecordSurfaces ( RHI::IRHICommandList &InCommandList,
                                           const Raster::FRasterFrameParams &InParams ) noexcept
{
    Raster::FRasterFrameParams Params      = InParams;
    UInt32 DrawCount                       = 0U;
    const RHI::IRHIPipeline *BoundPipeline = nullptr;

    for ( const FRasterDraw &Draw : Draws )
    {
        /**
         * INFO: A material that brings shaders is drawn over the displayed image instead. A proxy with no surface,
         *       registered or not, takes the default one, as the path tracer does.
         */

        const FRenderMaterialAsset *Material = Draw.Material;
        if ( Material != nullptr and Material->Shaders.IsValid() )
        {
            continue;
        }

        const ERenderCullMode Cull                    = Material != nullptr ? Material->Cull : ERenderCullMode::Back;
        const TSharedRef<RHI::IRHIPipeline> &Pipeline = Pipelines.GetSurface( Cull );
        if ( Pipeline.Get() != BoundPipeline )
        {
            LUMEN_TRY( InCommandList.SetPipeline( Pipeline ) );
            LUMEN_TRY( InCommandList.SetBindingSet( 0U, Shadows.SurfaceSet ) );
            LUMEN_TRY( SetFrameParams( InCommandList, Params ) );
            BoundPipeline = Pipeline.Get();
        }

        Params.World   = Draw.World;
        Params.Surface = Lighting::PackSurface( Material != nullptr and Material->Surface ? *Material->Surface : FSurfaceDesc{} );
        LUMEN_TRY( SetDrawParams( InCommandList, Params ) );
        LUMEN_TRY( DrawGeometry( InCommandList, *Draw.Geometry ) );
        ++DrawCount;
    }
    return DrawCount;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderRasterPass::RecordDisplay (
    RHI::IRHICommandList &InCommandList, const FRenderFrameInput &InFrame, const Raster::FRasterFrameParams &InParams ) noexcept
{
    Transitions.Queue( Targets.OutputDepth, RHI::ERHIResourceState::DepthWrite );
    LUMEN_TRY( Transitions.Record( InCommandList ) );

    LUMEN_EXPECT( Plan, BarrierCache.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::BeforePass, InCommandList ) );

    RenderingDesc.ColorAttachments.resize( 1ULL );
    SetRenderingTarget( RenderingDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    SetAttachment( RenderingDesc.DepthStencilAttachment, *Targets.OutputDepth.View,
                   RHI::FRHIDepthStencilClearValue{ .Depth = SceneDepthClear } );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    LUMEN_TRY( InCommandList.SetPipeline( Pipelines.Get( ERenderRasterProgram::Display ) ) );
    LUMEN_TRY( InCommandList.SetBindingSet( 0U, Targets.DisplaySet ) );
    LUMEN_TRY( SetFrameParams( InCommandList, InParams ) );
    LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = FullscreenTriangleVertexCount } ) );
    LUMEN_TRY( InCommandList.EndRendering() );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::AfterPass, InCommandList ) );
    return {};
}
