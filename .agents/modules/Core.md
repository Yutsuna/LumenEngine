# Module: Core

- **Type:** Shared library (`Source/Core/meson.build`), no module dependencies.
  External libraries only: `synchronization` + `stdc++exp` on Windows (MinGW),
  `dl` on Linux.
- **Status:** built; everything else depends on it (auto-linked into every
  benchmark target; test targets list `Core` in `Depends` explicitly).
- **Role:** engine foundation: containers, strings, memory, algorithms,
  threading, synchronization, filesystem, HAL, reflection, parsing, logging,
  math types (vectors/matrices/SIMD), the in-house test and benchmark
  frameworks.

## Public headers map (use these before writing anything new)

Some headers are thin aliases over `std` (`TVector`, `TArray`, `TMap`,
`TPair`, `TQueue`, `TVariant`, `TFunction`, `TSpan`, `FString`,
`FStringView`). Always use the Lumen name anyway: aliases may be replaced by
real implementations later, and the name keeps call sites consistent.
Hand-written replacements exist for ownership (unique/shared pointers),
optional/expected, threads, stop tokens, condition variables, atomic bitsets,
locks, the HAL, the algorithms and the math types.

### Core basics, containers, strings, ownership

| Area / header | Provides | Use when |
| --- | --- | --- |
| `Templates/Vector.hpp` | `TVector<T>` | resizable array (`std::vector` equivalent) |
| `Templates/Array.hpp` | `TArray<T, Size>` | fixed-size array (`std::array` equivalent) |
| `Templates/Map.hpp` | `TMap<K, V>` | hash-map lookup (`std::unordered_map` equivalent) |
| `Templates/Pair.hpp` | `TPair<A, B>` | two-tuple key/value |
| `Templates/Queue.hpp` | `TQueue<T>` | FIFO (`std::queue` equivalent) |
| `Templates/BinaryHeap.hpp` | `TBinaryHeap<T, TCompare = std::less<>>` (`Push`/`Pop`/`TryPop`/`Top`/`TryTop`/`Reserve`/`Clear`) | priority extraction in O(log n); default is a min-heap, `std::greater<>` makes it a max-heap |
| `Memory/SlotStorage.hpp` | `TSlotStorage<TValue, THandle = FSlotHandle>` (`Emplace`/`Acquire`/`Release`/`Get`/`Contains`/`ForEachAlive`/`Clear`), `FSlotHandle`, `InvalidSlotIndex` | slot storage with generational handles and LIFO free-list reuse; stale handles are rejected |
| `Templates/Variant.hpp` | `TVariant<…>` | type-safe union |
| `Templates/Optional.hpp` | `TOptional<T>` | maybe-value (hand-written) |
| `Templates/Expected.hpp` (+ `Unexpected.hpp`, `Monadic.hpp`, `MonadicDetails.hpp`) | `TExpected<T, E>`, `TUnexpected<E>`, `MakeUnexpected`, `Unexpect`, `FMonadic`, `Transform`/`AndThen`/`OrElse`/`Inspect`/`ValueOr`/`ValueOrElse`; concepts `CMonadic`, `CTransformable`, `CBindable`, `CRecoverable` (`TOptional` and non-array `TUniquePtr` also inherit `FMonadic`) | error propagation without exceptions |
| `Templates/Function.hpp` | `TFunction<Signature>` | type-erased callable (`std::function` equivalent) |
| `Services/MulticastDelegate.hpp`, `Services/Subscription.hpp` | `TMulticastDelegate`, `FSubscription`, `TDelegateCallback` | single-thread ordered events; capacity must be reserved with `Reserve` before `Subscribe`, move-only subscriptions, tombstones during dispatch, no allocation in `Broadcast` |
| `String/String.hpp`, `String/StringView.hpp`, `String/StringUtils.hpp`, `String/TextScanner.hpp` | `FString`, `FStringView` (aliases); `IsSpace`, `ToLower`/`ToLowerInline`, `EqualsIgnoreCase`, `StartsWithIgnoreCase`, `AppendSeparated`/`JoinStrings` (a range to `A, B, C`, with an optional projection), `AppendLine`, `MatchesWildcard` (case-sensitive glob, `*` and `?`, whole text: filters and permission patterns), `ReplaceAll` (every occurrence of a pattern, left to right, no rescan of the replacement: templates), `TrimBlanks`, `StripParam`/`StripDashes`/`AsOption`, `IsPlainName` (ASCII letters, digits, `_`, `-`, not starting with `-`: safe as a file name and as one segment of a dotted path; mods, debug statistics and captures); `AppendUTF8` (encode) / `DecodeUTF8` (strict decode of one scalar value: empty on malformed input, then advances one byte so loops always progress), `DecodeUTF16` (one code unit at a time, pairs surrogates through `IsHighSurrogate`/`IsLowSurrogate`/`CombineSurrogates`), `IsControlCodePoint`; `FTextScanner`, line/identifier/unsigned scanning, newline normalization and C-style comment stripping | all text handling and shared text cursors |
| `Memory/UniquePtr.hpp`, `Memory/SharedPtr.hpp`, `Memory/Span.hpp` | `TUniquePtr`/`MakeUnique`, `TSharedPtr`/`TSharedRef` (both expose `GetSharedReferenceCount`), `MakeShared` (returns `TSharedRef`)/`MakeSharedRef`/`MakeShareable`, `StaticCastSharedPtr`/`StaticCastSharedRef`, `TSpan` | memory ownership (no raw `new`) |
| `Memory/IndiceAllocator.hpp` | `FIndiceAllocator` (free-list, first-fit), `FIndiceHeapAllocator` (bitmap), `FIndiceAllocation`, `FIndiceAllocatorRange` | thread-safe index/descriptor allocation, variable-size or fixed-size |
| `Memory/Cache.hpp` | bounded, sharded, thread-safe content-addressed cache of immutable values (`FCacheStats` counters) | caching expensive immutable results by key |
| `Core/CoreTypes.hpp` | `Int8`…`UInt64`, `Float32/64`, `LongDouble`, `AnsiChar`, `WideChar`, `Byte`, `Bool`, `USize`, `ISize`, `UPtr/IPtr`, `NullPtrType`, `AlwaysFalseV`, `TVoid`/`TVoidT`, `TAtomic<T>`, `FAtomicFlag` | Lumen typedefs, compile-time helpers and atomics |
| `Core/CoreDefinitions.hpp` | `LUMEN_PLATFORM_{UNIX,WINDOWS,LINUX,MACOS}`, `LUMEN_ARCH_*`, `LUMEN_COMPILER_*`, `LUMEN_PATH_SEPARATOR`, `LUMEN_NEWLINE`, `LUMEN_SHARED_LIB_EXTENSION`, `LUMEN_EXIT_SUCCESS`/`LUMEN_EXIT_FAILURE`, `LUMEN_FORCE_INLINE`/`LUMEN_NO_INLINE`, `LUMEN_ASSERT`, `LUMEN_UNUSED`, `LUMEN_DISABLE_UBSAN` | platform/compiler gating, path/exit constants and inline attributes |

