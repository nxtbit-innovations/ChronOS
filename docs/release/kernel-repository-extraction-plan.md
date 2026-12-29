# Chronix Kernel Repository Extraction Plan

**Status:** Plan  
**Goal:** Make Chronix the independently versioned kernel project. Keep
NxtCore-SRT as the STM32 reference application, hardware validation bench, and
integration example.

Chronix is the product and new repository name. Existing source paths and
identifiers such as `Test-Proj/nxtCore`, the `nxtCore` implementation target,
and `NXT_*` configuration symbols are retained during the extraction; rename
them only in a separately reviewed compatibility change.

## Recommendation

Create a separate `Chronix` repository and preserve the history of
`Test-Proj/nxtCore` when moving it. Make `NxtCore-SRT` consume a pinned Chronix
release as a Git submodule at `Test-Proj/nxtCore`.

Do the extraction before publishing the first pre-release if Chronix is meant
to be the independently released product. The repository move changes source
provenance, build inputs, CI, and packaging, so the final regression and soak
must run after the move against a pinned Chronix commit. The existing
2026-12-12 report remains baseline evidence only.

This is a repository boundary change, not a reason to redesign kernel APIs or
add features. First preserve behavior and build results. Separate generic
kernel code from STM32 dependencies only where the extracted project needs a
clear, buildable boundary.

## Target repository responsibilities

### New `Chronix` repository

Own the kernel product and its versioned public contracts:

- `api/`, public headers and public API implementation.
- `kernel/`, scheduler, objects, syscalls, timers, synchronization, IPC,
  memory pool, panic and statistics implementation.
- `port/`, architecture and processor port code, with port configuration.
- `config/`, `Kconfig`, CMake integration, and supported kernel profiles.
- `modules/` that are maintained and released as part of Chronix. Keep
  independent products such as NxTrace separate where they have their own
  release lifecycle; consume them by a documented version or integration
  contract.
- Kernel architecture, API, porting, configuration, and release documentation.
- Portable host tests and specifications that validate kernel behavior.
- Kernel build and test scripts that do not assume the STM32Cube project tree.

The new repository should publish versioned source releases and a support
statement. It should not own the NUCLEO application's linker script, startup
assembly, board `main.c`, vendor HAL/CMSIS checkout, Saleae capture records, or
board-specific firmware package.

### Existing `NxtCore-SRT` repository

Keep it as the reference application and hardware integration project:

- `Test-Proj/Src`, BSP, board linker script, startup files and board settings.
- STM32Cube/CMSIS dependencies and their pinned revisions.
- Board-specific firmware test fixtures and the CMake glue that builds them.
- Hardware flash/capture/analyze orchestration and generated results.
- Integration scenarios that exercise the pinned Chronix version on the
  NUCLEO-F401RE.
- Documentation for setting up and running the reference board.

Keep NxTrace as its own project if it is independently maintained. Pin the
version or commit used by CI and archived test runs; do not silently track a
moving development branch for release qualification.

## Current coupling to remove or formalize

The current kernel is not yet independent of its board host:

1. `Test-Proj/nxtCore/CMakeLists.txt` reads `STM32CUBE_F4_DIR` supplied by the
   parent application and adds STM32F4 CMSIS include paths.
2. The kernel target contains STM32F401 memory bounds in compile definitions.
3. Kernel implementation files include `stm32f401xe.h` directly, including
   core, panic, statistics, and Cortex-M4 port code.
4. Port code is named Cortex-M4 but currently has STM32F401 assumptions. Keep
   that board dependence explicit until a supported port contract exists.
5. Board startup assembly and linker settings come from the consuming
   application rather than a self-contained kernel package.

For the first extraction, define a small CMake port interface that supplies
CMSIS/device include paths, memory bounds, and required startup/link options.
Move STM32F401-specific register access behind the STM32F401 port or a small
port hook where practical. Do not claim generic Cortex-M4 support from the
directory name alone. The NUCLEO-F401RE remains the sole qualified target until
another port is tested.

## Migration phases

### Phase 0 — Baseline and ownership

- [ ] Confirm the new repository name, owner, visibility, and license choice.
- [ ] Record the source commit, clean/dirty state, current submodule revisions,
  build tool versions, and the baseline test evidence.
- [ ] Classify files as kernel product, board integration, external dependency,
  generated output, or hardware result.
- [ ] Decide which modules ship with Chronix and which are independently
  versioned dependencies.
- [ ] Do not copy build directories, `.config` outputs, ELF/HEX files, traces,
  Saleae captures, or generated reports into the source repository.

### Phase 1 — Preserve kernel history in the new repository

- [ ] Create the new repository without a generated initial commit that would
  complicate history import.
