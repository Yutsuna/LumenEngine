# Module: RHI

- **Type:** shared library (`Source/RHI/meson.build`), depends on `Core`
  only. The Maths types live in Core (`Public/Maths/`); `Maths` is not a
  separate module.
- **Status:** built. The public layers, the Null backend and the validation
  decorator are implemented.
- **Role:** the hardware-independent contract between the renderer and graphics
  backends. RHI defines portable values, interfaces, allocation algorithms,
  validation and test backends. It is backend-neutral: no vendor-, API- or
  window-system-specific implementation belongs in this module.
- **Namespaces and includes:** all RHI API lives in `namespace Lumen {
  namespace RHI { ... } }` (nested blocks, never `namespace Lumen::RHI { }`);
  `.cpp`/`.inl` qualify with `Lumen::RHI::` and leave Core symbols (Maths
  types included) under
  `Lumen::`. Public headers are under `Public/RHI/` and use `<RHI/...>`
  includes; test helpers are in `Lumen::RHI::Tests`.

## Purpose and scope

The baseline API covers adapter/device creation, graphics/compute/copy queues,
resources and views, memory, bindings, shaders, graphics/compute pipelines,
dynamic rendering, command recording, timeline synchronization, presentation,
queries, caches, debug diagnostics and validation. Optional hardware features
are negotiated through capabilities; a backend must not weaken a required
operation silently.

The public API is a renderer-facing contract. Public base classes and allocator
helpers form an optional backend-facing SPI: backends may use those helpers
without inheriting their allocation or native-handle policy.

## Dependency layers

`Types` depends only on Core (including its Maths types). `Module` and
`Device` depend on Types.
Memory value types and requirements precede Resources. Shaders and Queries are
created by Device. Bindings consumes Resources; Pipelines consumes Shaders and
Bindings. Commands consumes Resources, Bindings, Pipelines and Queries.
Synchronization depends on Types. Queue consumes Commands and Synchronization.
Presentation consumes Resources, Queue and Synchronization. Caches consume
immutable descriptors and shared objects. Debug depends on Types. Utilities and
Validation are leaves and are never included by lower layers.

Public headers forward-declare factory return types and references when a
complete type is unnecessary; private implementations may include the complete
type. No lower layer includes a higher layer to reach a concrete backend.
Native surface payloads are isolated in `RHISurfaceDesc.hpp`. Public headers
never include Private or Tests headers. Circular includes are defects even when
a forward declaration would make them compile.

## Object model and ownership

`IRHIObject` is the common polymorphic base: an immutable typed identifier, a
debug name and a backend type tag, with no manual retain/release API.
`FRHIObjectBase` is the exported optional implementation of those operations.
Typed identifiers are values; zero is invalid; uniqueness is per device and
category. They are used by registries, diagnostics and validation, are not
ownership tokens, and are not cast to raw integers in public signatures.

Factories return `TExpected<TSharedRef<T>, FRHIError>`; callers own returned
objects. A device keeps a synchronized non-owning registry and receives
destruction notifications; it never holds a strong reference to every child,
which would form cycles. Resource views and binding sets retain the objects
they reference. A command stream retains every object required by its recorded
commands until the command allocator recycles the stream after GPU completion.
Shared pointers stay out of individual draw/dispatch argument values.

`TryRHIBackendCast` checks the backend tag before casting. The `TSharedRef`
overload returns `TOptional<TSharedPtr<T>>`; the `IRHIObject&` overload returns
a raw pointer or null. It is an explicit extension point, not a replacement for
portable APIs. Validation unwrap checks the decorator chain and the expected
tag. Concrete objects compose `FRHIObjectBase` and use the public forwarding macros in
`Public/RHI/Types/RHIObjectForward.hpp` (`LUMEN_RHI_OBJECT_DECLARATIONS`,
namespace-aware `LUMEN_RHI_OBJECT_FORWARDERS`); virtual inheritance is forbidden here because
it breaks static downcasts with Core smart pointers. Backends also use the public
`CheckRHICapabilityGate` helper in `Public/RHI/Device/RHIBackendSupport.hpp`.

## Module, device and errors

`IRHIModule` enumerates immutable
`FRHIAdapterInfo` values and creates a device from `FRHIDeviceDesc`. Adapter
information includes backend identity, queue families, capabilities and limits.
`FRHILimits::MaxColorSamples` and `MaxDepthSamples` are the highest sample counts of a color and of a depth
attachment: a texture or a graphics pipeline above them is refused at creation. Both are at least 1.
Unsupported requests are rejected before native allocation. `IRHIDevice` is the
factory for all queues, resources, memory objects, binding objects, shaders,
pipelines, command objects, semaphores, swapchains, query pools and caches.
`FRHIDeviceBase` supplies common status, registry and retirement behavior;
native creation stays pure virtual in derived devices.
`FRHIDeviceDesc::DebugSink` is non-owning and must
outlive device/native callback teardown; native debug enablement remains an
independent flag.

