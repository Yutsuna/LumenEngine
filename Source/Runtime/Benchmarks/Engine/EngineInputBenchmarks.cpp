/**
 * @file EngineInputBenchmarks.cpp
 * @brief Timed evidence for the Input provider hot path: raw key edge to axis publication.
 */

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <Engine/Modules/EngineInputModule.hpp>

#include <Services/InputService.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace
{

    inline constexpr EKeys::Type BenchLeftKeys[]  = { EKeys::Left, EKeys::A };
    inline constexpr EKeys::Type BenchRightKeys[] = { EKeys::Right, EKeys::D };
    inline constexpr EKeys::Type BenchUpKeys[]    = { EKeys::Up, EKeys::W };
    inline constexpr EKeys::Type BenchDownKeys[]  = { EKeys::Down, EKeys::S };

    inline constexpr FInputAxis2DAction BenchSpinAction{
        .Name  = "Bench.Spin",
        .Left  = BenchLeftKeys,
        .Right = BenchRightKeys,
        .Up    = BenchUpKeys,
        .Down  = BenchDownKeys,
    };

    class FBenchAxisClient final : public Runtime::FEngineModule
    {
    public:

        explicit FBenchAxisClient ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "BenchAxis" )
        {
            /* */
        }

        TVector<FInputAxis2D> Values;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return Subscribe( BenchSpinAction, this, &FBenchAxisClient::OnAxis );
        }

    private:

        void OnAxis ( const FInputAxis2D &InAxis ) noexcept
        {
            Values.push_back( InAxis );
        }
    };

    /**
     * One raw key press/release cycle through the Input provider: held-set maintenance, axis
     * recomputation with dirty-check publication, and Latest retention. The subscriber vector
     * is cleared per iteration outside the timed region shape of the loop by reserving once.
     */
    LUMEN_BENCHMARK( EngineInputAxis, PressRelease )
    {
        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        Runtime::FEngineInputModule Input{ Bus, Config };
        if ( Input.OnStart() )
        {
            /* */
        }
        Bus.Advertise( Topics::Input::KeyDown, "Bench" );
        Bus.Advertise( Topics::Input::KeyUp, "Bench" );

        FBenchAxisClient Client{ Bus };
        if ( Client.OnStart() )
        {
            /* */
        }
        Client.Values.reserve( 1024ULL );

        State.SetItemsPerIteration( 2ULL );
        for ( auto _ : State )
        {
            Bus.Publish( Topics::Input::KeyDown, FInputKeyDown{ .Key = EKeys::Right, .bIsRepeated = false } );
            Bus.Publish( Topics::Input::KeyUp, FInputKeyUp{ .Key = EKeys::Right, .bIsRepeated = false } );
            if ( Client.Values.size() > 512ULL )
            {
                Client.Values.clear();
            }
        }

        Float32 Sink = 0.0F;
        for ( const FInputAxis2D &Value : Client.Values )
        {
            Sink += Value.X + Value.Y;
        }
        Benchmarks::DoNotOptimize( Sink );
    }

} // namespace

} // namespace Lumen
