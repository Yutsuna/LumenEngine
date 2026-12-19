/**
 * @file OwnedRegistryTests.cpp
 * @brief Functional tests for TOwnedRegistry: sharing, collisions, casing and dispatch-safe release.
 */

#include <Engine/Registry/OwnedRegistry.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    using FRegistry = Runtime::TOwnedRegistry<Int32>;

    [[nodiscard]] Bool
    Register ( FRegistry &InRegistry, const FStringView InName, const FStringView InOwner, Int32 InValue ) noexcept
    {
        return InRegistry
            .Register( InName, InOwner, std::move( InValue ),
                       [] ( const FStringView, const Int32 &InStored, const Int32 &InNew ) noexcept -> Bool
        {
            return InStored == InNew;
        } ).HasValue();
    }

    [[nodiscard]] TVector<FString> Names ( FRegistry &InRegistry ) noexcept
    {
        TVector<FString> Result;
        InRegistry.ForEach( [&Result] ( const FStringView InName, const Int32 & ) noexcept
        {
            Result.emplace_back( InName );
        } );
        return Result;
    }

} // namespace

LUMEN_TEST( TOwnedRegistry_Sharing, EntryLivesUntilItsLastOwnerReleases )
{
    FRegistry Registry;
    LUMEN_CHECK_TRUE( Register( Registry, "Spin", "Alpha", 1 ) );
    LUMEN_CHECK_TRUE( Register( Registry, "Spin", "Beta", 1 ) );
    LUMEN_CHECK_TRUE( Register( Registry, "Spin", "Beta", 1 ) );
    LUMEN_CHECK_EQ( Names( Registry ).size(), 1ULL );

    UInt32 Removed       = 0U;
    const auto OnRemoved = [&Removed] ( const FStringView, const Int32 & ) noexcept
    {
        ++Removed;
    };
    Registry.ReleaseOwner( "Beta", OnRemoved );
    Registry.ReleaseOwner( "Unknown", OnRemoved );
    LUMEN_CHECK_EQ( Removed, 0U );
    LUMEN_CHECK_TRUE( Registry.Find( "Spin" ) != nullptr );

    Registry.ReleaseOwner( "Alpha", OnRemoved );
    LUMEN_CHECK_EQ( Removed, 1U );
    LUMEN_CHECK_TRUE( Registry.Find( "Spin" ) == nullptr );
}

LUMEN_TEST( TOwnedRegistry_Collision, NamesCompareIgnoringCaseAndReportTheFirstRegistration )
{
    FRegistry Registry;
    LUMEN_CHECK_TRUE( Register( Registry, "Editor.Grid", "Alpha", 1 ) );
    LUMEN_CHECK_TRUE( Register( Registry, "editor.grid", "Beta", 1 ) );
    LUMEN_CHECK_TRUE( Registry.Find( "EDITOR.GRID" ) != nullptr );

    Int32 Different    = 2;
    const auto Refused = Registry.Register( "EDITOR.GRID", "Gamma", std::move( Different ),
                                            [] ( const FStringView, const Int32 &InStored, const Int32 &InNew ) noexcept -> Bool
    {
        return InStored == InNew;
    } );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Refused.Error().Name == "Editor.Grid" );
    LUMEN_CHECK_TRUE( Refused.Error().Owner == "Alpha" );

    /**
     * INFO: The refused owner was not added: the two real owners leaving removes the entry.
     */
    Registry.ReleaseOwner( "Alpha" );
    Registry.ReleaseOwner( "Beta" );
    LUMEN_CHECK_TRUE( Registry.Find( "Editor.Grid" ) == nullptr );
}

LUMEN_TEST( TOwnedRegistry_Dispatch, ReleaseInsideAScopeHidesAtOnceAndKeepsTheEntryAlive )
{
    FRegistry Registry;
    LUMEN_CHECK_TRUE( Register( Registry, "First", "Alpha", 1 ) );
    LUMEN_CHECK_TRUE( Register( Registry, "Second", "Alpha", 2 ) );

    {
        const auto Scope   = Registry.BeginDispatch();
        const auto Nested  = Registry.BeginDispatch();
        Int32 *const Entry = Registry.Find( "First" );
        LUMEN_CHECK_TRUE( Entry != nullptr );

        Registry.ReleaseOwner( "Alpha" );
        LUMEN_CHECK_TRUE( Registry.Find( "First" ) == nullptr );
        LUMEN_CHECK_EQ( Names( Registry ).size(), 0ULL );

        /**
         * INFO: A name registered again while its tombstone lives gets a fresh entry.
         */
        LUMEN_CHECK_TRUE( Register( Registry, "First", "Beta", 3 ) );
        LUMEN_CHECK_EQ( *Entry, 1 );
        LUMEN_CHECK_EQ( *Registry.Find( "First" ), 3 );
    }

    LUMEN_CHECK_EQ( Names( Registry ).size(), 1ULL );
    LUMEN_CHECK_EQ( *Registry.Find( "First" ), 3 );
}

LUMEN_TEST( TOwnedRegistry_Dispatch, CallbacksMayRegisterAndReleaseDuringAWalk )
{
    FRegistry Registry;
    LUMEN_CHECK_TRUE( Register( Registry, "First", "Alpha", 1 ) );
    LUMEN_CHECK_TRUE( Register( Registry, "Second", "Beta", 2 ) );

    TVector<FString> Visited;
    Registry.ForEach( [&Registry, &Visited] ( const FStringView InName, const Int32 & ) noexcept
    {
        Visited.emplace_back( InName );
        LUMEN_UNUSED const Bool bAdded = Register( Registry, "Third", "Gamma", 3 );
        Registry.ReleaseOwner( "Beta" );
    } );

    LUMEN_CHECK_EQ( Visited.size(), 1ULL );
    LUMEN_CHECK_EQ( Names( Registry ).size(), 2ULL );

    Registry.Clear();
    LUMEN_CHECK_EQ( Names( Registry ).size(), 0ULL );
}

} // namespace Lumen