`FRHIError` carries an `ERHIErrorCode`, a more specific condition, an owned
message and an optional native result. It is a value suitable for monadic
composition. Absence uses `TOptional`; failure uses `TExpected` and
`TUnexpected`. Engine code never throws; validation boundaries catch a throwing
std call (`std::visit`) and return a structured error instead
(`RHIValidationBindings.cpp`, `RHIBindingWrite.cpp`, `RHITransition.cpp`).
Device status is atomic: after loss or closure, creation and submission fail
with `DeviceLost` or `DeviceClosed`; polling, diagnostics and safe cleanup
remain available. No failure path throws or terminates by default. A missing
capability is reported as
`ERHIErrorCode::Unsupported` with `ERHIErrorCondition::Capability`; there is no
`UnsupportedFeature` enumerator.

## Threading model

Module enumeration and device factories are thread-safe unless a concrete
descriptor explicitly documents external ownership. Object identity and debug
name access are synchronized by the object base.

A command list is confined to one recording thread; begin/end, rendering scope
and state changes are externally ordered by that thread. A command allocator
serializes reset and recycling and cannot reset a stream whose submitted list
is pending. Submission to one queue is serialized internally; different queues
may submit concurrently when their synchronization descriptors make resource
access legal. Semaphore values and device status are atomic; timeline values
never regress.

Caches, shared allocators, object registries and deferred release queues are
thread-safe. Binding-set writes are serialized per set by a mutex and tracked
with a single coarse dirty flag (`IsDirty()` / `ClearDirty()`). Validation uses
fine-grained shared locking for read-mostly registries and
exclusive locking for graph changes. Core SPMC queues are not used for MPSC
submission; triple buffers are not used for ownership.

## Memory architecture

`FRHIResourceRequirements` describes size, alignment and acceptable memory
classes; `FRHIAllocationDesc` is the allocator-facing form and `FRHIAllocation`
identifies a placed range and its heap. `IRHIHeap` owns native memory and
placement operations; `IRHIAllocator` owns address-range policy. `IRHIDevice`
creates placed buffers/textures from a heap plus an `FRHIAllocation`, validates
ownership, alignment, memory class and bounds, and retains the heap. Upload
allocations expose their `IRHIBuffer`; readback allocators expose the buffer
containing a validated allocation, so both can be used directly by copy commands.
`FRHIMemoryAllocator` is a facade that selects heaps and allocators, enforces
`FRHIMemoryBudget`, updates `FRHIAllocatorStats` and notifies observers.

`IRHIDevice::GetResourceBytes` tells the device-local bytes of the live buffers, textures and heaps. A backend keeps one
`FRHIMemoryBudget` per device and gives each resource an `FRHIMemoryReservation` once its native allocation succeeded:
the bytes come back when the resource is destroyed. Upload and readback memory belongs to the system and is not counted,
and a buffer placed in a heap adds nothing to that heap. `FRHIAdapterInfo::DedicatedMemoryBytes` is the memory of the
adapter, empty when the driver does not tell.

All size, offset, pitch and alignment arithmetic uses checked helpers.
Alignment must be a nonzero power of two. Overflow, exhaustion, invalid free
and incompatible placement are explicit errors.

- `FRHILinearAllocator`: bounded bump allocator with global reset.
- `FRHIRingAllocator`: variable ranges, wraparound and retirement fences;
  completed ranges cannot be overwritten before completion.
- `FRHIPoolAllocator`: size classes backed by Core `FIndiceHeapAllocator` bitmaps.
- `FRHITlsfAllocator`: two-level segregated free lists with split/coalesce; not
  an alias for the Core first-fit allocator.
- `FRHIDescriptorAllocatorBase`: Core `FIndiceAllocator` for contiguous ranges,
  with native pool operations delegated to `IRHIDescriptorPoolBackend`.
- `TRHIObjectPool`: fixed slots and bitmap allocation for CPU objects.

Upload and readback allocators use rings and timeline values; mapping is only
allowed in the matching memory class and lifetime, and readback mapping waits
for or observes completion according to the API contract. Transient batches
carry requirements and lifetimes; two resources may alias only when their live
intervals do not overlap and their requirements are compatible. Defragmentation
produces a validated plan of non-overlapping moves, deferred until source
allocations are no longer used by the GPU.

## Resources, bindings, shaders and pipelines

