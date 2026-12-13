/**
 * @file MathsDeathTests.cpp
 * @brief Subprocess death tests for Maths LUMEN_ASSERT preconditions.
 * @details The unit framework has no death-test support (UnitTest.hpp/UnitTestsAssert.hpp
 *          expose only LUMEN_CHECK*), and LUMEN_ASSERT traps via __builtin_trap on
 *          GCC/Clang (CoreDefinitions.hpp). So each parent test below re-executes this
 *          very executable with the MathsDeathChild suite filter and an env-var case
 *          name; the child dispatch traps on exactly one precondition, and the parent
 *          asserts the child did not exit normally. The child never runs the whole
 *          suite: the runner's argv filter selects only MathsDeathChild, and with the
 *          env var unset the child test is a no-op that passes trivially.
 */

#include <Maths/Matrix.hpp>
#include <Maths/Scalar.hpp>
#include <Maths/Vec.hpp>
#include <Tests/UnitTest.hpp>

#include <cstdlib>
#include <cstring>

#if defined( LUMEN_PLATFORM_WINDOWS )
    #define WIN32_LEAN_AND_MEAN
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <process.h>
    #include <windows.h>
#elif defined( LUMEN_PLATFORM_LINUX )
    #include <limits.h>
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <unistd.h>
#elif defined( LUMEN_PLATFORM_MACOS )
    #include <mach-o/dyld.h>
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <unistd.h>
#endif

namespace Lumen
{

namespace
{

    /** Env var carrying the child case name from parent to child process. */
    constexpr const AnsiChar *DeathCaseVariable = "LUMEN_MATHS_DEATH_CASE";

    /* */

    /**
     *  Child dispatch: run exactly the precondition named by the env var.
     *  In a normal (parent) run the variable is unset/empty and this returns at once.
     *  Every case is expected to trap inside LUMEN_ASSERT before returning; reaching
     *  the final check means the assert did not fire (e.g. NDEBUG), which the parent
     *  never relies on because it refuses to spawn children in NDEBUG builds.
     */

    /** Out-of-bounds indexes must reach the subscript at runtime, not compile time:
     *  at -O3 the compiler otherwise proves them constant and -Warray-bounds stops
     *  the Release build before the child can trap in Debug. A volatile round-trip
     *  keeps the value opaque to that analysis while identical at runtime. */
    [[nodiscard]] USize OpaqueIndex ( const USize Value ) noexcept
    {
        volatile USize Opaque = Value;
        return Opaque;
    }

    /* */

