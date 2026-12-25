# Core-first rule

**Before writing any function, class, container, string helper, locking
primitive, or platform call: check `Source/Core/Public/` first.** If Core
already provides it, use it: do not rewrite it, do not wrap a std type to
avoid Core.

That's your index reference for what Core offers and when to use each part:
`modules/Core.md`. Naming, typedefs and `noexcept` conventions come from
`rules/coding-style.md`; worked call-site recipes from
`.agents/skills/core-abstractions.md`.

## How to apply

1. Classify what you need: container? string? error/optional? sync primitive?
   file access? reflection? logging?
2. Look it up in `modules/Core.md` (or grep `Source/Core/Public/**`).
3. Found → use the Core type (`TVector`, `FStringView`, `FThread`,
   `FConditionVariable`, `HAL::FPlatformMutex`…) instead of `std::vector`,
   `std::string_view`, `std::thread`, `std::mutex`, … in your code.
4. Not found → use `std` **only for facilities Core has not implemented yet**
   (e.g. `std::tuple`, `std::index_sequence`). Do not
   hand-roll a replacement and do not wrap a std type to avoid Core. Then
   decide where the new utility belongs:
   - Genuinely generic and reusable by all modules → add it to **Core**
     (Public + Private + tests), then depend on it.
   - Only meaningful to one module → keep it in that module, but follow the
     same names/patterns as Core so it can graduate later.
5. If a std construct exists but Core's version adds guarantees (header-only,
   no allocation on hot path, i-cache-friendliness, lock-free semantics),
   Core's version wins: prefer `TVector`/`FStringView`/`FThread` over std in
   all public signatures and hot paths.

## std → Core map

Use the right-hand name whenever the left-hand facility is needed. Several
Core types are still aliases over `std` (`TVector`, `TArray`, `TMap`, `TPair`,
`TQueue`, `TVariant`, `TFunction` in `Templates/`; `TSpan` in
`Memory/Span.hpp`; `TAtomic`/`FAtomicFlag` in `Core/CoreTypes.hpp`); that does
not change the rule: use the Lumen name. Hand-written replacements live in
the same headers (`TOptional`, `TExpected`, ownership, threads, stop tokens,
condition variables, locks, the HAL and the algorithms).

