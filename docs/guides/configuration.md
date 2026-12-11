# NxtCore-SRT Configuration

## 1. Overview

NxtCore-SRT uses Kconfig for build-time configuration.

Kconfig provides a structured mechanism for enabling, disabling, and configuring kernel and module functionality.

The configuration is evaluated before compilation.

## 2. Configuration Flow

The configuration process is:

```text
Kconfig Files
     |
     v
Kconfig Configuration Tool
     |
     v
.config
     |
     v
Configuration Header
     |
     v
C/C++ Compiler
     |
     v
NxtCore-SRT
```

## 3. Root Kconfig

The root configuration file is:

```text
kconfig
```

The root file includes configuration definitions from kernel and module components.

A typical module structure is:

```text
modules/
└── nxtChannel/
    ├── Kconfig
    ├── config/
    ├── core/
    └── include/
```

Kconfig source paths use the source-tree variable:

```kconfig
source "$srctree/modules/nxtChannel/kconfig"
```

The source-tree variable must point to the NxtCore source root.

## 4. Configuration File

The evaluated configuration is stored in:

```text
.config
```

This file represents the selected configuration values for a particular build.

The file should normally be treated as generated configuration data rather than handwritten source code.

## 5. Generated Configuration

The selected Kconfig values are converted into a configuration representation consumed by the C/C++ build.

This allows source code to conditionally include functionality using configuration macros.

For example:

```c
#if CONFIG_NXT_TRACE_ENABLE
    /* Trace functionality */
#endif
```

The exact configuration symbol names are defined by the current Kconfig tree.

## 6. Configuration Categories

NxtCore configuration can include options related to:

* Kernel core
* Scheduler
* Tasks
* Synchronization
* IPC
* Timers
* Memory
* System calls
* Trace
* Channels
* Testing
* Timing probes and benchmarks

## 7. Configuration Principles

Configuration options should follow these principles:

### Clear names

Configuration symbols should communicate their purpose.

### Safe defaults

Default settings should provide a sensible and stable configuration.

### Minimal dependencies

Configuration dependencies should be kept understandable.

### Explicit relationships

Dependencies, selections, and implications should be documented.

### Deterministic builds

The same source and configuration should produce a reproducible build environment.

## 8. Adding a New Configuration Option

When adding a new feature:

1. Add the Kconfig symbol.
2. Define an appropriate default.
3. Document the option.
4. Add required dependencies.
5. Use the configuration symbol in the source code.
6. Add or update tests.
7. Verify the generated configuration.
8. Build both enabled and disabled configurations where practical.

## 9. Module Configuration

Modules should maintain their configuration close to the module source.

For example:

```text
modules/
└── nxtChannel/
    └── config/
```

This helps keep module-specific configuration separate from unrelated kernel functionality.

## 10. Documentation Generation

NxtDoc reads both:

```text
kconfig
```

and:

```text
.config
```

to generate a configuration reference.

The generated documentation provides information such as:

* Symbol name
* Type
* Current value
* Prompt
* Help text

This makes the generated documentation reflect the configuration used during the documentation build.

## 11. Configuration Validation

When changing configuration, verify:

```text
kconfig
    |
    +--> .config
    |
    +--> generated header
    |
    +--> compiler definitions
    |
    +--> source behavior
```

A configuration change should not be considered complete until the resulting build and tests have been validated.

## 12. Best Practices

Avoid adding configuration options for behavior that does not need compile-time selection.

Prefer a configuration option when:

* The feature is optional.
* The feature affects code size.
* The feature affects memory usage.
* The feature requires a platform-specific implementation.
* The feature materially changes kernel behavior.

Keep runtime behavior separate from build-time configuration whenever practical.


## Test-Proj feature profiles

`ReleaseSoak` enables the core components and RTT tracing used by the soak firmware.
`Minimal` selects fixed priority and disables optional components for the idle image.
Both build with the Test-Proj firmware platform. Other applications can pass a
profile in `nxtCore/config/profiles/` through `NXT_KCONFIG_DEFCONFIG`.

The seed applies when the build directory has no saved Kconfig configuration.
Subsequent menuconfig changes are stored in `<build>/nxtCore/kconfig/.config`.
Use a fresh build directory when qualifying a profile.
