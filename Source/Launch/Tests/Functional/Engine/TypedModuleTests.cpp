/**
 * @file TypedModuleTests.cpp
 * @brief Tests typed dependencies, CRTP construction and generated tick thunks.
 */

#include <Launch/LaunchModuleStack.hpp>
#include <Tests/UnitTest.hpp>

#include <utility>

namespace Lumen
{

namespace
{
    class IRequiredProbe
    {
    public:

        virtual ~IRequiredProbe () noexcept                  = default;
        [[nodiscard]] virtual Bool IsAlive () const noexcept = 0;
    };

    class IObservedProbe
    {
    public:

        virtual ~IObservedProbe () noexcept                  = default;
        [[nodiscard]] virtual Bool IsAlive () const noexcept = 0;
    };

    class IOptionalProbe
    {
    public:

        virtual ~IOptionalProbe () noexcept = default;
    };

    class ICollectionProbe
    {
    public:

        virtual ~ICollectionProbe () noexcept = default;
    };

    class FTypedProvider final : public Launch::TModule<FTypedProvider>,
                                 public IRequiredProbe,
                                 public IObservedProbe,
                                 public IOptionalProbe,
                                 public ICollectionProbe
    {
    public:

        using FProvides = Launch::TModuleList<IRequiredProbe, IObservedProbe, IOptionalProbe, ICollectionProbe>;

        ~FTypedProvider () noexcept override
        {
            bAlive = false;
        }

        [[nodiscard]] Bool IsAlive () const noexcept override
        {
            return bAlive;
        }

    private:

        Bool bAlive = true;
    };

    class FCollectionProvider final : public Launch::TModule<FCollectionProvider>, public ICollectionProbe
    {
    public:

        using FProvides = Launch::TModuleList<ICollectionProbe>;
    };

    TVector<FStringView> GEvents;
    UInt32 GUnboundCount        = 0U;
    Bool GProviderAliveAtUnbind = false;

    class FTypedConsumer final : public Launch::TModule<FTypedConsumer>
    {
    public:

        struct FDependencies
        {
            Launch::TRequiredService<IRequiredProbe> Required;
            Launch::TObservedService<IObservedProbe> Observed;
            Launch::TOptionalService<IOptionalProbe> Optional;
            Launch::TServiceSet<ICollectionProbe> Collection;
        };

        FDependencies Deps;

        [[nodiscard]] Launch::TLaunchResult<void> Initialize () noexcept
        {
            bInitialized = true;
            bSawServices = Deps.Required->IsAlive() and Deps.Optional.Get() != nullptr and Deps.Collection.Num() == 2ULL;
            GEvents.push_back( "Initialize" );
            return {};
        }

        void OnBound ( IObservedProbe &InService ) noexcept
        {
            bObserved = bInitialized and InService.IsAlive();
            ++BoundCount;
            GEvents.push_back( "Bound" );
        }

        void OnUnbound ( IObservedProbe &InService ) noexcept
        {
            bProviderAliveAtUnbind = InService.IsAlive();
            GProviderAliveAtUnbind = bProviderAliveAtUnbind;
            ++UnboundCount;
            ++GUnboundCount;
            GEvents.push_back( "Unbound" );
        }

        void Tick ( const Float64 InDeltaSeconds, const Float64 InAlpha ) noexcept override
        {
            TickDelta = InDeltaSeconds;
            TickAlpha = InAlpha;
            ++TickCount;
        }

        void FixedTick ( const Float64 InDeltaSeconds ) noexcept override
        {
            FixedDelta = InDeltaSeconds;
            ++FixedTickCount;
        }

        UInt32 BoundCount           = 0U;
        UInt32 UnboundCount         = 0U;
        UInt32 TickCount            = 0U;
        UInt32 FixedTickCount       = 0U;
        Float64 TickDelta           = 0.0;
        Float64 TickAlpha           = 0.0;
        Float64 FixedDelta          = 0.0;
        Bool bInitialized           = false;
        Bool bSawServices           = false;
        Bool bObserved              = false;
        Bool bProviderAliveAtUnbind = false;
    };

    class FFailingConsumer final : public Launch::TModule<FFailingConsumer>
    {
    public:

        struct FDependencies
        {
            Launch::TObservedService<IObservedProbe> Observed;
        };
        FDependencies Deps;

        [[nodiscard]] Launch::TLaunchResult<void> Initialize () noexcept
        {
            return Launch::LaunchFailure( Launch::ELaunchStage::Init, Launch::ELaunchErrorCode::ModuleCreationFailed,
                                          "Intentional initialization failure" );
        }

        void OnBound ( IObservedProbe & ) noexcept
        {
            ++BoundCount;
        }

        void OnUnbound ( IObservedProbe & ) noexcept
        {
            ++UnboundCount;
        }

        static inline UInt32 BoundCount   = 0U;
        static inline UInt32 UnboundCount = 0U;
    };

    class FNoTickConsumer final : public Launch::TModule<FNoTickConsumer>
    {
    public:

        struct FDependencies
        {
            Launch::TOptionalService<IOptionalProbe> Optional;
        };
        FDependencies Deps;
    };

