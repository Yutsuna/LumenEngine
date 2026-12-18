/**
 * @file ConsoleTopics.cpp
 * @brief Topic lookup by typed name.
 */

#include <Console/ConsoleTopics.hpp>

#include <Algo/Find.hpp>

#include <String/StringUtils.hpp>

/**
 * Public
 */

Lumen::TOptional<Lumen::Runtime::FBusScriptTopic> Lumen::DevConsole::FindConsoleTopic ( const Runtime::FEngineBus &InBus,
                                                                                        const FStringView InName ) noexcept
{
    if ( const Runtime::FBusScriptCodec *const Codec = InBus.FindScriptTopic( InName ); Codec != nullptr )
    {
        return TOptional<Runtime::FBusScriptTopic>( Runtime::FBusScriptTopic{ .Name = FString( InName ), .Codec = Codec } );
    }

    TVector<Runtime::FBusScriptTopic> Topics = InBus.ListScriptTopics();
    const auto Found = Algo::FindIfOrNone( Topics, [InName] ( const Runtime::FBusScriptTopic &InTopic ) noexcept -> Bool
    {
        return EqualsIgnoreCase( InTopic.Name, InName );
    } );
    return Found;
}
