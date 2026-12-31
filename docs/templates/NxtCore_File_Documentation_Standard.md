# NxtCore-SRT File Documentation and Template Standard

## 1. Purpose

This document defines the recommended commenting and file-structure convention for NxtCore-SRT C source files, C headers, CMake module files, and CMake-configured `.h.in` templates.

The goals are:

- consistent source-code documentation;
- useful generated API documentation;
- clear separation between public API and private implementation;
- readable embedded/RTOS code;
- predictable CMake module structure;
- minimal duplication;
- compatibility with Doxygen;
- consistency across NxtCore, NxtChannel, NxtTrace, and NxtTest.

## 2. Research Basis

### Doxygen

Doxygen supports structured documentation blocks for C-like languages, including Javadoc-style `/** ... */` blocks and special commands such as `@brief`, `@param`, and `@return`.

Doxygen distinguishes brief and detailed descriptions. A short brief description should identify what an entity is or does; detailed documentation should explain behavior, constraints, and important semantics.

For NxtCore, the recommended approach is:

- use a structured file header;
- use `/** ... */` for public API declarations;
- use normal `/* ... */` comments for implementation organization;
- document behavior and contracts rather than restating obvious code.

## 3. File Header Policy

Every `.c`, `.h`, `CMakeLists.txt`, and `.h.in` file should begin with a file-level documentation block.

The file header should identify:

- file name;
- author/owner;
- brief purpose;
- major responsibilities;
- important design/dependency notes where useful.

Do not put implementation history, ticket history, or large change logs into every file header. Git should normally provide that history.

## 4. C Source Files

Recommended section order:

1. File header
2. Includes
3. Private definitions
4. Private types
5. Private variables
6. Private function declarations
7. Public functions
8. Private function implementations

Not every section is mandatory. Empty sections should be omitted.

### Function documentation

Public functions should normally document:

- `@brief`
- `@param` for meaningful parameters
- `@return` where applicable
- important blocking, timeout, ISR, ownership, concurrency, or error behavior

Private functions should be documented when their behavior is non-obvious or safety-critical.

## 5. C Header Files

Headers define interfaces and therefore deserve stronger documentation than implementation files.

Recommended section order:

1. File header
2. Include guard
3. Includes
4. Public definitions
5. Public types
6. Public enums
7. Public structures
8. Public API declarations

Avoid exposing private implementation details in public headers.

The public API documentation should describe the contract rather than explain how the function is implemented.

## 6. CMakeLists.txt

NxtCore uses a single binary target architecture.

The top-level project creates:

    nxtCore

Optional modules such as NxtChannel, NxtTrace, and NxtTest do not create separate `.a` libraries. Their module CMake files add sources to the existing `nxtCore` target using `target_sources()`.

Therefore:

    modules/nxtChannel/CMakeLists.txt
    modules/nxtTrace/CMakeLists.txt
    modules/nxtTest/CMakeLists.txt

are organizational build modules, not independent binary targets.

Recommended CMake section order:

1. File header
2. Version
3. Generated files, only if needed
4. Sources
5. Optional sources
6. Include directories
7. Compile definitions
8. Configuration summary

Do not use `include_directories()` for new module code. Use target-scoped commands such as `target_include_directories()`.

## 7. .h.in Files

A `.h.in` file is a C header template processed by CMake `configure_file()`.

It should:

- remain valid-looking C;
- contain only values that genuinely need CMake substitution;
- use an include guard;
- avoid embedding build-system logic into the C API;
- document generated values clearly.

Example substitution:

    #define NXT_TRACE_VERSION "@NXT_TRACE_VERSION@"

Do not duplicate the complete runtime configuration system in `.h.in` files if the project already has a single authoritative `nxt_config.h`.

## 8. Configuration Principle

NxtCore should have one authoritative runtime/build configuration header:

    config/nxt_config.h

Module CMake files should primarily decide which sources participate in the build.

Version information may remain module-specific and may be generated through `.h.in` files.

Avoid maintaining the same configuration option independently in both CMake and C headers.

## 9. Recommended Documentation Rules

### Good

Document:

- ownership;
- blocking behavior;
- timeout semantics;
- ISR restrictions;
- concurrency assumptions;
- lifetime requirements;
- error behavior;
- object state transitions;
- architecture-specific constraints;
- externally visible side effects.

### Avoid

Avoid comments that merely restate code:

    i++;

    /* Increment i */

Avoid large comments that duplicate the implementation line by line.

Avoid stale comments. A short accurate comment is better than a detailed comment that no longer matches the code.

## 10. NxtCore Comment Style

Use the existing NxtCore visual section style:

    /* ============================================================================
     * Section
     * ========================================================================== */

Use Doxygen-style blocks for API contracts:

    /**
     * @brief  ...
     *
     * @param  ...
     * @return ...
     */

This gives the project both strong source readability and machine-readable API documentation.

## 11. CMake Design Guidance

CMake target commands should remain target-scoped.

Preferred:

    target_sources(nxtCore PRIVATE ...)
    target_include_directories(nxtCore PRIVATE ...)
    target_compile_definitions(nxtCore PRIVATE ...)

Avoid broad directory-level configuration such as:

    include_directories(...)

because target-scoped configuration makes dependencies and build behavior clearer.

For NxtCore's current architecture, a module can therefore be represented as:

    modules/
        nxtChannel/
            CMakeLists.txt
        nxtTrace/
            CMakeLists.txt
        nxtTest/
            CMakeLists.txt

while the final static artifact remains:

    libnxtCore.a

## 12. Summary

The standard is:

- `.c` = implementation + private organization + public function contracts.
- `.h` = public interface + API contracts.
- `CMakeLists.txt` = build organization for the existing `nxtCore` target.
- `.h.in` = generated-header template containing only values that genuinely require CMake substitution.
- `nxt_config.h` = authoritative NxtCore configuration header.