    template <typename TService, typename = void> struct THasObservedGetter : std::false_type
    {
    };
    template <typename TService>
    struct THasObservedGetter<TService, TVoidT<decltype( std::declval<TService &>().Get() )>> : std::true_type
    {
    };

    static_assert( not THasObservedGetter<Launch::TObservedService<IObservedProbe>>::value );
    static_assert( not Launch::Internal::THasDeclaredTick<FNoTickConsumer>::value );
    static_assert( Launch::Internal::THasDeclaredTick<FTypedConsumer>::value );
} // namespace

LUMEN_TEST( TModule_Dependencies, BindBeforeInitializeAndUnbindBeforeDestruction )
{
    GEvents.clear();
    GUnboundCount          = 0U;
    GProviderAliveAtUnbind = false;
    Launch::FLaunchModuleStack Stack;
    static constexpr const Launch::FModuleDescriptor *Descriptors[] = {
        &Launch::Internal::TModuleStorage<FTypedProvider>::Descriptor,
        &Launch::Internal::TModuleStorage<FCollectionProvider>::Descriptor,
        &Launch::Internal::TModuleStorage<FTypedConsumer>::Descriptor,
    };

    const auto Started = Stack.StartAll( Descriptors, Launch::FLaunchEngineConfig{} );
    LUMEN_CHECK_HAS_VALUE( Started );
    auto *const Consumer = static_cast<FTypedConsumer *>( Stack.FindService<FTypedConsumer>() );
    LUMEN_CHECK_TRUE( Consumer != nullptr );
    LUMEN_CHECK_TRUE( Consumer->bSawServices );
    LUMEN_CHECK_TRUE( Consumer->bObserved );
    LUMEN_CHECK_EQ( Consumer->BoundCount, 1U );
    LUMEN_CHECK_EQ( Consumer->UnboundCount, 0U );
    LUMEN_CHECK_EQ( Stack.Num(), 3ULL );

    Stack.Tick( 0.25, 0.75 );
    Stack.FixedTick( 0.125 );
    LUMEN_CHECK_EQ( Consumer->TickCount, 1U );
    LUMEN_CHECK_EQ( Consumer->FixedTickCount, 1U );
    LUMEN_CHECK_EQ( Consumer->TickDelta, 0.25 );
    LUMEN_CHECK_EQ( Consumer->TickAlpha, 0.75 );
    LUMEN_CHECK_EQ( Consumer->FixedDelta, 0.125 );

    Stack.ShutdownAll();
    LUMEN_CHECK_EQ( GUnboundCount, 1U );
    LUMEN_CHECK_TRUE( GProviderAliveAtUnbind );
    LUMEN_CHECK_EQ( GEvents.size(), 3ULL );
    LUMEN_CHECK_TRUE( GEvents[0] == "Initialize" );
    LUMEN_CHECK_TRUE( GEvents[1] == "Bound" );
    LUMEN_CHECK_TRUE( GEvents[2] == "Unbound" );
}

LUMEN_TEST( TModule_Initialize, FailureDoesNotNotifyObservedServices )
{
    FFailingConsumer::BoundCount   = 0U;
    FFailingConsumer::UnboundCount = 0U;
    Launch::FLaunchModuleStack Stack;
    static constexpr const Launch::FModuleDescriptor *Descriptors[] = {
        &Launch::Internal::TModuleStorage<FTypedProvider>::Descriptor,
        &Launch::Internal::TModuleStorage<FFailingConsumer>::Descriptor,
    };

    const auto Started = Stack.StartAll( Descriptors, Launch::FLaunchEngineConfig{} );
    LUMEN_CHECK_HAS_ERROR( Started );
    LUMEN_CHECK_EQ( FFailingConsumer::BoundCount, 0U );
    LUMEN_CHECK_EQ( FFailingConsumer::UnboundCount, 0U );
    LUMEN_CHECK_EQ( Stack.Num(), 0ULL );
}

LUMEN_TEST( TModule_Dependencies, RejectsMissingRequiredProvider )
{
    Launch::FLaunchModuleStack Stack;
    static constexpr const Launch::FModuleDescriptor *Descriptors[] = {
        &Launch::Internal::TModuleStorage<FCollectionProvider>::Descriptor,
        &Launch::Internal::TModuleStorage<FTypedConsumer>::Descriptor,
    };

    const auto Started = Stack.StartAll( Descriptors, Launch::FLaunchEngineConfig{} );
    LUMEN_CHECK_HAS_ERROR( Started );
    LUMEN_CHECK_EQ( Stack.Num(), 0ULL );
}

LUMEN_TEST( TModule_Dependencies, AllowsAbsentOptionalProvider )
{
    Launch::FLaunchModuleStack Stack;
    static constexpr const Launch::FModuleDescriptor *Descriptors[] = {
        &Launch::Internal::TModuleStorage<FNoTickConsumer>::Descriptor,
    };

    const auto Started = Stack.StartAll( Descriptors, Launch::FLaunchEngineConfig{} );
    LUMEN_CHECK_HAS_VALUE( Started );
    auto *const Consumer = static_cast<FNoTickConsumer *>( Stack.FindService<FNoTickConsumer>() );
    LUMEN_CHECK_TRUE( Consumer != nullptr );
    LUMEN_CHECK_TRUE( Consumer->Deps.Optional.Get() == nullptr );
}

} // namespace Lumen
