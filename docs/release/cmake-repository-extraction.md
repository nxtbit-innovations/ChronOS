# CMake Changes for the Chronix Repository Extraction

**Scope:** CMake design and migration instructions only. This document does not
change the current CMake source files.

The RTOS product is now named **Chronix**. Existing source paths (`nxtCore`),
the implementation target (`nxtCore`), and `NXT_*` configuration symbols stay
as-is for the first migration. Add `Chronix::Core` as the canonical CMake alias
and retain the current `NxtCore::Core` alias during transition.

## Recommended integration

Keep the implementation target `nxtCore` during extraction. Add
`Chronix::Core` as the canonical consumer name and retain `NxtCore::Core` as a
temporary compatibility alias. Make the new repository usable both as a
standalone CMake project and as an `add_subdirectory()` dependency. NxtCore-SRT
should pin the new repository as a Git submodule and pass explicit platform
inputs when it configures the kernel.

```text
Chronix standalone configure         NxtCore-SRT integration configure
        |                                         |
        +---- Chronix/CMakeLists.txt -------------+
                  |                               |
            Chronix::Core                board app + test images
                  |                               |
           selected port target <------ board/CMSIS configuration
```

Do not make Chronix search upward for `Test-Proj`, `STM32CubeF4_DIR`, or a
particular directory layout. The consumer should supply paths and a selected
port deliberately.

## CMake files and their new responsibilities

| File | Change needed | Owner |
|---|---|---|
| New repo `CMakeLists.txt` (moves from `Test-Proj/nxtCore/CMakeLists.txt`) | Add standalone project setup guarded by `CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR`; keep implementation target `nxtCore`, add canonical alias `Chronix::Core`, and retain compatibility alias `NxtCore::Core`; select/configure the port; keep generated files in the binary tree; expose only public API/config includes; remove fixed STM32F401 memory definitions and parent-path assumptions. | Chronix |
| New repo `cmake/nxt_kconfig.cmake` | Take source and build roots explicitly; keep `.config`, generated CMake and `nxt_config.h` under the binary directory; support a caller-provided defconfig; do not write generated configuration into the source tree. | Chronix |
| New repo `cmake/nxt_port.cmake` (new helper) | Validate the selected port and define the variables/targets expected by the core. Fail with a useful error when a port is missing or unsupported. | Chronix |
| `port/.../CMakeLists.txt` (new per-port build file) | Own port C/ASM sources, architecture and device includes, compile definitions, and platform-specific link requirements. | Chronix port |
| `modules/nxtTrace/CMakeLists.txt` | Initially retain its current source integration if that is required to avoid behavior changes. In a later boundary change, produce a dedicated trace target and express its public link dependency on the core. | Chronix or separate NxtTrace |
| `modules/nxtChannel/CMakeLists.txt` | Same staged treatment as trace; put backend source selection and platform-specific transport requirements in the channel/backend target. | Chronix or separate NxtChannel |
| `modules/nxtTest/CMakeLists.txt` | Keep test framework code out of production by default. Prefer a test support target or test-only object library instead of adding it to the production core target. | Chronix tests |
| `tests/firmware/CMakeLists.txt` | Keep STM32 startup, linker, test ELF selection and board test fixtures in NxtCore-SRT. It consumes `Chronix::Core`; it should not define the core's source list. | NxtCore-SRT |
| `Test-Proj/CMakeLists.txt` | Stop treating the kernel as a local source tree after cutover. Add the pinned submodule with `add_subdirectory(nxtCore)`; configure the board/port inputs; link applications/tests to `Chronix::Core`. Keep board flags and linker script on board targets. | NxtCore-SRT |
| `Test-Proj/cmake/test-platform.cmake` | Keep compiler/toolchain and STM32 test metadata here. Do not use it as an implicit kernel configuration channel; pass needed values to Chronix explicitly. | NxtCore-SRT |
| `CMakePresets.json` | Keep board-specific presets in NxtCore-SRT. Add standalone host/port presets to Chronix's own repository. Pass a named Chronix defconfig and port selection for firmware configurations. | Both |
| CI workflow CMake steps | Chronix CI configures standalone builds. NxtCore-SRT CI checks out the pinned submodule and builds integration firmware. Hardware CI records the exact submodule commit. | Both |

