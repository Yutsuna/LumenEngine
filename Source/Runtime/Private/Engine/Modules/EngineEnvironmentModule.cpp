/**
 * @file EngineEnvironmentModule.cpp
 * @brief Engine environment provider behind the Environment service topics.
 */

#include <Engine/Modules/EngineEnvironmentModule.hpp>

#include <Engine/Modules/EngineEnvironmentLeaseState.hpp>
#include <Engine/Modules/EngineWorldLease.hpp>
#include <Engine/Modules/EnvironmentMath.hpp>

#include <Algo/ForEach.hpp>
#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Scalar.hpp>
#include <Templates/Vector.hpp>

#include <cmath>

LUMEN_LOG_DEFINE_CATEGORY( LogRuntimeEnvironment, "RuntimeEnvironment" );

/**
 * Private
 */

namespace
{

/** @brief Creates one InvalidDesc creation failure naming the offending field. */
[[nodiscard]] Lumen::Runtime::TRuntimeResult<Lumen::FEnvironmentHandle> DescFailure ( Lumen::FString InMessage ) noexcept
{
    return Lumen::Runtime::RuntimeFailure( Lumen::Runtime::ERuntimeStage::Init, Lumen::Runtime::ERuntimeErrorCode::InvalidDesc,
                                           std::move( InMessage ) );
}

/* */

/** @brief Wraps a wind offset onto [0, EnvironmentCloudWindWrapMetres) by whole tile periods. */
[[nodiscard]] Lumen::Float32 WrapWindOffset ( const Lumen::Float32 InOffset ) noexcept
{
    Lumen::Float32 Wrapped = std::fmod( InOffset, Lumen::EnvironmentCloudWindWrapMetres );
    if ( Wrapped < 0.0F )
    {
        Wrapped += Lumen::EnvironmentCloudWindWrapMetres;
    }
    return Wrapped;
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::FEngineEnvironmentModule::FEngineEnvironmentModule ( FEngineBus &InBus ) noexcept
    : FEngineModule( InBus, "Environment" )
{
    /* */
}

/* */

Lumen::Runtime::FEngineEnvironmentModule::~FEngineEnvironmentModule () noexcept
{
    OnStop();
}

/* */

Lumen::TOptional<Lumen::FRenderEnvironment>
Lumen::Runtime::FEngineEnvironmentModule::GetRenderEnvironment ( const UInt64 InWorldId ) const noexcept
{
    for ( const TMap<FEnvironmentId, FEnvironmentInstance>::value_type &Entry : Instances )
    {
        const FEnvironmentInstance &Instance = Entry.second;
        if ( Instance.WorldId == InWorldId and Instance.LeaseState.IsValid() and not Instance.LeaseState->IsReleased() )
        {
            return TOptional<FRenderEnvironment>( AssembleRenderEnvironment( Instance ) );
        }
    }
    return {};
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineEnvironmentModule::OnStartImpl () noexcept
{
    Advertise( Topics::Environment::RenderStateChanged );
    Advertise( Topics::Environment::Drive );
    Advertise( Topics::Environment::Reset );
    Respond( Topics::Environment::Create, this, &FEngineEnvironmentModule::OnCreate );
    Subscribe( Topics::Environment::Drive, this, &FEngineEnvironmentModule::OnDrive );
    Subscribe( Topics::Environment::Reset, this, &FEngineEnvironmentModule::OnReset );
    Subscribe( Topics::Frame::Update, this, &FEngineEnvironmentModule::OnFrameUpdate, EBusTopicNeed::Optional );
    return {};
}

/* */

void Lumen::Runtime::FEngineEnvironmentModule::OnStopImpl () noexcept
{
    /* No publication at stop: the bus is being torn down and no session survives the provider. */
    Instances.clear();
}

/* */

Lumen::Runtime::TRuntimeResult<Lumen::FEnvironmentHandle>
Lumen::Runtime::FEngineEnvironmentModule::OnCreate ( const FBusRequestContext &, const FEnvironmentDesc &InDesc ) noexcept
{
    DrainReleasedInstances();

    /**
     * INFO: Full validation before any mutation (Orbit patron): every authored range is
     *       checked here so the assembled FRenderEnvironment can never violate the renderer
     *       frontier validation. Messages name the offending field.
     */
    const FTimeOfDayDesc &Time = InDesc.Time;
    if ( not Maths::IsFinite( Time.Latitude ) or Time.Latitude < -90.0F or Time.Latitude > 90.0F ) [[unlikely]]
    {
        return DescFailure( "Environment latitude must be finite and inside [-90, 90] degrees." );
    }
    if ( Time.DayOfYear < 1U or Time.DayOfYear > 366U ) [[unlikely]]
    {
        return DescFailure( "Environment day of year must be inside [1, 366]." );
    }
    if ( not Maths::IsFinite( Time.Rate ) or Time.Rate < 0.0F or Time.Rate > 1000.0F ) [[unlikely]]
    {
        return DescFailure( "Environment time rate must be finite and inside [0, 1000] hours per second." );
    }
    if ( not Maths::IsFinite( InDesc.Sky.Turbidity ) or InDesc.Sky.Turbidity < 1.0F ) [[unlikely]]
    {
        return DescFailure( "Environment turbidity must be finite and at least 1." );
    }
    switch ( InDesc.Sky.Source )
    {
    case ESkySource::Atmosphere:
        break;
    case ESkySource::Cubemap:
        return DescFailure( "Environment cubemap skies are not supported yet (Atmosphere only in MVP)." );
    default:
        return DescFailure( "Environment sky source is not a defined ESkySource value." );
    }
    if ( not InDesc.Sky.Cubemap.empty() ) [[unlikely]]
    {
        return DescFailure( "Environment cubemap asset is authored but the sky source is not Cubemap." );
    }
    if ( not Maths::IsFinite( InDesc.Sun.AngularDiameter ) or InDesc.Sun.AngularDiameter <= 0.0F or
         InDesc.Sun.AngularDiameter > 10.0F ) [[unlikely]]
    {
        return DescFailure( "Environment sun angular diameter must be finite and inside (0, 10] degrees." );
    }
    if ( not Maths::IsFinite( InDesc.Sun.Intensity ) or InDesc.Sun.Intensity < 0.0F ) [[unlikely]]
    {
        return DescFailure( "Environment sun intensity must be finite and non-negative." );
    }
    const FCloudsDesc &Clouds = InDesc.Clouds;
    if ( not Maths::IsFinite( Clouds.Coverage ) or Clouds.Coverage < 0.0F or Clouds.Coverage > 1.0F ) [[unlikely]]
    {
        return DescFailure( "Environment cloud coverage must be finite and inside [0, 1]." );
    }
    if ( not Maths::IsFinite( Clouds.Density ) or Clouds.Density < 0.0F ) [[unlikely]]
    {
        return DescFailure( "Environment cloud density must be finite and non-negative." );
    }
    if ( not Maths::IsFinite( Clouds.Altitude ) or Clouds.Altitude < 0.0F ) [[unlikely]]
    {
        return DescFailure( "Environment cloud altitude must be finite and non-negative." );
    }
    if ( not Maths::IsFinite( Clouds.Thickness ) or Clouds.Thickness <= 0.0F ) [[unlikely]]
    {
        return DescFailure( "Environment cloud thickness must be finite and positive." );
    }
    if ( not Maths::IsFinite( Clouds.WindSpeed ) ) [[unlikely]]
    {
        return DescFailure( "Environment cloud wind speed must be finite." );
    }

    /**
     * INFO: Retain the descriptor lease locally first (Orbit patron): pointers are taken from
     *       the retained lease so a concurrent close cannot turn accesses into null dereferences.
     */
    const TSharedPtr<Internal::FWorldLease> Lease = InDesc.World.GetLease();
    if ( not Lease.IsValid() or Lease->IsCloseRequested() ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Environment.Create requires a valid world handle." );
    }
    const UInt64 WorldId = Lease->World.GetWorldId();

    /**
     * INFO: One live environment per world. Released instances were drained above, so any
     *       surviving instance with this world id is live by construction.
     */
    for ( const TMap<FEnvironmentId, FEnvironmentInstance>::value_type &Entry : Instances )
    {
        if ( Entry.second.WorldId == WorldId ) [[unlikely]]
        {
            return DescFailure(
                "World already has an environment: release the first environment lease before creating another." );
        }
    }

    const FEnvironmentId Id{ NextEnvironmentId++ };
    TSharedRef<Internal::FEnvironmentLeaseState> LeaseState = MakeShared<Internal::FEnvironmentLeaseState>();
    LeaseState->Id                                          = Id;
    LeaseState->RetainPublicLease();

    FEnvironmentInstance Instance;
    Instance.OriginalDesc  = InDesc;
    Instance.Clock         = InDesc.Time.ResolveClock();
    Instance.CloudCoverage = InDesc.Clouds.Coverage;
    Instance.Generation    = NextGeneration++;
    Instance.WorldId       = WorldId;
    Instance.WorldLease    = Lease;
    Instance.LeaseState    = LeaseState;
    Instances.emplace( Id, std::move( Instance ) );

    PublishState( Instances.at( Id ) );
    return FEnvironmentHandle( LeaseState );
}

/* */

void Lumen::Runtime::FEngineEnvironmentModule::OnDrive ( const FEnvironmentDriveRequest &InRequest ) noexcept
{
    DrainReleasedInstances();

    const auto Found = Instances.find( InRequest.Target.Id );
    if ( Found == Instances.end() )
    {
        /**
         * INFO: A stale ref (released or never created) is a documented no-op for a command:
         *       nothing answers, nothing logged above discard level.
         */
        LUMEN_LOG_VERBOSE( LogRuntimeEnvironment, "Environment drive for stale id {} ignored.", InRequest.Target.Id.GetValue() );
        return;
    }
    if ( not HasLiveWorld( Found->second ) ) [[unlikely]]
    {
        LUMEN_LOG_VERBOSE( LogRuntimeEnvironment, "Environment drive for id {} ignored: its world is closed.",
                           InRequest.Target.Id.GetValue() );
        return;
    }

    const Float32 TimeRate  = Maths::Clamp( InRequest.TimeRateHoursPerSecond, -MaxEnvironmentDriveTimeRateHoursPerSecond,
                                            MaxEnvironmentDriveTimeRateHoursPerSecond );
    const Float32 CloudRate = Maths::Clamp( InRequest.CloudRatePerSecond, -MaxEnvironmentDriveCloudRatePerSecond,
                                            MaxEnvironmentDriveCloudRatePerSecond );
    if ( TimeRate != InRequest.TimeRateHoursPerSecond or CloudRate != InRequest.CloudRatePerSecond ) [[unlikely]]
    {
        LUMEN_LOG_VERBOSE( LogRuntimeEnvironment, "Environment drive rates for id {} clamped to ({}, {}).",
                           InRequest.Target.Id.GetValue(), TimeRate, CloudRate );
    }
    Found->second.TimeRate  = TimeRate;
    Found->second.CloudRate = CloudRate;
}

/* */

void Lumen::Runtime::FEngineEnvironmentModule::OnReset ( const FEnvironmentResetRequest &InRequest ) noexcept
{
    DrainReleasedInstances();

    const auto Found = Instances.find( InRequest.Target.Id );
    if ( Found == Instances.end() )
    {
        LUMEN_LOG_VERBOSE( LogRuntimeEnvironment, "Environment reset for stale id {} ignored.", InRequest.Target.Id.GetValue() );
        return;
    }
    if ( not HasLiveWorld( Found->second ) ) [[unlikely]]
    {
        LUMEN_LOG_VERBOSE( LogRuntimeEnvironment, "Environment reset for id {} ignored: its world is closed.",
                           InRequest.Target.Id.GetValue() );
        return;
    }

    FEnvironmentInstance &Instance = Found->second;
    Instance.Clock                 = Instance.OriginalDesc.Time.ResolveClock();
    Instance.CloudCoverage         = Instance.OriginalDesc.Clouds.Coverage;
    Instance.TimeRate              = 0.0F;
    Instance.CloudRate             = 0.0F;
    Instance.CloudWindOffset       = 0.0F;
    Instance.Generation            = NextGeneration++;
    PublishState( Instance );
}

/* */

void Lumen::Runtime::FEngineEnvironmentModule::OnFrameUpdate ( const FBusFrameTick &InTick ) noexcept
{
    DrainReleasedInstances();
    if ( not( InTick.DeltaSeconds > 0.0 ) )
    {
        return;
    }

    /**
     * INFO: Integrate every instance first, publish afterwards: publication is synchronous,
     *       and a handler answering with a Drive command would drain (and erase) here,
     *       invalidating the map iteration. Collecting first keeps the traversal sound.
     */
    TVector<FEnvironmentRenderState> Pending;

    Algo::ForEach( Instances,
                   [this, &InTick, &Pending] ( TMap<FEnvironmentId, FEnvironmentInstance>::value_type &InEntry ) noexcept
    {
        FEnvironmentInstance &Instance = InEntry.second;
        if ( not HasLiveWorld( Instance ) )
        {
            return;
        }

        Bool bChanged = false;

        const Float64 HoursPerSecond =
            static_cast<Float64>( Instance.OriginalDesc.Time.Rate ) + static_cast<Float64>( Instance.TimeRate );
        if ( HoursPerSecond != 0.0 )
        {
            const HAL::FTimeOfDay PreviousClock = Instance.Clock;
            Instance.Clock = Instance.Clock.Add( HAL::FDuration::FromSeconds( HoursPerSecond * InTick.DeltaSeconds * 3600.0 ) );
            bChanged       = bChanged or Instance.Clock != PreviousClock;
        }

        if ( Instance.CloudRate != 0.0F )
        {
            const Float32 PreviousCoverage = Instance.CloudCoverage;
            Instance.CloudCoverage         = Maths::Clamp(
                Instance.CloudCoverage + Instance.CloudRate * static_cast<Float32>( InTick.DeltaSeconds ), 0.0F, 1.0F );
            bChanged = bChanged or Instance.CloudCoverage != PreviousCoverage;
        }

        const Float32 WindSpeed = Instance.OriginalDesc.Clouds.WindSpeed;
        if ( WindSpeed != 0.0F )
        {
            const Float32 PreviousOffset = Instance.CloudWindOffset;
            Instance.CloudWindOffset =
                WrapWindOffset( Instance.CloudWindOffset + WindSpeed * static_cast<Float32>( InTick.DeltaSeconds ) );
            bChanged = bChanged or Instance.CloudWindOffset != PreviousOffset;
        }

        if ( bChanged )
        {
            Instance.Generation = NextGeneration++;
            Pending.push_back(
                FEnvironmentRenderState{ .WorldId = Instance.WorldId, .State = AssembleRenderEnvironment( Instance ) } );
        }
    } );

    for ( const FEnvironmentRenderState &State : Pending )
    {
        Publish( Topics::Environment::RenderStateChanged, State );
    }
}

/* */

Lumen::Bool Lumen::Runtime::FEngineEnvironmentModule::HasLiveWorld ( const FEnvironmentInstance &InInstance ) const noexcept
{
    return InInstance.WorldLease.IsValid() and not InInstance.WorldLease->IsCloseRequested();
}

/* */

Lumen::FRenderEnvironment
Lumen::Runtime::FEngineEnvironmentModule::AssembleRenderEnvironment ( const FEnvironmentInstance &InInstance ) const noexcept
{
    const FEnvironmentDesc &Desc = InInstance.OriginalDesc;
    const Internal::FSunState Sun =
        Internal::ComputeSunState( InInstance.Clock.ToHours(), Desc.Time.Latitude, Desc.Time.DayOfYear, Desc.Sun.AngularDiameter,
                                   Desc.Sun.Intensity, Desc.Sky.Turbidity );

    FRenderEnvironment Render;
    Render.SunDirection        = Sun.Direction;
    Render.SunColor            = Sun.SunColor;
    Render.SunCosAngularRadius = Sun.CosAngularRadius;
    Render.Turbidity           = Desc.Sky.Turbidity;
    Render.CloudCoverage       = InInstance.CloudCoverage;
    Render.CloudDensity        = Desc.Clouds.Density;
    Render.CloudAltitude       = Desc.Clouds.Altitude;
    Render.CloudThickness      = Desc.Clouds.Thickness;
    Render.CloudWindOffset     = InInstance.CloudWindOffset;
    Render.CloudSeed           = Desc.Clouds.Seed;
    Render.Generation          = InInstance.Generation;
    LUMEN_ASSERT( Render.Validate() );
    return Render;
}

/* */

void Lumen::Runtime::FEngineEnvironmentModule::PublishState ( const FEnvironmentInstance &InInstance ) noexcept
{
    Publish( Topics::Environment::RenderStateChanged,
             FEnvironmentRenderState{ .WorldId = InInstance.WorldId, .State = AssembleRenderEnvironment( InInstance ) } );
}

/* */

void Lumen::Runtime::FEngineEnvironmentModule::DrainReleasedInstances () noexcept
{
    /**
     * INFO: Collected first, erased second (Orbit patron): the ids are re-found per erase.
     *       When the last instance covering a world retires, the default daylight state is
     *       published for that world so an open session never freezes an orphaned sun.
     */
    TVector<FEnvironmentId> Released;
    Algo::ForEach( Instances, [&Released] ( const TMap<FEnvironmentId, FEnvironmentInstance>::value_type &InEntry ) noexcept
    {
        if ( InEntry.second.LeaseState.IsValid() and InEntry.second.LeaseState->IsReleased() )
        {
            Released.push_back( InEntry.first );
        }
    } );

    TVector<UInt64> FreedWorlds;
    Algo::ForEach( Released, [this, &FreedWorlds] ( const FEnvironmentId InId ) noexcept
    {
        const auto Found = Instances.find( InId );
        if ( Found == Instances.end() )
        {
            return;
        }
        const UInt64 FreedWorldId = Found->second.WorldId;
        Instances.erase( Found );

        Bool bStillCovered = false;
        Algo::ForEach( Instances, [FreedWorldId, &bStillCovered] (
                                      const TMap<FEnvironmentId, FEnvironmentInstance>::value_type &InEntry ) noexcept
        {
            bStillCovered = bStillCovered or InEntry.second.WorldId == FreedWorldId;
        } );
        if ( not bStillCovered )
        {
            Bool bAlreadyFreed = false;
            Algo::ForEach( FreedWorlds, [FreedWorldId, &bAlreadyFreed] ( const UInt64 InWorldId ) noexcept
            {
                bAlreadyFreed = bAlreadyFreed or InWorldId == FreedWorldId;
            } );
            if ( not bAlreadyFreed )
            {
                FreedWorlds.push_back( FreedWorldId );
            }
        }
    } );

    for ( const UInt64 FreedWorldId : FreedWorlds )
    {
        FRenderEnvironment Default;
        Default.Generation = NextGeneration++;
        Publish( Topics::Environment::RenderStateChanged, FEnvironmentRenderState{ .WorldId = FreedWorldId, .State = Default } );
    }
}
