/**
 * @file LaunchModuleManager.cpp
 * @brief Declarative module graph reconciliation and safe reverse-order teardown.
 */

#include <Launch/ModuleManager.hpp>

#include <Algo/Sort.hpp>
#include <Logging/Logger.hpp>

#include <limits>
#include <utility>

namespace
{
LUMEN_LOG_DEFINE_CATEGORY( LogModuleManager, "ModuleManager" );

constexpr Lumen::USize InvalidIndex = std::numeric_limits<Lumen::USize>::max();

void AddUnique ( Lumen::TVector<Lumen::Launch::FModuleId> &InOutIds, const Lumen::Launch::FModuleId InId ) noexcept
{
    for ( const Lumen::Launch::FModuleId Existing : InOutIds )
    {
        if ( Existing == InId )
        {
            return;
        }
    }
    InOutIds.push_back( InId );
}

[[nodiscard]] Lumen::Bool Provides ( const Lumen::Launch::FModuleDescriptor &InDescriptor,
                                     const Lumen::Launch::FModuleId InServiceId ) noexcept
{
    for ( const Lumen::Launch::FServiceProvider &Provider : InDescriptor.Provides )
    {
        if ( Provider.Id == InServiceId )
        {
            return true;
        }
    }
    return false;
}

[[nodiscard]] Lumen::Bool AddEdge ( Lumen::TVector<Lumen::TVector<Lumen::USize>> &InOutEdges,
                                    Lumen::TVector<Lumen::USize> &InOutDegrees,
                                    const Lumen::USize InFrom,
                                    const Lumen::USize InTo ) noexcept
{
    if ( InFrom == InTo )
    {
        return false;
    }
    for ( const Lumen::USize Existing : InOutEdges[InFrom] )
    {
        if ( Existing == InTo )
        {
            return true;
        }
    }
    InOutEdges[InFrom].push_back( InTo );
    ++InOutDegrees[InTo];
    return true;
}

[[nodiscard]] Lumen::FStringView StateName ( const Lumen::Launch::EModuleState InState ) noexcept
{
    using namespace Lumen::Launch;
    switch ( InState )
    {
    case EModuleState::Unwanted:
        return "Unwanted";
    case EModuleState::Wanted:
        return "Wanted";
    case EModuleState::Blocked:
        return "Blocked";
    case EModuleState::Live:
        return "Live";
    case EModuleState::Failed:
        return "Failed";
    }
    return "Unknown";
}
} // namespace

Lumen::Launch::FModuleManager::FModuleManager ( FModuleManager &&InOther ) noexcept
    : Catalog( std::move( InOther.Catalog ) ), Overrides( std::move( InOther.Overrides ) ),
      Services( std::move( InOther.Services ) ), FixedTickList( std::move( InOther.FixedTickList ) ),
      TickList( std::move( InOther.TickList ) ), Config( InOther.Config ), CommandLine( InOther.CommandLine ),
      Diagnostics( std::move( InOther.Diagnostics ) ), FrameIndex( InOther.FrameIndex ), bDirty( InOther.bDirty ),
      bInitial( InOther.bInitial ), bReconciling( false )
{
    LUMEN_ASSERT( not InOther.bReconciling );
    for ( FNode &Node : Catalog )
    {
        if ( Node.Instance and Node.Descriptor->SetEnvironment != nullptr )
        {
            Node.Descriptor->SetEnvironment( Node.Instance.Get(), Config, CommandLine );
        }
    }
    InOther.Catalog.clear();
    InOther.Services.clear();
    InOther.FixedTickList.clear();
    InOther.TickList.clear();
}

Lumen::Launch::FModuleManager::~FModuleManager () noexcept
{
    Shutdown();
}

Lumen::Launch::TLaunchResult<void> Lumen::Launch::FModuleManager::StartAll ( const FLaunchEngineConfig &InConfig,
                                                                             const FCommandLine &InCommandLine ) noexcept
{
    return StartAll( CollectRegisteredModules(), InConfig, InCommandLine );
}

Lumen::Launch::TLaunchResult<void>
Lumen::Launch::FModuleManager::StartAll ( const TSpan<const FModuleDescriptor *const> InDescriptors,
                                          const FLaunchEngineConfig &InConfig,
                                          const FCommandLine &InCommandLine ) noexcept
{
    return StartRooted( InDescriptors, {}, InConfig, InCommandLine );
}