## Existing target inventory

The current project has more targets than the `nxtCore` library. Keep each
target's ownership clear during the move:

| Current target or target family | How it is created now | Destination after extraction |
|---|---|---|
| `nxtCore` (`STATIC`) | Declared in `Test-Proj/nxtCore/CMakeLists.txt`; kernel, API, port and enabled optional-module sources are combined into it. | New Chronix repo. Preserve its target name for transition compatibility. |
| `NxtCore::Core` (existing alias) | Alias of `nxtCore`. | New Chronix repo. Keep temporarily for source compatibility. |
| `Chronix::Core` (new alias) | Not present yet. Add as an alias of `nxtCore` during extraction. | New Chronix repo. Use for new consumer links. |
| `Test-Proj` executable | The root `Test-Proj/CMakeLists.txt` creates the board/demo ELF and links `nxtCore`. | NxtCore-SRT only. Change its kernel link to `Chronix::Core`. |
| Firmware scheduler ELFs | Generated by `nxt_add_firmware_test()`: `test_scheduler`, `test_scheduler_basic_priority`, `test_scheduler_delay_wakeup`, `test_scheduler_equal_priority`, `test_scheduler_idle`, `test_scheduler_long_stress`, `test_scheduler_many_task`, `test_scheduler_mixed_work_load`, `test_scheduler_preemption`, `test_scheduler_priority_chain`, and `test_scheduler_rapid_switch`. | NxtCore-SRT. They use the STM32 startup, linker script and hardware harness. |
| Firmware mutex ELFs | `test_mutex_basic_lock_unlock`, `test_mutex_contention`, `test_mutex_recursive_lock`, and `test_mutex_timeout`. | NxtCore-SRT. |
| Firmware component/integration ELFs | `test_event_flags_wait_set_timeout`, `test_timer_one_shot_periodic`, `test_task_suspend_resume_delete`, `test_panic_assert`, `test_panic_hardfault`, `test_semaphore_counting_saturation_timeout`, `test_mailbox_overwrite_peek_clear`, `test_queue_fifo_capacity_reset`, `test_stream_buffer_partial_wrap_reset`, `test_ipc_concurrent_producer_consumer`, `test_syscall_isr_policy`, `test_system_soak`, and `test_system_soak_idle`. | NxtCore-SRT. Their scenarios and board startup remain with the hardware integration suite. Portable logic tests may also exist in Chronix host tests. |
| Benchmark firmware ELF | Dynamic target `test_bench_${NXT_BENCH_CASE}` for `tick_idle`, `tick_one_expiry`, `tick_expiry_burst`, or `irq_wakeup`. | NxtCore-SRT. It depends on board GPIO wiring and Saleae analysis. |
| Host CTest targets | In the separately configured `tests/ctest` project: interface target `nxtCtestNxtCore`, static utility `nxtCtestCommon`, executable `nxt_correctness_regression`. | Move with Chronix when they test portable kernel behavior; keep only board-dependent cases in NxtCore-SRT. |
| `menuconfig` | Custom target created by `cmake/nxt_kconfig.cmake`. | New Chronix repo, with its config file in the selected build tree. |
| `nxt_doxygen`, `nxtdoc`, `docs` | Custom targets from `cmake/nxt_docs.cmake` when documentation generation is enabled and tools are available. | Chronix repo for kernel docs. Board-specific docs targets, if added, stay in NxtCore-SRT. |
| Size report post-build command | `add_custom_command(TARGET nxtCore POST_BUILD ...)`. | New Chronix repo, attached to the library or a dedicated reporting target; must handle cross builds where `CMAKE_SIZE` is unavailable. |
| ELF/HEX/BIN and map generation | Firmware-test post-build commands and board executable linker options. | NxtCore-SRT, because these commands package board firmware. |

The firmware executable list is conditional: `NXT_SCHEDULER_TEST`,
`NXT_MUTEX_TEST`, `NXT_COMPONENT_TEST`, and `NXT_BENCH_CASE` control which
targets exist in a configured build. Do not expect every target to be present
in one build directory. In the extracted design, keep those selection options
on the NxtCore-SRT test harness, not in the production kernel library API.

