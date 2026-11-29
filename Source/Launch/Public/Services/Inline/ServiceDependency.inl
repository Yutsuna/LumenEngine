/**
 * @file ServiceDependency.inl
 * @brief Template implementation of typed service dependencies.
 */

#pragma once

#include <Services/ServiceDependency.hpp>

#include <Core/CoreDefinitions.hpp>

namespace Lumen
{
namespace Launch
{

    template <typename T> T &TRequiredService<T>::Get () const noexcept
    {
        LUMEN_ASSERT( Instance != nullptr );
        return *Instance;
    }

    template <typename T> T *TRequiredService<T>::operator->() const noexcept
    {
        LUMEN_ASSERT( Instance != nullptr );
        return Instance;
    }

    template <typename T> T &TRequiredService<T>::operator*() const noexcept
    {
        return Get();
    }

    template <typename T> T *TOptionalService<T>::Get () const noexcept
    {
        return Instance;
    }

    template <typename T> TSpan<T *const> TServiceSet<T>::Get () const noexcept
    {
        return TSpan<T *const>( Instances.data(), Instances.size() );
    }

    template <typename T> USize TServiceSet<T>::Num () const noexcept
    {
        return Instances.size();
    }

    template <typename T> T *TServiceRef<T>::Get () const noexcept
    {
        return State.IsValid() ? static_cast<T *>( State->Instance ) : nullptr;
    }

    template <typename T> UInt64 TServiceRef<T>::GetGeneration () const noexcept
    {
        return State.IsValid() ? State->Generation : 0ULL;
    }

    template <typename T> void TServiceRef<T>::Reset () noexcept
    {
        State.Reset();
    }

    template <typename T>
    TServiceRef<T>::TServiceRef ( TSharedPtr<Internal::FServiceReferenceState> InState ) noexcept : State( std::move( InState ) )
    {
    }

} // namespace Launch
} // namespace Lumen