Lumen::Launch::TLaunchResult<void>
Lumen::Launch::FModuleManager::StartRooted ( const TSpan<const FModuleDescriptor *const> InDescriptors,
                                             const TSpan<const FModuleId> InRoots,
                                             const FLaunchEngineConfig &InConfig,
                                             const FCommandLine &InCommandLine ) noexcept
{
    Shutdown();
    Catalog.clear();
    Overrides.clear();
    Config      = InConfig;
    CommandLine = InCommandLine;
    FrameIndex  = 0ULL;
    Catalog.reserve( InDescriptors.size() );
    for ( const FModuleDescriptor *const Descriptor : InDescriptors )
    {
        if ( Descriptor == nullptr )
        {
            return LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::InvalidConfiguration, "Null module descriptor" );
        }
        FNode Node;
        Node.Descriptor = Descriptor;
        Node.bRequested =
            InRoots.empty() and ( Descriptor->IsEnabled == nullptr or Descriptor->IsEnabled( Config, CommandLine ) );
        for ( const FModuleId Root : InRoots )
        {
            Node.bRequested |= Root == Descriptor->Id;
        }
        Catalog.push_back( std::move( Node ) );
    }
    bInitial = true;
    bDirty   = true;
    return Reconcile();
}

void Lumen::Launch::FModuleManager::RequestLoad ( const FModuleDescriptor &InDescriptor ) noexcept
{
    FNode *Node = FindNode( &InDescriptor );
    if ( Node == nullptr )
    {
        FNode Added;
        Added.Descriptor = &InDescriptor;
        Catalog.push_back( std::move( Added ) );
        Node = &Catalog.back();
    }
    Node->bRequested = true;
    bDirty           = true;
}

void Lumen::Launch::FModuleManager::RequestUnload ( const FModuleId InModuleId ) noexcept
{
    if ( FNode *const Node = FindNode( InModuleId ) )
    {
        Node->bRequested = false;
        bDirty           = true;
    }
}

void Lumen::Launch::FModuleManager::SetProviderOverride ( const FModuleId InServiceId,
                                                          const FModuleDescriptor *const InProvider ) noexcept
{
    if ( InProvider != nullptr and FindNode( InProvider ) == nullptr )
    {
        RequestLoad( *InProvider );
    }
    for ( FOverride &Override : Overrides )
    {
        if ( Override.ServiceId == InServiceId )
        {
            Override.Provider = InProvider;
            bDirty            = true;
            return;
        }
    }
    Overrides.push_back( FOverride{ .ServiceId = InServiceId, .Provider = InProvider } );
    bDirty = true;
}

Lumen::Launch::FModuleManager::FNode *Lumen::Launch::FModuleManager::FindNode ( const FModuleId InModuleId ) noexcept
{
    for ( FNode &Node : Catalog )
    {
        if ( Node.Descriptor->Id == InModuleId )
        {
            return &Node;
        }
    }
    return nullptr;
}

const Lumen::Launch::FModuleManager::FNode *Lumen::Launch::FModuleManager::FindNode ( const FModuleId InModuleId ) const noexcept
{
    for ( const FNode &Node : Catalog )
    {
        if ( Node.Descriptor->Id == InModuleId )
        {
            return &Node;
        }
    }
    return nullptr;
}

Lumen::Launch::FModuleManager::FNode *
Lumen::Launch::FModuleManager::FindNode ( const FModuleDescriptor *const InDescriptor ) noexcept
{
    for ( FNode &Node : Catalog )
    {
        if ( Node.Descriptor == InDescriptor )
        {
            return &Node;
        }
    }
    return nullptr;
}

