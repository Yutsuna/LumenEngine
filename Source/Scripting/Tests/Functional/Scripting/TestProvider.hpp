/**
 * @file TestProvider.hpp
 * @brief The engine side of the scripting tests: a module serving one topic of each contract in two namespaces.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>

#include <String/String.hpp>

namespace Lumen
{

namespace Tests
{

    struct FDoubleRequest final
    {
        Int32 Value = 0;
    };

    struct FDoubleReply final
    {
        Int32 Doubled = 0;
    };

    struct FNote final
    {
        FString Text;
    };

    struct FPing final
    {
        Int32 Count = 0;
    };

    inline constexpr Runtime::TBusRequestTopic<FDoubleRequest, FDoubleReply> DoubleTopic = { .Name = "Tests.Double" };
    inline constexpr Runtime::TBusCommandTopic<FNote> NoteTopic                          = { .Name = "Tests.Note" };
    inline constexpr Runtime::TBusEventTopic<FPing> PingTopic                            = { .Name = "Tests.Ping" };
    inline constexpr Runtime::TBusRequestTopic<FDoubleRequest, FDoubleReply> OtherTopic  = { .Name = "Other.Double" };

    /** @brief The engine side: a module serving one topic of each contract, in two namespaces. */
    class FProviderModule final : public Runtime::FEngineModule
    {
    public:

        explicit FProviderModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Provider" )
        {
            /* */
        }

        void Ping ( const Int32 InCount ) noexcept
        {
            Publish( PingTopic, FPing{ .Count = InCount } );
        }

        void ServeOther () noexcept
        {
            Respond( OtherTopic, this, &FProviderModule::OnDouble );
        }

        FString LastNote;
        FString LastCaller;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( DoubleTopic, this, &FProviderModule::OnDouble );
            Advertise( NoteTopic );
            Subscribe( NoteTopic, this, &FProviderModule::OnNote );
            Advertise( PingTopic );
            return {};
        }

    private:

        [[nodiscard]] FDoubleReply OnDouble ( const Runtime::FBusRequestContext &InContext,
                                              const FDoubleRequest &InRequest ) noexcept
        {
            LastCaller = FString( InContext.Caller );
            return FDoubleReply{ .Doubled = InRequest.Value * 2 };
        }

        void OnNote ( const FNote &InNote ) noexcept
        {
            LastNote = InNote.Text;
        }
    };

} // namespace Tests

} // namespace Lumen