Buffer and texture descriptors are immutable after creation; usage flags
determine legal copies, bindings, transitions and rendering operations. Texture
views retain their texture and expose a validated format and subresource range.
Samplers are immutable and cacheable.

Binding layouts describe immutable slots, descriptor types, counts, stages and
bindless flags. Sets retain written resources and expose a single dirty flag
(`IsDirty()` / `ClearDirty()`). `FRHIBindingWrite` contains an array-element
index and a typed variant covering buffers, texture views, samplers and combined
texture/sampler pairs; no untyped native descriptor enters the portable API.
`Write` validates the complete batch before atomically replacing the binding
snapshot. Command lists record copied inline-constant bytes with stage, offset
and size metadata.

Shader packages own their bytecode and reflection. The versioned codec
validates lengths and checksums without exceptions. Reflection describes
inputs, outputs, bindings, combined texture/samplers, inline constants and
compute workgroup size. Backends advertise accepted shader formats through the
`ShaderFormats` collection in capabilities; required formats are negotiated at
device creation. Build-time shader package generation is planned; no Meson
shader target exists yet.

Pipeline layouts combine binding layouts and inline constant ranges. Graphics
pipelines use dynamic rendering attachment formats, not legacy render-pass or
framebuffer objects. Compute pipelines contain only compute state. Dynamic
states not provided at creation must be set during recording.
`FRHIPipelineCompatibility` canonicalizes data affecting pipeline/set
compatibility. RHI hashes hash values, not object addresses, debug names or
uninitialized padding; `FHash::TypeHash` is reserved for backend type tags.
Setting a graphics pipeline sets all the fixed-function state it authors, and with it
the depth bias (to its own) and the stencil reference (to zero): record
`SetDepthBias` and `SetStencilReference` after `SetPipeline`.

## Commands, synchronization, presentation and queries

`FRHICommandStream` stores aligned opcodes and trivially copyable payloads in
chunked storage and owns required shared references. The Null backend and
validation use it; native backends may record directly while preserving the
same state and lifetime contracts.

A command list moves through `Initial`, `Recording`, `Rendering`, `Executable`
and `Pending` (`ERHICommandListState`). Illegal nesting, draw outside rendering,
reset while pending or submission in a non-executable state is an error. Copy
descriptors validate format aspects, footprints, extents, pitches and
overlapping ranges; transitions validate resource states, subresources and
queue transfers. A transition must change the state, except
`UnorderedAccess -> UnorderedAccess`: it is the memory barrier between two
dispatches that write, then read, the same storage resource.

Semaphores are binary or timeline (`ERHISemaphoreType`); timeline signals never
regress and binary signals do not form monotonic timelines. They connect queue
submissions, frame completion, allocator recycling, query availability and
presentation. Host waits return success, timeout or a structured error.
`FRHIDeferredReleaseQueue` accepts thread-safe retirement entries tagged with a
timeline value, uses fixed-capacity chunks with Core index allocation,
poll-destroys only completed entries, drains safely at shutdown and owns
deferred callback state until invocation.

`IRHISurfaceBridge` isolates native surface/context creation, presentation and
procedure resolution. `Window` descriptors require a shared bridge; swapchains
retain it through their immutable surface descriptor. SDL/AppCore integration is
backend-neutral and no backend depends on AppCore.

Swapchains expose capabilities and a bounded image ring. Acquire returns an
image index, texture, synchronization primitive and status; present validates
the acquired frame and queue synchronization. The present semaphore is optional:
without it, the image is shown once every submission the queue accepted before
the call has executed, and the call does not wait for them. Out-of-date and suboptimal are
explicit results. Resize/recreate may reference an old swapchain but never
invalidates an image still in flight. Query pools support reset, recording,
resolution and readback after timeline completion; optional timestamp,
occlusion and statistics operations are gated by queue capabilities.

## Caches and diagnostics

Object caches are synchronized templates with explicit ownership and eviction
policies. Pipeline caches use `FRHIPipelineCacheKey`: command compatibility,
canonical immutable state, ordered shader-content/reflection hashes and backend
schema version. They expose statistics and support versioned opaque
serialization; creation faults are propagated without partial entries.

`FRHIDebugMessage` owns its text and carries severity, category, stable code,
object identifiers and submission context. `IRHIDebugSink` receives messages
without requiring the Core logger; private log helpers adapt messages to
`FLogger`, and validation and tests may use independent sinks.
`FRHIScopedDebugRegion` closes a command region through RAII and never relies
on exception unwinding.

## Validation