const Lumen::Launch::FModuleDescriptor *Lumen::Launch::FModuleManager::SelectProvider ( const FModuleId InServiceId,
                                                                                        const TVector<Bool> &InWanted,
                                                                                        const Bool bAllowUnwanted ) const noexcept
{
    for ( const FOverride &Override : Overrides )
    {
        if ( Override.ServiceId == InServiceId and Override.Provider != nullptr and Provides( *Override.Provider, InServiceId ) )
        {
            return Override.Provider;
        }
    }

    const FModuleDescriptor *Best = nullptr;
    for ( USize Index = 0ULL; Index < Catalog.size(); ++Index )
    {
        const FModuleDescriptor *const Candidate = Catalog[Index].Descriptor;
        if ( not Provides( *Candidate, InServiceId ) or ( not bAllowUnwanted and not InWanted[Index] ) )
        {
            continue;
        }
        if ( Best == nullptr or Candidate->SelectionPriority > Best->SelectionPriority or
             ( Candidate->SelectionPriority == Best->SelectionPriority and Candidate->Name < Best->Name ) )
        {
            Best = Candidate;
        }
    }
    return Best;
}

Lumen::Launch::TLaunchResult<void> Lumen::Launch::FModuleManager::Reconcile () noexcept
{
    LUMEN_ASSERT( not bReconciling );
    const UInt64 CurrentFrame = FrameIndex++;
    Bool bDueRetry            = false;
    for ( const FNode &Node : Catalog )
    {
        bDueRetry |= Node.State == EModuleState::Failed and CurrentFrame >= Node.NextRetryFrame;
    }
    if ( not bDirty and not bDueRetry )
    {
        return {};
    }

    bReconciling      = true;
    bDirty            = false;
    const USize Count = Catalog.size();
    for ( USize Left = 0ULL; Left < Count; ++Left )
    {
        for ( USize Right = Left + 1ULL; Right < Count; ++Right )
        {
            for ( const FServiceProvider &LeftProvider : Catalog[Left].Descriptor->Provides )
            {
                for ( const FServiceProvider &RightProvider : Catalog[Right].Descriptor->Provides )
                {
                    if ( LeftProvider.Id == RightProvider.Id and LeftProvider.QualifiedName != RightProvider.QualifiedName )
                    {
                        bReconciling = false;
                        return LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::ConflictingModule,
                                              "Module service type hash collision" );
                    }
                }
            }
        }
    }

    TVector<Bool> Wanted( Count, false );
    for ( USize Index = 0ULL; Index < Count; ++Index )
    {
        Wanted[Index] = Catalog[Index].bRequested;
    }

    for ( USize Step = 0ULL; Step <= Count; ++Step )
    {
        Bool bChanged = false;
        for ( USize Index = 0ULL; Index < Count; ++Index )
        {
            if ( not Wanted[Index] )
            {
                continue;
            }
            const FModuleDescriptor &Descriptor = *Catalog[Index].Descriptor;
            for ( const FModuleDep &Dependency : Descriptor.Requires )
            {
                const FModuleDescriptor *const Provider = SelectProvider( Dependency.Id, Wanted, true );
                if ( Provider != nullptr )
                {
                    FNode *const ProviderNode = FindNode( Provider );
                    if ( ProviderNode != nullptr and not Wanted[static_cast<USize>( ProviderNode - Catalog.data() )] )
                    {
                        Wanted[static_cast<USize>( ProviderNode - Catalog.data() )] = true;
                        bChanged                                                    = true;
                    }
                }
            }
            for ( const FModuleDep &Dependency : Descriptor.OptionalRequires )
            {
                const FModuleDescriptor *const Provider = SelectProvider( Dependency.Id, Wanted, true );
                Bool bOverridden                        = false;
                for ( const FOverride &Override : Overrides )
                {
                    bOverridden |= Override.ServiceId == Dependency.Id and Override.Provider == Provider and Provider != nullptr;
                }
                if ( bOverridden )
                {
                    FNode *const ProviderNode = FindNode( Provider );
                    if ( ProviderNode != nullptr and not Wanted[static_cast<USize>( ProviderNode - Catalog.data() )] )
                    {
                        Wanted[static_cast<USize>( ProviderNode - Catalog.data() )] = true;
                        bChanged                                                    = true;
                    }
                }
            }
            for ( const FModuleDep &Dependency : Descriptor.MultipleRequires )
            {
                for ( USize ProviderIndex = 0ULL; ProviderIndex < Count; ++ProviderIndex )
                {
                    if ( Provides( *Catalog[ProviderIndex].Descriptor, Dependency.Id ) and not Wanted[ProviderIndex] )
                    {
                        Wanted[ProviderIndex] = true;
                        bChanged              = true;
                    }
                }
            }
        }
        if ( not bChanged )
        {
            break;
        }
    }

    TVector<Bool> Blocked( Count, false );
    TVector<TVector<FResolvedService>> NextResolved( Count );
    for ( USize Index = 0ULL; Index < Count; ++Index )
    {
        if ( not Wanted[Index] )
        {
            continue;
        }
        const FModuleDescriptor &Descriptor = *Catalog[Index].Descriptor;
        for ( const FModuleDep &Dependency : Descriptor.Requires )
        {
            const FModuleDescriptor *const Provider = SelectProvider( Dependency.Id, Wanted, true );
            if ( Provider == nullptr )
            {
                Blocked[Index] = true;
            }
            NextResolved[Index].push_back( { Dependency.Id, Provider, true, false } );
        }
        for ( const FModuleDep &Dependency : Descriptor.OptionalRequires )
        {
            NextResolved[Index].push_back( { Dependency.Id, SelectProvider( Dependency.Id, Wanted, false ), false, false } );
        }
        for ( const FModuleDep &Dependency : Descriptor.MultipleRequires )
        {
            for ( USize ProviderIndex = 0ULL; ProviderIndex < Count; ++ProviderIndex )
            {
                if ( Wanted[ProviderIndex] and Provides( *Catalog[ProviderIndex].Descriptor, Dependency.Id ) )
                {
                    NextResolved[Index].push_back( { Dependency.Id, Catalog[ProviderIndex].Descriptor, false, true } );
                }
            }
        }
    }

    TVector<TVector<USize>> Edges( Count );
    TVector<USize> Degrees( Count, 0ULL );
    TVector<USize> Order;
    for ( USize Index = 0ULL; Index < Count; ++Index )
    {
        if ( not Wanted[Index] or Blocked[Index] )
        {
            continue;
        }
        for ( const FResolvedService &Resolved : NextResolved[Index] )
        {
            if ( Resolved.Provider == nullptr )
            {
                continue;
            }
            const FNode *const ProviderNode = FindNode( Resolved.Provider->Id );
            if ( ProviderNode == nullptr )
            {
                continue;
            }
            const USize ProviderIndex = static_cast<USize>( ProviderNode - Catalog.data() );
            if ( not AddEdge( Edges, Degrees, ProviderIndex, Index ) )
            {
                bReconciling = false;
                return LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::CircularDependency,
                                      "Self-referential module dependency" );
            }
        }
        for ( const FModuleDep &Before : Catalog[Index].Descriptor->Before )
        {
            const FModuleDescriptor *const Provider = SelectProvider( Before.Id, Wanted, false );
            if ( Provider != nullptr )
            {
                const FNode *const Target = FindNode( Provider->Id );
                if ( Target != nullptr and not AddEdge( Edges, Degrees, Index, static_cast<USize>( Target - Catalog.data() ) ) )
                {
                    bReconciling = false;
                    return LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::CircularDependency,
                                          "Self-referential module ordering" );
                }
            }
        }
    }

    TVector<Bool> Visited( Count, false );
    TVector<USize> TopologicalPosition( Count, 0ULL );
    for ( USize Step = 0ULL; Step < Count; ++Step )
    {
        USize Best = InvalidIndex;
        for ( USize Candidate = 0ULL; Candidate < Count; ++Candidate )
        {
            if ( not Wanted[Candidate] or Blocked[Candidate] or Visited[Candidate] or Degrees[Candidate] != 0ULL )
            {
                continue;
            }
            if ( Best == InvalidIndex or Catalog[Candidate].Descriptor->LoadPriority < Catalog[Best].Descriptor->LoadPriority or
                 ( Catalog[Candidate].Descriptor->LoadPriority == Catalog[Best].Descriptor->LoadPriority and
                   Catalog[Candidate].Descriptor->Name < Catalog[Best].Descriptor->Name ) )
            {
                Best = Candidate;
            }
        }
        if ( Best == InvalidIndex )
        {
            break;
        }
        Visited[Best]             = true;
        TopologicalPosition[Best] = Order.size();
        Order.push_back( Best );
        for ( const USize Dependent : Edges[Best] )
        {
            --Degrees[Dependent];
        }
    }

    USize WantedCount = 0ULL;
    for ( USize Index = 0ULL; Index < Count; ++Index )
    {
        WantedCount += Wanted[Index] and not Blocked[Index] ? 1ULL : 0ULL;
    }
    if ( Order.size() != WantedCount )
    {
        for ( USize Index = 0ULL; Index < Count; ++Index )
        {
            if ( Wanted[Index] and not Visited[Index] )
            {
                Catalog[Index].State      = EModuleState::Blocked;
                Catalog[Index].Diagnostic = "Circular module dependency";
            }
        }
        bReconciling = false;
        return LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::CircularDependency, "Circular module dependency" );
    }

    TVector<Bool> Condemned( Count, false );
    for ( USize Index = 0ULL; Index < Count; ++Index )
    {
        FNode &Node = Catalog[Index];
        if ( not Node.Instance )
        {
            continue;
        }
        Condemned[Index] = not Wanted[Index] or Blocked[Index];
        for ( const FResolvedService &Old : Node.Resolved )
        {
            if ( not Old.bRequired )
            {
                continue;
            }
            for ( const FResolvedService &Next : NextResolved[Index] )
            {
                if ( Next.bRequired and Next.ServiceId == Old.ServiceId and Next.Provider != Old.Provider )
                {
                    Condemned[Index] = true;
                }
            }
        }
    }
    for ( USize Step = 0ULL; Step < Count; ++Step )
    {
        Bool bChanged = false;
        for ( USize Index = 0ULL; Index < Count; ++Index )
        {
            if ( Condemned[Index] or not Catalog[Index].Instance )
            {
                continue;
            }
            for ( const FResolvedService &Old : Catalog[Index].Resolved )
            {
                if ( not Old.bRequired or Old.Provider == nullptr )
                {
                    continue;
                }
                const FNode *const Provider = FindNode( Old.Provider->Id );
                if ( Provider != nullptr and Condemned[static_cast<USize>( Provider - Catalog.data() )] )
                {
                    Condemned[Index] = true;
                    bChanged         = true;
                }
            }
        }
        if ( not bChanged )
        {
            break;
        }
    }

    TVector<FModuleId> RemovedBindings;
    TVector<FModuleId> AddedBindings;
    for ( USize Index = 0ULL; Index < Count; ++Index )
    {
        if ( Condemned[Index] )
        {
            for ( const FServiceProvider &Provider : Catalog[Index].Descriptor->Provides )
            {
                AddUnique( RemovedBindings, Provider.Id );
            }
        }
        for ( const FResolvedService &Old : Catalog[Index].Resolved )
        {
            for ( const FResolvedService &Next : NextResolved[Index] )
            {
                if ( not Old.bRequired and not Old.bMultiple and Old.ServiceId == Next.ServiceId and
                     Old.Provider != Next.Provider )
                {
                    AddUnique( RemovedBindings, Old.ServiceId );
                }
            }
        }
    }

    FixedTickList.clear();
    TickList.clear();
    for ( USize Index = 0ULL; Index < Count; ++Index )
    {
        if ( Condemned[Index] )
        {
            InvalidateReferences( Catalog[Index] );
        }
    }
    for ( FNode &Node : Catalog )
    {
        if ( Node.Instance and Node.Descriptor->UnbindServices != nullptr )
        {
            Node.Descriptor->UnbindServices( Node.Instance.Get(), RemovedBindings );
        }
    }

    TVector<USize> DestroyOrder;
    for ( USize Index = 0ULL; Index < Count; ++Index )
    {
        if ( Condemned[Index] )
        {
            DestroyOrder.push_back( Index );
        }
    }
    Algo::Sort( DestroyOrder, [this] ( const USize InLeft, const USize InRight ) noexcept
    {
        return Catalog[InLeft].TopoOrder > Catalog[InRight].TopoOrder;
    } );
    for ( const USize Index : DestroyOrder )
    {
        FNode &Node = Catalog[Index];
        DestroyInstance( Node );
        Node.State = Wanted[Index] ? EModuleState::Wanted : EModuleState::Unwanted;
        Node.Resolved.clear();
    }

    TVector<Bool> Created( Count, false );
    RebuildServices( Wanted );
    for ( const USize Index : Order )
    {
        FNode &Node = Catalog[Index];
        if ( Node.Instance )
        {
            continue;
        }
        if ( Node.State == EModuleState::Failed and CurrentFrame < Node.NextRetryFrame )
        {
            continue;
        }

        const FModuleContext Context( Config, CommandLine, Services );
        Bool bMissingProvider = false;
        for ( const FResolvedService &Resolved : NextResolved[Index] )
        {
            if ( Resolved.bRequired and ( Resolved.Provider == nullptr or Context.FindRaw( Resolved.ServiceId ) == nullptr ) )
            {
                bMissingProvider = true;
            }
        }
        if ( bMissingProvider )
        {
            Node.State      = EModuleState::Blocked;
            Node.Diagnostic = "A required service provider is unavailable";
            if ( bInitial )
            {
                Shutdown();
                bReconciling = false;
                bInitial     = false;
                return LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::MissingDependency,
                                      "Required service provider is unavailable" );
            }
            continue;
        }

        FModuleResult Result =
            Node.Descriptor->Create != nullptr
                ? Node.Descriptor->Create( Context )
                : LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::ModuleCreationFailed, "Module factory is null" );
        if ( not Result or not *Result )
        {
            Node.State = EModuleState::Failed;
            ++Node.FailureCount;
            const UInt32 BackoffShift = Node.FailureCount < 6U ? Node.FailureCount : 6U;
            Node.NextRetryFrame       = CurrentFrame + ( 1ULL << BackoffShift );
            Node.Diagnostic =
                Result ? FStringView( "Module factory returned null" ) : Diagnostics->Intern( Result.Error().Message );
            if ( bInitial )
            {
                const FLaunchError Error = Result ? LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::ModuleCreationFailed,
                                                                   "Module factory returned null" )
                                                        .Error()
                                                  : Result.Error();
                Shutdown();
                bReconciling = false;
                bInitial     = false;
                return MakeUnexpected( Error );
            }
            LUMEN_LOG_WARNING( LogModuleManager, "Module '{}' failed to initialize; retry at frame {}.", Node.Descriptor->Name,
                               Node.NextRetryFrame );
            continue;
        }

        Node.Instance     = std::move( *Result );
        Node.State        = EModuleState::Live;
        Node.Diagnostic   = {};
        Node.FailureCount = 0U;
        Node.TopoOrder    = TopologicalPosition[Index];
        Node.Resolved     = NextResolved[Index];
        Created[Index]    = true;
        for ( const FServiceProvider &Provider : Node.Descriptor->Provides )
        {
            AddUnique( AddedBindings, Provider.Id );
        }
        RebuildServices( Wanted );
    }

    for ( USize Index = 0ULL; Index < Count; ++Index )
    {
        FNode &Node = Catalog[Index];
        if ( Node.Instance )
        {
            Node.Resolved  = NextResolved[Index];
            Node.TopoOrder = TopologicalPosition[Index];
            if ( not Created[Index] and Node.Descriptor->BindServices != nullptr )
            {
                const FModuleContext Context( Config, CommandLine, Services );
                Node.Descriptor->BindServices( Node.Instance.Get(), Context, AddedBindings );
            }
        }
        else if ( Wanted[Index] and Node.State != EModuleState::Failed )
        {
            Node.State = Blocked[Index] ? EModuleState::Blocked : EModuleState::Wanted;
        }
    }
    RebuildServices( Wanted );
    RebuildTicks();
    bInitial     = false;
    bReconciling = false;
    return {};
}