| Need | std | Lumen Core |
| --- | --- | --- |
| Boolean | `bool` | `Bool` (`Core/CoreTypes.hpp`) |
| Character | `char` / `wchar_t` / `unsigned char` | `AnsiChar` / `WideChar` / `Byte` |
| Fixed-width integer | `std::int8_t`…`std::uint64_t`, `short` / `int` / `long long` | `Int8`…`UInt64` |
| Floating point | `float` / `double` | `Float32` / `Float64` |
| Size / index | `size_t` / `ptrdiff_t` | `USize` / `ISize` |
| Pointer-sized integer | `uintptr_t` / `intptr_t` | `UPtr` / `IPtr` |
| Null pointer type | `std::nullptr_t` | `NullPtrType` |
| Dependent false / void helper | `std::false_type` / `std::void_t` | `AlwaysFalseV` / `TVoid` / `TVoidT` (`Core/CoreTypes.hpp`) |
| Dynamic array | `std::vector` | `TVector<T>` (`Templates/Vector.hpp`) |
| Fixed array | `std::array` | `TArray<T, N>` (`Templates/Array.hpp`) |
| Hash map | `std::unordered_map` | `TMap<K, V>` (`Templates/Map.hpp`) |
| Pair | `std::pair` | `TPair<A, B>` (`Templates/Pair.hpp`) |
| FIFO | `std::queue` | `TQueue<T>` (`Templates/Queue.hpp`) |
| Variant | `std::variant` | `TVariant<…>` (`Templates/Variant.hpp`) |
| Variant visitation | hand-written overload set for `std::visit` | `Meta::Overloaded` (`Meta/Overloaded.hpp`) |
| Maybe-value | `std::optional` | `TOptional<T>` (`Templates/Optional.hpp`) |
| Error value | `std::expected` | `TExpected<T, E>` + `TUnexpected<E>`, `Unexpect`, `MakeUnexpected` (`Templates/Expected.hpp`, `Templates/Unexpected.hpp`) |
| Monadic pipeline | ad-hoc `if` chains | `FMonadic`: `Transform` / `AndThen` / `OrElse` / `Inspect` / `ValueOr` / `ValueOrElse` (`Templates/Monadic.hpp`; inherited by `TOptional`, `TExpected` and non-array `TUniquePtr`) |
| Callable | `std::function` | `TFunction<Signature>` (`Templates/Function.hpp`) |
| Events / multicast callbacks | hand-rolled listener arrays | `TMulticastDelegate<TArgs...>`, `FSubscription`, `TDelegateCallback<TArgs...>` (`Services/MulticastDelegate.hpp`; call `Reserve` before `Subscribe`) |
| String / view | `std::string` / `std::string_view` | `FString` / `FStringView` |
| Span | `std::span` | `TSpan<T>` (`Memory/Span.hpp`) |
| Unique ownership | `std::unique_ptr` / `std::make_unique` | `TUniquePtr<T>` / `MakeUnique<T>` |
| Shared ownership | `std::shared_ptr` / `std::make_shared` | `TSharedPtr<T>` / `TSharedRef<T>`; `MakeShared<T>()` returns a `TSharedRef<T>`, `MakeShareable(ptr)` adopts a raw pointer, `MakeSharedRef` builds from an existing controller, `StaticCastSharedPtr`/`StaticCastSharedRef` for casts (`Memory/SharedPtr.hpp`) |
| Bitmask enum operators | hand-rolled bitwise overloads | `LUMEN_ENUM_FLAGS` (`Core/EnumFlags.hpp`) |
| Reuse control base | `= delete` on every class | `FNonCopyable` / `FNonMovable` (`Core/NonCopyable.hpp`, `Core/NonMovable.hpp`) |
| Thread | `std::thread`, `std::jthread` | `FThread` (`Thread/Thread.hpp`) |
| Cooperative stop | `std::stop_token` / `std::stop_source` / `std::stop_callback` | `FStopToken` / `FStopSource` / `FStopCallback` |
| Mutex | `std::mutex` | `HAL::FPlatformMutex` (`HAL/PlatformMutex.hpp`) |
| Shared mutex | `std::shared_mutex` | `HAL::FPlatformSharedMutex` |
| Recursive mutex | `std::recursive_mutex` | `HAL::FPlatformRecursiveSharedMutex` |
| Spin lock |: (hand-rolled) | `HAL::FPlatformSpinLockMutex` |
| Condition variable | `std::condition_variable` | `FConditionVariable` (`Templates/ConditionVariable.hpp`) |
| RAII lock | `std::lock_guard` / `std::unique_lock` / `std::shared_lock` | `HAL::TLockGuard` / `HAL::TUniqueLock` / `HAL::TSharedLock` |
| Atomic | `std::atomic<T>` / `std::atomic_flag` | `TAtomic<T>` / `FAtomicFlag` (`Core/CoreTypes.hpp`) |
| Atomic bitset | `std::bitset` + manual locks | `FAtomicBitset` (`Templates/AtomicBitset.hpp`) |
| Address-based wait/wake | `std::atomic::wait` / raw futex syscalls | `HAL::FPlatformFutex` (`HAL/PlatformFutex.hpp`) |
| Native thread backend | `pthread_*` / Win32 threads | `HAL::FPlatformThread` (`HAL/PlatformThread.hpp`): prefer `FThread` |
| Timing / sleeping | `std::chrono`, `std::this_thread::sleep_for` | `HAL::FPlatformTime` (`HAL/PlatformTime.hpp`) |
| CPU time and memory of this process | raw `GetProcessTimes` / `getrusage` / `/proc` reads | `HAL::FPlatformResources::Sample` (`HAL/PlatformResources.hpp`) |
| OS signal handling | `std::signal` | `HAL::FPlatformSignal` / `HAL::FSignal` (`HAL/PlatformSignal.hpp`) |
| Dynamic library loading | raw `dlopen` / `LoadLibrary` / `GetProcAddress` | `HAL::FPlatformDynamicLibrary`, `HAL::FDynamicLibraryError` (`HAL/PlatformDynamicLibrary.hpp`) |
| Lock-free bounded SPMC queue | hand-rolled ring buffer | `Thread::TSPMCQueue<T>` (`Thread/SPMCQueue.hpp`) |
| Lock-free latest snapshot | mutex + copy | `Thread::TTripleBuffer<T>` (`Thread/TripleBuffer.hpp`) |
| Index / descriptor allocation | hand-rolled free list or bitmap | `FIndiceAllocator` / `FIndiceHeapAllocator` (`Memory/IndiceAllocator.hpp`) |
| Path / file / directory | `std::filesystem` | `Filesystem::FPath`, `FFile`, `FDirectory`, `IFileSystem`, `IFileHandle` (`Filesystem/*.hpp`) |
| Logging | `printf` / `std::cout` | `FLogger`, `FLogCategory`, `LUMEN_LOG*` (`Logging/*.hpp`) |
| Enum → name / reflection / JSON | ad-hoc `switch` / macros | `CReflected`, `Meta::EnumName`, `Meta::EnumQualifiedName` (`Meta/Reflection.hpp`), `Parser::ToJSON` (`Parser/ParserJSON.hpp`) |
| Invoke | `std::invoke` | `Invoke`, `TInvokeResult` / `TInvokeResultT`, `TIsInvocable` / `TIsInvocableV` (`Templates/Invoke.hpp`) |
| Sort | `std::sort` / `std::stable_sort` | `Algo::Sort` / `Algo::StableSort` (`Algo/Sort.hpp`; introsort variants in `Algo/{IntroSort,QuickSort,HeapSort,InsertionSort}.hpp`) |
| Range access / traits | `std::ranges` | `Algo::Begin` / `End` / `IterMove`, `Concepts::CRange` / `CInputRange` / `CBorrowedRange` (`Algo/Range.hpp`) |
| Find | `std::find*` | `Algo::Find*` + `…OrNone` (`Algo/Find.hpp`) |
| Glob match (`*`, `?`) | hand-rolled matcher | `MatchesWildcard( Pattern, Text )` (`String/StringUtils.hpp`) |
| Replace every occurrence in a text | hand-rolled `find`/`replace` loop | `ReplaceAll( Text, Pattern, Replacement )` (`String/StringUtils.hpp`) |
| Case-insensitive compare / prefix | hand-rolled `tolower` loop | `EqualsIgnoreCase` / `StartsWithIgnoreCase` (`String/StringUtils.hpp`) |
| Build a list or lines of text | hand-rolled separator flag | `JoinStrings` / `AppendSeparated` / `AppendLine` (`String/StringUtils.hpp`) |
| Name from a script used as a file or a path segment | hand-rolled character check | `IsPlainName` (`String/StringUtils.hpp`) |
| Decode UTF-8 / UTF-16 | hand-rolled decoder | `DecodeUTF8` / `DecodeUTF16`, `AppendUTF8` to encode (`String/StringUtils.hpp`) |
| Dotted path or `Name=Value` tokens | hand-rolled split | `Parser::FindPath` / `AssignPath` / `ReadAssignments` (`Parser/ParserPath.hpp`) |
| Change only some fields of a value | a second struct of optionals, copied field by field | `Parser::TPatch<T>` (`Parser/ParserPatch.hpp`) |
| Dependency order | hand-rolled Kahn or DFS | `Algo::TopologicalSort` (`Algo/TopologicalSort.hpp`) |
| React to changed files | timestamp bookkeeping | `Filesystem::FFileWatcher` (`Filesystem/FileWatcher.hpp`) |
| Receive the engine log | patching `FLogger` | `ILogSink` + `FLogger::AddSink` (`Logging/LogSink.hpp`) |
| Value crossing the console or a script | hand-written conversion | `Script::ToValue` / `FromValue` (`Script/ScriptMarshal.hpp`); failures through `Script::MakeScriptFailure` |
| For-each | `std::for_each` | `Algo::ForEach` / `Algo::ForEachUntil` (`Algo/ForEach.hpp`) |
| Any match | `std::any_of` | `Algo::AnyOf` (`Algo/Any.hpp`) |
| Range equality | `std::equal` | `Algo::Equal` (`Algo/Equal.hpp`) |
| Type hash | `std::hash` (where applicable) | `FHash::TypeHash<T>()` (`Templates/Hash.hpp`) |
| Mean, median, percentiles of a series | hand-rolled sort and index | `Maths::ComputeSampleStatistics` (`Maths/Statistics.hpp`) |
| Bit reinterpretation | `std::bit_cast` | `BitCast<To>(From)` (`Templates/Bit.hpp`) |