    void TriggerDeathCase ( const AnsiChar *CaseName )
    {
        if ( std::strcmp( CaseName, "PerspectiveFovZero" ) == 0 )
        {
            const Maths::FMat4x4f Invalid = Maths::FMat4x4f::Perspective( 0.0F, 1.0F, 0.1F, 100.0F );
            LUMEN_CHECK_FALSE( Invalid( 3, 3 ) == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "PerspectiveFovPi" ) == 0 )
        {
            const Maths::FMat4x4f Invalid = Maths::FMat4x4f::Perspective( Maths::Pi<Float32>, 1.0F, 0.1F, 100.0F );
            LUMEN_CHECK_FALSE( Invalid( 3, 3 ) == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "PerspectiveAspectZero" ) == 0 )
        {
            const Maths::FMat4x4f Invalid = Maths::FMat4x4f::Perspective( 1.0F, 0.0F, 0.1F, 100.0F );
            LUMEN_CHECK_FALSE( Invalid( 3, 3 ) == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "PerspectiveNearNotLessThanFar" ) == 0 )
        {
            const Maths::FMat4x4f Invalid = Maths::FMat4x4f::Perspective( 1.0F, 1.0F, 100.0F, 0.1F );
            LUMEN_CHECK_FALSE( Invalid( 3, 3 ) == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "OrthographicWidthZero" ) == 0 )
        {
            const Maths::FMat4x4f Invalid = Maths::FMat4x4f::Orthographic( 0.0F, 2.0F, 0.1F, 100.0F );
            LUMEN_CHECK_FALSE( Invalid( 3, 3 ) == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "OrthographicHeightZero" ) == 0 )
        {
            const Maths::FMat4x4f Invalid = Maths::FMat4x4f::Orthographic( 2.0F, 0.0F, 0.1F, 100.0F );
            LUMEN_CHECK_FALSE( Invalid( 3, 3 ) == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "OrthographicNearEqualsFar" ) == 0 )
        {
            const Maths::FMat4x4f Invalid = Maths::FMat4x4f::Orthographic( 2.0F, 2.0F, 5.0F, 5.0F );
            LUMEN_CHECK_FALSE( Invalid( 3, 3 ) == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "LookAtEyeEqualsTarget" ) == 0 )
        {
            const Maths::FMat4x4f Invalid = Maths::FMat4x4f::LookAt(
                Maths::FVec3f( 1.0F, 2.0F, 3.0F ), Maths::FVec3f( 1.0F, 2.0F, 3.0F ), Maths::FVec3f( 0.0F, 1.0F, 0.0F ) );
            LUMEN_CHECK_FALSE( Invalid( 3, 3 ) == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "LookAtUpParallel" ) == 0 )
        {
            const Maths::FMat4x4f Invalid = Maths::FMat4x4f::LookAt(
                Maths::FVec3f( 0.0F, 0.0F, 0.0F ), Maths::FVec3f( 0.0F, 0.0F, -1.0F ), Maths::FVec3f( 0.0F, 0.0F, 1.0F ) );
            LUMEN_CHECK_FALSE( Invalid( 3, 3 ) == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "VecIndexOutOfBounds" ) == 0 )
        {
            Maths::FVec3f Vector( 1.0F, 2.0F, 3.0F );
            volatile Float32 Sink = Vector[OpaqueIndex( 5 )];
            LUMEN_CHECK_FALSE( Sink == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "VecIndexConstOutOfBounds" ) == 0 )
        {
            const Maths::FVec3f Vector( 1.0F, 2.0F, 3.0F );
            volatile Float32 Sink = Vector[OpaqueIndex( 3 )];
            LUMEN_CHECK_FALSE( Sink == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "MatrixColumnOutOfBounds" ) == 0 )
        {
            Maths::FMat4x4f Matrix = Maths::FMat4x4f::Identity();
            volatile Float32 Sink  = Matrix[OpaqueIndex( 7 )].X;
            LUMEN_CHECK_FALSE( Sink == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "MatrixRowColumnRowOutOfBounds" ) == 0 )
        {
            Maths::FMat4x4f Matrix = Maths::FMat4x4f::Identity();
            volatile Float32 Sink  = Matrix( OpaqueIndex( 9 ), 0 );
            LUMEN_CHECK_FALSE( Sink == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "MatrixRowColumnColOutOfBounds" ) == 0 )
        {
            Maths::FMat4x4f Matrix = Maths::FMat4x4f::Identity();
            volatile Float32 Sink  = Matrix( 0, OpaqueIndex( 9 ) );
            LUMEN_CHECK_FALSE( Sink == 12345.0F );
        }
        else if ( std::strcmp( CaseName, "MatrixGetRowOutOfBounds" ) == 0 )
        {
            const Maths::FMat4x4f Matrix = Maths::FMat4x4f::Identity();
            const Maths::FVec4f Row      = Matrix.GetRow( OpaqueIndex( 4 ) );
            volatile Float32 Sink        = Row.X;
            LUMEN_CHECK_FALSE( Sink == 12345.0F );
        }

        LUMEN_CHECK_MSG( false, "death case returned without trapping (unknown case name, or asserts compiled out)" );
    }