Validation is an optional decorator created from `FRHIValidationDesc`. It wraps
a device and every child requiring checks, forwards successful operations,
preserves observable results, reports through `IRHIDebugSink` and returns
structured errors before forwarding an invalid operation. Shared validation
state tracks identity, ownership, resource states, bindings, command states,
queue submissions, swapchain frames, transient lifetimes and deferred
destruction; it detects leaks and invalid unwraps. It has no vendor or platform
dependency and may wrap any conforming backend.

## Null backend and conformance

The Null backend lives only in Tests. It implements every public interface,
owns deterministic simulated data and uses `FNullFaultPlan`
(`Tests/Device/NullFaultPlan.hpp`) to inject an error at a selected operation
and occurrence. It exposes manual timeline advancement so completion and
retirement tests never depend on GPU timing.

`IRHIConformanceDeviceFactory` abstracts device creation for conformance
scenarios. Its no-argument `CreateDevice()` follows a configurable default
validation policy, while `CreateDevice(Bool bEnableValidation)` remains
explicit. Conformance translation units use only that factory and public RHI
interfaces;
`Lumen::RHI::Tests::GetRHIConformanceDeviceFactory()` supplies the Null factory.
`RHINullTestSupportSources` in `Source/RHI/meson.build` lets other module test
binaries reuse the deterministic Null implementation without moving it into
production sources. `RHIConformanceSources` in `Source/RHI/meson.build` is the
explicit portable manifest; backend targets consume it through the generic Meson
`ExtraTestSources`/`ExtraTestIncludeDirectories`/`ExtraTestDependencies` keys.
Core scenarios are mandatory; optional scenarios run only when the corresponding
capability and adapter queue family are advertised. Conformance checks functional
results, errors, ordering, lifetime and documented concurrency, never native
handles or performance timings. Portable Tier B behavior lives in the same
conformance TUs; deterministic native values remain Null-only tests.

## Testing

`RHITests` is the single RHI test binary. Meson discovers test `.cpp` files at
configure time, so reconfigure after adding or removing one and build
`RHITests` explicitly. Run the suite with `meson test -C Build --suite RHI`.
Its custom runner executes the full suite with default validation off, then all
`*Conformance*` suites with default validation on.

Deterministic fuzz tests use literal seeds recorded in the test source (not
emitted at runtime) and a simple reference model; stress
tests are bounded and run under sanitizers. Sanitizer builds are configured
manually with `-Db_sanitize=address,undefined` (Debug ASan/UBSan) or
`-Db_sanitize=thread` (TSan); see `commands/build-debug.md` and
`skills/debug-sanitizer.md`.

## Backend porting contract

1. Implement and version `IRHIModule`; enumerate adapters; publish accurate
   capabilities and limits.
2. Implement `IRHIDevice`, optionally deriving `FRHIDeviceBase` and using
   `FRHIObjectBase` for common identity and retirement behavior.
3. Map formats, resource descriptors, memory classes, queues, resource states
   and shader formats without exposing vendor-specific types publicly.
4. Implement heap, descriptor-pool, semaphore, queue and command contracts;
   reuse public allocators and command/descriptor bases where appropriate.
5. Retain recorded references and connect every native destruction to the
   deferred release timeline.
6. Implement presentation only behind a native surface payload and advertise
   the actual capabilities.
7. Supply a conformance device factory and compile the shared scenarios.
8. Run the complete suite with and without validation, then under the
   sanitizers supported by the platform.

A backend-specific workaround must not change portable semantics: if an
operation cannot be represented, capability negotiation rejects it or the
common contract is revised explicitly. Platform conditionals stay in the
backend module.

## Constraints and limitations

RHI depends only on Core (Maths types included); no allocator,
shader-translation or other third-party dependency belongs here. No vendor
name, native header, shader
language or window-system name appears under `Source/RHI`.

RHI itself contains only the Null and validation backends. RHIVulkan is a
separate backend whose native module/device implementation is present;
no shared native conformance is currently wired. Optional shader formats, query
types and presentation results are supplied or gated by the conformance factory,
so every backend must validate them independently. Fuzz determinism holds for the
recorded seed values and is not a collision-freedom proof. Inline and template
implementations live in neighboring `Inline/` directories.

## Relationship to Renderer

- `RHI` remains the only device abstraction, but it is a **private** dependency
  of `Renderer` (`PrivateDepends` in `Source/Renderer/meson.build`). RHI headers
  must not be included from `Renderer/Public`, `Launch/Public` or any client.
- Backend discovery, adapter preference, device/swapchain creation and error
  translation into neutral `FRenderExtensionError` live in
  `Renderer/Private/Renderer/Backend`. Production Renderer code never exposes `FRHIError`
  across its public API.
- The Null backend still lives under `RHI/Tests`; Renderer tests and benchmarks
  link `RHINullTestSupportSources` and reach it through the private
  `StartWithTestDevice` hook.

