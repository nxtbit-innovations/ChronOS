# NxtCore-SRT Getting Started

## 1. Overview

This guide describes the basic workflow for building and configuring NxtCore-SRT.

The project uses:

* CMake
* Ninja
* C/C++ compiler toolchains
* Kconfig
* Python
* Doxygen
* NxtDoc

The exact compiler and target configuration depends on the selected platform.

## 2. Source Tree

A simplified source tree is:

```text
nxtCore/
├── api/
├── cmake/
├── config/
├── docs/
├── kernel/
├── modules/
├── port/
├── tools/
├── CMakeLists.txt
└── Kconfig
```

## 3. Prerequisites

Install the tools required by the selected development environment.

At minimum, the development environment should provide:

* CMake
* Ninja
* Appropriate C/C++ compiler
* Python 3
* Kconfiglib
* Doxygen

Verify the installations:

```bash
cmake --version
ninja --version
python --version
doxygen --version
```

## 4. Configure the Build

Create a build directory:

```bash
cmake -S . -B build/Debug -G Ninja
```

The project configuration is generated into the selected build directory.

## 5. Build NxtCore

Build the project:

```bash
cmake --build build/Debug
```

A specific target can also be built:

```bash
cmake --build build/Debug --target <target>
```

The available targets depend on the current project configuration.

## 6. Kconfig Configuration

NxtCore uses Kconfig to control build-time features.

The generated configuration is stored inside the build directory.

A typical workflow is:

```text
Kconfig
   |
   v
Configuration
   |
   v
.config
   |
   v
Generated header
   |
   v
Build
```

If menuconfig is available, it can be invoked through the corresponding CMake target.

## 7. Documentation

Documentation can be generated using:

```bash
cmake --build build/Debug --target nxtdoc
```

The documentation pipeline consists of:

```text
Source Code
    |
    v
Doxygen
    |
    v
Doxygen XML
    |
    v
NxtDoc
    |
    +---- Kconfig
    |
    v
Generated Documentation
```

The generated documentation is placed under the build documentation directory.

## 8. Doxygen Only

To generate only the Doxygen documentation:

```bash
cmake --build build/Debug --target nxt_doxygen
```

Doxygen generates XML and HTML output according to the configured Doxyfile.

## 9. Clean Build

If configuration or generated files become inconsistent, perform a clean configuration:

```bash
cmake --fresh -S . -B build/Debug
```

Then rebuild:

```bash
cmake --build build/Debug
```

## 10. Target Hardware

Hardware-specific execution depends on the selected NxtCore port.

Before running on a target:

1. Select the appropriate architecture.
2. Select the processor/platform configuration.
3. Build the target image.
4. Program the target.
5. Connect the required debug or communication interface.
6. Observe the target through the appropriate debugging or trace mechanism.

## 11. Development Workflow

A recommended development workflow is:

```text
Modify Source
     |
     v
Configure
     |
     v
Build
     |
     v
Run Tests
     |
     v
Run Target Tests
     |
     v
Generate Documentation
     |
     v
Review Changes
```

## 12. Troubleshooting

### CMake configuration failure

Start with a fresh configuration:

```bash
cmake --fresh -S . -B build/Debug
```

### Kconfig errors

Check:

* Root `Kconfig`
* `$srctree`
* `.config`
* Referenced module Kconfig files
* Generated configuration header

### Documentation errors

Check:

* Doxygen installation
* Doxygen XML generation
* Kconfig configuration
* Python environment
* Kconfiglib installation

### Missing source documentation

Check the Doxygen `INPUT`, `RECURSIVE`, `FILE_PATTERNS`, and `EXCLUDE` settings.
