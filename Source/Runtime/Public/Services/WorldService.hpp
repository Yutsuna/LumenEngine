/**
 * @file WorldService.hpp
 * @brief Owning world handles and centralized world creation.
 */

#pragma once

#include <Core/NonCopyable.hpp>
#include <Memory/SharedPtr.hpp>
#include <RuntimeExport.hpp>
#include <Templates/Expected.hpp>
#include <World/World.hpp>

namespace Lumen
{

namespace Launch
{

    class FLaunchWorldModule;
    class FLaunchRendererModule;

    namespace Internal
    {
        struct FWorldLease;
    }

    /**
     * @enum EWorldPostError
     * @brief Failures accepted while journaling an external world message.
     */
    enum class EWorldPostError : UInt8
    {
        InvalidHandle,
        CapacityExceeded,
        FrameOrderViolation,
    };

    /**
     * @class FWorldHandle
     * @brief Removes a world from ticking on reset while renderer leases may retain its snapshots.
     */
    class RUNTIME_EXPORT FWorldHandle final : public FNonCopyable
    {
    public:

        FWorldHandle () noexcept = default;
        FWorldHandle ( FWorldHandle &&InOther ) noexcept;
        FWorldHandle &operator=( FWorldHandle &&InOther ) noexcept;
        ~FWorldHandle () noexcept;

    public:

        void Reset () noexcept;
        [[nodiscard]] Bool IsValid () const noexcept;
        [[nodiscard]] FWorld *Get () const noexcept;
        [[nodiscard]] UInt64 GetLastCompletedFrame () const noexcept;
        [[nodiscard]] FWorldIngressJournal *GetJournal () const noexcept;
        [[nodiscard]] TExpected<void, EWorldPostError> Post ( ActorID InTarget, const FMessage &InMessage ) noexcept;

    private:

        explicit FWorldHandle ( TSharedPtr<Internal::FWorldLease> InLease ) noexcept;
        [[nodiscard]] const TSharedPtr<Internal::FWorldLease> &GetLease () const noexcept;

    private:

        TSharedPtr<Internal::FWorldLease> Lease;

        friend class FLaunchWorldModule;
        friend class FLaunchRendererModule;
    };

    /**
     * @class IWorldService
     * @brief Creates worlds; the provider ticks all live handles in stable creation order.
     */
    class RUNTIME_EXPORT IWorldService
    {
    public:

        virtual ~IWorldService () noexcept                                                                  = default;
        [[nodiscard]] virtual TLaunchResult<FWorldHandle> CreateWorld ( const FWorldDesc &InDesc ) noexcept = 0;
    };

} // namespace Launch

} // namespace Lumen
