/**
 * @file RendererService.cpp
 * @brief Copyable lease and deferred-closure implementation of the Renderer service session.
 */

#include <Services/RendererService.hpp>

#include <Engine/Modules/EngineAssetLeaseState.hpp>
#include <Engine/Modules/EnginePostFeatureLeaseState.hpp>
#include <Engine/Modules/EngineRenderSessionState.hpp>

/**
 * Private
 */

void Lumen::Runtime::Internal::FRenderSessionState::RetainPublicLease () noexcept
{
    PublicLeases.fetch_add( 1ULL, std::memory_order_relaxed );
}

/* */

void Lumen::Runtime::Internal::FRenderSessionState::ReleasePublicLease () noexcept
{
    const UInt64 PreviousCount = PublicLeases.fetch_sub( 1ULL, std::memory_order_acq_rel );
    LUMEN_ASSERT( PreviousCount > 0ULL );
    if ( PreviousCount == 1ULL )
    {
        RequestClose();
    }
}

/* */

void Lumen::Runtime::Internal::FRenderSessionState::RequestClose () noexcept
{
    bCloseRequested.store( true, std::memory_order_release );
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FRenderSessionState::IsCloseRequested () const noexcept
{
    return bCloseRequested.load( std::memory_order_acquire );
}

/* */

void Lumen::Runtime::Internal::FGeometryLeaseState::RetainPublicLease () noexcept
{
    PublicLeases.fetch_add( 1U, std::memory_order_relaxed );
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FGeometryLeaseState::ReleasePublicLease () noexcept
{
    const UInt32 PreviousCount = PublicLeases.fetch_sub( 1U, std::memory_order_acq_rel );
    LUMEN_ASSERT( PreviousCount > 0U );
    if ( PreviousCount == 1U )
    {
        bRetired.store( true, std::memory_order_release );
        return true;
    }
    return false;
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FGeometryLeaseState::IsRetired () const noexcept
{
    return bRetired.load( std::memory_order_acquire );
}

/* */

void Lumen::Runtime::Internal::FMaterialLeaseState::RetainPublicLease () noexcept
{
    PublicLeases.fetch_add( 1U, std::memory_order_relaxed );
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FMaterialLeaseState::ReleasePublicLease () noexcept
{
    const UInt32 PreviousCount = PublicLeases.fetch_sub( 1U, std::memory_order_acq_rel );
    LUMEN_ASSERT( PreviousCount > 0U );
    if ( PreviousCount == 1U )
    {
        bRetired.store( true, std::memory_order_release );
        return true;
    }
    return false;
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FMaterialLeaseState::IsRetired () const noexcept
{
    return bRetired.load( std::memory_order_acquire );
}

/* */

void Lumen::Runtime::Internal::FPostFeatureLeaseState::RetainPublicLease () noexcept
{
    PublicLeases.fetch_add( 1U, std::memory_order_relaxed );
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FPostFeatureLeaseState::ReleasePublicLease () noexcept
{
    const UInt32 PreviousCount = PublicLeases.fetch_sub( 1U, std::memory_order_acq_rel );
    LUMEN_ASSERT( PreviousCount > 0U );
    if ( PreviousCount == 1U )
    {
        bRetired.store( true, std::memory_order_release );
        return true;
    }
    return false;
}

/* */

Lumen::Bool Lumen::Runtime::Internal::FPostFeatureLeaseState::IsRetired () const noexcept
{
    return bRetired.load( std::memory_order_acquire );
}

/**
 * Public
 */

Lumen::FRenderSession::FRenderSession ( TSharedPtr<Runtime::Internal::FRenderSessionState> InState ) noexcept
    : State( std::move( InState ) )
{
    LUMEN_ASSERT( State.IsValid() );
    State->RetainPublicLease();
}

/* */

Lumen::FRenderSession::FRenderSession ( const FRenderSession &InOther ) noexcept : State( InOther.State )
{
    if ( State.IsValid() )
    {
        State->RetainPublicLease();
    }
}

/* */

Lumen::FRenderSession::FRenderSession ( FRenderSession &&InOther ) noexcept : State( std::move( InOther.State ) )
{
    /* */
}

/* */

Lumen::FRenderSession &Lumen::FRenderSession::operator=( const FRenderSession &InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = InOther.State;
        if ( State.IsValid() )
        {
            State->RetainPublicLease();
        }
    }
    return *this;
}

/* */

Lumen::FRenderSession &Lumen::FRenderSession::operator=( FRenderSession &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = std::move( InOther.State );
    }
    return *this;
}

/* */

Lumen::FRenderSession::~FRenderSession () noexcept
{
    Reset();
}

/* */

void Lumen::FRenderSession::Reset () noexcept
{
    if ( State.IsValid() )
    {
        State->ReleasePublicLease();
    }
    State.Reset();
}

/* */

Lumen::Bool Lumen::FRenderSession::IsActive () const noexcept
{
    return State.IsValid() and not State->IsCloseRequested() and State->Renderer.IsRunning();
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FGeometryDesc::Validate () const noexcept
{
    LUMEN_TRY( ValidateRenderGeometry( { .Positions = Positions, .Colors = Colors, .Normals = Normals, .Indices = Indices } ) );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FPrimitiveDesc::Validate () const noexcept
{
    /**
     * INFO: Dimensions are bounded above by the supported scene scale: a merely finite size
     *       like 1e30 is finite yet produces infinities inside the acceleration structure.
     */
    constexpr Float32 MaxPrimitiveSize = 1.0e6F;

    if ( not Size.IsFinite() or Size.X > MaxPrimitiveSize or Size.Y > MaxPrimitiveSize or Size.Z > MaxPrimitiveSize ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Primitive size must be finite with every component at most 1e6." );
    }

    switch ( Shape )
    {
    case EPrimitiveShape::Plane:
        /* The plane spans X/Z; its Y component is ignored (authored as 0 by convention). */
        if ( Size.X <= 0.0F or Size.Z <= 0.0F ) [[unlikely]]
        {
            return RendererFailure( ERendererError::InvalidDesc, "Plane primitive requires positive X and Z sizes." );
        }
        return {};
    case EPrimitiveShape::Box:
    case EPrimitiveShape::Sphere:
    case EPrimitiveShape::Cylinder:
        if ( Size.X <= 0.0F or Size.Y <= 0.0F or Size.Z <= 0.0F ) [[unlikely]]
        {
            return RendererFailure( ERendererError::InvalidDesc, "Primitive size components must all be positive." );
        }
        return {};
    default:
        return RendererFailure( ERendererError::InvalidDesc, "Primitive shape is not a defined EPrimitiveShape value." );
    }
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderSessionDesc::Validate () const noexcept
{
    switch ( Technique )
    {
    case ERenderTechnique::Raster:
    case ERenderTechnique::PathTracing:
        break;
    default:
        return RendererFailure( ERendererError::InvalidDesc,
                                "Render session technique is not a defined ERenderTechnique value." );
    }
    constexpr UInt8 DefinedTechniqueBits = static_cast<UInt8>( ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing );
    if ( ( static_cast<UInt8>( AllowedTechniques ) & ~DefinedTechniqueBits ) != 0U ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "Render session allowed techniques contain bits that are not ERenderTechniqueMask values." );
    }
    return Settings ? Settings->Validate() : TExpected<void, FRendererError>{};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FMaterialDesc::Validate () const noexcept
{
    if ( ( not Shader.empty() ) == Surface.HasValue() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Material must author exactly one of a shader name or a surface." );
    }
    if ( Surface )
    {
        LUMEN_TRY( Surface->Validate() );
    }

    switch ( Cull )
    {
    case ERenderCullMode::None:
    case ERenderCullMode::Front:
    case ERenderCullMode::Back:
        return {};
    default:
        return RendererFailure( ERendererError::InvalidDesc, "Material culling is not a defined ERenderCullMode value." );
    }
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderPostFeatureDesc::Validate () const noexcept
{
    if ( Name.empty() or not Feature.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "A post feature needs a non-empty name and a valid feature." );
    }
    return {};
}

/* */

Lumen::FRenderPostFeatureHandle::FRenderPostFeatureHandle (
    TSharedPtr<Runtime::Internal::FPostFeatureLeaseState> InState ) noexcept
    : State( std::move( InState ) )
{
    LUMEN_ASSERT( State.IsValid() );
    State->RetainPublicLease();
}

/* */

Lumen::FRenderPostFeatureHandle::FRenderPostFeatureHandle ( const FRenderPostFeatureHandle &InOther ) noexcept
    : State( InOther.State )
{
    if ( State.IsValid() )
    {
        State->RetainPublicLease();
    }
}

/* */

Lumen::FRenderPostFeatureHandle::FRenderPostFeatureHandle ( FRenderPostFeatureHandle &&InOther ) noexcept
    : State( std::move( InOther.State ) )
{
    /* */
}

/* */

Lumen::FRenderPostFeatureHandle &Lumen::FRenderPostFeatureHandle::operator=( const FRenderPostFeatureHandle &InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = InOther.State;
        if ( State.IsValid() )
        {
            State->RetainPublicLease();
        }
    }
    return *this;
}

/* */

Lumen::FRenderPostFeatureHandle &Lumen::FRenderPostFeatureHandle::operator=( FRenderPostFeatureHandle &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = std::move( InOther.State );
    }
    return *this;
}

/* */

Lumen::FRenderPostFeatureHandle::~FRenderPostFeatureHandle () noexcept
{
    Reset();
}

/* */

void Lumen::FRenderPostFeatureHandle::Reset () noexcept
{
    if ( State.IsValid() )
    {
        static_cast<void>( State->ReleasePublicLease() );
    }
    State.Reset();
}

/* */

Lumen::Bool Lumen::FRenderPostFeatureHandle::IsValid () const noexcept
{
    return State.IsValid();
}

/* */

Lumen::FStringView Lumen::FRenderPostFeatureHandle::GetName () const noexcept
{
    return State.IsValid() ? FStringView( State->Name ) : FStringView{};
}

/* */

Lumen::FGeometryHandle::FGeometryHandle ( TSharedPtr<Runtime::Internal::FGeometryLeaseState> InState ) noexcept
    : State( std::move( InState ) )
{
    LUMEN_ASSERT( State.IsValid() );
    State->RetainPublicLease();
}

/* */

Lumen::FGeometryHandle::FGeometryHandle ( const FGeometryHandle &InOther ) noexcept : State( InOther.State )
{
    if ( State.IsValid() )
    {
        State->RetainPublicLease();
    }
}

/* */

Lumen::FGeometryHandle::FGeometryHandle ( FGeometryHandle &&InOther ) noexcept : State( std::move( InOther.State ) )
{
    /* */
}

/* */

Lumen::FGeometryHandle &Lumen::FGeometryHandle::operator=( const FGeometryHandle &InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = InOther.State;
        if ( State.IsValid() )
        {
            State->RetainPublicLease();
        }
    }
    return *this;
}

/* */

Lumen::FGeometryHandle &Lumen::FGeometryHandle::operator=( FGeometryHandle &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = std::move( InOther.State );
    }
    return *this;
}

/* */

Lumen::FGeometryHandle::~FGeometryHandle () noexcept
{
    Reset();
}

/* */

void Lumen::FGeometryHandle::Reset () noexcept
{
    if ( State.IsValid() )
    {
        static_cast<void>( State->ReleasePublicLease() );
    }
    State.Reset();
}

/* */

Lumen::Bool Lumen::FGeometryHandle::IsValid () const noexcept
{
    return State.IsValid();
}

/* */

Lumen::FRenderGeometryId Lumen::FGeometryHandle::GetId () const noexcept
{
    return State.IsValid() ? State->Id : Lumen::InvalidRenderGeometryId;
}

/* */

Lumen::FMaterialHandle::FMaterialHandle ( TSharedPtr<Runtime::Internal::FMaterialLeaseState> InState ) noexcept
    : State( std::move( InState ) )
{
    LUMEN_ASSERT( State.IsValid() );
    State->RetainPublicLease();
}

/* */

Lumen::FMaterialHandle::FMaterialHandle ( const FMaterialHandle &InOther ) noexcept : State( InOther.State )
{
    if ( State.IsValid() )
    {
        State->RetainPublicLease();
    }
}

/* */

Lumen::FMaterialHandle::FMaterialHandle ( FMaterialHandle &&InOther ) noexcept : State( std::move( InOther.State ) )
{
    /* */
}

/* */

Lumen::FMaterialHandle &Lumen::FMaterialHandle::operator=( const FMaterialHandle &InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = InOther.State;
        if ( State.IsValid() )
        {
            State->RetainPublicLease();
        }
    }
    return *this;
}

/* */

Lumen::FMaterialHandle &Lumen::FMaterialHandle::operator=( FMaterialHandle &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = std::move( InOther.State );
    }
    return *this;
}

/* */

Lumen::FMaterialHandle::~FMaterialHandle () noexcept
{
    Reset();
}

/* */

void Lumen::FMaterialHandle::Reset () noexcept
{
    if ( State.IsValid() )
    {
        static_cast<void>( State->ReleasePublicLease() );
    }
    State.Reset();
}

/* */

Lumen::Bool Lumen::FMaterialHandle::IsValid () const noexcept
{
    return State.IsValid();
}

/* */

Lumen::FRenderMaterialId Lumen::FMaterialHandle::GetId () const noexcept
{
    return State.IsValid() ? State->Id : Lumen::InvalidRenderMaterialId;
}