    /* */

#if defined( LUMEN_PLATFORM_WINDOWS )
    /**
     *  The doomed child must die fast in every session type: a real unhandled crash in an
     *  interactive desktop session routes through Windows Error Reporting (~4 s per crash,
     *  which blows the test timeout across 15 cases). Handling the exception here and exiting
     *  with its code keeps the parent-visible result identical (0xC000001D from the ud2 trap)
     *  while never involving WER.
     */
    LONG WINAPI DeathChildExceptionFilter ( EXCEPTION_POINTERS *InExceptionInfo ) noexcept
    {
        ExitProcess( InExceptionInfo->ExceptionRecord->ExceptionCode );
        return EXCEPTION_EXECUTE_HANDLER;
    }
#endif

    /* */

    LUMEN_TEST( MathsDeathChild, DispatchOnEnvVar )
    {
        const AnsiChar *CaseName = std::getenv( DeathCaseVariable );
        if ( ( CaseName == nullptr ) or ( CaseName[0] == '\0' ) )
        {
            return;
        }
#if defined( LUMEN_PLATFORM_WINDOWS )
        SetErrorMode( SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX );
        SetUnhandledExceptionFilter( &DeathChildExceptionFilter );
#endif
        TriggerDeathCase( CaseName );
    }

    /* */

    /**
     *  Parent side: spawn this executable running only MathsDeathChild with the case env var.
     *  Returns true when the child died abnormally (trap), false on a normal exit.
     *  Only called from non-NDEBUG builds: with LUMEN_ASSERT compiled out there is
     *  no trap to observe, so the parent tests below pass trivially instead.
     */

    [[nodiscard]] [[maybe_unused]] Bool RunDeathCase ( const AnsiChar *CaseName )
    {
#if defined( LUMEN_PLATFORM_WINDOWS )
        AnsiChar ExecutablePath[MAX_PATH]{};
        const DWORD PathLength = GetModuleFileNameA( nullptr, ExecutablePath, static_cast<DWORD>( MAX_PATH ) );
        LUMEN_CHECK_TRUE( PathLength > 0 and PathLength < static_cast<DWORD>( MAX_PATH ) );
        LUMEN_CHECK_EQ( _putenv_s( DeathCaseVariable, CaseName ), 0 );

        const auto ExitCode = _spawnl( _P_WAIT, ExecutablePath, ExecutablePath, "MathsDeathChild", nullptr );
        LUMEN_CHECK_EQ( _putenv_s( DeathCaseVariable, "" ), 0 );

        /** _spawnl returns -1 only when the spawn itself failed; a trapped child returns its
         *  abnormal termination code (0xC000001D STATUS_ILLEGAL_INSTRUCTION from ud2 on MinGW). */
        LUMEN_CHECK_NOT_EQ( ExitCode, -1 );
        return ExitCode != 0;
#elif defined( LUMEN_PLATFORM_LINUX )
        AnsiChar ExecutablePath[PATH_MAX]{};
        const ssize_t PathLength = readlink( "/proc/self/exe", ExecutablePath, sizeof( ExecutablePath ) - 1 );
        LUMEN_CHECK_TRUE( PathLength > 0 );
        LUMEN_CHECK_EQ( setenv( DeathCaseVariable, CaseName, 1 ), 0 );

        const pid_t ChildPid = fork();
        LUMEN_CHECK_TRUE( ChildPid >= 0 );
        if ( ChildPid == 0 )
        {
            execl( ExecutablePath, ExecutablePath, "MathsDeathChild", static_cast<AnsiChar *>( nullptr ) );
            _exit( 127 );
        }

        int Status = 0;
        LUMEN_CHECK_EQ( waitpid( ChildPid, &Status, 0 ), ChildPid );
        LUMEN_CHECK_EQ( unsetenv( DeathCaseVariable ), 0 );
        return ( not WIFEXITED( Status ) ) or ( WEXITSTATUS( Status ) != 0 );
#elif defined( LUMEN_PLATFORM_MACOS )
        uint32_t PathSize = 0;
        LUMEN_CHECK_EQ( _NSGetExecutablePath( nullptr, &PathSize ), 0 );
        AnsiChar ExecutablePath[4096]{};
        LUMEN_CHECK_TRUE( PathSize <= sizeof( ExecutablePath ) );
        LUMEN_CHECK_EQ( _NSGetExecutablePath( ExecutablePath, &PathSize ), 0 );
        LUMEN_CHECK_EQ( setenv( DeathCaseVariable, CaseName, 1 ), 0 );

        const pid_t ChildPid = fork();
        LUMEN_CHECK_TRUE( ChildPid >= 0 );
        if ( ChildPid == 0 )
        {
            execl( ExecutablePath, ExecutablePath, "MathsDeathChild", static_cast<AnsiChar *>( nullptr ) );
            _exit( 127 );
        }

        int Status = 0;
        LUMEN_CHECK_EQ( waitpid( ChildPid, &Status, 0 ), ChildPid );
        LUMEN_CHECK_EQ( unsetenv( DeathCaseVariable ), 0 );
        return ( not WIFEXITED( Status ) ) or ( WEXITSTATUS( Status ) != 0 );
#else
        ( void )CaseName;
        return false;
#endif
    }