void Lumen::Launch::FModuleManager::RebuildServices ( const TVector<Bool> &InWanted ) noexcept
{
    Services.clear();
    TVector<const FNode *> Sorted;
    for ( const FNode &Node : Catalog )
    {
        if ( Node.Instance )
        {
            Sorted.push_back( &Node );
        }
    }
    Algo::Sort( Sorted, [] ( const FNode *const InLeft, const FNode *const InRight ) noexcept
    {
        return InLeft->TopoOrder < InRight->TopoOrder;
    } );
    for ( const FNode *const Node : Sorted )
    {
        for ( const FServiceProvider &Provider : Node->Descriptor->Provides )
        {
            Bool bSelected = Provider.Id == Node->Descriptor->Id;
            if ( not bSelected )
            {
                bSelected = SelectProvider( Provider.Id, InWanted, false ) == Node->Descriptor;
            }
            for ( const FNode &Consumer : Catalog )
            {
                if ( not InWanted[static_cast<USize>( &Consumer - Catalog.data() )] )
                {
                    continue;
                }
                for ( const FModuleDep &Dependency : Consumer.Descriptor->MultipleRequires )
                {
                    bSelected |= Dependency.Id == Provider.Id;
                }
            }
            if ( not bSelected )
            {
                continue;
            }
            for ( const FModuleContext::FServiceEntry &Existing : Services )
            {
                if ( Existing.Id == Provider.Id and Existing.Instance == Provider.Upcast( Node->Instance.Get() ) )
                {
                    bSelected = false;
                }
            }
            if ( bSelected )
            {
                Services.push_back(
                    { Provider.Id, Provider.Name, Provider.QualifiedName, Provider.Upcast( Node->Instance.Get() ) } );
                GetReferenceState( *FindNode( Node->Descriptor ), Provider.Id )->Instance =
                    Provider.Upcast( Node->Instance.Get() );
            }
        }
    }
}

