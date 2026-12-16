/**
 * @file EnginePlugin.cpp
 * @brief Process-wide plugin registry and its deterministic start order.
 */

#include <Engine/EnginePlugin.hpp>
#include <Engine/EnginePluginOrder.hpp>

#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>
#include <Algo/Sort.hpp>
#include <Algo/TopologicalSort.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief Returns the process-wide registry filled by the plugin registrars. */
Lumen::TVector<Lumen::Runtime::FEnginePluginDesc> &EnginePluginRegistry () noexcept
{
    static Lumen::TVector<Lumen::Runtime::FEnginePluginDesc> Registry;
    return Registry;
}

/* */

[[nodiscard]] Lumen::TUnexpected<Lumen::Runtime::FRuntimeError> PluginFailure ( Lumen::FString InMessage ) noexcept
{
    return Lumen::Runtime::RuntimeFailure( Lumen::Runtime::ERuntimeStage::PreInit, Lumen::Runtime::ERuntimeErrorCode::WiringError,
                                           std::move( InMessage ) );
}

/* */

/** @brief Calls InVisit with each trimmed, non-empty name of a comma-separated list. */
template <typename TVisit> void ForEachDependencyName ( const Lumen::FStringView InList, TVisit &&InVisit ) noexcept
{
    Lumen::USize Start = 0ULL;
    while ( Start < InList.size() )
    {
        const Lumen::USize Comma      = InList.find( ',', Start );
        const Lumen::USize End        = Comma == Lumen::FStringView::npos ? InList.size() : Comma;
        const Lumen::FStringView Name = Lumen::TrimBlanks( InList.substr( Start, End - Start ) );
        if ( not Name.empty() )
        {
            InVisit( Name );
        }
        Start = End + 1ULL;
    }
}

} // namespace

/**
 * Public
 */

void Lumen::Runtime::RegisterEnginePlugin ( const FEnginePluginDesc &InDesc ) noexcept
{
    EnginePluginRegistry().push_back( InDesc );
}

/* */

Lumen::TSpan<const Lumen::Runtime::FEnginePluginDesc> Lumen::Runtime::GetEnginePlugins () noexcept
{
    return EnginePluginRegistry();
}

/* */

void Lumen::Runtime::ClearEnginePlugins () noexcept
{
    EnginePluginRegistry().clear();
}

/* */

Lumen::Runtime::FEnginePluginRegistrar::FEnginePluginRegistrar ( const FEnginePluginDesc &InDesc ) noexcept
{
    RegisterEnginePlugin( InDesc );
}

/* */

Lumen::Runtime::TRuntimeResult<Lumen::TVector<Lumen::UInt32>>
Lumen::Runtime::Internal::OrderEnginePlugins ( const TSpan<const FEnginePluginDesc> InPlugins ) noexcept
{
    const UInt32 Count = static_cast<UInt32>( InPlugins.size() );

    /**
     * INFO: ByName is the tie-break of the sort below: node i of the sorted graph is the i-th name.
     */
    TVector<UInt32> ByName( Count );
    for ( UInt32 Index = 0U; Index < Count; ++Index )
    {
        ByName[Index] = Index;
    }
    Algo::Sort( ByName, [InPlugins] ( const UInt32 InLeft, const UInt32 InRight ) noexcept -> Bool
    {
        return InPlugins[InLeft].Name < InPlugins[InRight].Name;
    } );

    TVector<TVector<UInt32>> Prerequisites( Count );
    for ( UInt32 Node = 0U; Node < Count; ++Node )
    {
        const FEnginePluginDesc &Plugin = InPlugins[ByName[Node]];
        if ( Plugin.Name.empty() or Plugin.Create == nullptr ) [[unlikely]]
        {
            return PluginFailure( std::format( "Plugin '{}' needs a name and a factory.", Plugin.Name ) );
        }
        if ( Node > 0U and InPlugins[ByName[Node - 1U]].Name == Plugin.Name ) [[unlikely]]
        {
            return PluginFailure( std::format( "Plugin '{}' is registered twice.", Plugin.Name ) );
        }

        FStringView Missing;
        ForEachDependencyName( Plugin.Dependencies, [&] ( const FStringView InDependency ) noexcept
        {
            for ( UInt32 Other = 0U; Other < Count; ++Other )
            {
                if ( InPlugins[ByName[Other]].Name == InDependency )
                {
                    Prerequisites[Node].push_back( Other );
                    return;
                }
            }
            Missing = InDependency;
        } );
        if ( not Missing.empty() ) [[unlikely]]
        {
            return PluginFailure( std::format( "Plugin '{}' requires '{}', which is not linked.", Plugin.Name, Missing ) );
        }
    }

    TExpected<TVector<UInt32>, Algo::FTopologicalCycle> Sorted =
        Algo::TopologicalSort( Count, [&Prerequisites] ( const UInt32 InNode, auto &&InEmit ) noexcept
    {
        Algo::ForEach( Prerequisites[InNode], InEmit );
    } );
    if ( not Sorted ) [[unlikely]]
    {
        FString Blocked;
        Algo::ForEach( Sorted.Error().BlockedNodes, [&] ( const UInt32 InNode ) noexcept
        {
            Blocked += Blocked.empty() ? "" : ", ";
            Blocked += InPlugins[ByName[InNode]].Name;
        } );
        return PluginFailure( std::format( "Plugin dependency cycle involving: {}.", Blocked ) );
    }

    TVector<UInt32> Order = std::move( *Sorted );
    Algo::ForEach( Order, [&ByName] ( UInt32 &InOutNode ) noexcept
    {
        InOutNode = ByName[InOutNode];
    } );
    return Order;
}
