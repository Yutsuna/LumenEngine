/**
 * @file ServiceDependency.hpp
 * @brief Typed service slots declared by modules in their aggregate FDependencies.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{
namespace Launch
{

    namespace Internal
    {
        struct FDependencyAccess;
    }

    template <typename T> class TRequiredService;
    template <typename T> class TOptionalService;
    template <typename T> class TObservedService;
    template <typename T> class TServiceSet;

    enum class EServiceDependencyKind : UInt8
    {
        None,
        Required,
        Optional,
        Observed,
        Multiple,
    };

    template <typename T> struct TServiceDependencyTraits
    {
        static constexpr EServiceDependencyKind Kind = EServiceDependencyKind::None;
    };

    template <typename T> struct TServiceDependencyTraits<TRequiredService<T>>
    {
        using FService                               = T;
        static constexpr EServiceDependencyKind Kind = EServiceDependencyKind::Required;
    };

    template <typename T> struct TServiceDependencyTraits<TOptionalService<T>>
    {
        using FService                               = T;
        static constexpr EServiceDependencyKind Kind = EServiceDependencyKind::Optional;
    };

    template <typename T> struct TServiceDependencyTraits<TObservedService<T>>
    {
        using FService                               = T;
        static constexpr EServiceDependencyKind Kind = EServiceDependencyKind::Observed;
    };

    template <typename T> struct TServiceDependencyTraits<TServiceSet<T>>
    {
        using FService                               = T;
        static constexpr EServiceDependencyKind Kind = EServiceDependencyKind::Multiple;
    };

    /**
     * @class TRequiredService
     * @brief Non-null service reference whose provider outlives the dependent module.
     */
    template <typename T> class TRequiredService final
    {
    public:

        [[nodiscard]] T &Get () const noexcept;
        [[nodiscard]] T *operator->() const noexcept;
        [[nodiscard]] T &operator*() const noexcept;

    private:

        T *Instance = nullptr;

        friend struct Internal::FDependencyAccess;
    };

    /**
     * @class TOptionalService
     * @brief Passively observed nullable service reference, patched at safe points.
     */
    template <typename T> class TOptionalService final
    {
    public:

        [[nodiscard]] T *Get () const noexcept;

    private:

        T *Instance = nullptr;

        friend struct Internal::FDependencyAccess;
    };

    /**
     * @class TObservedService
     * @brief Service received only through OnBound/OnUnbound callbacks.
     */
    template <typename T> class TObservedService final
    {
    private:

        T *Instance = nullptr;
        Bool bBound = false;

        friend struct Internal::FDependencyAccess;
    };

    /**
     * @class TServiceSet
     * @brief Deterministically ordered cache of all providers for one service.
     */
    template <typename T> class TServiceSet final
    {
    public:

        [[nodiscard]] TSpan<T *const> Get () const noexcept;
        [[nodiscard]] USize Num () const noexcept;

    private:

        TVector<T *> Instances;

        friend struct Internal::FDependencyAccess;
    };

    namespace Internal
    {
        struct FServiceReferenceState
        {
            void *Instance    = nullptr;
            UInt64 Generation = 0ULL;
        };
    } // namespace Internal

    /**
     * @class TServiceRef
     * @brief Out-of-graph reference invalidated when its provider is removed.
     */
    template <typename T> class TServiceRef final
    {
    public:

        TServiceRef () noexcept = default;
        [[nodiscard]] T *Get () const noexcept;
        [[nodiscard]] UInt64 GetGeneration () const noexcept;
        void Reset () noexcept;

    private:

        explicit TServiceRef ( TSharedPtr<Internal::FServiceReferenceState> InState ) noexcept;

    private:

        TSharedPtr<Internal::FServiceReferenceState> State;

        friend class FModuleManager;
    };

} // namespace Launch
} // namespace Lumen

#include "Inline/ServiceDependency.inl"
