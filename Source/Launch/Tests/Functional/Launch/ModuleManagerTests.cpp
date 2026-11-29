/**
 * @file ModuleManagerTests.cpp
 * @brief Runtime graph reconciliation, provider swaps and safe-point tests.
 */

#include <Launch/ModuleManager.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{
    class IManagerService
    {
    public:

        virtual ~IManagerService () noexcept                   = default;
        [[nodiscard]] virtual Bool IsAlive () const noexcept   = 0;
        [[nodiscard]] virtual Int32 GetValue () const noexcept = 0;
    };

    class FPassiveConsumer;
    FPassiveConsumer *GPassive           = nullptr;
    Bool GPassivePurgedBeforeDestruction = false;
    [[nodiscard]] Bool IsPassiveCleared () noexcept;

    class FProviderA final : public Launch::TModule<FProviderA>, public IManagerService
    {
    public:

        using FProvides = Launch::TModuleList<IManagerService>;
        ~FProviderA () noexcept override
        {
            GPassivePurgedBeforeDestruction = IsPassiveCleared();
        }
        [[nodiscard]] Bool IsAlive () const noexcept override
        {
            return true;
        }
        [[nodiscard]] Int32 GetValue () const noexcept override
        {
            return 1;
        }
    };

    class FProviderB final : public Launch::TModule<FProviderB>, public IManagerService
    {
    public:

        using FProvides = Launch::TModuleList<IManagerService>;
        [[nodiscard]] Bool IsAlive () const noexcept override
        {
            return true;
        }
        [[nodiscard]] Int32 GetValue () const noexcept override
        {
            return 2;
        }
    };

    class FRequiredConsumer final : public Launch::TModule<FRequiredConsumer>
    {
    public:

        struct FDependencies
        {
            Launch::TRequiredService<IManagerService> Service;
        };
        FDependencies Deps;

        FRequiredConsumer () noexcept
        {
            ++LiveCount;
            InstanceId = ++NextInstanceId;
        }
        ~FRequiredConsumer () noexcept override
        {
            --LiveCount;
        }

        static inline UInt32 LiveCount      = 0U;
        static inline UInt32 NextInstanceId = 0U;
        UInt32 InstanceId                   = 0U;
    };

    class FObservedConsumer final : public Launch::TModule<FObservedConsumer>
    {
    public:

        struct FDependencies
        {
            Launch::TObservedService<IManagerService> Service;
        };
        FDependencies Deps;

        void OnBound ( IManagerService &InService ) noexcept
        {
            ++BoundCount;
            LastValue = InService.GetValue();
        }
        void OnUnbound ( IManagerService &InService ) noexcept
        {
            ++UnboundCount;
            AliveAtUnbound = InService.IsAlive();
        }

        static inline UInt32 BoundCount   = 0U;
        static inline UInt32 UnboundCount = 0U;
        static inline Int32 LastValue     = 0;
        static inline Bool AliveAtUnbound = false;
    };

    class FPassiveConsumer final : public Launch::TModule<FPassiveConsumer>
    {
    public:

        struct FDependencies
        {
            Launch::TOptionalService<IManagerService> Service;
        };
        FDependencies Deps;

        FPassiveConsumer () noexcept
        {
            GPassive = this;
        }
        ~FPassiveConsumer () noexcept override
        {
            if ( GPassive == this )
            {
                GPassive = nullptr;
            }
        }
        [[nodiscard]] Bool IsCleared () const noexcept
        {
            return Deps.Service.Get() == nullptr;
        }
    };

    class FIndependentModule final : public Launch::TModule<FIndependentModule>
    {
    public:

        ~FIndependentModule () noexcept override
        {
            ++DestructionCount;
        }
        static inline UInt32 DestructionCount = 0U;
    };

    Bool IsPassiveCleared () noexcept
    {
        return GPassive == nullptr or GPassive->IsCleared();
    }

    class FFailingModule final : public Launch::TModule<FFailingModule>
    {
    public:

        [[nodiscard]] Launch::TLaunchResult<void> Initialize () noexcept
        {
            ++Attempts;
            return Launch::LaunchFailure( Launch::ELaunchStage::Init, Launch::ELaunchErrorCode::ModuleCreationFailed,
                                          "Intentional retry failure" );
        }
        static inline UInt32 Attempts = 0U;
    };

    class FDeferredTickModule final : public Launch::TModule<FDeferredTickModule>
    {
    public:

        void Tick ( Float64, Float64 ) noexcept override
        {
            Manager->RequestUnload( Target );
            bAliveDuringTick = Manager->FindService<FProviderA>() != nullptr;
        }
        static inline Launch::FModuleManager *Manager = nullptr;
        static inline Launch::FModuleId Target        = 0ULL;
        static inline Bool bAliveDuringTick           = false;
    };

    using FDescriptorArray = TArray<const Launch::FModuleDescriptor *, 6ULL>;

    [[nodiscard]] FDescriptorArray ManagerDescriptors () noexcept
    {
        return { &Launch::Internal::TModuleStorage<FProviderA>::Descriptor,
                 &Launch::Internal::TModuleStorage<FProviderB>::Descriptor,
                 &Launch::Internal::TModuleStorage<FRequiredConsumer>::Descriptor,
                 &Launch::Internal::TModuleStorage<FObservedConsumer>::Descriptor,
                 &Launch::Internal::TModuleStorage<FPassiveConsumer>::Descriptor,
                 &Launch::Internal::TModuleStorage<FIndependentModule>::Descriptor };
    }

    void ResetObservations () noexcept
    {
        FObservedConsumer::BoundCount        = 0U;
        FObservedConsumer::UnboundCount      = 0U;
        FObservedConsumer::AliveAtUnbound    = false;
        FIndependentModule::DestructionCount = 0U;
        GPassivePurgedBeforeDestruction      = false;
    }
} // namespace

