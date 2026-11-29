/**
 * @file ModuleManager.hpp
 * @brief Declarative runtime module graph and safe-point reconciliation.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <Engine/LaunchEngineModule.hpp>
#include <Plugins/StableStringArena.hpp>
#include <String/String.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{
namespace Launch
{

    /**
     * @enum EModuleState
     * @brief Observable lifecycle state of one catalog node.
     */
    enum class EModuleState : UInt8
    {
        Unwanted,
        Wanted,
        Blocked,
        Live,
        Failed,
    };

    /**
     * @struct FModuleStatus
     * @brief Stable diagnostic snapshot for tooling.
     */
    struct LAUNCH_EXPORT FModuleStatus
    {
        const FModuleDescriptor *Descriptor = nullptr;
        EModuleState State                  = EModuleState::Unwanted;
        FStringView Diagnostic;
        UInt32 FailureCount   = 0U;
        UInt64 NextRetryFrame = 0ULL;
    };

    /**
     * @class FModuleManager
     * @brief Owns a static catalog and applies load/unload/provider changes at a safe point.
     */
    class LAUNCH_EXPORT FModuleManager final : public FNonCopyable
    {
    public:

        FModuleManager () noexcept = default;
        FModuleManager ( FModuleManager &&InOther ) noexcept;
        FModuleManager &operator=( FModuleManager && ) = delete;
        ~FModuleManager () noexcept;

    public:

        [[nodiscard]] TLaunchResult<void> StartAll ( const FLaunchEngineConfig &InConfig,
                                                     const FCommandLine &InCommandLine = {} ) noexcept;
        [[nodiscard]] TLaunchResult<void> StartAll ( TSpan<const FModuleDescriptor *const> InDescriptors,
                                                     const FLaunchEngineConfig &InConfig,
                                                     const FCommandLine &InCommandLine = {} ) noexcept;
        [[nodiscard]] TLaunchResult<void> StartRooted ( TSpan<const FModuleDescriptor *const> InDescriptors,
                                                        TSpan<const FModuleId> InRoots,
                                                        const FLaunchEngineConfig &InConfig,
                                                        const FCommandLine &InCommandLine = {} ) noexcept;
        void RequestLoad ( const FModuleDescriptor &InDescriptor ) noexcept;
        void RequestUnload ( FModuleId InModuleId ) noexcept;
        void SetProviderOverride ( FModuleId InServiceId, const FModuleDescriptor *InProvider ) noexcept;
        [[nodiscard]] Bool UnregisterDescriptor ( FModuleDescriptor &InDescriptor ) noexcept;

        /** @brief Applies queued changes and due retries. Must run before input and fixed ticks. */
        [[nodiscard]] TLaunchResult<void> Reconcile () noexcept;
        void Shutdown () noexcept;

        void FixedTick ( Float64 InFixedDeltaSeconds ) noexcept;
        void Tick ( Float64 InDeltaSeconds, Float64 InAlpha ) noexcept;

        [[nodiscard]] USize Num () const noexcept;
        [[nodiscard]] TOptional<FModuleStatus> GetStatus ( FModuleId InModuleId ) const noexcept;
        [[nodiscard]] FString DumpDOT () const noexcept;
        [[nodiscard]] Bool IsDirty () const noexcept;
        [[nodiscard]] void *FindServiceRaw ( FModuleId InServiceId ) const noexcept;

        template <typename TService> [[nodiscard]] TService *FindService () const noexcept;
        template <typename TService> [[nodiscard]] TServiceRef<TService> GetServiceRef () noexcept;
        template <typename TService> void SetProviderOverride ( const FModuleDescriptor *InProvider ) noexcept;

    private:

        struct FResolvedService
        {
            FModuleId ServiceId               = 0ULL;
            const FModuleDescriptor *Provider = nullptr;
            Bool bRequired                    = false;
            Bool bMultiple                    = false;
        };

        struct FReferenceSlot
        {
            FModuleId ServiceId = 0ULL;
            TSharedPtr<Internal::FServiceReferenceState> State;
        };

        struct FNode
        {
            const FModuleDescriptor *Descriptor = nullptr;
            TUniquePtr<IEngineModule> Instance;
            TVector<FResolvedService> Resolved;
            TVector<FReferenceSlot> References;
            EModuleState State = EModuleState::Unwanted;
            FStringView Diagnostic;
            UInt32 FailureCount   = 0U;
            UInt64 NextRetryFrame = 0ULL;
            USize TopoOrder       = 0ULL;
            Bool bRequested       = false;
        };

        struct FOverride
        {
            FModuleId ServiceId               = 0ULL;
            const FModuleDescriptor *Provider = nullptr;
        };

        struct FTickEntry
        {
            IEngineModule *Module                                        = nullptr;
            void ( *FixedTick )( IEngineModule *, Float64 ) noexcept     = nullptr;
            void ( *Tick )( IEngineModule *, Float64, Float64 ) noexcept = nullptr;
            ETickPhase Phase                                             = ETickPhase::Update;
            USize TopoOrder                                              = 0ULL;
        };

        [[nodiscard]] FNode *FindNode ( FModuleId InModuleId ) noexcept;
        [[nodiscard]] const FNode *FindNode ( FModuleId InModuleId ) const noexcept;
        [[nodiscard]] FNode *FindNode ( const FModuleDescriptor *InDescriptor ) noexcept;
        [[nodiscard]] const FModuleDescriptor *
        SelectProvider ( FModuleId InServiceId, const TVector<Bool> &InWanted, Bool bAllowUnwanted ) const noexcept;
        [[nodiscard]] TSharedPtr<Internal::FServiceReferenceState> GetReferenceState ( FNode &InNode,
                                                                                       FModuleId InServiceId ) noexcept;
        void RebuildServices ( const TVector<Bool> &InWanted ) noexcept;
        void RebuildTicks () noexcept;
        void InvalidateReferences ( FNode &InNode ) noexcept;
        void DestroyInstance ( FNode &InNode ) noexcept;

    private:

        TVector<FNode> Catalog;
        TVector<FOverride> Overrides;
        TVector<FModuleContext::FServiceEntry> Services;
        TVector<FTickEntry> FixedTickList;
        TVector<FTickEntry> TickList;
        FLaunchEngineConfig Config;
        FCommandLine CommandLine;
        TUniquePtr<FStableStringArena> Diagnostics = MakeUnique<FStableStringArena>();
        UInt64 FrameIndex                          = 0ULL;
        Bool bDirty                                = false;
        Bool bInitial                              = false;
        Bool bReconciling                          = false;
    };

} // namespace Launch
} // namespace Lumen

#include "Inline/ModuleManager.inl"