### Optional modules do not currently make targets

Although the source tree has `modules/nxtTrace`, `modules/nxtChannel`, and
`modules/nxtTest` directories, their CMake files currently call
`target_sources(nxtCore ...)`, `target_include_directories(nxtCore ...)`, and
`target_compile_definitions(nxtCore ...)`. They do **not** create
`nxtTrace`, `nxtChannel`, or `nxtTest` CMake library targets today. Treat them
as source groups folded into `nxtCore` during the first extraction. Creating
separate targets is a later build-graph change and needs an explicit dependency
and link review.

### CMake target reference to resolve

`cmake/nxt_docs.cmake` declares `nxtdoc` with `DEPENDS kconfig`, but the current
source search finds no `add_custom_target(kconfig ...)` declaration. During
the migration, decide whether to add a real configuration-generation target
or remove/replace that dependency with the generated configuration outputs.
Keep this separate from the repository move so the docs build graph change can
be checked independently.

## Stage 1: preserve the existing build while extracting

The first migration should keep existing source selection and target behavior.
Make only the build boundary explicit:

1. Move the current kernel CMake tree with history.
2. Preserve the implementation target `nxtCore` and existing alias
   `NxtCore::Core`; add `Chronix::Core` as the canonical new alias so existing
   consumers keep working while new integrations use the Chronix name.
3. Add a guarded standalone `project()` call. When included from NxtCore-SRT,
   rely on the parent having enabled C, ASM, and the selected toolchain.
4. Replace implicit parent state with cache/configuration inputs such as:
   `NXT_PORT`, `NXT_PORT_INCLUDE_DIRS`, and an explicit defconfig path.
5. Keep board startup and linker settings on NxtCore-SRT executable targets.
6. Keep Kconfig output in each build directory and make preset values explicit.
7. Pin NxtCore-SRT to an immutable Chronix commit, not a moving branch.

Illustrative root structure (not a drop-in implementation):

```cmake
cmake_minimum_required(VERSION 3.20)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(Chronix VERSION 0.1.0 LANGUAGES C ASM)
    include(CTest)
endif()

add_library(nxtCore STATIC)
add_library(Chronix::Core ALIAS nxtCore)
# Temporary compatibility alias for existing NxtCore-SRT consumers.
add_library(NxtCore::Core ALIAS nxtCore)

# Configure Kconfig and the selected port before collecting target properties.
# Keep Chronix sources and generated files rooted at CMAKE_CURRENT_SOURCE_DIR
# and CMAKE_CURRENT_BINARY_DIR respectively.
```

In subdirectory mode, `CMAKE_SOURCE_DIR` belongs to NxtCore-SRT. All kernel
paths therefore need to use `CMAKE_CURRENT_SOURCE_DIR` or a saved
`NXTCORE_SOURCE_DIR`, never `CMAKE_SOURCE_DIR`.

## Stage 2: define the port contract

The current `nxtCore/CMakeLists.txt` reads `${STM32CUBE_F4_DIR}` from the
parent, adds STM32F4 CMSIS paths itself, and hard-codes STM32F401 RAM/Flash
bounds. Several kernel/port C files also include `stm32f401xe.h`. These facts
mean the present target is not yet a generic Cortex-M4 library.

For the transition build, NxtCore-SRT can pass explicit include and device
configuration values into the selected STM32F401 port. The long-term target
relationship should look like:

```text
Test-Proj board target
  ├── STM32Cube startup + system source
  ├── board linker script and board compile definitions
  └── Chronix::Core
       └── selected Chronix Cortex-M4 / STM32F401 port
            ├── port C and assembly
            ├── CMSIS core and STM32F4 device include paths
            └── STM32F401 memory layout and interrupt configuration
```

The port should expose its platform requirements through a target or a
documented CMake interface. The core must not receive device headers or memory
limits from global `include_directories()`, global `add_compile_definitions()`,
or unrelated parent variables.

The present kernel directly accesses device registers from core, panic and
statistics code. A distinct port target cannot own all STM32 dependency until
those references are moved behind port hooks or deliberately classified as
STM32-specific implementation. Keep the first extraction buildable and
behavior-preserving; do not claim that a CMake target split alone makes this
port portable.

## Stage 3: clean include and module boundaries