- [ ] Split the existing history at `Test-Proj/nxtCore` into a migration branch
  using `git subtree split` or an equivalent history-preserving filter.
- [ ] Push that branch to the new repository and verify the expected files,
  commit history, tags, and authorship.
- [ ] Add a top-level README, license, contribution guidance, security/reporting
  instructions, supported-target statement, and release policy.
- [ ] Keep the extracted tree buildable before changing its hardware behavior.

### Phase 2 — Make the extracted build contract explicit

- [ ] Replace implicit parent variables such as `STM32CUBE_F4_DIR` with a
  documented port target or explicit CMake configuration inputs.
- [ ] Put STM32F401 memory ranges and device-header selection in the
  STM32F401 port configuration, not generic kernel build definitions.
- [ ] Establish the public include/install surface; keep private kernel and
  backend headers out of the application include contract.
- [ ] Test standalone configuration from the new repository and integration
  through `add_subdirectory` using a small consumer target.
- [ ] Keep `nxtCore` as the implementation target, add `Chronix::Core` as the
  canonical public alias, and retain `NxtCore::Core` temporarily for existing
  consumers. Document any unavoidable API/ABI changes separately.

### Phase 3 — Convert NxtCore-SRT to a pinned consumer

- [ ] Remove the tracked kernel tree from the integration repository and add
  the new Chronix repository as a submodule at `Test-Proj/nxtCore`.
- [ ] Pin a reviewed commit or release tag; avoid a branch head dependency.
- [ ] Update CMake to provide the board/port inputs and consume the public
  Chronix target.
- [ ] Update presets, test firmware, test runners, documentation links, and
  CI checkout steps for the submodule path.
- [ ] Keep board tests and hardware evidence in NxtCore-SRT, tagged with the
  exact Chronix commit they validate.

### Phase 4 — Verify the boundary

- [ ] Build Chronix standalone with the documented host configuration.
- [ ] Build the NUCLEO-F401RE reference application and all supported test
  firmware against the pinned submodule.
- [ ] Run host regressions and the hardware regression suite.
- [ ] Run Saleae timing cases, including IRQ wakeup with all required channels
  recorded and analyzed.
- [ ] Run the 24-hour soak against the exact candidate commit and preserve
  source, toolchain, Kconfig, ELF hashes, trace and analysis provenance.
- [ ] Review installed headers, release archive contents, license notices,
  version identifiers, and clean checkout instructions.

### Phase 5 — Cut the first pre-release

- [ ] Create a release tag in Chronix after its standalone gates pass.
- [ ] Pin that tag's resolved commit in NxtCore-SRT and run final integration
  qualification there.
- [ ] Publish Chronix source artifacts and NxtCore-SRT test evidence with the
  exact version/commit relationship stated in both release notes.
- [ ] Keep the pre-release marked as evaluation software with only the tested
  board and configuration claimed as supported.

## Proposed repository layout

```text
Chronix/                         # new independently versioned kernel repo
  api/
  config/
  kernel/
  port/
  modules/
  tests/                         # portable and kernel-owned tests
  docs/
  CMakeLists.txt
  Kconfig
  README.md
  LICENSE

NxtCore-SRT/                     # existing reference integration repo
  Test-Proj/
    Src/                         # board application
    bsp/
    external/                    # CMSIS and STM32Cube revisions
    nxtCore/                     # pinned Chronix submodule
    tests/                       # STM32 firmware scenarios/specifications
    cmake/                       # board toolchain and integration glue
  hardware-test-results/
```

## Main risks and controls

| Risk | Control |
|---|---|
| History or authorship lost during split | Use a subtree/history filter and verify commit ancestry before cutover |
| New repo still builds only from the old parent | Require a standalone configure/build and document all required inputs |
| Hardware assumptions become hidden behind a generic port name | Keep STM32F401 explicit and claim only the tested target |
| Integration silently moves to a changing kernel branch | Pin the submodule to an immutable release commit |
| Test evidence no longer matches the source | Include kernel commit, application commit, ELF hashes and configs in every result |
| Both repositories drift or duplicate fixes | Kernel fixes land in Chronix first; integration repo updates its pinned revision and tests |
| Extraction is combined with behavior changes | Keep the initial move behavior-preserving; review functional changes separately |

## Release sequencing

The pre-release date previously proposed for 2026-12-23 is not a safe promise
while the release gates and repository extraction are open. Treat it as a
planning target only. Reassess the date after the kernel builds independently,
NxtCore-SRT consumes a pinned revision, and the post-migration hardware suite
and soak pass. Any kernel code change after qualification restarts the affected
checks and the final regression/soak cycle.