Platform, compiler and build-level definitions come from
`Core/CoreDefinitions.hpp`: gate platform code with `LUMEN_PLATFORM_*`,
`LUMEN_ARCH_*` and `LUMEN_COMPILER_*` instead of raw `_WIN32`, `__linux__`,
`__clang__`, etc.; use `LUMEN_FORCE_INLINE`/`LUMEN_NO_INLINE`,
`LUMEN_UNUSED` and `LUMEN_EXIT_SUCCESS`/`LUMEN_EXIT_FAILURE` instead of
compiler-specific attributes or literal exit codes. Use `LUMEN_ASSERT` for
runtime preconditions: it traps on an `[[unlikely]]` branch in Debug and is
removed under `NDEBUG`; use `static_assert` for compile-time invariants.

Facilities with no Core equivalent (`std::tuple`, `std::index_sequence`,
non-atomic `std::bitset`) remain allowed until Core grows one.
Range access and range concepts use `Algo/Range.hpp`, not `std::ranges`.

## Concepts: use Core's, not std's

`Concepts/*.hpp` defines the project concepts. Use them in template
constraints instead of spelling out `std::constructible_from`,
`std::convertible_to`, `std::same_as`, `std::invocable`, etc.

| Header | Concept |
| --- | --- |
| `Concepts/ConstructibleFrom.hpp` | `CConstructibleFrom` |
| `Concepts/ConvertibleTo.hpp` | `CConvertibleTo` |
| `Concepts/Boolean.hpp` | `CIsBool` |
| `Concepts/Numeric.hpp` | `CIsIntegral`, `CIsFloatingPoint`, `CIsArithmetic`, `CIsSignedIntegral`, `CIsUnsignedIntegral`, `CIsNumber` |
| `Concepts/RemoveCv.hpp` | `TRemoveCvV` / `TRemoveCVvVT` (trait, not a concept) |
| `Concepts/IsInvocable.hpp` | `CIsInvocable` (in `Lumen::Concepts`) |
| `Concepts/IsLockable.hpp` | `CIsLockable` |
| `Concepts/IsStringLike.hpp` | `CIsStringLike` |
| `Concepts/IsVoid.hpp` | `CIsVoid` |
| `Concepts/SameAs.hpp` | `CSameAs`, `CIsSame` |
| `Algo/Range.hpp` | `CRange`, `CInputRange`, `CRandomAccessRange`, `CCommonRange`, `CBorrowedRange` |
| `Concepts/Sortable.hpp` | `CSortableRange` |
| `Concepts/TriviallyCopyable.hpp` | `CTriviallyCopyable` |
| `Templates/Invoke.hpp` | `CIsInvocable` (in `Lumen`, companion to `Invoke`) |
| `Templates/Monadic.hpp` | `CMonadic`, `CTransformable`, `CBindable`, `CRecoverable` |
| `Meta/Reflection.hpp` | `CReflected` |
| `Templates/MonadicDetails.hpp` | `CHasValueMember`, `CBoolTestable`, `CHasError`, `CHasFailHook`, `CHasEmplaceHook`: hooks for custom monadic containers, not call sites |
| `Tests/UnitTestsAssert.hpp` | `CFormattableOrEnum`: test framework only |

