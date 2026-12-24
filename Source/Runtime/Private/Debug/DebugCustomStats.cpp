/**
 * @file DebugCustomStats.cpp
 * @brief The numbers modules and mods publish next to the statistics of the engine.
 */

#include <Debug/DebugCustomStats.hpp>

#include <Parser/ParserPath.hpp>
#include <String/StringUtils.hpp>

#include <cmath>
#include <format>

/**
 * Private
 */

namespace
{

Lumen::TUnexpected<Lumen::Runtime::FRuntimeError> RefuseStat ( Lumen::FString InMessage ) noexcept
{
    return Lumen::Runtime::RuntimeFailure( Lumen::Runtime::ERuntimeStage::Update, Lumen::Runtime::ERuntimeErrorCode::InvalidDesc,
                                           std::move( InMessage ) );
}

/* */

/** @brief A finite number, or Null for a statistic without a value now. */
Lumen::Bool IsStatValue ( const Lumen::Script::FValue &InValue ) noexcept
{
    return InValue.Kind == Lumen::Parser::EValueKind::Null or InValue.Kind == Lumen::Parser::EValueKind::Integer or
           ( InValue.Kind == Lumen::Parser::EValueKind::Float and std::isfinite( InValue.Real ) );
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::Internal::FDebugCustomStats::Set ( const FStringView InOwner,
                                                                                        const FDebugCustomStat &InStat ) noexcept
{
    if ( not IsPlainName( InStat.Name ) ) [[unlikely]]
    {
        return RefuseStat( std::format( "A statistic name is made of letters, digits, '_' and '-' (got '{}').", InStat.Name ) );
    }
    if ( not IsStatValue( InStat.Value ) ) [[unlikely]]
    {
        return RefuseStat( std::format( "The statistic '{}' needs a finite number, or nothing.", InStat.Name ) );
    }

    const FString Path = std::format( "{}.{}", InOwner, InStat.Name );
    if ( Stats.Find( Path ) == nullptr )
    {
        LUMEN_TRY( RequireRoom( Path ) );
    }

    /**
     * INFO: The registry ignores case, dotted names do not: another spelling would be a second name of the same number.
     */
    const auto Registered =
        Stats.Register( Path, InOwner, Script::FValue{},
                        [&Path] ( const FStringView InName, const Script::FValue &, const Script::FValue & ) noexcept -> Bool
    {
        return InName == Path;
    } );
    if ( not Registered ) [[unlikely]]
    {
        return RefuseStat(
            std::format( "The statistic '{}' is already published as '{}'.", InStat.Name, Registered.Error().Name ) );
    }
    *Registered->Entry = InStat.Value;
    return {};
}

/* */

void Lumen::Runtime::Internal::FDebugCustomStats::ReleaseOwner ( const FStringView InOwner ) noexcept
{
    Stats.ReleaseOwner( InOwner );
}

/* */

Lumen::Script::FValue Lumen::Runtime::Internal::FDebugCustomStats::MakeDocument () noexcept
{
    Script::FValue Document = Script::FValue::MakeObject();
    Stats.ForEach( [&Document] ( const FStringView InPath, const Script::FValue &InValue ) noexcept
    {
        /** NOTE: RequireRoom refused every path that could not be assigned. */
        static_cast<void>( Parser::AssignPath( Document, InPath, InValue ) );
    } );
    return Document;
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::Internal::FDebugCustomStats::RequireRoom ( const FStringView InPath ) noexcept
{
    USize Count = 0ULL;
    Stats.ForEach( [&Count] ( const FStringView, const Script::FValue & ) noexcept
    {
        ++Count;
    } );
    if ( Count >= MaxDebugCustomStats ) [[unlikely]]
    {
        return RefuseStat( std::format( "Modules can publish {} statistics in all, and they already do.", MaxDebugCustomStats ) );
    }

    Script::FValue Document = MakeDocument();
    if ( Parser::FindPath( Document, InPath ) != nullptr or not Parser::AssignPath( Document, InPath, Script::FValue{} ) )
        [[unlikely]]
    {
        return RefuseStat( std::format( "The name '{}' crosses the statistics of another module.", InPath ) );
    }
    return {};
}