### Algorithms and utilities

| Area / header | Provides | Use when |
| --- | --- | --- |
| `Algo/Sort.hpp` (+ `IntroSort.hpp`, `MergeSort.hpp`, `QuickSort.hpp`, `HeapSort.hpp`, `InsertionSort.hpp`) | `Algo::Sort`, `Algo::StableSort` (declared in `Sort.hpp`, merge-sort implementation in `MergeSort.hpp`), `Algo::IntroSort`, `Algo::QuickSort`, `Algo::HeapSort`, `Algo::InsertionSort` | sorting without `std::sort`; prefer `Sort` (introsort, in-place, O(n log n) worst case), `StableSort` only when stability is required |
| `Algo/TopologicalSort.hpp` | `Algo::TopologicalSort` (stable Kahn over node indices, smallest ready index first; callback invoked twice per node — counting then CSR fill — must emit the same prerequisites; flat O(n+e) auxiliary buffers), `Algo::FTopologicalCycle` (`BlockedNodes`) | ordering nodes by prerequisites without a module-private sorter |
| `Algo/Find.hpp` | `Algo::Find`, `FindIf`, `FindIfNot`, `FindIfEqual` (+ `…OrNone` returning `TOptional`) | searching ranges without `std::find` |
| `Algo/ForEach.hpp` | `Algo::ForEach`, predicate-filtered `ForEach`, `Algo::ForEachUntil` (early-exit variants) | iterating ranges |
| `Algo/Any.hpp` | `Algo::AnyOf` | any element matches a predicate, without `std::any_of` |
| `Algo/Equal.hpp` | `Algo::Equal` (with optional binary predicate) | comparing two ranges, without `std::equal` |
| `Algo/Range.hpp` (`RangeTraits.hpp` compatibility header) | `Algo::Begin`/`End`/`IterMove`; `Concepts::CRange`, `CInputRange`, `CRandomAccessRange`, `CCommonRange`, `CBorrowedRange`; range type traits (`Algo::Internal`) | range access and introspection without `std::ranges`; `EnableBorrowedRangeV` marks non-owning views |
| `Templates/Hash.hpp` | `FHash::TypeHash<T>()`, `FHash::BytesHash`, `FHash::StringHash` (constant-expression usable), `FHash::HashCombine` | compile-time type hashing and FNV-1a content hashing |
| `Templates/Invoke.hpp` | `Invoke`, `TInvokeResult`/`TInvokeResultT`, `TIsInvocable`/`TIsInvocableV`, `CIsInvocable` (in `Lumen`) | invoking callables/member pointers without `std::invoke` |
| `Templates/Bit.hpp` | `BitCast<To>(From)` (in `Lumen`) | bitwise reinterpretation between trivially copyable types of exactly equal size, without conversion (negative zero / NaN payloads preserved verbatim) |
| `Templates/AtomicBitset.hpp` | `FAtomicBitset` (`Resize`/`ClearAll`/`GetNumBits`, `Set`/`Clear`/`Test`/`ForEachSetBitAndClear`) | concurrent dirty tracking / flag sets |
| `Core/EnumFlags.hpp`, `Core/NonCopyable.hpp`, `Core/NonMovable.hpp` | `LUMEN_ENUM_FLAGS`, `FNonCopyable`, `FNonMovable` | bitmask enums, reuse control |
| `Concepts/*.hpp` | `CConstructibleFrom`, `CConvertibleTo`, `CIsBool`, `CIsIntegral`, `CIsFloatingPoint`, `CIsArithmetic`, `CIsSignedIntegral`, `CIsUnsignedIntegral`, `CIsNumber`, `CIsInvocable`, `CIsLockable`, `CIsStringLike`, `CIsVoid`, `CSameAs`/`CIsSame`, `CRange`/`CInputRange`/`CRandomAccessRange`/`CCommonRange`/`CBorrowedRange`, `CSortableRange`, `CTriviallyCopyable`; `TRemoveCvV`/`TRemoveCVvVT` (`Concepts/RemoveCv.hpp`) | constraining templates; use these instead of `std::` concepts (full list in `rules/core-first.md`) |