Concept names follow `rules/coding-style.md`: PascalCase with a `C` prefix.

## TOptional / TExpected / Monadic are mandatory

**Lumen is `noexcept` by definition: no exceptions are tolerated anywhere
in engine code.** Absence and failure therefore cannot be signalled by
throwing; they are part of the type system:

- **Absence** → `TOptional<T>` (`Templates/Optional.hpp`).
- **Failure** → `TExpected<T, E>` (`Templates/Expected.hpp`,
  pre-built errors carried by `TUnexpected` from `Templates/Unexpected.hpp`).
- **Pipeline** → combine results with the **Monadic** operations of
  `Templates/Monadic.hpp`: `Transform` (T->U), `AndThen` (bind into another
  valid value), `OrElse` (recover from an error), `Inspect` (peek without
  changing the container), `ValueOr` (unwrap with a fallback) and
  `ValueOrElse` (lazy fallback). Do not
  unwrap with ad-hoc `if (opt) {...}` chains across a public API; express the
  whole flow monadically.

For signatures, the propagation macros, worked recipes and pitfalls, follow
the section below and `.agents/skills/core-abstractions.md`.

Why this is enforced:

- **Paradigm**: error handling and absence are explicit in signatures;
  `Transform`/`AndThen`/`OrElse`/`Inspect`/`ValueOr`/`ValueOrElse` compose
  failure handling once, instead of repeating checks at every call site.
