# Coding style rules

The standard is **Epic Games / Unreal Engine style applied to C++26**:
senior-quality, modular code first. Prefer the clean design over the quick
hack, and prefer reusing Core (`rules/core-first.md`).

## Naming prefixes

| Prefix | Applies to |
| --- | --- |
| `A` | Actors (`AActor`, verified existing convention) |
| `F` | every other object/framework type (`FMailBox`, `FLogger`, `FPath`) |
| `T` | templates (`TVector`, `TOptional`, `TTripleBuffer<T>`) |
| `E` | enums (`EUnitTestKind`) |
| `I` | pure interfaces (`IFileHandle`, `IFileSystem`) |
| `b` | bools — locals, params, members (`bIsLocked`, `bInParallelPhase`) |

- **PascalCase everywhere**: types, functions, files, enums values, params,
  locals, members. No snake_case, no camelCase.
- **Never single-letter variables.** No `int i`; write `Index`, `Attempt`,
  `ChannelIndex`… The name must say what it holds without reading the docs.
- Use Lumen typedefs over raw/std types in all code: `Int32/UInt32/Bool/USize`,
  `FStringView`, `InOut` style params via reference — not `int`,
  `bool` params into public APIs, not `std::string_view`.

## Error handling: noexcept by definition

- **Lumen is `noexcept` by definition — zero exceptions thrown.** Engine code
  (`.hpp`/`.inl`/`.cpp`, non-test) must never `throw`: no exceptions are
  tolerated as a control flow, by paradigm, safety, and performance (no
  unwinding paths, optimiser-friendly). `try`/`catch` are confined to
  boundaries that translate a throwing std call into a structured error — RHI
  binding/transition validation (`Source/RHI/Private/Validation/RHIValidationBindings.cpp`,
  `Source/RHI/Private/Bindings/RHIBindingWrite.cpp`,
  `Source/RHI/Private/Commands/RHITransition.cpp`) — or report console output
  failure (`Source/Core/Private/Logging/Logger.cpp`).
  Constructor / destructor / virtual overrides are all `noexcept`
  (`AActor::Receive`, `AActor::~AActor` are the canonical pattern).
- Absence of a value is **`TOptional<T>`**; failure is
  **`TExpected<T, E>`** (`Templates/Expected.hpp` + `Unexpected.hpp`),
  both deriving from `FMonadic` and pipelined with the monadic operations of
  `Templates/Monadic.hpp` (`Transform`, `AndThen`, `OrElse`). No
  exceptions, nothing thrown — see `rules/core-first.md`.
- Do not call std APIs defined to throw (`std::vector` growth producing
  `bad_alloc`, `std::format` on unbuffered failure paths, `std::stoi`…);
  prefer the Core equivalents that return `TOptional`/`TExpected` instead.
- The sole `throw` site (literally) is the **test framework**:
  `LUMEN_CHECK*` macros `throw FUnitTestAssertionFailure`, which the test
  runner catches/reports. Only test code may throw.

## Files: strict separation of concerns

| Extension | Contains |
| --- | --- |
| `.hpp` | signatures and definitions **only** (declarations, contracts) |
| `.inl` | inline/template implementations |
| `.cpp` | implementations |

- `.inl` files live in an `Inline/` directory next to their `.hpp`
  (`Public/Actor/Inline/ActorTypes.inl`), and the `.hpp` ends with a single
  `#include "Inline/<Name>.inl"`.
- Generated headers follow the same rules; wrap generated macros in
  `//clang-format off` … `//clang-format on`.
- `.cpp` layout, in order (omit empty groups): a `Private` group header +
  anonymous-namespace helpers, a `Public` group header + public definitions,
  a second `Private` group header + private member definitions. Group headers
  are three-line `/**` / ` * Private` (or ` * Public`) / ` */` blocks; separate
  consecutive definitions with a lone `/* */` line.

## Namespaces

- `.hpp`: open `namespace Lumen { }` (optionally a nested sub-namespace for
  the topic, e.g. `Lumen::Tests`). The RHI module is the exception: every
  header opens nested blocks `namespace Lumen { namespace RHI { ... } }`
  (never the shortened `namespace Lumen::RHI { }` form), and public headers
  live under `Public/RHI/` so they are included as `<RHI/...>`.
- `.cpp` and `.inl`: **never** open `namespace Lumen { }` for the whole file.
  Qualify symbols explicitly with `Lumen::` (with `Lumen::RHI::` for RHI
  symbols; Core/Maths symbols such as `TExpected` or `FString` stay `Lumen::`).
  Internal helpers go in an anonymous namespace (`namespace { ... }`), not
  `static` — that is the idiomatic C++ form and is friendlier to the linker.
  **Exception:** `.cpp` sources under `Tests/` and benchmark sources open
  `namespace Lumen { }` (RHI tests included) — never the shortened
  `namespace Lumen::RHI { }` form.

## Comments

- Doxygen `/** */` blocks. Authorised tags: `@file`, `@brief`, `@class`,
  `@enum`, `@details`, `@tparam`, `@param`, `@return`, `@struct`. All are
  valid; use whichever fits the declaration. Headers start with a `@file`
  + `@brief` block, and public declarations carry the matching `@class`,
  `@enum` or `@struct` tag plus a `@brief`.
- **Canonical tag-block layout (mandatory).** For a block carrying a type tag
  (`@class`, `@struct`, `@enum`), `/**` MUST be alone on its opening line,
  each tag MUST occupy its own ` * @tag ...` line (exactly one space after
  `*`), and ` */` MUST be alone on its closing line. The `@brief` line follows
  the type tag immediately: no text on the opening line, no tag combination,
  no empty ` *` line between them.

  ```cpp
  /**
   * @class FActor
   * @brief One-line description of the class.
   */
  ```

- **Forbidden variants** (never write these for a tagged declaration):

  ```cpp
  /** @class FActor @brief One-line description. */  // both tags on one line
  /** @class FActor
   *  @brief One-line description. */                // tag on opening line
  /**
   * @class FActor
   *
   */                                                // empty ` *` line, no @brief
  ```

  A one-line `/** @brief ... */` remains allowed for functions and variables
  that have no type tag, as in `Core/Public/String/StringUtils.hpp`.
- One-liner notes use the same `/** */` doxygen style with the tags:
  `NOTE:`, `TODO:`, `WARN:` (uppercase, followed by colon, at the start of the
  comment, e.g. `/** NOTE: To be implemented by children */`).
  `INFO:` is the exception: never one-line — write it as a multi-line block at
  the statement's indentation (`/**` alone, ` * INFO: ...`, ` */` alone).
  All tags are valid; pick the one that matches the intent.
- Comments explain intent and contracts, not restated code.

## Formatting

- Format with `Scripts/CI/CheckClangFormat.py`: `python3 Scripts/CI/CheckClangFormat.py`
  checks `Source/` and fails on drift; `python3 Scripts/CI/CheckClangFormat.py --fix`
  reformats files in place — commit the result. It runs in parallel, skips
  files already known valid, and reads `.clang-format`.
- Enforced by `.clang-format` (LLVM-based): Allman braces, 4-space indent,
  column limit 130, aligned consecutive assignments, **spaces inside
  parentheses** and before parameter lists: `Run ( const Int32 Argc )`.
  Don't "fix" this; see `Scripts/Meson/TestRunner.cpp` for canonical examples.
- Everything builds with `-Werror` plus aggressive warnings
  (`-Wconversion`, `-Wsign-conversion`, `-Wold-style-cast`, `-Wshadow`…);
  code must be warning-clean.