### Threading and synchronization

| Area / header | Provides | Use when |
| --- | --- | --- |
| `Thread/Thread.hpp` | `FThread`: move-only thread with cooperative stop + automatic join; accepts a callable taking `FStopToken` as first argument; `GetStopToken`/`RequestStop`, `Join`/`Detach`, `GetCurrentId`, `HardwareConcurrency`, `Yield` | any thread creation (never `std::thread`/`std::jthread`) |
| `Templates/StopToken.hpp` | `FStopToken`, `FStopSource`, `FStopCallback` | cooperative cancellation; register cleanup callbacks |
| `Templates/ConditionVariable.hpp` | `FConditionVariable::Wait`/`WaitFor`/`WaitUntil` (with optional predicate), `NotifyOne`/`NotifyAll`; futex-backed, works with any `CIsLockable` | waiting/signalling on shared state |
| `HAL/PlatformMutex.hpp` (+ `Unix/`, `Windows/` implementations) | `HAL::FPlatformMutex`, `FPlatformSharedMutex`, `FPlatformRecursiveSharedMutex`, `FPlatformSpinLockMutex` | mutex/rwlock/spinlock (never `std::mutex`, `std::shared_mutex`, `std::recursive_mutex`) |
| `HAL/LockGuard.hpp` | `HAL::TLockGuard`, `TUniqueLock`, `TSharedLock`, `TSharedUniqueLock`, `FDeferLockT`/`FTryToLockT`/`FAdoptLockT` | RAII locking (never `std::lock_guard`/`std::unique_lock`) |
| `HAL/PlatformAtomic.hpp` | `HAL::CpuRelax()` | spin-wait relax hint |
| `HAL/PlatformFutex.hpp` (+ `Linux/`, `MacOS/`, `Windows/`) | `HAL::FPlatformFutex::{Wait, WaitFor, WakeOne, WakeAll}` | address-based wait/wake under condition variables |
| `HAL/PlatformThread.hpp` (+ `Unix/`, `Windows/`) | `HAL::FPlatformThread` with `FId`, `FNativeHandle` | low-level native thread backend (prefer `FThread`) |
| `HAL/PlatformTime.hpp` (+ `HAL/Generic/GenericTime.hpp`) | `HAL::FPlatformTime::{Seconds, NowNanoseconds, Sleep}`; `HAL::FDuration` (strong signed ns duration, saturating `FromSeconds`, `H`/`M`/`S` literals in `PlatformTime.hpp`), `HAL::FTimeOfDay` (24h clock, signed-midnight wrap) | timing, sleeping, clock arithmetic |
| `HAL/PlatformResources.hpp` (queries in `Private/HAL/{Unix,Windows}/`) | `HAL::FPlatformResources::Sample` returning `TOptional<HAL::FResourceUsage>`: cumulative `ProcessCpuSeconds` of every thread, `ProcessBytes` occupied in physical memory, `SystemTotalBytes` installed. A load is the difference of two samples over the elapsed time and `FThread::HardwareConcurrency()`; costs system calls, so sample it periodically | what this process consumes |
| `HAL/NativeWindowHandles.hpp` | `FNativeWindowHandles`, `ENativeWindowSystem` | shared non-owning native handles used by AppCore and Renderer |
| `Thread/MPSCQueue.hpp` | `Lumen::Thread::TMPSCQueue<T>`, `EMPSCQueueError::{InvalidCapacity,AlreadyInitialized,NotInitialized,OutOfMemory,QueueFull}` | bounded preallocated multi-producer/single-consumer queue; `Initialize` is serial and allocates all nodes once, `Push`/`Pop`/recycle never allocate or release |
| `Thread/SPMCQueue.hpp` | `Lumen::Thread::TSPMCQueue<T>` | lock-free bounded single-producer/multi-consumer queue (e.g. free lists) |
| `Thread/TripleBuffer.hpp` | `Lumen::Thread::TTripleBuffer<T>` | lock-free latest-snapshot publish/swap of state |

