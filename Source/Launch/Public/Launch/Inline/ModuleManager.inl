/**
 * @file ModuleManager.inl
 * @brief Typed service access for the runtime module manager.
 */

#pragma once

#include <Launch/ModuleManager.hpp>

namespace Lumen
{
namespace Launch
{

    template <typename TService> TService *FModuleManager::FindService () const noexcept
    {
        return static_cast<TService *>( FindServiceRaw( Internal::ModuleIdOf<TService>() ) );
    }

    template <typename TService> TServiceRef<TService> FModuleManager::GetServiceRef () noexcept
    {
        const FModuleId ServiceId = Internal::ModuleIdOf<TService>();
        TVector<Bool> Wanted( Catalog.size(), false );
        const FModuleDescriptor *Provider = SelectProvider( ServiceId, Wanted, true );
        if ( Provider == nullptr )
        {
            return {};
        }
        FNode *const Node = FindNode( Provider );
        return TServiceRef<TService>( GetReferenceState( *Node, ServiceId ) );
    }

    template <typename TService> void FModuleManager::SetProviderOverride ( const FModuleDescriptor *InProvider ) noexcept
    {
        SetProviderOverride( Internal::ModuleIdOf<TService>(), InProvider );
    }

} // namespace Launch
} // namespace Lumen
