/**
 * @file EnginePlugin.inl
 * @brief Inline implementation of the plugin factory and config section helpers.
 */

#pragma once

#include <Engine/EnginePlugin.hpp>

#include <String/StringUtils.hpp>

#include <format>
#include <type_traits>

/**
 * Public
 */

template <typename TModule>
Lumen::TUniquePtr<Lumen::Runtime::FEngineModule> Lumen::Runtime::CreateEnginePlugin ( FEngineBus &InBus,
                                                                                      const FEngineConfig &InConfig ) noexcept
{
    if constexpr ( std::is_constructible_v<TModule, FEngineBus &, const FEngineConfig &> )
    {
        return MakeUnique<TModule>( InBus, InConfig );
    }
    else
    {
        static_cast<void>( InConfig );
        return MakeUnique<TModule>( InBus );
    }
}

/* */

template <typename TSection>
Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::ReadPluginConfig ( const FEngineConfig &InConfig, const FStringView InPlugin, TSection &InOutSection ) noexcept
{
    const Parser::FParserValue &Sections = InConfig.PluginConfigs;
    for ( USize Index = 0ULL; Index < Sections.Keys.size(); ++Index )
    {
        if ( not EqualsIgnoreCase( Sections.Keys[Index], InPlugin ) )
        {
            continue;
        }
        /** NOTE: Command-line leaves are strings, so they are coerced like the rest of the configuration. */
        const Parser::TParseResult<void> Result =
            Parser::Deserialize( Sections.Items[Index], InOutSection, Parser::FDeserializeOptions{ .bCoerceStrings = true } );
        if ( not Result ) [[unlikely]]
        {
            return RuntimeFailure( ERuntimeStage::PreInit, ERuntimeErrorCode::InvalidDesc,
                                   std::format( "PluginConfigs.{}: {}", InPlugin, Result.Error().ToString() ) );
        }
    }
    return {};
}

/* */

template <typename TSection>
Lumen::Runtime::TPluginSettings<TSection>::TPluginSettings ( const FEngineConfig &InConfig, const FStringView InPlugin ) noexcept
    : Status( ReadPluginConfig( InConfig, InPlugin, Section ) )
{
    /* */
}

/* */

template <typename TSection>
const Lumen::Runtime::TRuntimeResult<void> &Lumen::Runtime::TPluginSettings<TSection>::GetStatus () const noexcept
{
    return Status;
}

/* */

template <typename TSection> const TSection &Lumen::Runtime::TPluginSettings<TSection>::operator*() const noexcept
{
    return Section;
}

/* */

template <typename TSection> const TSection *Lumen::Runtime::TPluginSettings<TSection>::operator->() const noexcept
{
    return &Section;
}