Lumen::TSharedPtr<Lumen::Launch::Internal::FServiceReferenceState>
Lumen::Launch::FModuleManager::GetReferenceState ( FNode &InNode, const FModuleId InServiceId ) noexcept
{
    for ( FReferenceSlot &Reference : InNode.References )
    {
        if ( Reference.ServiceId == InServiceId )
        {
            return Reference.State;
        }
    }
    TSharedRef<Internal::FServiceReferenceState> State = MakeShared<Internal::FServiceReferenceState>();
    InNode.References.push_back( { InServiceId, State } );
    return State;
}

void Lumen::Launch::FModuleManager::InvalidateReferences ( FNode &InNode ) noexcept
{
    for ( FReferenceSlot &Reference : InNode.References )
    {
        Reference.State->Instance = nullptr;
        ++Reference.State->Generation;
    }
}

void Lumen::Launch::FModuleManager::DestroyInstance ( FNode &InNode ) noexcept
{
    if ( InNode.Descriptor->Unbind != nullptr )
    {
        InNode.Descriptor->Unbind( InNode.Instance.Get() );
    }
    if ( InNode.Descriptor->Destroy != nullptr )
    {
        IEngineModule *const Instance = InNode.Instance.Release();
        InNode.Descriptor->Destroy( Instance );
    }
    else
    {
        InNode.Instance.Reset();
    }
}

