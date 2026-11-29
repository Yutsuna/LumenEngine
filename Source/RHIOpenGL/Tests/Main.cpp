/**
 * @file Main.cpp
 * @brief Runs backend-local OpenGL tests and the portable conformance validation matrix.
 */

#include <Core/CoreDefinitions.hpp>

#include <Device/RHIConformanceDeviceFactory.hpp>
#include <Logging/Logger.hpp>
#include <Tests/UnitTest.hpp>

LUMEN_LOG_DEFINE_CATEGORY( LogRHIOpenGLTests, "RHIOpenGLTests" );

Lumen::Int32 main ( const Lumen::Int32 Argc, const Lumen::AnsiChar *Argv[] )
{
    Lumen::FStringView SuiteFilter{};
    if ( Argc > 1 )
    {
        SuiteFilter = Argv[1];
    }

    struct FGuardedScope final
    {
        constexpr FGuardedScope () noexcept
        {
            Lumen::FLogger::GetInstance().Initialize();
        }
        ~FGuardedScope () noexcept
        {
            Lumen::FLogger::GetInstance().Shutdown();
        }
    } GuardedScope{};

    /* Headless CI runners may not expose any OpenGL 4.6 device. Report it
     * explicitly instead of failing every device-dependent test. */
    const auto bDeviceAvailable = [] () noexcept
    {
        const auto Probe = Lumen::RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice( false );
        if ( not Probe )
        {
            LUMEN_LOG_WARNING( LogRHIOpenGLTests, "Skipping OpenGL tests: no OpenGL 4.6 device is available ({})",
                               Probe.Error().Message );
            return false;
        }
        return true;
    }();
    if ( not bDeviceAvailable )
    {
        return LUMEN_EXIT_SUCCESS;
    }

    Lumen::RHI::Tests::GetRHIConformanceDeviceFactory().SetDefaultValidation( false );
    const Lumen::Tests::FUnitTestTestRunSummary StandardSummary =
        Lumen::Tests::FUnitTestRegistry::GetInstance().Run( SuiteFilter );
    Lumen::Bool bSuccessful = StandardSummary.IsSuccessful();
    if ( SuiteFilter.empty() )
    {
        Lumen::RHI::Tests::GetRHIConformanceDeviceFactory().SetDefaultValidation( true );
        const Lumen::Tests::FUnitTestTestRunSummary ValidationSummary =
            Lumen::Tests::FUnitTestRegistry::GetInstance().Run( "Conformance" );
        bSuccessful = bSuccessful and ValidationSummary.IsSuccessful();
    }
    Lumen::RHI::Tests::GetRHIConformanceDeviceFactory().SetDefaultValidation( false );
    return bSuccessful ? LUMEN_EXIT_SUCCESS : LUMEN_EXIT_FAILURE;
}