### HAL, filesystem, reflection, parsing, logging, diagnostics

| Area / header | Provides | Use when |
| --- | --- | --- |
| `HAL/PlatformDynamicLibrary.hpp` | `HAL::FPlatformDynamicLibrary`, `HAL::FDynamicLibraryError` | RAII dynamic library/symbol loading; owned errors; quiescence is the caller's responsibility before unload |
| `HAL/PlatformSignal.hpp` | `HAL::FPlatformSignal` (alias `HAL::FSignal`), `ESystemSignal`, `Bind`/`Raise`/`Dispatch`/`Unbind`/`Reset` | OS signal trapping (never `std::signal` handling directly) |
| `Filesystem/Path.hpp`, `File.hpp`, `FileTypes.hpp`, `IFileSystem.hpp`, `IFileHandle.hpp` | `FPath`, file/dir abstractions behind interfaces; `GetExecutableDirectory` (shared by every game of a build) and `GetExecutableResourceDirectory` (`<executable>.resources`, what this game ships for itself) | any file/dir work |
| `Filesystem/MemoryFileSystem.hpp` | in-memory `IFileSystem` implementation (implicit directories: `DirectoryExists` is true while a file lies under the path; `LastModifiedTime` is a revision counter) | virtual files and tests |
| `Filesystem/FileWatcher.hpp` | `FFileWatcher` (`Watch`/`Unwatch`/`Poll`), `FFileChange`, `EFileChangeKind`: polling change detection over any `IFileSystem` (enumerated through `IFileSystem::ForEachEntry`), no thread, not thread-safe | hot reload |
| `Filesystem/FilesystemUtils.hpp` | `Filesystem::ResolveExistingPath` (parent dir + ordered search roots) | resolving a name against search paths |
| `Logging/Logger.hpp`, `LogSink.hpp`, `LoggingCategory.hpp`, `LoggingVerbosity.hpp` | `FLogger`, `FLogCategory`, verbosity levels; `FLogger::AddSink( ILogSink & )` returns a RAII `FLogSinkRegistration` receiving each `FLogMessage` after the console write (`Receive` may run concurrently, must not block or add/remove sinks; its own logs reach the console only) | all diagnostics (tests init/shutdown it) |
| `Meta/Reflection.hpp`, `Meta/Overloaded.hpp` | C++26 reflection-based introspection (`CReflected` concept), `Meta::FOverloaded` visitor helper, `Meta::EnumName` (unqualified) and `Meta::EnumQualifiedName` (qualified) enum-name helpers; member iteration (`ForEachMember`, `MemberCount`) visits the fields of base classes first | field iteration, enum → name conversion |
| `Parser/ParserPath.hpp` | `Parser::FindPath` / `AssignPath` (dotted paths over `FParserValue`; `AssignPath` is atomic on failure), `Parser::ReadAssignments` (`Key=Value` tokens to an object, bare key means `true`; `ReadCommandLine` is built on it) | dotted-path lookup/assignment and `Name=Value` arguments; never split paths by hand |
| `Parser/Parser.hpp` (+ `ParserJSON.hpp`, `ParserTOML.hpp`, `ParserYAML.hpp`, `ParserCommandLine.hpp`, `ParserSerialize.hpp`, `ParserDeserialize.hpp`, `ParserError.hpp`, `ParserValue.hpp`) | format-agnostic `FParserValue` DOM, `ReadJSON`/`ReadTOML`/`ReadYAML`/`ReadCommandLine` + writers, reflection-driven `Serialize`/`Deserialize`, `FromJSON`/`FromTOML`/`FromYAML`/`FromCommandLine`/`FromFile` facade, `ToJSON`/`ToTOML`/`ToYAML`, `BuildCommandLineHelp`, `TParseResult`/`FParserError` | configuration parsing/serialization (replaces `Meta::SerializeToJSON`) |
| `Parser/ParserBinding.hpp`, `ParserArena.hpp` | `TParserBinding<T>` (the one extension point of `Serialize`/`Deserialize`), `CParsable`; `TVec`/`TMatrix` bound as arrays; `FParserArena` + `FDeserializeOptions::Arena` for borrowed views | a type structural reflection cannot read or write: specialize, never write a second walker |
| `Parser/ParserPatch.hpp` | `Parser::TPatch<T>` (`From`, `ApplyTo`): the fields a document or a script names, checked against `T` when read, applied over a `T` whose other fields keep their value | a request that changes part of a value (`Renderer.SetSettings`); never a second struct of optionals |
| `Script/ScriptSchema.hpp` | `DescribeType<T>()`: type, enum values, fields with defaults, native-only fields; a `TPatch<T>` shows the fields of `T`, all optional | showing a script user what a payload accepts |
| `Script/ScriptValue.hpp`, `ScriptMarshal.hpp`, `ScriptError.hpp` | `FValue` (= `FParserValue`), `ICallable`, `FScriptObject` + `TObjectTraits<T>` + `MakeMethod`, `ToValue`/`FromValue`, `CMarshalable`, `ParseLiteral`, `FScriptError`/`TScriptResult`/`MakeScriptFailure` (the one way to build a failing result) | anything crossing the console or script boundary (no VM lives in Core) |
| `Tests/UnitTest.hpp` (framework) | `LUMEN_TEST`, `LUMEN_INTEGRATION_TEST`, `LUMEN_CHECK*` | unit tests (see `rules/testing.md`) |
| `Benchmarks/Benchmark.hpp` (framework) | `LUMEN_BENCHMARK*` | benchmarks (see `rules/testing.md`) |