Lumen::Bool Lumen::Launch::FModuleManager::UnregisterDescriptor ( FModuleDescriptor &InDescriptor ) noexcept
{
    FNode *const Node = FindNode( &InDescriptor );
    if ( Node == nullptr or Node->Instance )
    {
        return false;
    }
    InvalidateReferences( *Node );
    for ( USize Index = 0ULL; Index < Overrides.size(); )
    {
        if ( Overrides[Index].Provider == &InDescriptor )
        {
            Overrides.erase( Overrides.begin() + static_cast<ISize>( Index ) );
        }
        else
        {
            ++Index;
        }
    }
    const USize Index = static_cast<USize>( Node - Catalog.data() );
    Catalog.erase( Catalog.begin() + static_cast<ISize>( Index ) );
    bDirty = true;
    return true;
}

void Lumen::Launch::FModuleManager::RebuildTicks () noexcept
{
    FixedTickList.clear();
    TickList.clear();
    for ( const FNode &Node : Catalog )
    {
        if ( not Node.Instance )
        {
            continue;
        }
        const FModuleDescriptor &Descriptor = *Node.Descriptor;
        const EModuleTraits Traits          = Node.Instance->GetTraits();
        if ( Descriptor.FixedTickThunk != nullptr or HasAnyFlags( Traits, EModuleTraits::FixedTick ) )
        {
            FixedTickList.push_back(
                { Node.Instance.Get(), Descriptor.FixedTickThunk, nullptr, Descriptor.TickPhase, Node.TopoOrder } );
        }
        if ( Descriptor.TickThunk != nullptr or HasAnyFlags( Traits, EModuleTraits::Tick ) )
        {
            TickList.push_back( { Node.Instance.Get(), nullptr, Descriptor.TickThunk, Descriptor.TickPhase, Node.TopoOrder } );
        }
    }
    Algo::Sort( FixedTickList, [] ( const FTickEntry &InLeft, const FTickEntry &InRight ) noexcept
    {
        return InLeft.TopoOrder < InRight.TopoOrder;
    } );
    Algo::Sort( TickList, [] ( const FTickEntry &InLeft, const FTickEntry &InRight ) noexcept
    {
        if ( InLeft.Phase != InRight.Phase )
        {
            return static_cast<UInt8>( InLeft.Phase ) < static_cast<UInt8>( InRight.Phase );
        }
        return InLeft.TopoOrder < InRight.TopoOrder;
    } );
}

