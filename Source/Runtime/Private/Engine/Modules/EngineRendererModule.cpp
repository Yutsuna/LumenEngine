/**
 * @file EngineRendererModule.cpp
 * @brief Renderer session ownership and game-thread status/resize dispatch.
 */

#include <Engine/Modules/EngineEnvironmentModule.hpp>
#include <Engine/Modules/EnginePrimitiveFactory.hpp>
#include <Engine/Modules/EngineRenderSessionState.hpp>
#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineShaderModule.hpp>
#include <Errors/RuntimeErrorConversion.hpp>
#include <Services/ShaderService.hpp>

#include <Renderer/Execution/Renderer.hpp>

#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>
#include <String/StringUtils.hpp>

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogRuntimeRenderer, "RuntimeRenderer" );

/**
 * @brief Builds the renderer-side geometry descriptor of one CPU lease state.
 * @details The spans borrow the lease payloads, which outlive the synchronous registration call.
 */
Lumen::FRenderGeometryAssetDesc MakeRendererGeometryDesc ( const Lumen::Runtime::Internal::FGeometryLeaseState &InEntry ) noexcept
{
    return Lumen::FRenderGeometryAssetDesc{
        .Id        = InEntry.Id,
        .Positions = { InEntry.Positions.data(), InEntry.Positions.size() },
        .Colors    = { InEntry.Colors.data(), InEntry.Colors.size() },
        .Normals   = { InEntry.Normals.data(), InEntry.Normals.size() },
        .Indices   = { InEntry.Indices.data(), InEntry.Indices.size() },
    };
}

/* */

/** @brief Builds the renderer-side material descriptor of one CPU lease state. */
[[nodiscard]] Lumen::FRenderMaterialAssetDesc
MakeRendererMaterialDesc ( const Lumen::Runtime::Internal::FMaterialLeaseState &InEntry ) noexcept
{
    return Lumen::FRenderMaterialAssetDesc{
        .Id = InEntry.Id, .Shaders = InEntry.Shaders, .Surface = InEntry.Surface, .Cull = InEntry.Cull };
}

/* */

/** @brief State of an open session that runs InTechnique and may switch to those of InAllowed. */
[[nodiscard]] Lumen::FRenderTechniqueState MakeTechniqueState ( const Lumen::ERenderTechnique InTechnique,
                                                                const Lumen::ERenderTechniqueMask InAllowed ) noexcept
{
    return { .bSessionOpen       = true,
             .Technique          = InTechnique,
             .bAllowsRaster      = Contains( InAllowed, Lumen::ERenderTechnique::Raster ),
             .bAllowsPathTracing = Contains( InAllowed, Lumen::ERenderTechnique::PathTracing ) };
}

/* */

/** @brief Logs a request the renderer refused, at the site that goes on without it. */
void LogRejected ( const Lumen::FStringView InRequest, const Lumen::FRendererError &InError ) noexcept
{
    LUMEN_LOG_WARNING( LogRuntimeRenderer, "{} rejected ({}): {}", InRequest, Lumen::Meta::EnumName( InError.Code ),
                       InError.Message );
}

/* */

/**
 * @brief Logs a refused request that is made again at the next tick when the command queue was full.
 * @details A full queue is normal backpressure: the render thread drains slower than an uncapped game loop produces. A
 *          warning per retry would outrun the async logger worker, whose unbounded queue would then grow with the run and
 *          be drained by the shutdown flush, so that case is logged once per interval.
 * @param InOutNextLogSeconds Platform time in seconds from which a full queue is logged again.
 */
void LogRejectedRetry ( const Lumen::FStringView InRequest,
                        const Lumen::FRendererError &InError,
                        Lumen::Float64 &InOutNextLogSeconds ) noexcept
{
    constexpr Lumen::Float64 IntervalSeconds = 5.0;
    if ( InError.Code == Lumen::ERendererError::QueueFull )
    {
        const Lumen::Float64 NowSeconds = Lumen::HAL::FPlatformTime::Seconds();
        if ( NowSeconds < InOutNextLogSeconds )
        {
            return;
        }
        InOutNextLogSeconds = NowSeconds + IntervalSeconds;
    }
    LogRejected( InRequest, InError );
}

/* */

/**
 * @brief Registers every live CPU asset of one kind in the renderer of a session that opens.
 * @details The first asset beyond InCapacity fails by identifier, before any registration.
 * @param InKind Kind the diagnostics name (for example "geometry").
 * @param InRegister Callable `( const TLeaseState & ) -> TExpected<void, FRendererError>`.
 */
template <typename TLeaseState, typename TRegister>
[[nodiscard]] Lumen::TExpected<void, Lumen::FRendererError>
ReplayAssets ( const Lumen::TVector<Lumen::TSharedPtr<TLeaseState>> &InAssets,
               const Lumen::USize InCapacity,
               const Lumen::FStringView InKind,
               const TRegister &InRegister ) noexcept
{
    if ( InAssets.size() > InCapacity ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::CapacityExceeded,
                                       std::format( "The {} asset {} exceeds the session capacity of {} assets.", InKind,
                                                    InAssets[InCapacity]->Id.GetValue(), InCapacity ) );
    }
    for ( const Lumen::TSharedPtr<TLeaseState> &Asset : InAssets )
    {
        const Lumen::TExpected<void, Lumen::FRendererError> Registered = InRegister( *Asset );
        if ( not Registered ) [[unlikely]]
        {
            return Lumen::RendererFailure(
                Registered.Error().Code,
                std::format( "Failed to register {} asset {}: {}", InKind, Asset->Id.GetValue(), Registered.Error().Message ) );
        }
    }
    return {};
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::FEngineRendererModule::FEngineRendererModule ( FEngineBus &InBus,
                                                               const FEngineConfig &InConfig,
                                                               FEngineEnvironmentModule *InEnvironmentProvider,
                                                               FEngineShaderModule *InShaderProvider ) noexcept
    : FEngineModule( InBus, "Renderer" ), Config( InConfig ), EnvironmentProvider( InEnvironmentProvider ),
      ShaderProvider( InShaderProvider )
{
    /**
     * INFO: Seed the render extent from the configured window size.
     */

    Extent = MakeWindowExtent( Config.RenderingConfig.WindowWidth, Config.RenderingConfig.WindowHeight );
}