### Maths (vectors, matrices, SIMD)

Maths is part of Core (`Public/Maths/`), not a separate module.

| Area / header | Provides | Use when |
| --- | --- | --- |
| `Maths/Vec.hpp`, `Maths/Matrix.hpp`, `Maths/Vertex.hpp` | `TVec<Type, Dimension>` (aliases `FVec2f`…`FVec4f`, `FVec2d`…, `FVec2i`…, `FVec2u`…; `TVec<Float32, 4>` is register-backed (128-bit SIMD storage overlaying `Data[4]`), `TVec<Float32, 3>` keeps packed 12-byte storage and lifts operands into a register with a zero fourth lane — runtime ops are SIMD on both, constant evaluation always takes the exact scalar path; scaling ctor is `explicit`, with `operator[]` and symmetric scalar-on-the-left operators; `Length`/`Normalize`/`NormalizeOr`/`NormalizePlane` are max-component-scaled for floating point so tiny/huge magnitudes neither under/overflow, zero/non-finite stay unchanged for `Normalize` and yield the fallback for `NormalizeOr`), matrix (`TMatrix`: column-major, `FMatRxC` = R rows × C columns, `operator()(row, col)`, column-pack ctor, full arithmetic set; 4x4 Float32 matmul uses the native SIMD fast path at runtime and the scalar loop in constant evaluation, so it stays `constexpr`-usable everywhere including the generic backend) and vertex math types, `Maths::AsBytes` (contiguous `TSpan<const Byte>` view over a trivially copyable, padding-free matrix; borrowing, for constant uploads — mind std140 padding on 3x3/non-square layouts), matrix×vector `operator*`, `Determinant3`/`Cofactor3` (upper 3x3), `TransformPoint`/`TransformDirection`/`TransformNormal` (cofactor rule, zero determinant returns the input); rotations are right-handed about every axis (notably `RotateY(π/2)` sends Z→+X, X→−Z) | vector/matrix math |
| `Maths/SIMD/SIMD.hpp`, `SIMD/SIMDTypes.hpp`, `SIMD/Backend/` (`SIMDSSE`, `SIMDNeon`) | SIMD abstraction with per-architecture backends. Selection is unified on `LUMEN_ARCH_*` from `CoreDefinitions.hpp` (x86-64/SSE2-x86 → SSE, AArch64 → NEON, else generic; `-DLUMEN_FORCE_GENERIC_SIMD` forces the generic backend for compile-testing the fallback); the generic register has the same API and zero-initialized default state as SSE/NEON | hot math paths: wire vectorized ops through `SIMD.hpp`, never call intrinsics at call sites |
| `Maths/Color.hpp` | `FColor` (straight RGBA in [0, 1], derives `FVec4f`) with `FromHex( 0xRRGGBB )`, `Mix`, `WithAlpha`, `Premultiplied` | colors, palettes and themes |
| `Maths/Scalar.hpp` | `Concepts::CIsFloatingPoint`; constants `Pi<Type>`, `TwoPi<Type>`, `HalfPi<Type>`, `DegToRad<Type>`, `RadToDeg<Type>`, `Epsilon<Type>`; `IsEqual` (`Float32`/`Float64` overloads); `IsFinite` (constexpr, any floating `Type`); `WrapAngle` (canonical `[-Pi, Pi)`); `Max`/`Min`/`Clamp`/`Abs`/`Sin`/`Cos`/`Atan2`/`Tan`/`Exp`, `MaxValue`/`MinValue`: `constexpr`, `noexcept`, implementations in `Inline/Scalar.inl` (`Atan2(0, 0)` is defined as 0); `CanonicalFloatBits` (`Float32`/`Float64` overloads, negative zero normalized to +0 bits for deterministic hashing/deduplication keys, built on `BitCast`) | scalar math helpers and angle constants |
| `Maths/Statistics.hpp` | `FSampleStatistics` (`Min`, `Max`, `Mean`, `Median`, nearest-rank `P95`/`P99`, `StdDev`, `CoefficientOfVariation`) computed by `ComputeSampleStatistics( TVector<Float64> )`; all zero for an empty series | distribution of a series of measures (benchmark results, captures) |
| `Maths/Ray.hpp` | `FRay3f`, `FAabb3f` (`Empty()` accumulator — the default box is the origin point, not empty — plus `Extend`/`Center`/`Extent`), `FTriangleHit3f`, slab test `IntersectsRay` (zero-direction safe, clipped at `InMaxT`; empty box or non-finite ray/`InMaxT` never hit), Moller-Trumbore `IntersectRayTriangle` (`TOptional`, strictly positive T, NaN-inverted acceptance; callers apply their own minimum-distance policy; three-vertex and `FTriangle3f` forms), `TransformAABB(box, mat)` returning the tight `FAabb3f` | generic ray queries (BVH traversal oracles, culling) |
| `Maths/Triangle.hpp` | `TTriangle<Type>` (aggregate of three `TVec<Type, 3>`; aliases `FTriangle3f`/`FTriangle3d`/`FTriangle3i`/`FTriangle3u`), `operator[]`/`==`, `Centroid()` (1/3-scaled in floating point, truncated division in integral types), unnormalized `FaceNormal()` (zero when degenerate), floating-point `Area()`, exact-zero `IsDegenerate()` | triangle derived quantities (BVH builder work triangles compose an `FTriangle3f`; ray queries) |
| `Memory/Span.hpp` (`AsBytes` overloads) | borrowing `TSpan<const Byte>`/`TSpan<Byte>` views over any trivially copyable contiguous span (`Inline/Span.inl`) | uploading packed arrays without a byte-copy layer |