void Lumen::Launch::FModuleManager::FixedTick ( const Float64 InDeltaSeconds ) noexcept
{
    for ( const FTickEntry &Entry : FixedTickList )
    {
        if ( Entry.FixedTick != nullptr )
        {
            Entry.FixedTick( Entry.Module, InDeltaSeconds );
        }
        else
        {
            Entry.Module->FixedTick( InDeltaSeconds );
        }
    }
}

void Lumen::Launch::FModuleManager::Tick ( const Float64 InDeltaSeconds, const Float64 InAlpha ) noexcept
{
    for ( const FTickEntry &Entry : TickList )
    {
        if ( Entry.Tick != nullptr )
        {
            Entry.Tick( Entry.Module, InDeltaSeconds, InAlpha );
        }
        else
        {
            Entry.Module->Tick( InDeltaSeconds, InAlpha );
        }
    }
}

void Lumen::Launch::FModuleManager::Shutdown () noexcept
{
    FixedTickList.clear();
    TickList.clear();
    Services.clear();
    TVector<USize> Order;
    for ( USize Index = 0ULL; Index < Catalog.size(); ++Index )
    {
        if ( Catalog[Index].Instance )
        {
            Order.push_back( Index );
        }
        InvalidateReferences( Catalog[Index] );
    }
    Algo::Sort( Order, [this] ( const USize InLeft, const USize InRight ) noexcept
    {
        return Catalog[InLeft].TopoOrder > Catalog[InRight].TopoOrder;
    } );
    for ( const USize Index : Order )
    {
        FNode &Node = Catalog[Index];
        DestroyInstance( Node );
        Node.State = EModuleState::Unwanted;
        Node.Resolved.clear();
    }
}