/* */

Lumen::Runtime::FEngineRendererModule::~FEngineRendererModule () noexcept
{
    OnStop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRendererModule::OnStartImpl () noexcept
{
    /**
     * INFO: Advertise renderer status to the bus.
     */

    Advertise( Topics::Renderer::FrameCompleted );
    Advertise( Topics::Renderer::AssetFailed );
    Advertise( Topics::Renderer::TechniqueChanged );
    Advertise( Topics::Renderer::SettingsChanged );

    /**
     * INFO: Respond to session open, geometry registration and resize requests.
     */

    Respond( Topics::Renderer::OpenSession, this, &FEngineRendererModule::OnOpenSession );
    Respond( Topics::Renderer::CreateGeometry, this, &FEngineRendererModule::OnCreateGeometry );
    Respond( Topics::Renderer::CreatePrimitive, this, &FEngineRendererModule::OnCreatePrimitive );
    Respond( Topics::Renderer::CreateMaterial, this, &FEngineRendererModule::OnCreateMaterial );
    Respond( Topics::Renderer::AddPostFeature, this, &FEngineRendererModule::OnAddPostFeature );
    Respond( Topics::Renderer::Resize, this, &FEngineRendererModule::OnRequestResize );
    Respond( Topics::Renderer::GetTechnique, this, &FEngineRendererModule::OnGetTechnique );
    Respond( Topics::Renderer::SetTechnique, this, &FEngineRendererModule::OnSetTechnique );
    Respond( Topics::Renderer::GetSettings, this, &FEngineRendererModule::OnGetSettings );
    Respond( Topics::Renderer::SetSettings, this, &FEngineRendererModule::OnSetSettings );

    /**
     * INFO: Track window state (optional: absent in headless runs) and dispatch per-frame work.
     */

    Subscribe( Topics::Window::State, this, &FEngineRendererModule::OnWindowState, EBusTopicNeed::Optional );
    Subscribe( Topics::Environment::RenderStateChanged, this, &FEngineRendererModule::OnEnvironmentRenderStateChanged,
               EBusTopicNeed::Optional );
    Subscribe( Topics::Frame::PreRender, this, &FEngineRendererModule::OnTickPreRender );

    return {};
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnStopImpl () noexcept
{
    /**
     * INFO: Close the active session, if any, so the renderer thread joins cleanly.
     */

    if ( ActiveSession.IsValid() )
    {
        CloseSession( *ActiveSession );
    }
    AssetRegistry.Clear();
    PostFeatures.clear();
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnTickPreRender ( const FBusFrameTick &InTick ) noexcept
{
    static_cast<void>( InTick );

    /**
     * INFO: Skip dispatch when no session is open.
     */

    if ( ActiveSession.IsValid() and ActiveSession->IsCloseRequested() )
    {
        CloseSession( *ActiveSession );
    }

    /**
     * INFO: Retired assets drain every tick, with or without a session: CPU erasure always
     *       happens here; ordered renderer releases are enqueued only while one is active.
     */

    DrainRetiredAssets();
    if ( not ActiveSession.IsValid() )
    {
        return;
    }

    Internal::FRenderSessionState &Session = *ActiveSession;

    /**
     * INFO: Flush a pending resize first, so the frame renders at the current extent.
     */

    if ( Session.PendingResize.HasValue() )
    {
        const FResizeResult Resized = FlushPendingResize( Session );
        if ( not Resized )
        {
            LogRejectedRetry( "Resize request", Resized.Error(), Session.NextResizeQueueFullLogSeconds );
        }
    }

    /**
     * INFO: Queue the latest frame, then publish any status change.
     */

    FlushPendingFrame( Session );
    PublishStatusIfChanged( Session );
    PublishAssetFailures( Session );
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnWindowState ( const FNativeWindowHandles &InHandles ) noexcept
{
    NativeWindow.Emplace( InHandles );

    /**
     * INFO: Ignore zero-sized extents (e.g. minimized window); the native window is never resized from here.
     */

    if ( InHandles.Width > 0U and InHandles.Height > 0U )
    {
        /**
         * INFO: Update the extent from the native window size; an unchanged extent (e.g. a
         *       WINDOWPOSCHANGED burst) forwards nothing to the session.
         */

        const FRenderExtent3D NewExtent = MakeWindowExtent( InHandles.Width, InHandles.Height );
        if ( NewExtent == Extent )
        {
            LUMEN_LOG_VERBOSE( LogRuntimeRenderer, "Window extent {}x{} unchanged; resize not forwarded.", NewExtent.Width,
                               NewExtent.Height );
        }
        else
        {
            Extent = NewExtent;

            /**
             * INFO: Forward the new extent to the active session, if any.
             */

            if ( ActiveSession.IsValid() )
            {
                const FResizeResult Resized = OnRequestResize( FBusRequestContext{}, Extent );
                if ( not Resized )
                {
                    LogRejected( "Resize request", Resized.Error() );
                }
            }
        }
    }
}

/* */

Lumen::FRenderTechniqueState
Lumen::Runtime::FEngineRendererModule::OnGetTechnique ( const FBusRequestContext & /** InContext */,
                                                        const FRenderTechniqueQuery & /** InQuery */ ) noexcept
{
    if ( not ActiveSession.IsValid() or not ActiveSession->PublishedTechnique )
    {
        return FRenderTechniqueState{};
    }
    return *ActiveSession->PublishedTechnique;
}

/* */

Lumen::FSetTechniqueResult
Lumen::Runtime::FEngineRendererModule::OnSetTechnique ( const FBusRequestContext & /** InContext */,
                                                        const FRenderTechniqueRequest &InRequest ) noexcept
{
    if ( not ActiveSession.IsValid() )
    {
        return RendererFailure( ERendererError::NotRunning, "No render session is open." );
    }

    Internal::FRenderSessionState &Session = *ActiveSession;
    LUMEN_TRY( Session.Renderer.RequestTechnique( InRequest.Technique ) );

    return MakeTechniqueState( InRequest.Technique, Session.AllowedTechniques );
}

/* */

Lumen::FRenderSettingsState
Lumen::Runtime::FEngineRendererModule::OnGetSettings ( const FBusRequestContext & /** InContext */,
                                                       const FRenderSettingsQuery & /** InQuery */ ) noexcept
{
    if ( not ActiveSession.IsValid() )
    {
        return FRenderSettingsState{ Config.RenderingConfig.Settings };
    }
    return FRenderSettingsState{ ActiveSession->Renderer.GetSettings(), ActiveSession->Renderer.GetStatus().ActiveAntiAliasing };
}

/* */

Lumen::FSetSettingsResult Lumen::Runtime::FEngineRendererModule::OnSetSettings ( const FBusRequestContext & /** InContext */,
                                                                                 const FRenderSettingsPatch &InPatch ) noexcept
{
    if ( not ActiveSession.IsValid() )
    {
        return RendererFailure( ERendererError::NotRunning, "No render session is open." );
    }

    FRenderer &Renderer = ActiveSession->Renderer;
    LUMEN_EXPECT( Patched, InPatch.ApplyTo( FRenderSettingsState{ Renderer.GetSettings() } ) );
    const FRenderSettings Settings = Patched;
    LUMEN_TRY( Renderer.RequestSettings( Settings ) );
    PublishSettingsIfChanged( Settings );
    return Settings;
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnEnvironmentRenderStateChanged ( const FEnvironmentRenderState &InState ) noexcept
{
    /**
     * INFO: Bus-first wiring: the environment provider publishes synchronously on Frame.Update,
     *       this handler crosses the ordered renderer inbox, and Frame.PreRender drains it before
     *       the render request — sun and transforms land in the same frame. States for other
     *       worlds (or with no session open) are ignored here; the open-time pull covers them.
     */
    if ( not ActiveSession.IsValid() )
    {
        return;
    }
    if ( ActiveSession->World->World.GetWorldId() != InState.WorldId )
    {
        return;
    }
    LUMEN_LOG_DISCARD( LogRuntimeRenderer, ActiveSession->Renderer.RequestEnvironmentUpdate( InState.State ),
                       "Environment update rejected" );
}

/* */

Lumen::FOpenSessionResult Lumen::Runtime::FEngineRendererModule::OnOpenSession ( const FBusRequestContext &,
                                                                                 const FRenderSessionDesc &InDesc ) noexcept
{
    LUMEN_TRY( InDesc.Validate() );

    if ( ActiveSession.IsValid() and ActiveSession->IsCloseRequested() )
    {
        CloseSession( *ActiveSession );
    }

    /**
     * INFO: Only one render session may be open at a time.
     */

    if ( ActiveSession.IsValid() )
    {
        return RendererFailure( ERendererError::AlreadyRunning, "A render session is already open." );
    }

    /**
     * INFO: A valid world lease and extent are required to open a session.
     */

    if ( not InDesc.World.IsValid() or not Extent.IsValid() )
    {
        return RendererFailure( ERendererError::InvalidDesc, "Render session requires a valid world lease and extent." );
    }

    /**
     * INFO: Proxy capacity derives from the authored mesh capacity of the world; the asset capacity and the readback
     *       policy come from the rendering configuration. Both fail here with their cause named.
     */

    const TSharedPtr<Internal::FWorldLease> World = InDesc.World.GetLease();
    const USize AssetCapacity                     = Config.RenderingConfig.AssetCapacity;
    const USize ProxyCapacity                     = World->World.GetMeshAttachmentCapacity();
    if ( AssetCapacity == 0ULL ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "Rendering.AssetCapacity must be non-zero; the session asset registry is sized from it." );
    }
    if ( AssetCapacity > MaxWorldCapacity ) [[unlikely]]
    {
        return RendererFailure(
            ERendererError::InvalidDesc,
            std::format( "Rendering.AssetCapacity exceeds the maximum supported capacity of {}", MaxWorldCapacity ) );
    }
    if ( ProxyCapacity == 0ULL ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "World mesh capacity is zero (rendering extraction disabled or derived to zero); "
                                "the session proxy capacity derives from it." );
    }

    /**
     * INFO: The renderer library never loads GLSL: a session consumes the shader sets of the shader provider. They are
     *       resolved before any session state exists, so a broken program fails the open by name and leaves nothing to
     *       roll back; path tracing never falls back to raster. The raster set is needed by every session: a path tracing
     *       one draws FXAA with it. Without a shader provider a session only has the forward pass of its materials.
     */

    const ERenderTechniqueMask Allowed = ResolveAllowedTechniques(
        Config.RenderingConfig.bAllowLiveTechniqueSwitch ? InDesc.AllowedTechniques : ERenderTechniqueMask::None,
        InDesc.Technique );
    FRenderRasterShaderSet RasterShaders;
    FRenderPathTracingShaderSet PathTracingShaders;
    if ( ShaderProvider != nullptr )
    {
        LUMEN_EXPECT( Loaded, ShaderProvider->GetRasterShaderSet() );
        RasterShaders = *Loaded;
    }
    if ( Contains( Allowed, ERenderTechnique::PathTracing ) )
    {
        if ( ShaderProvider == nullptr ) [[unlikely]]
        {
            return RendererFailure( ERendererError::ShaderFailed,
                                    "A session that may run path tracing requires the shader provider to compile the path "
                                    "tracing shader set; none is composed." );
        }
        LUMEN_EXPECT( Loaded, ShaderProvider->GetPathTracingShaderSet() );
        PathTracingShaders = *Loaded;
    }

    /**
     * INFO: Every live post feature starts with the session; retired registrations are dropped first so a
     *       feature whose last lease was released never reaches a fresh renderer.
     */

    DrainRetiredPostFeatures();
    TVector<FRenderPostFeature> SessionPostFeatures;
    SessionPostFeatures.reserve( PostFeatures.size() );
    for ( const TSharedPtr<Internal::FPostFeatureLeaseState> &Entry : PostFeatures )
    {
        SessionPostFeatures.push_back( { .Name = Entry->Name, .Order = Entry->Order, .Feature = Entry->Feature } );
    }

    const Bool bReadback = Config.RenderingConfig.Readback == ERenderReadbackPolicy::WhenHeadless and not NativeWindow.HasValue();
    const FRendererDesc RendererDesc{
        .SnapshotStream  = &World->World.GetRenderSnapshotStream(),
        .Extent          = Extent,
        .NativeWindow    = NativeWindow,
        .Backend         = Config.RenderingConfig.Backend,
        .CommandCapacity = 8ULL,
        .Shaders         = {},
        .Technique       = InDesc.Technique,
        .Settings        = InDesc.Settings.ValueOr( Config.RenderingConfig.Settings ),
        .ProxyCapacity   = ProxyCapacity,
        .AssetCapacity   = AssetCapacity,
        .Readback =
            {
                .Capacity = bReadback ? static_cast<UInt64>( Extent.Width ) * static_cast<UInt64>( Extent.Height ) * 4ULL : 0ULL,
            },
        .Feature            = InDesc.Feature,
        .PathTracingShaders = std::move( PathTracingShaders ),
        .RasterShaders      = std::move( RasterShaders ),
        .PostFeatures       = std::move( SessionPostFeatures ),
        .AllowedTechniques  = Allowed,
    };

    /**
     * INFO: From here on the session holds a lease of the world: a failure closes it before it is reported.
     */

    TSharedRef<Internal::FRenderSessionState> State = MakeShared<Internal::FRenderSessionState>();
    State->Owner                                    = this;
    State->World                                    = World;
    State->AllowedTechniques                        = Allowed;
    if ( const TExpected<void, FRendererError> Started = StartSession( *State, RendererDesc ); not Started ) [[unlikely]]
    {
        CloseSession( *State );
        return MakeUnexpected( Started.Error() );
    }

    /**
     * INFO: Mark the session active and hand out its handle. The CPU registry keeps owning
     *       the payloads so the next open replays them into a fresh renderer.
     */

    ActiveSession = State;
    PublishTechniqueIfChanged( *State, InDesc.Technique );
    PublishSettingsIfChanged( State->Renderer.GetSettings() );
    return FRenderSession( State );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::Runtime::FEngineRendererModule::StartSession ( Internal::FRenderSessionState &InState,
                                                      const FRendererDesc &InDesc ) noexcept
{
    /**
     * INFO: Replay every live CPU asset into the fresh renderer: a new FRenderer is built per
     *       open, so identifiers can never collide with a previous session's device registry,
     *       including assets created dynamically during that session. Start uploads geometry
     *       on the render thread before any feature initializes. The CPU registry is retained
     *       on failure: correct the capacity and reopen.
     */

    FRenderer &Renderer = InState.Renderer;
    LUMEN_TRY( ReplayAssets( AssetRegistry.GetLiveGeometries(), InDesc.AssetCapacity, "geometry",
                             [&Renderer] ( const Internal::FGeometryLeaseState &InAsset ) noexcept
    {
        return Renderer.RegisterGeometry( MakeRendererGeometryDesc( InAsset ) );
    } ) );
    LUMEN_TRY( ReplayAssets( AssetRegistry.GetLiveMaterials(), InDesc.AssetCapacity, "material",
                             [&Renderer] ( const Internal::FMaterialLeaseState &InAsset ) noexcept
    {
        return Renderer.RegisterMaterial( MakeRendererMaterialDesc( InAsset ) );
    } ) );

    /**
     * INFO: Pull the initial environment of this world before Start (control-time storage):
     *       the bus event has no retention, so a session opening after the environment was
     *       created would otherwise start on the renderer default daylight. Absent provider
     *       or absent environment keeps that documented default.
     */

    if ( EnvironmentProvider != nullptr )
    {
        if ( const TOptional<FRenderEnvironment> Pulled =
                 EnvironmentProvider->GetRenderEnvironment( InState.World->World.GetWorldId() ) )
        {
            LUMEN_LOG_DISCARD( LogRuntimeRenderer, Renderer.RequestEnvironmentUpdate( *Pulled ),
                               "Initial environment pull rejected" );
        }
    }
    return Renderer.Start( InDesc );
}

/* */

Lumen::FAddPostFeatureResult
Lumen::Runtime::FEngineRendererModule::OnAddPostFeature ( const FBusRequestContext &,
                                                          const FRenderPostFeatureDesc &InDesc ) noexcept
{
    LUMEN_TRY( InDesc.Validate() );

    /**
     * INFO: Retired registrations leave first, so a name released just before this request is free again and
     *       its ordered removal reaches the renderer ahead of the new addition.
     */

    DrainRetiredPostFeatures();
    for ( const TSharedPtr<Internal::FPostFeatureLeaseState> &Entry : PostFeatures )
    {
        if ( Entry->Name == InDesc.Name ) [[unlikely]]
        {
            return RendererFailure( ERendererError::InvalidState,
                                    std::format( "A post feature named '{}' is already registered.", InDesc.Name ) );
        }
    }

    TSharedPtr<Internal::FPostFeatureLeaseState> State = MakeShared<Internal::FPostFeatureLeaseState>();
    State->Name                                        = InDesc.Name;
    State->Order                                       = InDesc.Order;
    State->Feature                                     = InDesc.Feature;
    PostFeatures.push_back( State );
    FRenderPostFeatureHandle Handle( State );

    /**
     * INFO: A rejected live addition keeps the registration: the next session open replays it, only the delay
     *       is logged. Initialize failures on the render thread surface on Renderer.AssetFailed.
     */

    if ( ActiveSession.IsValid() )
    {
        const TExpected<void, FRendererError> Queued = ActiveSession->Renderer.RequestAddPostFeature(
            { .Name = InDesc.Name, .Order = InDesc.Order, .Feature = InDesc.Feature } );
        if ( not Queued ) [[unlikely]]
        {
            LogRejected( std::format( "Live addition of the post feature '{}'", InDesc.Name ), Queued.Error() );
        }
    }
    return Handle;
}

/* */

Lumen::FCreateGeometryResult Lumen::Runtime::FEngineRendererModule::OnCreateGeometry ( const FBusRequestContext &,
                                                                                       const FGeometryDesc &InDesc ) noexcept
{
    /**
     * INFO: Validation, copying and lease creation happen in the CPU registry first. With a
     *       session active the copied payload is also queued as an ordered dynamic creation;
     *       if that queueing is rejected the asset stays CPU-registered and replays at the
     *       next open, so the CPU-side success stands and only the delay is logged.
     */

    LUMEN_EXPECT( CreatedHandle, AssetRegistry.CreateGeometry( InDesc ) );
    QueueCreatedGeometry( CreatedHandle );
    return CreatedHandle;
}

/* */

Lumen::FCreateGeometryResult Lumen::Runtime::FEngineRendererModule::OnCreatePrimitive ( const FBusRequestContext &,
                                                                                        const FPrimitiveDesc &InDesc ) noexcept
{
    LUMEN_TRY( InDesc.Validate() );

    /**
     * INFO: Exact memoization (shape + size bits): a cache hit returns the retained lease and
     *       consumes no registry identifier. The cache keeps its handles alive until provider
     *       stop; past the cap, primitives are created fresh and uncached so enumerating sizes
     *       cannot leak registry slots.
     */
    for ( const TPair<FPrimitiveDesc, FGeometryHandle> &Cached : PrimitiveCache )
    {
        if ( Cached.first.Shape == InDesc.Shape and Cached.first.Size == InDesc.Size )
        {
            return Cached.second;
        }
    }

    const Internal::FGeneratedPrimitive Generated = Internal::GeneratePrimitive( InDesc );
    const FGeometryDesc GeometryDesc{
        .Positions = { Generated.Positions.data(), Generated.Positions.size() },
        .Normals   = { Generated.Normals.data(), Generated.Normals.size() },
        .Indices   = { Generated.Indices.data(), Generated.Indices.size() },
    };
    LUMEN_EXPECT( CreatedHandle, AssetRegistry.CreateGeometry( GeometryDesc ) );

    if ( PrimitiveCache.size() < MaxCachedPrimitives )
    {
        PrimitiveCache.emplace_back( InDesc, CreatedHandle );
    }
    QueueCreatedGeometry( CreatedHandle );
    return CreatedHandle;
}

/* */

void Lumen::Runtime::FEngineRendererModule::QueueCreatedGeometry ( const FGeometryHandle &InHandle ) noexcept
{
    if ( not ActiveSession.IsValid() )
    {
        return;
    }
    const TExpected<void, FRendererError> Queued =
        ActiveSession->Renderer.RequestCreateGeometry( MakeRendererGeometryDesc( *InHandle.State ) );
    if ( not Queued ) [[unlikely]]
    {
        LogRejected( "Dynamic geometry queueing", Queued.Error() );
    }
}

/* */

Lumen::FCreateMaterialResult Lumen::Runtime::FEngineRendererModule::OnCreateMaterial ( const FBusRequestContext &InContext,
                                                                                       const FMaterialDesc &InDesc ) noexcept
{
    LUMEN_TRY( InDesc.Validate() );

    /**
     * INFO: A data-only surface resolves no shader program: the path tracing pass consumes the
     *       surface data directly, and the Raster path falls back to the pinned default pipeline.
     *       Shader-backed materials keep the caller-scoped resolution below unchanged.
     */

    FString QualifiedName;
    TSharedPtr<const FRenderShaderSet> ShaderSet;
    if ( not InDesc.Surface )
    {
        const TOptional<FString> ResolvedName = ResolveShaderProgramName( InContext.Caller, InDesc.Shader );
        if ( not ResolvedName ) [[unlikely]]
        {
            FString Message =
                std::format( "Material shader name '{}' is unqualified and the request carries no caller scope.", InDesc.Shader );
            return RendererFailure( ERendererError::InvalidDesc, std::move( Message ) );
        }

        /**
         * INFO: Resolve through the bus with the CALLER's context: never this module's own name,
         *       which would scope the program under "Renderer/". The shader provider recomputes
         *       the same qualified name; its located errors propagate unchanged (ShaderFailed).
         */

        TExpected<FLoadShaderResult, EBusError> Loaded =
            Bus->Request( Topics::Shader::Load, FString( InDesc.Shader ), InContext );
        if ( not Loaded ) [[unlikely]]
        {
            FString Message = std::format( "Shader.Load request failed: {}", Lumen::Meta::EnumName( Loaded.Error() ) );
            return RendererFailure( ERendererError::NotRunning, std::move( Message ) );
        }

        LUMEN_EXPECT( LoadedSet, std::move( *Loaded ) );
        ShaderSet     = std::move( LoadedSet );
        QualifiedName = *ResolvedName;
    }

    LUMEN_EXPECT( CreatedHandle,
                  AssetRegistry.CreateMaterial( std::move( QualifiedName ), ShaderSet, InDesc.Cull, InDesc.Surface ) );

    if ( ActiveSession.IsValid() )
    {
        const TExpected<void, FRendererError> Queued =
            ActiveSession->Renderer.RequestCreateMaterial( MakeRendererMaterialDesc( *CreatedHandle.State ) );
        if ( not Queued ) [[unlikely]]
        {
            LogRejected( "Dynamic material queueing", Queued.Error() );
        }
    }
    return CreatedHandle;
}

/* */

Lumen::FResizeResult Lumen::Runtime::FEngineRendererModule::OnRequestResize ( const FBusRequestContext &,
                                                                              const FRenderExtent3D &InExtent ) noexcept
{
    /**
     * INFO: Reject invalid extents (e.g. a minimized, zero-sized window).
     */

    if ( not InExtent.IsValid() )
    {
        return RendererFailure( ERendererError::InvalidDesc, "Invalid render extent." );
    }

    /**
     * INFO: Always cache the extent, even without a session, for the next open.
     */

    Extent = InExtent;
    if ( ActiveSession.IsValid() )
    {
        /**
         * INFO: Stash the resize as pending and try to flush it immediately.
         */

        ActiveSession->PendingResize.Emplace( Extent );
        return FlushPendingResize( *ActiveSession );
    }
    return {};
}

/* */

Lumen::FResizeResult Lumen::Runtime::FEngineRendererModule::FlushPendingResize ( Internal::FRenderSessionState &InState ) noexcept
{
    /**
     * INFO: Forward the pending resize to the renderer.
     */

    const FResizeResult Result = InState.Renderer.RequestResize( *InState.PendingResize );

    /**
     * INFO: Keep the resize pending on QueueFull (retry next tick); drop it otherwise.
     */

    if ( Result or Result.Error().Code != ERendererError::QueueFull )
    {
        InState.PendingResize.Reset();
    }
    return Result;
}

/* */

void Lumen::Runtime::FEngineRendererModule::FlushPendingFrame /**<NOLINT(readability-convert-member-functions-to-static) */
    ( Internal::FRenderSessionState &InState ) const noexcept
{
    /**
     * INFO: Request frame 0 first, then only frames completed since the last request.
     */

    const UInt64 LastCompletedFrame = InState.World->LastCompletedFrame.load( std::memory_order_relaxed );
    if ( not InState.LastRequestedFrame.HasValue() )
    {
        InState.PendingFrame.Emplace( 0ULL );
    }
    else if ( LastCompletedFrame > *InState.LastRequestedFrame )
    {
        InState.PendingFrame.Emplace( LastCompletedFrame );
    }

    if ( not InState.PendingFrame.HasValue() )
    {
        return;
    }

    /**
     * INFO: One request waits behind the one the render thread handles, no more: a frame shows the newest snapshot, so
     *       a longer queue would only repeat images, and a resize or a stop would wait behind it.
     */

    if ( InState.Renderer.GetStatus().LastRequestedFrame < InState.EarlierRequestedFrame )
    {
        return;
    }

    /**
     * INFO: Queue the pending frame; keep it for retry only on QueueFull.
     */

    const TExpected<void, FRendererError> Queued = InState.Renderer.RequestRender( *InState.PendingFrame );
    if ( Queued )
    {
        InState.EarlierRequestedFrame = InState.LastRequestedFrame.HasValue() ? *InState.LastRequestedFrame : 0ULL;
        InState.LastRequestedFrame.Emplace( *InState.PendingFrame );
        InState.PendingFrame.Reset();
    }
    else
    {
        LogRejectedRetry( "Render request", Queued.Error(), InState.NextQueueFullLogSeconds );
        if ( Queued.Error().Code != ERendererError::QueueFull )
        {
            InState.PendingFrame.Reset();
        }
    }
}

/* */

void Lumen::Runtime::FEngineRendererModule::PublishStatusIfChanged ( Internal::FRenderSessionState &InState ) noexcept
{
    /**
     * INFO: Swap status buffers so GetStatus reads the render thread's latest snapshot.
     */

    const FRenderFrameStatus Previous = InState.Renderer.GetStatus();
    InState.Renderer.SwapStatusBuffers();
    const FRenderFrameStatus &Current = InState.Renderer.GetStatus();

    /**
     * INFO: Publish only on change, to avoid redundant bus traffic.
     */

    if ( Current != Previous )
    {
        Publish( Topics::Renderer::FrameCompleted, Current );
    }
    PublishTechniqueIfChanged( InState, Current.Technique );

    /**
     * INFO: The provider owns the first-frame log (once per session, on the first promoted
     *       status with a presented frame) so clients never reimplement it.
     */

    if ( not InState.bFirstFrameLogged and Current.PresentCount > 0ULL )
    {
        InState.bFirstFrameLogged   = true;
        InState.FirstPresentSeconds = HAL::FPlatformTime::Seconds();
        InState.FirstPresentCount   = Current.PresentCount;
        LUMEN_LOG_DISPLAY( LogRuntimeRenderer,
                           "First frame presented at {}x{} (draws={}, proxies={}, meshes={}, camera={}, forward={}).",
                           Current.Extent.Width, Current.Extent.Height, Current.DrawCallCount, Current.ProxyCount,
                           Current.SnapshotMeshCount, Current.bHasActiveCamera, Current.bHasForwardPass );
        /**
         * INFO: Raster-only diagnostic: a path tracing session draws through its private pass, so a
         *       zero forward draw count is its normal state, never a blank scene.
         */
        if ( Current.Technique == ERenderTechnique::Raster and Current.ProxyCount > 0ULL and Current.DrawCallCount == 0ULL )
            [[unlikely]]
        {
            LUMEN_LOG_WARNING( LogRuntimeRenderer,
                               "First frame has visible proxies but no draw calls; the scene will be blank." );
        }
    }

    /**
     * INFO: Proxy validation rejection is observable, but deduplicated per episode. A scene whose mesh
     *       cannot reach the forward pass must never look like a successful black frame in the logs.
     */
    if ( Current.RejectedProxyCount > 0ULL and not InState.bProxyRejectionLogged ) [[unlikely]]
    {
        InState.bProxyRejectionLogged = true;
        LUMEN_LOG_WARNING( LogRuntimeRenderer, "Snapshot proxy validation rejected {} of {} mesh records (active camera: {}).",
                           Current.RejectedProxyCount, Current.SnapshotMeshCount, Current.bHasActiveCamera );
    }
    else if ( Current.RejectedProxyCount == 0ULL )
    {
        InState.bProxyRejectionLogged = false;
    }

    /**
     * INFO: Same ownership as the first-frame log: the first completed headless readback is logged
     *       once per session by the provider, never by clients.
     */
    if ( not InState.bFirstReadbackLogged and Current.ReadbackByteCount > 0ULL )
    {
        InState.bFirstReadbackLogged = true;
        LUMEN_LOG_DISPLAY( LogRuntimeRenderer, "First headless readback completed ({} bytes, {} draw calls, {} proxies).",
                           Current.ReadbackByteCount, Current.DrawCallCount, Current.ProxyCount );
    }

    /**
     * INFO: Raster-only diagnostic, same reason as the first-frame guard above.
     */
    if ( Current.Technique == ERenderTechnique::Raster and not Current.bHasCustomFeature and Current.SnapshotMeshCount > 0ULL and
         not Current.bHasForwardPass and not InState.bMissingForwardPassLogged ) [[unlikely]]
    {
        InState.bMissingForwardPassLogged = true;
        LUMEN_LOG_WARNING( LogRuntimeRenderer,
                           "Cannot draw {} snapshot meshes: no registered material can initialize the forward pass.",
                           Current.SnapshotMeshCount );
    }
    else if ( Current.bHasForwardPass )
    {
        InState.bMissingForwardPassLogged = false;
    }

    /**
     * INFO: Log each distinct frame failure once; reset the guard on recovery.
     */

    const Bool bFrameFailed =
        Current.Result == ERenderFrameResult::DeviceLost or Current.Result == ERenderFrameResult::DeviceClosed or
        Current.Result == ERenderFrameResult::RHIError or Current.Result == ERenderFrameResult::GraphError or
        Current.Result == ERenderFrameResult::CapacityExceeded or Current.Result == ERenderFrameResult::SwapchainOutOfDate or
        Current.Result == ERenderFrameResult::InvalidState;

    if ( not bFrameFailed )
    {
        InState.LastLoggedFrameError.Reset();
        return;
    }
    const TOptional<FRendererError> &Error = InState.Renderer.GetLastError();
    if ( not Error or ( InState.LastLoggedFrameError and *InState.LastLoggedFrameError == *Error ) )
    {
        return;
    }

    /**
     * INFO: Device/RHI failures log as errors; other frame failures as warnings.
     */

    if ( Current.Result == ERenderFrameResult::DeviceLost or Current.Result == ERenderFrameResult::DeviceClosed or
         Current.Result == ERenderFrameResult::RHIError )
    {
        LUMEN_LOG_ERROR( LogRuntimeRenderer, "Render frame failed ({}): {}", Lumen::Meta::EnumName( Error->Code ),
                         Error->Message );
    }
    else
    {
        LUMEN_LOG_WARNING( LogRuntimeRenderer, "Render frame failed ({}): {}", Lumen::Meta::EnumName( Error->Code ),
                           Error->Message );
    }
    InState.LastLoggedFrameError.Emplace( *Error );
}

/* */

void Lumen::Runtime::FEngineRendererModule::DrainRetiredPostFeatures () noexcept
{
    for ( USize Index = 0ULL; Index < PostFeatures.size(); )
    {
        if ( not PostFeatures[Index]->IsRetired() )
        {
            ++Index;
            continue;
        }

        /**
         * INFO: With no session the registration simply disappears: a later open no longer replays it.
         */

        if ( ActiveSession.IsValid() )
        {
            const TExpected<void, FRendererError> Removed =
                ActiveSession->Renderer.RequestRemovePostFeature( PostFeatures[Index]->Name );
            if ( not Removed ) [[unlikely]]
            {
                LogRejected( std::format( "Removal of the post feature '{}'", PostFeatures[Index]->Name ), Removed.Error() );
            }
        }
        PostFeatures.erase( PostFeatures.begin() + static_cast<ISize>( Index ) );
    }
}

/* */

void Lumen::Runtime::FEngineRendererModule::DrainRetiredAssets () noexcept
{
    DrainRetiredPostFeatures();

    /**
     * INFO: CPU erasure always happens on this drain point; the ordered renderer releases
     *       are enqueued only while a session is active (a closing session's device registry
     *       dies with it, so its assets need no release commands).
     */

    const FEngineAssetRegistry::FDrainedAssetIds Drained = AssetRegistry.DrainRetired();
    if ( not ActiveSession.IsValid() ) [[unlikely]]
    {
        return;
    }

    for ( const FRenderGeometryId GeometryId : Drained.Geometries )
    {
        const TExpected<void, FRendererError> Released = ActiveSession->Renderer.RequestReleaseGeometry( GeometryId );
        if ( not Released ) [[unlikely]]
        {
            LogRejected( std::format( "Release of the geometry asset {}", GeometryId.GetValue() ), Released.Error() );
        }
    }
    for ( const FRenderMaterialId MaterialId : Drained.Materials )
    {
        const TExpected<void, FRendererError> Released = ActiveSession->Renderer.RequestReleaseMaterial( MaterialId );
        if ( not Released ) [[unlikely]]
        {
            LogRejected( std::format( "Release of the material asset {}", MaterialId.GetValue() ), Released.Error() );
        }
    }
}

/* */

void Lumen::Runtime::FEngineRendererModule::PublishAssetFailures ( Internal::FRenderSessionState &InState ) noexcept
{
    /**
     * INFO: Dynamic creation failures are diagnosed once, here: one structured event plus
     *       one log line per drained failure. The render thread never logs them itself.
     */

    for ( const FRenderAssetFailure &Failure : InState.Renderer.DrainAssetFailures() )
    {
        LUMEN_LOG_WARNING( LogRuntimeRenderer, "Dynamic {} operation failed (id {}): {}", Meta::EnumName( Failure.Kind ),
                           Failure.Id, Failure.Message );
        Publish( Topics::Renderer::AssetFailed, Failure );

        /**
         * INFO: The renderer went back to the settings it could apply: those announced with the request are not in effect.
         */
        if ( Failure.Kind == ERenderAssetKind::Settings )
        {
            PublishSettingsIfChanged( InState.Renderer.GetSettings() );
        }
    }
}

/* */

void Lumen::Runtime::FEngineRendererModule::PublishTechniqueIfChanged ( Internal::FRenderSessionState &InState,
                                                                        const ERenderTechnique InEffective ) noexcept
{
    const FRenderTechniqueState State = MakeTechniqueState( InEffective, InState.AllowedTechniques );
    if ( InState.PublishedTechnique and *InState.PublishedTechnique == State )
    {
        return;
    }
    InState.PublishedTechnique.Emplace( State );
    Publish( Topics::Renderer::TechniqueChanged, State );
}

/* */

void Lumen::Runtime::FEngineRendererModule::PublishSettingsIfChanged ( const FRenderSettings &InSettings ) noexcept
{
    if ( PublishedSettings and *PublishedSettings == InSettings )
    {
        return;
    }
    PublishedSettings.Emplace( InSettings );
    Publish( Topics::Renderer::SettingsChanged, InSettings );
}

/* */

void Lumen::Runtime::FEngineRendererModule::CloseSession ( Internal::FRenderSessionState &InState ) noexcept
{
    /**
     * INFO: Only the owning module may close this session.
     */

    if ( InState.Owner != this )
    {
        return;
    }
    InState.RequestClose();
    PublishAssetFailures( InState );

    /**
     * INFO: Late subscribers replay the last retained state, so a closed session must say so.
     */
    if ( InState.PublishedTechnique.HasValue() )
    {
        InState.PublishedTechnique.Reset();
        Publish( Topics::Renderer::TechniqueChanged, FRenderTechniqueState{} );
    }

    /**
     * INFO: Shut the renderer down fully, resources included, before releasing the world
     *       lease: public session leases may outlive this provider, and the backend
     *       resources must die while the native window and display are still alive.
     */

    InState.Renderer.SwapStatusBuffers();
    const UInt64 LastPresentCount = InState.Renderer.GetStatus().PresentCount;
    const Float64 StartedSeconds  = HAL::FPlatformTime::Seconds();
    InState.Renderer.Shutdown();
    const Float64 JoinSeconds = HAL::FPlatformTime::Seconds() - StartedSeconds;

    /**
     * INFO: The rate of the game loop says nothing of what reached the screen: a slow GPU skips images while the
     *       loop keeps its pace. Report the images themselves, from the first one to the end of the session.
     */

    const Float64 PresentingSeconds = StartedSeconds - InState.FirstPresentSeconds;
    if ( InState.bFirstFrameLogged and PresentingSeconds > 0.0 )
    {
        const UInt64 PresentedCount = LastPresentCount - InState.FirstPresentCount;
        LUMEN_LOG_DISPLAY( LogRuntimeRenderer, "Render session finished: presented={}, elapsed={:.2f}s, presented/s={:.1f}",
                           PresentedCount, PresentingSeconds, static_cast<Float64>( PresentedCount ) / PresentingSeconds );
    }

    /**
     * INFO: Warn when the join exceeds the shutdown budget.
     */

    if ( JoinSeconds > JoinWarningSeconds )
    {
        LUMEN_LOG_WARNING( LogRuntimeRenderer, "Renderer shutdown join took {:.3f} ms.", JoinSeconds * 1000.0 );
    }

    /**
     * INFO: Release the world lease and clear the active session, if still current.
     */

    InState.World.Reset();
    InState.Owner = nullptr;
    if ( ActiveSession.Get() == &InState )
    {
        ActiveSession.Reset();
        PublishSettingsIfChanged( Config.RenderingConfig.Settings );
    }
}
