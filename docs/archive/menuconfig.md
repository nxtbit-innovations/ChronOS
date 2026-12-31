# NxtCore-SRT Menuconfig and Kconfig Guide

**Project:** NxtCore-SRT  
**Document:** Menuconfig and Kconfig Configuration Guide  
**Status:** Design / Implementation Guide  
**Configuration System:** Kconfig + Kconfiglib  
**Build System:** CMake  
**Language:** C / C++  
**Target:** Embedded / RTOS

---

## 1. Purpose

This document defines the configuration architecture and implementation strategy for the NxtCore-SRT RTOS using **Kconfig** and **menuconfig**.

The purpose of this system is to provide a centralized, scalable, and reproducible configuration mechanism for NxtCore-SRT.

The configuration system shall support:

- Interactive configuration through `menuconfig`
- Configuration dependencies
- Boolean, integer, hexadecimal, and string options
- Scheduler policy selection
- Kernel feature selection
- Module feature selection
- Debug and release configurations
- Test configurations
- Generated C configuration headers
- Generated CMake configuration
- Reproducible builds
- CI-friendly configuration
- Configuration validation
- Future expansion of the NxtCore feature set

The central design principle is:

> **Kconfig is the single source of truth for NxtCore configuration.**

CMake and C/C++ source code shall consume the generated configuration rather than maintaining independent configuration systems.

---

## 2. Design Goals

The NxtCore configuration system is designed around the following goals.

### 2.1 Single Configuration Authority

All user-selectable NxtCore features shall be defined through Kconfig.

The following systems shall not independently define the same configuration option:

- Kconfig
- CMake
- C source files
- Header files
- Build scripts

For example, the following is preferred:

```text
Kconfig
   |
   v
.config
   |
   +------> nxt_config.h
   |
   +------> nxt_config.cmake

   2.2 Interactive Configuration

Developers shall be able to configure NxtCore using:

menuconfig

This allows configuration without manually editing .config.

2.3 Dependency Management

Kconfig shall express dependencies between NxtCore components.

For example:

NxtTest
   |
   +-- requires NxtTrace
           |
           +-- requires RTT transport

Kconfig should prevent invalid configurations where possible.

2.4 Build-System Integration

CMake shall consume the configuration generated from Kconfig.

CMake may use configuration values to determine:

Source files
Include directories
Libraries
Compiler definitions
Optional modules
Test components
Trace components
Scheduler implementations

Running 

cmake -S . -B build/Debug
cmake --build build/Debug --target menuconfig