- **Safety**: nothing can escape a `noexcept` frame or an actor boundary;
  the compiler forces callers to consume the `TOptional`/expected value, so
  ignored error states become review findings rather than runtime surprises.
- **Performance**: no exception machinery, no unwinding paths; monadic
  chains keep hot paths allocation-free, inline-friendly, and
  branch-predictable.

Banned in engine code (non-test): `throw`, `std::expected`, `std::optional`
(use Core's), and std APIs defined to throw (`std::stoi`, growth-`throwing`
std containers in public paths, …). The single allowed throw site is the test
framework (`LUMEN_CHECK*` throws `FUnitTestAssertionFailure`, caught and
reported by the test runner: see `rules/testing.md`). `try`/`catch` are
allowed only at boundaries that translate a throwing std call (e.g.
`std::visit`) into a structured error (RHI binding and transition validation)
or report console output failure (`FLogger`); they are never control flow.

## Early-exit propagation macros

The macros are the idiomatic way to unwrap a result or bail out of a function
that **already returns** `TOptional<T>` or `TExpected<T, E>`. They are defined
next to the type they operate on (`Templates/Expected.hpp`,
`Templates/Optional.hpp`); the shared machinery
(`Internal::UnpackResult`, `Internal::PropagateError`,
`Internal::PropagateResultError`, `ConvertError`) lives in
`Templates/Inline/ResultMacros.inl`. Each macro tests `static_cast<bool>` on
the result and marks the failure branch `[[unlikely]]`.