    /* */

    /** One parent test per case; in NDEBUG the trap does not exist, so say so and pass. */
#if defined( NDEBUG )
    #define LUMEN_MATHS_DEATH_TEST( TestName, CaseString )                                                                       \
        LUMEN_TEST( MathsDeath, TestName )                                                                                       \
        {                                                                                                                        \
            ( void )CaseString;                                                                                                  \
            LUMEN_CHECK_TRUE( true );                                                                                            \
        }
#else
    #define LUMEN_MATHS_DEATH_TEST( TestName, CaseString )                                                                       \
        LUMEN_TEST( MathsDeath, TestName )                                                                                       \
        {                                                                                                                        \
            LUMEN_CHECK_MSG( RunDeathCase( CaseString ), "child exited normally; expected a LUMEN_ASSERT trap" );                \
        }
#endif

    LUMEN_MATHS_DEATH_TEST( PerspectiveFovZeroTraps, "PerspectiveFovZero" )
    LUMEN_MATHS_DEATH_TEST( PerspectiveFovPiTraps, "PerspectiveFovPi" )
    LUMEN_MATHS_DEATH_TEST( PerspectiveAspectZeroTraps, "PerspectiveAspectZero" )
    LUMEN_MATHS_DEATH_TEST( PerspectiveNearNotLessThanFarTraps, "PerspectiveNearNotLessThanFar" )
    LUMEN_MATHS_DEATH_TEST( OrthographicWidthZeroTraps, "OrthographicWidthZero" )
    LUMEN_MATHS_DEATH_TEST( OrthographicHeightZeroTraps, "OrthographicHeightZero" )
    LUMEN_MATHS_DEATH_TEST( OrthographicNearEqualsFarTraps, "OrthographicNearEqualsFar" )
    LUMEN_MATHS_DEATH_TEST( LookAtEyeEqualsTargetTraps, "LookAtEyeEqualsTarget" )
    LUMEN_MATHS_DEATH_TEST( LookAtUpParallelTraps, "LookAtUpParallel" )
    LUMEN_MATHS_DEATH_TEST( VecIndexOutOfBoundsTraps, "VecIndexOutOfBounds" )
    LUMEN_MATHS_DEATH_TEST( VecIndexConstOutOfBoundsTraps, "VecIndexConstOutOfBounds" )
    LUMEN_MATHS_DEATH_TEST( MatrixColumnOutOfBoundsTraps, "MatrixColumnOutOfBounds" )
    LUMEN_MATHS_DEATH_TEST( MatrixRowOutOfBoundsTraps, "MatrixRowColumnRowOutOfBounds" )
    LUMEN_MATHS_DEATH_TEST( MatrixColOutOfBoundsTraps, "MatrixRowColumnColOutOfBounds" )
    LUMEN_MATHS_DEATH_TEST( MatrixGetRowOutOfBoundsTraps, "MatrixGetRowOutOfBounds" )

#undef LUMEN_MATHS_DEATH_TEST

} // namespace

} // namespace Lumen