LUMEN_TEST( FModuleManager_Reconcile, PreservesIndependentBranchesAndUnbindsBeforeDestruction )
{
    ResetObservations();
    const FDescriptorArray Descriptors  = ManagerDescriptors();
    constexpr Launch::FModuleId Roots[] = {
        Launch::Internal::ModuleIdOf<FRequiredConsumer>(),
        Launch::Internal::ModuleIdOf<FObservedConsumer>(),
        Launch::Internal::ModuleIdOf<FPassiveConsumer>(),
        Launch::Internal::ModuleIdOf<FIndependentModule>(),
    };
    Launch::FModuleManager Manager;
    const auto Started = Manager.StartRooted( Descriptors, Roots, Launch::FLaunchEngineConfig{} );
    LUMEN_CHECK_HAS_VALUE( Started );
    LUMEN_CHECK_EQ( Manager.Num(), 5ULL );
    LUMEN_CHECK_EQ( FObservedConsumer::BoundCount, 1U );

    auto *const Independent               = Manager.FindService<FIndependentModule>();
    auto Reference                        = Manager.GetServiceRef<IManagerService>();
    const UInt64 InitialGeneration        = Reference.GetGeneration();
    IManagerService *const InitialService = Reference.Get();
    LUMEN_CHECK_TRUE( InitialService != nullptr );
    if ( InitialService != nullptr )
    {
        LUMEN_CHECK_EQ( InitialService->GetValue(), 1 );
    }
    LUMEN_CHECK_HAS_VALUE( Manager.Reconcile() );
    LUMEN_CHECK_TRUE( Manager.FindService<FIndependentModule>() == Independent );
    LUMEN_CHECK_EQ( FIndependentModule::DestructionCount, 0U );

    Manager.RequestUnload( Launch::Internal::ModuleIdOf<FRequiredConsumer>() );
    LUMEN_CHECK_HAS_VALUE( Manager.Reconcile() );
    LUMEN_CHECK_EQ( FRequiredConsumer::LiveCount, 0U );
    LUMEN_CHECK_EQ( FObservedConsumer::UnboundCount, 1U );
    LUMEN_CHECK_TRUE( FObservedConsumer::AliveAtUnbound );
    LUMEN_CHECK_TRUE( GPassivePurgedBeforeDestruction );
    LUMEN_CHECK_TRUE( Reference.Get() == nullptr );
    LUMEN_CHECK_TRUE( Reference.GetGeneration() > InitialGeneration );
    LUMEN_CHECK_TRUE( Manager.FindService<FIndependentModule>() == Independent );
    LUMEN_CHECK_EQ( FIndependentModule::DestructionCount, 0U );

    Manager.RequestLoad( Launch::Internal::TModuleStorage<FRequiredConsumer>::Descriptor );
    LUMEN_CHECK_HAS_VALUE( Manager.Reconcile() );
    LUMEN_CHECK_EQ( FRequiredConsumer::LiveCount, 1U );
    LUMEN_CHECK_EQ( FObservedConsumer::BoundCount, 2U );
    LUMEN_CHECK_EQ( FObservedConsumer::UnboundCount, 1U );
    LUMEN_CHECK_TRUE( Manager.FindService<IManagerService>() != nullptr );
}