| Macro | Only valid in a function returning | Success path | Failure path |
| --- | --- | --- | --- |
| `LUMEN_EXPECT( Var, Expr )` | `TExpected<T, E>` | binds `Var` to the payload, preserving value category (`void` payload → unused stand-in) | `return PropagateResultError( Expr )`: the result's own error, converted to `E` |
| `LUMEN_TRY( Expr )` | `TExpected<T, E>` | nothing, execution continues | same as `LUMEN_EXPECT`, payload discarded |
| `LUMEN_EXPECT_AS( Var, Expr, Error )` | `TExpected<T, E>` | binds `Var` | `return PropagateError( Error )`: explicit error, not the result's |
| `LUMEN_EXPECT_INTO( Lvalue, Expr )` | `TExpected<T, E>` | assigns the payload into the existing lvalue (moved from an rvalue result); repeatable, block-scoped | `return PropagateResultError( Expr )`; the lvalue is left untouched |
| `LUMEN_OPTIONAL( Var, Expr )` | `TOptional<T>` | binds `Var` | `return {}`: empty optional |
| `LUMEN_OPTIONAL_AS( Var, Expr, Error )` | `TExpected<T, E>` | binds `Var` | `return PropagateError( Error )`: absence becomes a structured error |
| `LUMEN_TRY_OPTIONAL( Expr )` | `TOptional<T>` | nothing, execution continues | `return {}` |
| `LUMEN_TRY_OPTIONAL_ERROR( Expr )` | `TExpected<T, E>` | nothing: the optional is **empty** | `return PropagateError( *Optional )`: the optional **has a value** |

### Use cases: correct patterns

```cpp
// Expected: unwrap a payload, or forward the callee's error unchanged.
TExpected<Int32, ERenderError> Double ( const TExpected<Int32, ERenderError> &InValue ) noexcept
{
    LUMEN_EXPECT( Value, InValue );
    return Value * 2;
}

// Expected<void>: validation step whose payload has no meaning.
TExpected<void, ERenderError> Validate ( const FDesc &InDesc ) noexcept
{
    LUMEN_TRY( InDesc.Validate() );
    return {};
}

// Optional: absence is a normal "no value" outcome.
TOptional<FStringView> GetTitle ( const WindowId InId ) noexcept
{
    LUMEN_OPTIONAL( Window, FindWindowByID( InId ) );
    return Window->GetTitle();
}

// Optional -> Expected: absence must become a specific error.
TExpected<FString, FError> GetTitleOrError ( const WindowId InId ) noexcept
{
    LUMEN_OPTIONAL_AS( Window, FindWindowByID( InId ), FError{ EErrorCode::WindowNotFound } );
    return Window;
}

// Optional<Error> used as an error channel: inverted check (has value => error).
TExpected<void, FError> Submit ( FContext &InContext ) noexcept
{
    LUMEN_TRY_OPTIONAL_ERROR( InContext.GetUnavailableError( "Queue::Submit" ) );
    /** ... submit ... */
    return {};
}

// Discard a payload: propagate the error without binding or unpacking it.
// No locals leak into the enclosing scope, and the macro can be repeated.
TExpected<void, E> Apply ( const TExpected<void, E> &InStep ) noexcept
{
    LUMEN_TRY( InStep );
    return {};
}
```

All failure paths go through `Internal::PropagateError`, whose conversion
operator deduces the enclosing `TExpected`'s error type and calls
`Lumen::ConvertError`. The generic fallback performs an implicit/`static_cast`
conversion; for cross-layer mappings, declare a **non-template** overload in
the namespace of either error type so ADL finds it, e.g.
`FRenderExtensionError ConvertError ( Internal::TErrorTag<FRenderExtensionError>, FShaderCompileError && )`.

### Anti-patterns: do not do this

- **Wrong container**: `LUMEN_OPTIONAL( Var, Expr )` in a `TExpected`-returning
  function: `return {}` means *success* there and silently hides the miss:
  use `LUMEN_OPTIONAL_AS`. Conversely, `LUMEN_EXPECT` in a `TOptional`-returning
  function cannot convert the error carrier to an optional: use
  `LUMEN_TRY_OPTIONAL_ERROR` when the optional carries the error, or handle it
  explicitly.
- **Inverted error channel**: `LUMEN_TRY_OPTIONAL_ERROR` on a `TOptional<T>`
  where `T` is not an error. The macro returns as soon as the optional **has**
  a value, so an ordinary payload would be mistaken for a failure.
