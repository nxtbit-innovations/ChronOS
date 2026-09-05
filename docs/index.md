# NxtCore-SRT

## Secure Real-Time Operating System

NxtCore-SRT is a lightweight, modular real-time operating system designed for embedded systems.

The project focuses on deterministic scheduling, kernel isolation, configurable kernel services, hardware portability, system-call based interfaces, inter-task communication, synchronization, tracing, and embedded-system security.

## Project Status

**Version:** 0.1.0

NxtCore-SRT is currently under active development. APIs, configuration options, internal interfaces, and kernel behavior may change between releases.

## Core Features

NxtCore-SRT currently provides or is developing support for:

* Task management
* Priority-based scheduling
* Round-robin scheduling policies
* Context switching
* Mutexes
* Semaphores
* Event flags
* Queues
* Mailboxes
* Message buffers
* Stream buffers
* Timers
* Kernel statistics
* System calls
* Panic handling
* Trace infrastructure
* Configurable kernel features through Kconfig
* Hardware abstraction and architecture-specific ports
* Channel-based communication through `nxtChannel`
* Trace transport through `nxtTrace`
* Testing infrastructure through `nxtTest`

## Documentation

### Architecture

See [Architecture](architecture.md) for the overall design of NxtCore-SRT and the relationships between its kernel components.

### Getting Started

See [Getting Started](getting_started.md) for building, configuring, and running NxtCore-SRT.

### Configuration

See [Configuration](configuration.md) for Kconfig and build-time configuration.

### Testing

See [Testing](testing.md) for the NxtCore testing architecture and test workflow.

### API Reference

The API reference is generated automatically from the NxtCore source code using Doxygen and NxtDoc.

The generated API documentation covers the public interfaces and documented kernel, module, and platform components.

## Source Organization

The main source tree is organized into the following areas:

```text
api/
    Public API definitions

kernel/
    Core RTOS implementation

modules/
    Optional and higher-level NxtCore modules

port/
    Architecture and platform-specific code

docs/
    Human-written project documentation

tools/
    Development and documentation tools

cmake/
    CMake build infrastructure

config/
    Project configuration data
```

## Design Goals

NxtCore-SRT is designed around the following principles:

1. Deterministic real-time behavior
2. Small and understandable kernel components
3. Clear separation between kernel and application interfaces
4. Hardware and architecture portability
5. Configurable functionality
6. Strong internal interfaces
7. Traceability and observability
8. Testability
9. Maintainable embedded C code
10. Security-aware kernel design

## License

Refer to the project license for the applicable licensing terms.

## Versioning

NxtCore-SRT uses semantic versioning:

```text
MAJOR.MINOR.PATCH
```

The project version is defined by the top-level CMake project configuration and is propagated to generated documentation.

## Development

NxtCore-SRT is an actively developed embedded operating-system project. Development documentation should be treated as authoritative for the current source tree, while generated API documentation reflects the exact source version used during the documentation build.