## Script values

- A script value **is** a parser document. `EValueKind::Opaque` nodes carry a
  `Parser::IParserOpaque` (an object or a callable), so handles nest inside
  objects and arrays at any depth; writers emit them as `"<TypeName>"`.
- To make a type pass by reference, specialize `Script::TObjectTraits<T>`
  (`Name`, optional `Methods` built with `MakeMethod<T, &T::Method>`) **next to
  `T`**, so every translation unit that sees `T` sees the traits. `T` must be
  default-constructible and copyable (a lease).
- `FStringView` and `TSpan<const E>` fields bind only where `ScriptMarshal.hpp`
  is included, and borrow from the `FCallArena` given to `FromValue`. Config
  parsing still rejects `FStringView` fields at compile time.
- `TSharedPtr<T>` fields are native-only: written as Null, and only Null or
  absence reads back. `TSharedPtr<Script::ICallable>` is the exception.
- `HAL::FDuration` reads and writes as seconds; a strong id (built from a `UInt64`, giving it back
  through `GetValue()`) as that integer. Neither needs a binding of its own.
- Trailing parameters of type `FValue` of a method built with `MakeMethod` may be left out by the caller: they
  arrive as Null (`World:Spawn( "StaticActor" )`).
- `TakeValue` is `ToValue` for a value given away: a binding with a static `Take` receives it, which
  is how a move-only owner becomes a script object.

