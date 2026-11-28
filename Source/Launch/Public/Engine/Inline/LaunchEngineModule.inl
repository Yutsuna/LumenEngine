/**
 * @file LaunchEngineModule.inl
 * @brief Inline and template implementation of LaunchEngineModule.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>
#include <Engine/LaunchEngineModule.hpp>

#include <Concepts/ConstructibleFrom.hpp>
#include <Concepts/SameAs.hpp>
#include <Meta/Reflection.hpp>
#include <Templates/Array.hpp>
#include <Templates/Hash.hpp>

#include <iterator>
#include <type_traits>
#include <utility>

namespace Lumen
{

namespace Launch
{

    namespace Internal
    {

        template <typename TType> [[nodiscard]] consteval FStringView CanonicalTypeName () noexcept
        {
#if defined( LUMEN_COMPILER_CLANG ) or defined( LUMEN_COMPILER_GCC )
            return __PRETTY_FUNCTION__;
#elif defined( LUMEN_COMPILER_MSVC )
            return __FUNCSIG__;
#else
            return Meta::TypeName<std::remove_cvref_t<TType>>();
#endif
        }

        template <typename TType> [[nodiscard]] consteval FStringView QualifiedModuleNameOf () noexcept
        {
            return CanonicalTypeName<std::remove_cvref_t<TType>>();
        }

        /**
         * @brief Module identity is Core's stable FNV-1a type hash: one implementation for the whole engine,
         *        no module-local duplicate and no cross-TU drift.
         */
        template <typename TType> [[nodiscard]] consteval FModuleId ModuleIdOf () noexcept
        {
            return FHash::TypeHash<std::remove_cvref_t<TType>>();
        }

        template <typename TType> [[nodiscard]] consteval FStringView ModuleNameOf () noexcept
        {
#if LUMEN_HAS_REFLECTION
            return Meta::TypeName<std::remove_cvref_t<TType>>();
#else
            return QualifiedModuleNameOf<TType>();
#endif
        }

        /** @brief Compile-time membership test built on Core's CSameAs concept. */
        template <typename TTarget, typename TList> inline constexpr Bool TListContainsV = false;

        template <typename TTarget, typename... Ts>
        inline constexpr Bool TListContainsV<TTarget, TModuleList<Ts...>> =
            ( ::Lumen::Concepts::CSameAs<std::remove_cvref_t<TTarget>, std::remove_cvref_t<Ts>> or ... );

        template <typename TModule> struct TGetRequires
        {
            using Type = TModuleList<>;
        };
        template <typename TModule>
            requires requires { typename TModule::FRequires; }
        struct TGetRequires<TModule>
        {
            using Type = TModule::FRequires;
        };

        template <typename TModule> struct TGetOptionalRequires
        {
            using Type = TModuleList<>;
        };
        template <typename TModule>
            requires requires { typename TModule::FOptionalRequires; }
        struct TGetOptionalRequires<TModule>
        {
            using Type = TModule::FOptionalRequires;
        };

        template <typename TModule> struct TGetBefore
        {
            using Type = TModuleList<>;
        };
        template <typename TModule>
            requires requires { typename TModule::FBefore; }
        struct TGetBefore<TModule>
        {
            using Type = TModule::FBefore;
        };

        template <typename TModule> struct TGetProvides
        {
            using Type = TModuleList<>;
        };
        template <typename TModule>
            requires requires { typename TModule::FProvides; }
        struct TGetProvides<TModule>
        {
            using Type = TModule::FProvides;
        };

        template <typename TModule, typename = void> struct THasDeclaredTick : std::false_type
        {
        };

        template <typename TModule>
        struct THasDeclaredTick<TModule, TVoidT<decltype( &TModule::Tick )>>
            : std::bool_constant<not std::is_same_v<decltype( &TModule::Tick ), decltype( &IEngineModule::Tick )>>
        {
        };

        template <typename TModule, typename = void> struct THasDeclaredFixedTick : std::false_type
        {
        };

        template <typename TModule>
        struct THasDeclaredFixedTick<TModule, TVoidT<decltype( &TModule::FixedTick )>>
            : std::bool_constant<not std::is_same_v<decltype( &TModule::FixedTick ), decltype( &IEngineModule::FixedTick )>>
        {
        };

        template <typename TModule, typename TService> [[nodiscard]] void *UpcastService ( IEngineModule *const InBase ) noexcept
        {
            static_assert( std::is_base_of_v<TService, TModule>, "Module must derive from every service listed in FProvides." );
            return static_cast<TService *>( static_cast<TModule *>( InBase ) );
        }

        template <typename... Ts> struct TDepStorage
        {
            static constexpr TArray<FModuleDep, sizeof...( Ts )> Items = {
                FModuleDep{
                    .Id            = ModuleIdOf<Ts>(),
                    .Name          = ModuleNameOf<Ts>(),
                    .QualifiedName = QualifiedModuleNameOf<Ts>(),
                }...,
            };
        };

        template <typename TModule, typename... TServices> struct TProvideStorage
        {
            static constexpr TArray<FServiceProvider, 1 + sizeof...( TServices )> Items = {
                FServiceProvider{
                    .Id            = ModuleIdOf<TModule>(),
                    .Name          = ModuleNameOf<TModule>(),
                    .QualifiedName = QualifiedModuleNameOf<TModule>(),
                    .Upcast        = &UpcastService<TModule, TModule>,
                },
                FServiceProvider{
                    .Id            = ModuleIdOf<TServices>(),
                    .Name          = ModuleNameOf<TServices>(),
                    .QualifiedName = QualifiedModuleNameOf<TServices>(),
                    .Upcast        = &UpcastService<TModule, TServices>,
                }...,
            };
        };

        template <typename... Ts> [[nodiscard]] consteval TSpan<const FModuleDep> MakeDepSpan ( TModuleList<Ts...> ) noexcept
        {
            if constexpr ( sizeof...( Ts ) == 0 )
            {
                return {};
            }
            else
            {
                return TSpan<const FModuleDep>( TDepStorage<Ts...>::Items.data(), TDepStorage<Ts...>::Items.size() );
            }
        }

        template <typename TModule, typename... TServices>
        [[nodiscard]] consteval TSpan<const FServiceProvider> MakeProvideSpan ( TModuleList<TServices...> ) noexcept
        {
            return TSpan<const FServiceProvider>( TProvideStorage<TModule, TServices...>::Items.data(),
                                                  TProvideStorage<TModule, TServices...>::Items.size() );
        }

        template <typename TModule> [[nodiscard]] consteval TSpan<const FStringView> ResolveCliOptions () noexcept
        {
            if constexpr ( requires {
                               std::data( TModule::CliOptions );
                               std::size( TModule::CliOptions );
                           } )
            {
                return TSpan<const FStringView>( std::data( TModule::CliOptions ), std::size( TModule::CliOptions ) );
            }
            else
            {
                return {};
            }
        }

        template <typename TModule> [[nodiscard]] consteval ETickPhase ResolveTickPhase () noexcept
        {
            if constexpr ( requires { TModule::TickPhase; } )
            {
                return TModule::TickPhase;
            }
            else
            {
                return ETickPhase::Update;
            }
        }

        template <typename TModule> [[nodiscard]] consteval Int32 ResolveLoadPriority () noexcept
        {
            if constexpr ( requires { TModule::LoadPriority; } )
            {
                return TModule::LoadPriority;
            }
            else
            {
                return 0;
            }
        }

        template <typename TModule>
        [[nodiscard]] Bool DefaultIsEnabled ( const FLaunchEngineConfig &InConfig, const FCommandLine &InCommandLine ) noexcept
        {
            if constexpr ( requires {
                               { TModule::IsEnabled( InConfig, InCommandLine ) } -> ::Lumen::Concepts::CSameAs<Bool>;
                           } )
            {
                return TModule::IsEnabled( InConfig, InCommandLine );
            }
            else if constexpr ( requires {
                                    { TModule::IsEnabled( InConfig ) } -> ::Lumen::Concepts::CSameAs<Bool>;
                                } )
            {
                static_cast<void>( InCommandLine );
                return TModule::IsEnabled( InConfig );
            }
            else
            {
                static_cast<void>( InConfig );
                static_cast<void>( InCommandLine );
                return true;
            }
        }

        struct FDependencyAccess
        {
            template <typename TDerived>
            static void SetEnvironment ( TModule<TDerived> &InBase,
                                         const FLaunchEngineConfig &InConfig,
                                         const FCommandLine &InCommandLine ) noexcept
            {
                InBase.Config      = &InConfig;
                InBase.CommandLine = &InCommandLine;
            }

            template <typename TModule>
            [[nodiscard]] static TLaunchResult<void> Bind ( TModule &InModule, const FModuleContext &InContext ) noexcept
            {
                Bool bMissing = false;
                if constexpr ( requires { typename TModule::FDependencies; } )
                {
                    Meta::ForEachMember( InModule.Deps, [&] ( FStringView, auto &InField ) noexcept
                    {
                        using FField                          = std::remove_cvref_t<decltype( InField )>;
                        constexpr EServiceDependencyKind Kind = TServiceDependencyTraits<FField>::Kind;
                        if constexpr ( Kind != EServiceDependencyKind::None )
                        {
                            using FService = TServiceDependencyTraits<FField>::FService;
                            if constexpr ( Kind == EServiceDependencyKind::Multiple )
                            {
                                InField.Instances.clear();
                                const TVector<void *> Providers = InContext.FindAllRaw( ModuleIdOf<FService>() );
                                InField.Instances.reserve( Providers.size() );
                                Algo::ForEach(Providers, [&InField] ( void *const Provider ) { InField.Instances.push_back( static_cast<FService *>( Provider ) ); });
                            }
                            else
                            {
                                FService *const Provider = static_cast<FService *>( InContext.FindRaw( ModuleIdOf<FService>() ) );
                                if constexpr ( Kind == EServiceDependencyKind::Required )
                                {
                                    bMissing |= Provider == nullptr;
                                }
                                InField.Instance = Provider;
                            }
                        }
                    } );
                }
                if ( bMissing )
                {
                    return LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::ModuleCreationFailed,
                                          "A required service dependency is missing" );
                }
                return {};
            }

            template <typename TModule> static void NotifyBound ( TModule &InModule ) noexcept
            {
                if constexpr ( requires { typename TModule::FDependencies; } )
                {
                    Meta::ForEachMember( InModule.Deps, [&InModule] ( FStringView, auto &InField ) noexcept
                    {
                        using FField                          = std::remove_cvref_t<decltype( InField )>;
                        constexpr EServiceDependencyKind Kind = TServiceDependencyTraits<FField>::Kind;
                        if constexpr ( Kind == EServiceDependencyKind::Observed )
                        {
                            using FService =  TServiceDependencyTraits<FField>::FService;
                            static_assert( requires( TModule &Module, FService &Service ) { Module.OnBound( Service ); },
                                           "TObservedService requires OnBound(Service&)." );
                            if ( InField.Instance != nullptr )
                            {
                                InModule.OnBound( *InField.Instance );
                                InField.bBound = true;
                            }
                        }
                        else if constexpr ( Kind == EServiceDependencyKind::Optional )
                        {
                            using FService =  TServiceDependencyTraits<FField>::FService;
                            static_assert( not requires( TModule &Module, FService &Service ) { Module.OnBound( Service ); },
                                           "Use TObservedService for a service with binding callbacks." );
                        }
                    } );
                }
                else
                {
                    static_cast<void>( InModule );
                }
            }

            template <typename TModule> static void Unbind ( TModule &InModule ) noexcept
            {
                if constexpr ( requires { typename TModule::FDependencies; } )
                {
                    Meta::ForEachMember( InModule.Deps, [&InModule] ( FStringView, auto &InField ) noexcept
                    {
                        using FField                          = std::remove_cvref_t<decltype( InField )>;
                        constexpr EServiceDependencyKind Kind = TServiceDependencyTraits<FField>::Kind;
                        if constexpr ( Kind == EServiceDependencyKind::Multiple )
                        {
                            InField.Instances.clear();
                        }
                        else if constexpr ( Kind == EServiceDependencyKind::Observed )
                        {
                            static_assert(
                                requires( TModule &Module,  TServiceDependencyTraits<FField>::FService &Service ) {
                                    Module.OnUnbound( Service );
                                }, "TObservedService requires OnUnbound(Service&)." );
                            if ( InField.Instance != nullptr and InField.bBound )
                            {
                                InModule.OnUnbound( *InField.Instance );
                            }
                            InField.Instance = nullptr;
                            InField.bBound   = false;
                        }
                        else if constexpr ( Kind != EServiceDependencyKind::None )
                        {
                            InField.Instance = nullptr;
                        }
                    } );
                }
                else
                {
                    static_cast<void>( InModule );
                }
            }
            template <typename TModule>
            static void UnbindSelected ( TModule &InModule, const TSpan<const FModuleId> InRemoved ) noexcept
            {
                if constexpr ( requires { typename TModule::FDependencies; } )
                {
                    Meta::ForEachMember( InModule.Deps, [&] ( FStringView, auto &InField ) noexcept
                    {
                        using FField                          = std::remove_cvref_t<decltype( InField )>;
                        constexpr EServiceDependencyKind Kind = TServiceDependencyTraits<FField>::Kind;
                        if constexpr ( Kind == EServiceDependencyKind::Optional or Kind == EServiceDependencyKind::Observed or
                                       Kind == EServiceDependencyKind::Multiple )
                        {
                            using FService     =  TServiceDependencyTraits<FField>::FService;
                            const FModuleId Id = ModuleIdOf<FService>();
                            Bool bRemoved      = false;

                            Algo::ForEach(InRemoved, [&bRemoved, Id] ( const FModuleId Removed ) { bRemoved |= Removed == Id; });
                            if ( not bRemoved )
                            {
                                return;
                            }
                            if constexpr ( Kind == EServiceDependencyKind::Multiple )
                            {
                                InField.Instances.clear();
                            }
                            else if constexpr ( Kind == EServiceDependencyKind::Observed )
                            {
                                if ( InField.Instance != nullptr and InField.bBound )
                                {
                                    InModule.OnUnbound( *InField.Instance );
                                }
                                InField.Instance = nullptr;
                                InField.bBound   = false;
                            }
                            else
                            {
                                InField.Instance = nullptr;
                            }
                        }
                    } );
                }
                else
                {
                    static_cast<void>( InModule );
                    static_cast<void>( InRemoved );
                }
            }

            template <typename TModule>
            static void
            BindSelected ( TModule &InModule, const FModuleContext &InContext, const TSpan<const FModuleId> InAdded ) noexcept
            {
                if constexpr ( requires { typename TModule::FDependencies; } )
                {
                    Meta::ForEachMember( InModule.Deps, [&] ( FStringView, auto &InField ) noexcept
                    {
                        using FField                          = std::remove_cvref_t<decltype( InField )>;
                        constexpr EServiceDependencyKind Kind = TServiceDependencyTraits<FField>::Kind;
                        if constexpr ( Kind == EServiceDependencyKind::Optional or Kind == EServiceDependencyKind::Observed or
                                       Kind == EServiceDependencyKind::Multiple )
                        {
                            using FService     =  TServiceDependencyTraits<FField>::FService;
                            const FModuleId Id = ModuleIdOf<FService>();
                            Bool bAdded        = false;
                            Algo::ForEach(InAdded, [&bAdded, Id] ( const FModuleId Added ) { bAdded |= Added == Id; });
                            if ( not bAdded )
                            {
                                return;
                            }
                            if constexpr ( Kind == EServiceDependencyKind::Multiple )
                            {
                                InField.Instances.clear();
                                const TVector<void *> Providers = InContext.FindAllRaw( Id );
                                Algo::ForEach(Providers, [&InField] ( void *const Provider ) { InField.Instances.push_back( static_cast<FService *>( Provider ) ); });
                            }
                            else if ( InField.Instance == nullptr )
                            {
                                InField.Instance = static_cast<FService *>( InContext.FindRaw( Id ) );
                                if constexpr ( Kind == EServiceDependencyKind::Observed )
                                {
                                    if ( InField.Instance != nullptr )
                                    {
                                        InModule.OnBound( *InField.Instance );
                                        InField.bBound = true;
                                    }
                                }
                            }
                        }
                    } );
                }
                else
                {
                    static_cast<void>( InModule );
                    static_cast<void>( InContext );
                    static_cast<void>( InAdded );
                }
            }
        };

        template <typename TModule, EServiceDependencyKind Kind> [[nodiscard]] consteval USize DependencyCount () noexcept
        {
            if constexpr ( requires { typename TModule::FDependencies; } )
            {
                USize Count = 0ULL;
                typename TModule::FDependencies Dependencies{};
                Meta::ForEachMember( Dependencies, [&Count] ( FStringView, auto &InField ) noexcept
                {
                    using FField = std::remove_cvref_t<decltype( InField )>;
                    Count += TServiceDependencyTraits<FField>::Kind == Kind ? 1ULL : 0ULL;
                } );
                return Count;
            }
            else
            {
                return 0ULL;
            }
        }

        template <typename TModule, EServiceDependencyKind Kind> [[nodiscard]] consteval auto MakeDependencies () noexcept
        {
            TArray<FModuleDep, DependencyCount<TModule, Kind>()> Dependencies{};
            if constexpr ( Dependencies.size() != 0ULL )
            {
                USize Index = 0ULL;
                typename TModule::FDependencies Fields{};
                Meta::ForEachMember( Fields, [&Dependencies, &Index] ( FStringView, auto &InField ) noexcept
                {
                    using FField = std::remove_cvref_t<decltype( InField )>;
                    if constexpr ( TServiceDependencyTraits<FField>::Kind == Kind )
                    {
                        using FService        =  TServiceDependencyTraits<FField>::FService;
                        Dependencies[Index++] = FModuleDep{
                            .Id            = ModuleIdOf<FService>(),
                            .Name          = ModuleNameOf<FService>(),
                            .QualifiedName = QualifiedModuleNameOf<FService>(),
                        };
                    }
                } );
            }
            return Dependencies;
        }

        template <typename TModule, EServiceDependencyKind Kind>
        [[nodiscard]] consteval TSpan<const FModuleDep> MakeDependencySpan () noexcept
        {
            static constexpr auto Dependencies = MakeDependencies<TModule, Kind>();
            return TSpan<const FModuleDep>( Dependencies.data(), Dependencies.size() );
        }

        template <typename TModule> [[nodiscard]] consteval TSpan<const FModuleDep> ResolveRequiredDependencies () noexcept
        {
            if constexpr ( requires { typename TModule::FDependencies; } )
            {
                static_assert( not requires { typename TModule::FRequires; },
                               "Use FDependencies instead of mixing old and new dependency declarations." );
                return MakeDependencySpan<TModule, EServiceDependencyKind::Required>();
            }
            else
            {
                return MakeDepSpan( typename TGetRequires<TModule>::Type{} );
            }
        }

        template <typename TModule> [[nodiscard]] consteval TSpan<const FModuleDep> ResolveOptionalDependencies () noexcept
        {
            if constexpr ( requires { typename TModule::FDependencies; } )
            {
                static_assert( not requires { typename TModule::FOptionalRequires; },
                               "Use FDependencies instead of mixing old and new dependency declarations." );
                static constexpr auto Optional = MakeDependencies<TModule, EServiceDependencyKind::Optional>();
                static constexpr auto Observed = MakeDependencies<TModule, EServiceDependencyKind::Observed>();
                static constexpr auto Combined = [] () consteval
                {
                    TArray<FModuleDep, Optional.size() + Observed.size()> Result{};
                    USize Index = 0ULL;
                    Algo::ForEach(Optional, [&Result, &Index] ( const FModuleDep &Dependency ) { Result[Index++] = Dependency; });
                    Algo::ForEach(Observed, [&Result, &Index] ( const FModuleDep &Dependency ) { Result[Index++] = Dependency; });
                    return Result;
                }();
                return TSpan<const FModuleDep>( Combined.data(), Combined.size() );
            }
            else
            {
                return MakeDepSpan( typename TGetOptionalRequires<TModule>::Type{} );
            }
        }

        template <typename TModule> [[nodiscard]] consteval TSpan<const FModuleDep> ResolveMultipleDependencies () noexcept
        {
            if constexpr ( requires { typename TModule::FDependencies; } )
            {
                return MakeDependencySpan<TModule, EServiceDependencyKind::Multiple>();
            }
            else
            {
                return {};
            }
        }

        template <typename TModule>
        void DefaultTick ( IEngineModule *const InModule, const Float64 InDeltaSeconds, const Float64 InAlpha ) noexcept
        {
            if constexpr ( THasDeclaredTick<TModule>::value )
            {
                static_cast<TModule *>( InModule )->Tick( InDeltaSeconds, InAlpha );
            }
            else
            {
                static_cast<void>( InModule );
                static_cast<void>( InDeltaSeconds );
                static_cast<void>( InAlpha );
            }
        }

        template <typename TModule> void DefaultFixedTick ( IEngineModule *const InModule, const Float64 InDeltaSeconds ) noexcept
        {
            if constexpr ( THasDeclaredFixedTick<TModule>::value )
            {
                static_cast<TModule *>( InModule )->FixedTick( InDeltaSeconds );
            }
            else
            {
                static_cast<void>( InModule );
                static_cast<void>( InDeltaSeconds );
            }
        }

        template <typename TModule> void DefaultUnbind ( IEngineModule *const InModule ) noexcept
        {
            if constexpr ( std::is_base_of_v<Launch::TModule<TModule>, TModule> )
            {
                FDependencyAccess::Unbind( *static_cast<TModule *>( InModule ) );
            }
            else
            {
                static_cast<void>( InModule );
            }
        }

        template <typename TModule>
        void DefaultUnbindServices ( IEngineModule *const InModule, const TSpan<const FModuleId> InRemoved ) noexcept
        {
            if constexpr ( std::is_base_of_v<Launch::TModule<TModule>, TModule> )
            {
                FDependencyAccess::UnbindSelected( *static_cast<TModule *>( InModule ), InRemoved );
            }
            else
            {
                static_cast<void>( InModule );
                static_cast<void>( InRemoved );
            }
        }

        template <typename TModule>
        void DefaultBindServices ( IEngineModule *const InModule,
                                   const FModuleContext &InContext,
                                   const TSpan<const FModuleId> InAdded ) noexcept
        {
            if constexpr ( std::is_base_of_v<Launch::TModule<TModule>, TModule> )
            {
                FDependencyAccess::BindSelected( *static_cast<TModule *>( InModule ), InContext, InAdded );
            }
            else
            {
                static_cast<void>( InModule );
                static_cast<void>( InContext );
                static_cast<void>( InAdded );
            }
        }

        template <typename TModule> [[nodiscard]] FModuleResult DefaultCreate ( const FModuleContext &InContext ) noexcept
        {
            if constexpr ( std::is_base_of_v<Launch::TModule<TModule>, TModule> )
            {
                TUniquePtr<TModule> Module = MakeUnique<TModule>();
                FDependencyAccess::SetEnvironment( *Module, InContext.GetConfig(), InContext.GetCommandLine() );
                TLaunchResult<void> Bound = FDependencyAccess::Bind( *Module, InContext );
                if ( not Bound )
                {
                    FDependencyAccess::Unbind( *Module );
                    return MakeUnexpected( Bound.Error() );
                }
                if constexpr ( requires( TModule &InModule ) { InModule.Initialize(); } )
                {
                    TLaunchResult<void> Initialized = Module->Initialize();
                    if ( not Initialized )
                    {
                        FDependencyAccess::Unbind( *Module );
                        return MakeUnexpected( Initialized.Error() );
                    }
                }
                else if constexpr ( requires( TModule &InModule, const FModuleEnvironment &InEnvironment ) {
                                        InModule.Initialize( InEnvironment );
                                    } )
                {
                    const FModuleEnvironment Environment{ .Config=InContext.GetConfig(), .CommandLine=InContext.GetCommandLine() };
                    TLaunchResult<void> Initialized = Module->Initialize( Environment );
                    if ( not Initialized )
                    {
                        FDependencyAccess::Unbind( *Module );
                        return MakeUnexpected( Initialized.Error() );
                    }
                }
                FDependencyAccess::NotifyBound( *Module );
                return TUniquePtr<IEngineModule>( std::move( Module ) );
            }
            else if constexpr ( requires( const TModuleContext<TModule> &Typed ) { TModule::Create( Typed ); } )
            {
                const TModuleContext<TModule> TypedContext( InContext );
                return TModule::Create( TypedContext )
                    .Transform( [] ( auto &&InPtr ) noexcept -> TUniquePtr<IEngineModule>
                {
                    return TUniquePtr<IEngineModule>( std::forward<decltype(InPtr)>( InPtr ) );
                } );
            }
            /** INFO: An empty argument list means default construction. */
            else if constexpr ( ::Lumen::Concepts::CConstructibleFrom<TModule, const TModuleContext<TModule> &> )
            {
                const TModuleContext<TModule> TypedContext( InContext );
                return TUniquePtr<IEngineModule>( MakeUnique<TModule>( TypedContext ) );
            }
            else if constexpr ( ::Lumen::Concepts::CConstructibleFrom<TModule> )
            {
                static_cast<void>( InContext );
                return TUniquePtr<IEngineModule>( MakeUnique<TModule>() );
            }
            else
            {
                static_cast<void>( InContext );
                static_assert( AlwaysFalseV<TModule>,
                               "Module must define Create(const TModuleContext<Self>&), "
                               "a constructor taking const TModuleContext<Self>&, or a default constructor." );
            }
        }

        template <typename TModule>
        void DefaultSetEnvironment ( IEngineModule *const InModule,
                                     const FLaunchEngineConfig &InConfig,
                                     const FCommandLine &InCommandLine ) noexcept
        {
            if constexpr ( std::is_base_of_v<Launch::TModule<TModule>, TModule> )
            {
                FDependencyAccess::SetEnvironment( *static_cast<TModule *>( InModule ), InConfig, InCommandLine );
            }
            else
            {
                static_cast<void>( InModule );
                static_cast<void>( InConfig );
                static_cast<void>( InCommandLine );
            }
        }

        template <typename TModule> [[nodiscard]] consteval Int32 ResolveSelectionPriority () noexcept
        {
            if constexpr ( requires { TModule::SelectionPriority; } )
            {
                return TModule::SelectionPriority;
            }
            return 0;
        }

        template <typename TModule> struct TModuleStorage
        {
            static_assert( std::is_base_of_v<IEngineModule, TModule>,
                           "LUMEN_REGISTER_MODULE requires a type derived from IEngineModule." );
            static_assert( not TListContainsV<TModule, typename TGetRequires<TModule>::Type>,
                           "A module cannot declare itself in FRequires." );

            static inline constinit FModuleDescriptor Descriptor = {
                .Id                = ModuleIdOf<TModule>(),
                .Name              = ModuleNameOf<TModule>(),
                .QualifiedName     = QualifiedModuleNameOf<TModule>(),
                .Provides          = MakeProvideSpan<TModule>( typename TGetProvides<TModule>::Type{} ),
                .Requires          = ResolveRequiredDependencies<TModule>(),
                .OptionalRequires  = ResolveOptionalDependencies<TModule>(),
                .MultipleRequires  = ResolveMultipleDependencies<TModule>(),
                .Before            = MakeDepSpan( typename TGetBefore<TModule>::Type{} ),
                .CliOptions        = ResolveCliOptions<TModule>(),
                .TickPhase         = ResolveTickPhase<TModule>(),
                .LoadPriority      = ResolveLoadPriority<TModule>(),
                .IsEnabled         = &DefaultIsEnabled<TModule>,
                .Create            = &DefaultCreate<TModule>,
                .Unbind            = &DefaultUnbind<TModule>,
                .FixedTickThunk    = THasDeclaredFixedTick<TModule>::value ? &DefaultFixedTick<TModule> : nullptr,
                .TickThunk         = THasDeclaredTick<TModule>::value ? &DefaultTick<TModule> : nullptr,
                .UnbindServices    = &DefaultUnbindServices<TModule>,
                .BindServices      = &DefaultBindServices<TModule>,
                .SelectionPriority = ResolveSelectionPriority<TModule>(),
                .SetEnvironment    = &DefaultSetEnvironment<TModule>,
            };
        };

    } // namespace Internal

    template <typename TDerived> const FLaunchEngineConfig &TModule<TDerived>::GetConfig () const noexcept
    {
        LUMEN_ASSERT( Config != nullptr );
        return *Config;
    }

    template <typename TDerived> const FCommandLine &TModule<TDerived>::GetCommandLine () const noexcept
    {
        LUMEN_ASSERT( CommandLine != nullptr );
        return *CommandLine;
    }

    template <typename TModule>
    TModuleContext<TModule>::TModuleContext ( const FModuleContext &InInner ) noexcept : Inner( InInner )
    {
        /** Empty */
    }

    template <typename TModule> template <typename TDep> TDep &TModuleContext<TModule>::Get () const noexcept
    {
        using FRequires = Internal::TGetRequires<TModule>::Type;
        static_assert( Internal::TListContainsV<TDep, FRequires>,
                       "Declare TDep in TModule::FRequires before calling InContext.Get<TDep>()." );

        void *const Ptr = Inner.FindRaw( Internal::ModuleIdOf<TDep>() );
        return *static_cast<TDep *>( Ptr );
    }

    template <typename TModule> template <typename TDep> TDep *TModuleContext<TModule>::Find () const noexcept
    {
        using FRequires = Internal::TGetRequires<TModule>::Type;
        using FOptional = Internal::TGetOptionalRequires<TModule>::Type;
        static_assert( Internal::TListContainsV<TDep, FRequires> or Internal::TListContainsV<TDep, FOptional>,
                       "Declare TDep in FRequires or FOptionalRequires before calling InContext.Find<TDep>()." );

        return static_cast<TDep *>( Inner.FindRaw( Internal::ModuleIdOf<TDep>() ) );
    }

    template <typename TModule> const FLaunchEngineConfig &TModuleContext<TModule>::GetConfig () const noexcept
    {
        return Inner.GetConfig();
    }

    template <typename TModule> const FCommandLine &TModuleContext<TModule>::GetCommandLine () const noexcept
    {
        return Inner.GetCommandLine();
    }

} // namespace Launch

} // namespace Lumen

/**
 * Registration
 */

#define LUMEN_REGISTER_MODULE_DETAIL_CONCAT_INNER( Left, Right ) Left##Right
#define LUMEN_REGISTER_MODULE_DETAIL_CONCAT( Left, Right ) LUMEN_REGISTER_MODULE_DETAIL_CONCAT_INNER( Left, Right )

#define LUMEN_REGISTER_MODULE_DETAIL_IMPL( ModuleType, UniqueId )                                                                  \
    namespace                                                                                                                      \
    {                                                                                                                              \
        [[maybe_unused]] const ::Lumen::Int32 LUMEN_REGISTER_MODULE_DETAIL_CONCAT( GAutoRegisterModule_, UniqueId ) =            \
            [] () noexcept -> ::Lumen::Int32                                                                                     \
        {                                                                                                                        \
            ::Lumen::Launch::RegisterModuleDescriptor(                                                                           \
                ::Lumen::Launch::Internal::TModuleStorage<ModuleType>::Descriptor );                                               \
            return 0;                                                                                                            \
        }(); \
    } // namespace
