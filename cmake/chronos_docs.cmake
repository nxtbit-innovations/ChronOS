# ============================================================================
# NxtCore Documentation Integration
# ============================================================================
#
# @file    nxt_docs.cmake
# @brief   CMake integration for NxtCore-SRT documentation generation.
#
# This module:
#   - Locates Doxygen.
#   - Locates Python.
#   - Uses the NxtCore Kconfig configuration.
#   - Generates Doxygen XML.
#   - Generates NxtCore configuration documentation.
#   - Generates API/module documentation through NxtDoc.
# ============================================================================

include_guard(GLOBAL)

# ============================================================================
# Dependencies
# ============================================================================
find_package(
    Python3
    REQUIRED
    COMPONENTS Interpreter
)

find_package(
    Doxygen
    REQUIRED
)

# ============================================================================
# Documentation Configuration
# ============================================================================

set(
    NXT_DOCS_OUTPUT_DIR
    "${CMAKE_CURRENT_BINARY_DIR}/docs"
    CACHE PATH
    "NxtCore generated documentation output directory"
)

set(
    NXT_DOXYGEN_OUTPUT_DIR
    "${CMAKE_CURRENT_BINARY_DIR}/doxygen"
    CACHE PATH
    "NxtCore Doxygen output directory"
)

set(
    NXT_DOCS_CONFIG_DIR
    "${CMAKE_CURRENT_BINARY_DIR}/docs_config"
)


# ============================================================================
# Documentation Source
# ============================================================================

set(
    NXT_DOCS_SOURCE_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/docs"
)

set(
    NXT_DOCS_DOXYFILE_TEMPLATE
    "${NXT_DOCS_SOURCE_DIR}/doxygen/Doxyfile.in"
)

set(
    NXT_DOCS_DOXYFILE
    "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile"
)

set(
    NXT_DOCS_NXTDOC_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/tools/docs"
)

set(
    NXT_DOCS_NXTDOC_SCRIPT
    "${NXT_DOCS_NXTDOC_DIR}/nxt_docs_gen.py"
)


# ============================================================================
# Validate NxtCore Kconfig
# ============================================================================

if(NOT DEFINED NXT_KCONFIG_ROOT)

    message(
        FATAL_ERROR
        "NxtCore: Kconfig has not been configured.\n"
        "Call nxt_configure_kconfig() before including nxt_docs.cmake."
    )

endif()


if(NOT EXISTS "${NXT_KCONFIG_ROOT}")

    message(
        FATAL_ERROR
        "NxtCore: Kconfig root not found:\n"
        "  ${NXT_KCONFIG_ROOT}"
    )

endif()


if(NOT EXISTS "${NXT_KCONFIG_CONFIG}")

    message(
        FATAL_ERROR
        "NxtCore: Kconfig configuration not found:\n"
        "  ${NXT_KCONFIG_CONFIG}\n"
        "\n"
        "Run:\n"
        "  cmake --build <build-dir> --target menuconfig"
    )

endif()


# ============================================================================
# Validate Doxygen Configuration
# ============================================================================

if(NOT EXISTS "${NXT_DOCS_DOXYFILE_TEMPLATE}")

    message(
        FATAL_ERROR
        "NxtCore: Doxygen template not found:\n"
        "  ${NXT_DOCS_DOXYFILE_TEMPLATE}"
    )

endif()

# ============================================================================
# Generate Doxygen Configuration
# ============================================================================

configure_file(
    "${NXT_DOCS_DOXYFILE_TEMPLATE}"
    "${NXT_DOCS_DOXYFILE}"
    @ONLY
)

# ============================================================================
# Create Output Directories
# ============================================================================

file(
    MAKE_DIRECTORY
    "${NXT_DOCS_OUTPUT_DIR}"
)

file(
    MAKE_DIRECTORY
    "${NXT_DOXYGEN_OUTPUT_DIR}"
)

file(
    MAKE_DIRECTORY
    "${NXT_DOCS_CONFIG_DIR}"
)


# ============================================================================
# Doxygen XML Target
# ============================================================================

add_custom_target(
    nxt_doxygen

    COMMAND
        "${CMAKE_COMMAND}"
        -E
        make_directory
        "${NXT_DOXYGEN_OUTPUT_DIR}"

    COMMAND
        "${DOXYGEN_EXECUTABLE}"
        "${NXT_DOCS_DOXYFILE}"

    WORKING_DIRECTORY
        "${CMAKE_CURRENT_SOURCE_DIR}"

    USES_TERMINAL

    COMMENT
        "Generating NxtCore Doxygen documentation..."

    VERBATIM
)


# ============================================================================
# NxtDoc Target
# ============================================================================

if(EXISTS "${NXT_DOCS_NXTDOC_SCRIPT}")

    add_custom_target(
        nxtdoc

        DEPENDS
            nxt_doxygen
            kconfig

        COMMAND
            "${CMAKE_COMMAND}" -E env
            "srctree=${CMAKE_CURRENT_SOURCE_DIR}"
            "${Python3_EXECUTABLE}"
            "${NXT_DOCS_NXTDOC_SCRIPT}"
            --kconfig
            "${NXT_KCONFIG_ROOT}"
            --config
            "${NXT_KCONFIG_CONFIG}"
            --doxygen
            "${NXT_DOXYGEN_OUTPUT_DIR}/xml"
            --output
            "${NXT_DOCS_OUTPUT_DIR}"
            --version
            "${NXT_VERSION}"

        WORKING_DIRECTORY
            "${CMAKE_CURRENT_SOURCE_DIR}"

        USES_TERMINAL

        COMMENT
            "Generating NxtCore documentation..."

        VERBATIM
    )

else()

    message(
        WARNING
        "NxtCore: NxtDoc generator not found:\n"
        "  ${NXT_DOCS_NXTDOC_SCRIPT}\n"
        "\n"
        "The 'nxtdoc' target will not be created."
    )

endif()


# ============================================================================
# Public Documentation Target
# ============================================================================

if(TARGET nxtdoc)

    if(NOT TARGET docs)

        add_custom_target(
            docs
            DEPENDS
                nxtdoc

            COMMENT
                "Building NxtCore-SRT documentation..."
        )

    endif()

else()

    if(NOT TARGET docs)

        add_custom_target(
            docs
            DEPENDS
                nxt_doxygen

            COMMENT
                "Building NxtCore-SRT Doxygen documentation..."
        )

    endif()

endif()


# ============================================================================
# Documentation Information
# ============================================================================

message(STATUS "")
message(STATUS "------------------------------------------------------------")
message(STATUS "NxtCore Documentation")
message(STATUS "------------------------------------------------------------")
message(STATUS "Version       : ${NXT_VERSION}")
message(STATUS "Doxygen       : ${DOXYGEN_EXECUTABLE}")
message(STATUS "Doxyfile      : ${NXT_DOCS_DOXYFILE}")
message(STATUS "Doxygen output: ${NXT_DOXYGEN_OUTPUT_DIR}")
message(STATUS "Documentation : ${NXT_DOCS_OUTPUT_DIR}")
message(STATUS "Kconfig       : ${NXT_KCONFIG_ROOT}")
message(STATUS "Configuration : ${NXT_KCONFIG_CONFIG}")
message(STATUS "NxtDoc        : ${NXT_DOCS_NXTDOC_SCRIPT}")
message(STATUS "------------------------------------------------------------")
message(STATUS "")
