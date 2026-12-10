/**
 * @file TypedActor.hpp
 * @brief CRTP typed actor base generating the runtime message dispatch table from the derived protocol lists.
 */

#pragma once

#include <SceneExport.hpp>

#include <Actor/Actor.hpp>
#include <Actor/ActorProtocol.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace Internal
{

    /**
     * @struct FActorDispatchEntry
     * @brief One runtime dispatch slot: a message identity and its typed thunk.
     */
    struct FActorDispatchEntry final
    {
        FMessageId Id                                                           = InvalidMessageId;
        void ( *Handler )( AActor *InSelf, const FMessage &InMessage ) noexcept = nullptr;
    };

    template <typename TDerived, typename TList> struct TTypedActorDispatch;

    template <typename TDerived, Concepts::CActorMessage... TMessages>
    struct TTypedActorDispatch<TDerived, TMessageList<TMessages...>>
    {
        static constexpr USize Count = sizeof...( TMessages );

    private:

        /**
         * INFO: Declared before Entries: GCC does not resolve a member template used in a static data member
         *       initializer before its declaration point (-Wtemplate-body).
         */
        template <typename TMessage> static void DispatchOne ( AActor *InSelf, const FMessage &InMessage ) noexcept;

    public:

        static constexpr FActorDispatchEntry Entries[Count != 0ULL ? Count : 1ULL] = {
            FActorDispatchEntry{ .Id = TMessages::MessageSchema.Id, .Handler = &DispatchOne<TMessages> }...,
        };
    };

    /**
     * @concept CHasFloat32OnTick
     * @brief True when the derived type declares its own Float32 tick hook.
     */
    template <typename TDerived>
    concept CHasFloat32OnTick = requires {
        {
            static_cast<void ( TDerived::* )( Float32 ) noexcept>( &TDerived::OnTick )
        } -> Concepts::CSameAs<void ( TDerived::* )( Float32 ) noexcept>;
    };

    /**
     * @concept CHasFloat32OnFixedTick
     * @brief True when the derived type declares its own Float32 fixed tick hook.
     */
    template <typename TDerived>
    concept CHasFloat32OnFixedTick = requires {
        {
            static_cast<void ( TDerived::* )( Float32 ) noexcept>( &TDerived::OnFixedTick )
        } -> Concepts::CSameAs<void ( TDerived::* )( Float32 ) noexcept>;
    };

    /**
     * @concept CHasOnTickPointer
     * @brief True when the member-pointer overload resolves to the probed tick member-pointer type.
     */
    template <typename TDerived, typename TMemberPointer>
    concept CHasOnTickPointer = requires {
        { static_cast<TMemberPointer>( &TDerived::OnTick ) } -> Concepts::CSameAs<TMemberPointer>;
    };

    /**
     * @concept CHasOnFixedTickPointer
     * @brief True when the member-pointer overload resolves to the probed fixed tick member-pointer type.
     */
    template <typename TDerived, typename TMemberPointer>
    concept CHasOnFixedTickPointer = requires {
        { static_cast<TMemberPointer>( &TDerived::OnFixedTick ) } -> Concepts::CSameAs<TMemberPointer>;
    };

    /**
     * @concept CHasFloat32OnTickOtherForm
     * @brief True when the derived type declares a public void(Float32) tick hook in a form other than the
     *        exact void(Float32) noexcept the bridge calls (any cv/ref/noexcept combination).
     */
    template <typename TDerived>
    concept CHasFloat32OnTickOtherForm =
        not CHasFloat32OnTick<TDerived> and ( CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 )> or
                                              CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 ) const> or
                                              CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 ) &> or
                                              CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 ) const &> or
                                              CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 ) &&> or
                                              CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 ) const &&> or
                                              CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 ) noexcept> or
                                              CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 ) const noexcept> or
                                              CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 ) & noexcept> or
                                              CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 ) const & noexcept> or
                                              CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 ) && noexcept> or
                                              CHasOnTickPointer<TDerived, void ( TDerived::* )( Float32 ) const && noexcept> );

    /**
     * @concept CHasFloat32OnFixedTickOtherForm
     * @brief True when the derived type declares a public void(Float32) fixed tick hook in a form other than the
     *        exact void(Float32) noexcept the bridge calls (any cv/ref/noexcept combination).
     */
    template <typename TDerived>
    concept CHasFloat32OnFixedTickOtherForm =
        not CHasFloat32OnFixedTick<TDerived> and
        ( CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 )> or
          CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 ) const> or
          CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 ) &> or
          CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 ) const &> or
          CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 ) &&> or
          CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 ) const &&> or
          CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 ) noexcept> or
          CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 ) const noexcept> or
          CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 ) & noexcept> or
          CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 ) const & noexcept> or
          CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 ) && noexcept> or
          CHasOnFixedTickPointer<TDerived, void ( TDerived::* )( Float32 ) const && noexcept> );

} // namespace Internal

/**
 * @class TActor
 * @brief Typed actor base; TDerived declares using Messages = TMessageList<...> and optionally using Events = TEventList<...>.
 */
template <typename TDerived> class TActor : public AActor
{
public:

    explicit TActor ( const FActorId InId ) noexcept;

    /** @brief Final typed dispatch: routes by schema identity, unknown identities are logged once per actor type. */
    void Receive ( const FMessage &InMessage ) noexcept final;

    /** @brief Final type identity from the compile-time actor type registry (replaces LUMEN_ACTOR_BODY on typed actors). */
    [[nodiscard]] USize GetTypeID () const noexcept final;

    /** @brief Bridges BeginPlay to the derived OnSpawn hook when it exists. */
    void OnBeginPlay () noexcept final;

    /** @brief Bridges the world Float64 tick to the derived Float32 OnTick hook; the cast lives here only. */
    void OnTick ( Float64 InDeltaTime ) noexcept final;

    /** @brief Bridges the world Float64 fixed tick to the derived Float32 OnFixedTick hook. */
    void OnFixedTick ( Float64 InDeltaTime ) noexcept final;

protected:

    /** @brief Queues one listed event in the actor event outbox; consumed by the world after the phase fence. */
    template <Concepts::CActorEvent TEvent> void Emit ( const TEvent &InEvent ) noexcept;
};

} // namespace Lumen

#include "Inline/TypedActor.inl"