## Layout

Source lives in `Source/Core/Private/**`, mirroring the `Public/` topics
(`Core/`, `Templates/`, `Thread/`, `Logging/`, `Filesystem/`, `HAL/`,
`Memory/`, `Maths/`, `Parser/`, `String/`, `Benchmarks/`, `Tests/`);
`Algo/`, `Concepts/`, `Meta/`, `Services/` are header-only. Tests
live in `Source/Core/Tests/Functional/`.

## Notes for agents

- Core is the reference implementation of the coding standard: when unsure
  how to write Lumen code, mimic Core's headers.
- For how and when to use `Algo` plus `TOptional`/`TExpected`/`FMonadic` at
  call sites, see `.agents/skills/core-abstractions.md`; the full std → Core
  map and concept list are in `rules/core-first.md`, naming and `noexcept`
  conventions in `rules/coding-style.md`.
- The HAL layer is `Lumen::HAL`: mutex/thread/futex/signal/time types are
  selected by `HAL/Platform*.hpp`; include the `Platform*` header, not a
  platform-specific one.
- Math hot paths must avoid allocation and dynamic dispatch; SIMD backends
  share one API contract.
- Never add module-specific or RHI-flavoured API to Core; keep it generic.
- New Core utilities must come with tests in `Source/Core/Tests/`.