LUMEN_TEST( FModuleManager_ProviderOverride, RecreatesRequiredDependentsAndNotifiesOnce )
{
    ResetObservations();
    const FDescriptorArray Descriptors  = ManagerDescriptors();
    constexpr Launch::FModuleId Roots[] = {
        Launch::Internal::ModuleIdOf<FRequiredConsumer>(),
        Launch::Internal::ModuleIdOf<FObservedConsumer>(),
        Launch::Internal::ModuleIdOf<FPassiveConsumer>(),
        Launch::Internal::ModuleIdOf<FIndependentModule>(),
    };
    Launch::FModuleManager Manager;
    LUMEN_CHECK_HAS_VALUE( Manager.StartRooted( Descriptors, Roots, Launch::FLaunchEngineConfig{} ) );
    auto *const OldConsumer    = Manager.FindService<FRequiredConsumer>();
    const UInt32 OldInstanceId = OldConsumer->InstanceId;
    auto *const Independent    = Manager.FindService<FIndependentModule>();

    Manager.SetProviderOverride<IManagerService>( &Launch::Internal::TModuleStorage<FProviderB>::Descriptor );
    LUMEN_CHECK_HAS_VALUE( Manager.Reconcile() );

    auto *const NewConsumer = Manager.FindService<FRequiredConsumer>();
    LUMEN_CHECK_TRUE( NewConsumer != nullptr );
    LUMEN_CHECK_NOT_EQ( NewConsumer->InstanceId, OldInstanceId );
    LUMEN_CHECK_TRUE( Manager.FindService<FIndependentModule>() == Independent );
    LUMEN_CHECK_EQ( Manager.FindService<IManagerService>()->GetValue(), 2 );
    LUMEN_CHECK_EQ( FObservedConsumer::UnboundCount, 1U );
    LUMEN_CHECK_EQ( FObservedConsumer::BoundCount, 2U );
    LUMEN_CHECK_EQ( FObservedConsumer::LastValue, 2 );
    LUMEN_CHECK_TRUE( FObservedConsumer::AliveAtUnbound );
    LUMEN_CHECK_TRUE( GPassivePurgedBeforeDestruction );
    LUMEN_CHECK_EQ( FIndependentModule::DestructionCount, 0U );

    const FString Graph = Manager.DumpDOT();
    LUMEN_CHECK_TRUE( Graph.find( "FProviderB" ) != FString::npos );
    LUMEN_CHECK_TRUE( Graph.find( "Live" ) != FString::npos );
}

LUMEN_TEST( FModuleManager_Failed, UsesDeterministicBackoff )
{
    static constexpr const Launch::FModuleDescriptor *Descriptors[] = {
        &Launch::Internal::TModuleStorage<FIndependentModule>::Descriptor,
        &Launch::Internal::TModuleStorage<FFailingModule>::Descriptor,
    };
    constexpr Launch::FModuleId Roots[] = { Launch::Internal::ModuleIdOf<FIndependentModule>() };
    FFailingModule::Attempts            = 0U;
    Launch::FModuleManager Manager;
    LUMEN_CHECK_HAS_VALUE( Manager.StartRooted( Descriptors, Roots, Launch::FLaunchEngineConfig{} ) );
    Manager.RequestLoad( Launch::Internal::TModuleStorage<FFailingModule>::Descriptor );

    LUMEN_CHECK_HAS_VALUE( Manager.Reconcile() );
    LUMEN_CHECK_EQ( FFailingModule::Attempts, 1U );
    const auto Failed = Manager.GetStatus( Launch::Internal::ModuleIdOf<FFailingModule>() );
    LUMEN_CHECK_TRUE( Failed.HasValue() );
    LUMEN_CHECK_EQ( Failed->State, Launch::EModuleState::Failed );
    const UInt64 RetryFrame = Failed->NextRetryFrame;

    LUMEN_CHECK_HAS_VALUE( Manager.Reconcile() );
    LUMEN_CHECK_EQ( FFailingModule::Attempts, 1U );
    LUMEN_CHECK_HAS_VALUE( Manager.Reconcile() );
    LUMEN_CHECK_EQ( FFailingModule::Attempts, 2U );
    LUMEN_CHECK_TRUE( RetryFrame > 0ULL );
    LUMEN_CHECK_EQ( Manager.Num(), 1ULL );
}