Lumen::USize Lumen::Launch::FModuleManager::Num () const noexcept
{
    USize Count = 0ULL;
    for ( const FNode &Node : Catalog )
    {
        Count += Node.Instance ? 1ULL : 0ULL;
    }
    return Count;
}

Lumen::TOptional<Lumen::Launch::FModuleStatus>
Lumen::Launch::FModuleManager::GetStatus ( const FModuleId InModuleId ) const noexcept
{
    const FNode *const Node = FindNode( InModuleId );
    if ( Node == nullptr )
    {
        return {};
    }
    return TOptional<FModuleStatus>(
        FModuleStatus{ Node->Descriptor, Node->State, Node->Diagnostic, Node->FailureCount, Node->NextRetryFrame } );
}

Lumen::Bool Lumen::Launch::FModuleManager::IsDirty () const noexcept
{
    return bDirty;
}

void *Lumen::Launch::FModuleManager::FindServiceRaw ( const FModuleId InServiceId ) const noexcept
{
    for ( const FModuleContext::FServiceEntry &Entry : Services )
    {
        if ( Entry.Id == InServiceId )
        {
            return Entry.Instance;
        }
    }
    return nullptr;
}

Lumen::FString Lumen::Launch::FModuleManager::DumpDOT () const noexcept
{
    FString Result = "digraph Lumen {\n";
    for ( const FNode &Node : Catalog )
    {
        Result += "  \"";
        Result += Node.Descriptor->Name;
        Result += "\" [label=\"";
        Result += Node.Descriptor->Name;
        Result += "\\n";
        Result += StateName( Node.State );
        Result += "\"];\n";
        for ( const FResolvedService &Resolved : Node.Resolved )
        {
            if ( Resolved.Provider != nullptr )
            {
                Result += "  \"";
                Result += Resolved.Provider->Name;
                Result += "\" -> \"";
                Result += Node.Descriptor->Name;
                Result += "\";\n";
            }
        }
    }
    Result += "}\n";
    return Result;
}
