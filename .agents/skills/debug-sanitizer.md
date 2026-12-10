---
name: Debug Sanitizers
description: Investigate crashes/UB/sanitizer reports in Lumen using the ASan/UBSan debug build and valgrind
---

Build a clean sanitized debug tree and reproduce (commands detail in
`.agents/commands/build-debug.md`):

1. Setup with the standard scripts from an activated local toolchain:
   `Scripts/Linux/BuildMeson.bash` on Linux/Nix, or
   `Scripts/Windows/BuildMeson.ps1` on Windows. They probe sanitizer support and
   configure or reconfigure the trees. MSYS2 UCRT64 currently has no
   ASan/UBSan/TSan runtime, so its plain Debug is not sanitizer validation;
   use Linux/Nix for that proof. Then run `meson compile -C Build`.
2. Reproduce under tests: `meson test -C Build` (exit **84** = failure, not
   1) or run one binary directly: `Build/Source/Meson/Tests/<Module>Tests` or
   `Build/Source/Meson/Benchmarks/<Module>Benchmarks`.
3. Read sanitizer stacks top-down; engine frames are the directories
   under `Source/`; ignore sanitizer/plumbing frames. Map any `0x…` address
   to a file:line via debug info (builds are unstripped, `-Og`).
4. Frequent findings in this codebase and where they usually come from:
   - use-after-free / dangling `FStringView`/`TSpan`: lifetime doubts in
     `Scene` actor payloads: that is why the bounded MPSC mailbox exists
     (`Thread/MPSCQueue.hpp`, class `TMPSCQueue`, and `ActorMailbox.hpp`);
     check `Scene/Actor` ownership before editing.
   - double-free: manual `delete`/mismatched ownership: engine policy is
     `Memory/UniquePtr.hpp`/`SharedPtr.hpp` and no raw `new` in engine code.
   - UBSan integer UB: shift/overflow/cast issues: engine uses
     `Int32/UInt32/USize` typedefs; unsigned wrap is not "fine", fix the range.
   - data race (TSan needs a separate build `-Db_sanitize=thread`): actor
     state must not be shared; only mailbox messages cross actors (`modules/Scene.md`).
5. If sanitizer stacks don't explain it, valgrind is installed in the Linux
   devshell (`nix develop`): `valgrind --tool=memcheck
   Build/Source/Meson/Tests/<Module>Tests`. Slower but no rebuild. It is not in
   the Windows MSYS2 package set, and the current UCRT64 toolchain also lacks
   sanitizer runtimes; use Linux/Nix for both kinds of validation.
   Leak triage: only *definitely/indirectly/possibly lost* bytes are leaks;
   *still reachable* blocks are allocations rooted in globals at exit,
   overwhelmingly third-party process-lifetime state. Classify loss records
   by allocation site (first frame after the `malloc`/`operator new`
   wrappers): a Lumen site is actionable; an external site (SDL/X11/Mesa/
   dbus/glibc) with Lumen merely as the caller is not a Lumen leak.
   `--show-leak-kinds=all` prints one full stack per reachable record
   (thousands on a windowed run): use the leak summary unless *lost* > 0,
   then rerun full and triage by site.
6. Known uninstrumented-third-party TSan reports on windowed Linux runs.
   Both stacks sit inside the third-party library; no Lumen access races:
   - Mesa llvmpipe `lp_fence_destroy`: the fence is created during a draw or
     `eglMakeCurrent` on the single GL worker thread and destroyed there
     (`pthread_mutex_destroy`/`pthread_cond_destroy`), while llvmpipe
     worker threads signal it (`mtx_lock`/`cnd_broadcast`). Gallium's atomic
     refcount is invisible to TSan, so no happens-before is seen. Triggered
     by software rendering (no DRI3/GPU); absent on hardware gallium drivers.
   - libdbus lock-order inversion between
     `_dbus_connection_new_for_transport` (during `SDL_Init`) and
     `_dbus_lock` (during `SDL_Quit`): both acquisitions are sequential on
     the main thread and no Lumen lock is held across either call.
   These are handled only by the narrow suppressions in
   `Scripts/CI/TSanSuppressions.supp`: exact third-party symbols, no Lumen
   pattern and no bare wildcard, per-entry justification in the file. Any
   addition requires a negative control (a witness race in Lumen-style code
   must still be reported with the file applied). Windowed run:
   `TSAN_OPTIONS=suppressions=$PWD/Scripts/CI/TSanSuppressions.supp
   ./Build-TSAN/Source/Meson/Private/TriangleGame
   --RuntimeConfig.MaxFrames=100`.
7. Shutdown ordering (found by valgrind+TSan on the windowed TriangleGame):
   EGL surface teardown must complete before SDL/X11 display teardown.
   Provider session close therefore destroys backend resources synchronously
   (`FRenderer::Shutdown()` from `CloseSession`) instead of only joining the
   render thread, because public `FRenderSession` leases can outlive the
   provider module. Violation symptom: invalid accesses in
   `xcb_send_request_with_fds64` from `eglDestroySurface` on the GL worker,
   on a block freed by `XCloseDisplay` on the main thread.
8. Remember: fixes follow `rules/core-first.md`,
   `rules/coding-style.md` (noexcept everywhere, Lumen error handling).

Do not "fix" sanitizer noise by disabling instrumentation or adding
suppressions; patch the root cause or document why the pattern is safe. The
sole exception is the documented third-party false positives in
`Scripts/CI/TSanSuppressions.supp`, under the scope and negative-control
rules above; never widen them so that a Lumen report would be silenced.