LUMEN_TEST( FModuleManager_Tick, DefersUnloadToNextSafePoint )
{
    static constexpr const Launch::FModuleDescriptor *Descriptors[] = {
        &Launch::Internal::TModuleStorage<FProviderA>::Descriptor,
        &Launch::Internal::TModuleStorage<FDeferredTickModule>::Descriptor,
    };
    constexpr Launch::FModuleId Roots[] = {
        Launch::Internal::ModuleIdOf<FProviderA>(),
        Launch::Internal::ModuleIdOf<FDeferredTickModule>(),
    };
    Launch::FModuleManager Manager;
    FDeferredTickModule::Manager = &Manager;
    FDeferredTickModule::Target  = Launch::Internal::ModuleIdOf<FProviderA>();
    LUMEN_CHECK_HAS_VALUE( Manager.StartRooted( Descriptors, Roots, Launch::FLaunchEngineConfig{} ) );

    Manager.Tick( 0.0, 0.0 );
    LUMEN_CHECK_TRUE( Manager.IsDirty() );
    LUMEN_CHECK_TRUE( FDeferredTickModule::bAliveDuringTick );
    LUMEN_CHECK_TRUE( Manager.FindService<FProviderA>() != nullptr );
    LUMEN_CHECK_HAS_VALUE( Manager.Reconcile() );
    LUMEN_CHECK_TRUE( Manager.FindService<FProviderA>() == nullptr );
}

LUMEN_TEST( FModuleManager_StartRooted, RejectsCyclesBeforeCreatingModules )
{
    static constexpr Launch::FServiceProvider ServiceA{ 1001ULL, "CycleA", "CycleA", nullptr };
    static constexpr Launch::FServiceProvider ServiceB{ 1002ULL, "CycleB", "CycleB", nullptr };
    static constexpr Launch::FModuleDep RequireB{ 1002ULL, "CycleB", "CycleB" };
    static constexpr Launch::FModuleDep RequireA{ 1001ULL, "CycleA", "CycleA" };
    static constexpr Launch::FModuleDescriptor A{ .Id               = 1001ULL,
                                                  .Name             = "CycleA",
                                                  .QualifiedName    = "CycleA",
                                                  .Provides         = { &ServiceA, 1ULL },
                                                  .Requires         = { &RequireB, 1ULL },
                                                  .OptionalRequires = {},
                                                  .MultipleRequires = {},
                                                  .Before           = {},
                                                  .CliOptions       = {} };
    static constexpr Launch::FModuleDescriptor B{ .Id               = 1002ULL,
                                                  .Name             = "CycleB",
                                                  .QualifiedName    = "CycleB",
                                                  .Provides         = { &ServiceB, 1ULL },
                                                  .Requires         = { &RequireA, 1ULL },
                                                  .OptionalRequires = {},
                                                  .MultipleRequires = {},
                                                  .Before           = {},
                                                  .CliOptions       = {} };
    static constexpr const Launch::FModuleDescriptor *Descriptors[] = { &A, &B };
    Launch::FModuleManager Manager;
    const auto Started = Manager.StartRooted( Descriptors, {}, Launch::FLaunchEngineConfig{} );

    LUMEN_CHECK_HAS_ERROR( Started );
    LUMEN_CHECK_EQ( Started.Error().Code, Launch::ELaunchErrorCode::CircularDependency );
    LUMEN_CHECK_EQ( Manager.Num(), 0ULL );
}

} // namespace Lumen