- **Manual `TUnexpected` in the failure expression**: writing
  `return MakeUnexpected( ... )` around a macro call bypasses `ConvertError`
  and breaks cross-layer error mapping. Pass the error to the macro's `Error`
  parameter instead.
- **Assuming loop control flow**: every macro `return`s from the **enclosing
  function**, it does not `break`/`continue` a loop. Use an explicit `if` when
  that is the intent.
- **Reusing the payload name in one scope**: the macros declare both `Var` and
  `Var##Lumen*Priv` locals; two expansions with the same `Var` in one scope
  collide. Use distinct names (or a nested scope), and do not declare locals
  named `LumenExpectedPriv`, `LumenOptionalPriv` or `LumenOptionalError_`.
- **Discarding via `_` when a `TRY_` macro exists**: binding a throwaway name
  with `LUMEN_EXPECT`/`LUMEN_OPTIONAL` leaks that name and its `*Priv`
  temporary into the enclosing scope, keeps the temporary alive until the end
  of the scope, and cannot be repeated under the same name. Use
  `LUMEN_TRY` / `LUMEN_TRY_OPTIONAL` instead: identical failure
  path, payload never unpacked, no locals leak. (The `*_AS` macros have no
  `TRY_` form, so a throwaway binding remains legitimate there when the
  payload is genuinely discarded under a custom error.)
- **Chained `if` without braces / multiple macros on one line**: these macros
  expand to several statements and a `do { … } while( false )` block. Always
  terminate with `;` and give each expansion its own statement.
- **Manual `HasValue()`/`Error()` chains across a public API**: prefer the
  macro for early exit, or `Transform`/`AndThen`/`OrElse` for a pipeline:
  both express the failure policy once and keep the `noexcept` contract.
- **Dropping the source error at a layer boundary**: writing
  `if ( not Result ) { return MakeUnexpected( GenericCode ); }` destroys the
  source code, message and context. Declare a non-template `ConvertError`
  overload for the pair instead (reference set:
  `Renderer/Private/Renderer/Execution/RenderErrorConversion.hpp`: `FRHIError`,
  `FRenderError`, `ERenderProxyError`, `ERenderExecutorError` and
  `FRenderExtensionError` into `FRendererError`, exhaustive switches, message
  moved) and propagate with `LUMEN_TRY`. Helpers that take no
  error argument (`RenderCreationFailed()`-style) institutionalize the loss:
  delete them.
- **Empty diagnostic messages**: `RendererFailure( Code, "" )` (or any
  error built with an empty message at its origin) forfeits the message
  channel the structured error exists to carry. Origin sites must supply the
  validation/operation context; enum-to-enum conversions must supply a
  descriptive message per code.
- **Logging instead of propagating**: logging `Error().Message` and then
  returning a generic code loses the diagnostic for the caller and duplicates
  the terminal log. Propagate the structured error and log exactly once where
  it is converted to a different type or becomes fatal (the Launch sink for
  `FRuntimeError`, the deduplicated `EngineRendererModule` frame log). The
  only exception is an interface with no error channel at all (e.g. a
  `TUniquePtr`-returning `Compile()`): there, the log is the terminal.

## Non-negotiables behind the rule

- Public APIs accept/return Lumen types (`Int32`, `USize`, `FStringView`,
  `TVector<T>`), not raw `int`/`size_t`/C++ std types.
- No per-message/object hidden allocation in actor/concurrency code: Core
  provides `Thread::TSPMCQueue<T>` (`Thread/SPMCQueue.hpp`) and
  `Thread::TTripleBuffer<T>` (`Thread/TripleBuffer.hpp`) for that (see
  `modules/Core.md`).
- Do not copy-paste a utility into your module "temporarily"; make it either
  a Core addition (with tests) or a properly-namespaced private helper.