### Include directories

The current `nxtCore` target exports the API, configuration, many kernel
folders, syscall headers, and port internals as `PUBLIC`. Applications should
only need the supported public API and generated public configuration headers.
Move internal paths to `PRIVATE`; keep only the actual application-facing
headers in `PUBLIC`/`BUILD_INTERFACE`/`INSTALL_INTERFACE`.

This is a consumer-visible change. Before applying it, search application and
test includes for private headers and either move those users behind a test
support target or document the intended supported header.

### Optional modules

NxtTrace, NxtChannel and NxtTest currently add sources and include directories
directly to `nxtCore`. Do not split all of them in the same change as the
repository move. First preserve the existing `nxtCore` source graph. Then
create a separate change with clear targets and dependencies, for example:

```text
Chronix::Core       kernel and public API
NxtChannel::Channel optional transport abstraction/backends
NxtTrace::Trace     trace implementation, links to the core/channel as needed
NxtTest::Test       test-only framework, excluded from production by default
```

Only use those target names if the modules are intended to have that release
and API ownership. If a module remains inside the Chronix product, it can still
have a separate internal CMake target without becoming a separate repository.

## NxtCore-SRT consumer CMake

After the submodule is pinned at `Test-Proj/nxtCore`, the parent should:

- Keep `project()`, toolchain loading, MCU flags, startup sources, linker
  script, STM32Cube paths and executable definition at the board-project level.
- Add the Chronix subdirectory once.
- Pass Chronix's port selection and defconfig through documented cache options.
- Link new firmware and test executables with `Chronix::Core`; keep the
  `NxtCore::Core` alias available during migration for existing consumers.
- Avoid globally applying board header paths or memory definitions to unrelated
  host tests.
- Keep `nxtCore/tests/firmware` out of the kernel repo if it requires this
  board's startup and linker setup; make its CMake consume public targets.

An eventual parent integration may be shaped like this:

```cmake
set(NXT_PORT "stm32f401" CACHE STRING "Chronix target port")
set(NXT_KCONFIG_DEFCONFIG
    "${CMAKE_CURRENT_SOURCE_DIR}/nxtCore/config/profiles/release-soak.conf"
    CACHE FILEPATH "Chronix kernel profile")

add_subdirectory(nxtCore)

target_link_libraries(test_firmware PRIVATE Chronix::Core)
```

The exact option names should be agreed by the two repositories before code is
changed. Keep board startup, linker script and MCU compile definitions on
`test_firmware`, not on every consumer target.

## Presets and CI

### New Chronix repository

- Provide a standalone host preset for portable tests.
- Provide an ARM cross-build preset only when the corresponding compiler is
  installed and the port input contract is explicit.
- Keep default, minimal and release configurations separate; avoid a default
  preset that silently expects STM32Cube to exist.
- Pin Python/Kconfiglib and any generator requirements in documented build
  dependencies or a reproducible environment file.

### NxtCore-SRT repository

- Make firmware presets select the pinned port and a checked-in defconfig.
- Keep STM32 toolchain and vendor paths in the board project.
- Ensure checkout steps initialize the Chronix submodule at the recorded gitlink
  commit; use recursive submodule checkout only if nested submodules are
  intentionally required.
- Upload the resolved Chronix commit, `.config`, compiler version, build flags,
  firmware hashes and test specifications with each hardware run.

## Acceptance checks for the CMake migration

- [ ] A clean clone of Chronix configures without the NxtCore-SRT directory.
- [ ] A clean clone of NxtCore-SRT with submodules builds the same application
  and firmware test targets.
- [ ] No generated `.config`, generated header, object, ELF, trace, or capture
  output is written into the Chronix source tree.
- [ ] Public consumers can include the documented API without kernel-private
  include paths.
- [ ] Core and port compile flags are target-scoped; board linker flags do not
  leak into host tests.
- [ ] Minimal and release-soak profiles resolve deterministically from clean
  build directories.
- [ ] Optional modules disabled in Kconfig do not contribute their sources or
  headers to the production build.
- [ ] NxtCore-SRT's hardware artifacts record the pinned kernel commit.
- [ ] Full regression and 24-hour soak pass after the migration on the exact
  pinned candidate.

