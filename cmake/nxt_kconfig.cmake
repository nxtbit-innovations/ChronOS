# ============================================================================
# NxtCore Kconfig Integration
# ============================================================================
#
# @file    nxt_kconfig.cmake
# @brief   CMake integration for the NxtCore-SRT Kconfig system.
#
# This module:
#
#   - Locates Python.
#   - Verifies Kconfiglib.
#   - Loads the top-level NxtCore Kconfig tree.
#   - Creates a default .config.
#   - Generates nxt_config.h.
#   - Exposes generated configuration paths to CMake.
#
# Configuration hierarchy:
#
#   nxtCore/Kconfig
#       |
#       +-- Kernel configuration
#       |
#       +-- System configuration
#       |
#       +-- Modules
#             |
#             +-- nxtChannel/Kconfig
#             +-- nxtTrace/Kconfig
#             +-- nxtTest/Kconfig
#
# ============================================================================
include_guard(GLOBAL)


# ============================================================================
# Python
# ============================================================================
find_package(
    Python3
    REQUIRED
    COMPONENTS Interpreter
)

# ============================================================================
# NxtCore Kconfig Profile
# ============================================================================
set(
    NXT_KCONFIG_PROFILE
    "debug"
    CACHE STRING
    "NxtCore Kconfig configuration profile"
)

set_property(
    CACHE
    NXT_KCONFIG_PROFILE
    PROPERTY STRINGS
        debug
        release
        test
)

# ============================================================================
# Kconfig Configuration Function
# ============================================================================
function(nxt_configure_kconfig)
    # ========================================================================
    # Paths
    # ========================================================================

    set(
        NXT_KCONFIG_ROOT
        "${CMAKE_CURRENT_SOURCE_DIR}/kconfig"
    )

    set(
        NXT_KCONFIG_SOURCE_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}"
    )

    set(
        NXT_KCONFIG_OUTPUT_DIR
        "${CMAKE_CURRENT_BINARY_DIR}/kconfig"
    )

    set(
        NXT_KCONFIG_CONFIG
        "${NXT_KCONFIG_OUTPUT_DIR}/.config"
    )

    set(
        NXT_KCONFIG_MENUCONFIG_SCRIPT
        "${NXT_KCONFIG_SOURCE_DIR}/kconfig"
    )

    set(
        NXT_KCONFIG_HEADER
        "${NXT_KCONFIG_OUTPUT_DIR}/nxt_config.h"
    )

    set(
        NXT_KCONFIG_CMAKE
        "${NXT_KCONFIG_OUTPUT_DIR}/nxt_config.cmake"
    )

    # ========================================================================
    # Validate Kconfig
    # ========================================================================
    if(NOT EXISTS "${NXT_KCONFIG_ROOT}")
        message(
            FATAL_ERROR
            "NxtCore: top-level Kconfig not found:\n"
            "  ${NXT_KCONFIG_ROOT}"
        )
    endif()

    # ========================================================================
    # Validate Module Kconfig Files
    # ========================================================================
    #
    # These checks make configuration errors much easier to diagnose than
    # allowing Kconfiglib to fail deep inside its parser.
    #
    # ========================================================================
    set(
        NXT_MODULE_KCONFIG_FILES

        "${NXT_KCONFIG_SOURCE_DIR}/modules/nxtChannel/Kconfig"
        "${NXT_KCONFIG_SOURCE_DIR}/modules/nxtTrace/Kconfig"
        "${NXT_KCONFIG_SOURCE_DIR}/modules/nxtTest/Kconfig"
    )

    foreach(
        NXT_MODULE_KCONFIG
        IN LISTS NXT_MODULE_KCONFIG_FILES
    )
        if(NOT EXISTS "${NXT_MODULE_KCONFIG}")
            message(
                WARNING
                "NxtCore: module Kconfig file not found:\n"
                "  ${NXT_MODULE_KCONFIG}"
            )
        endif()
    endforeach()

    # ========================================================================
    # Create Output Directory
    # ========================================================================
    file(
        MAKE_DIRECTORY
        "${NXT_KCONFIG_OUTPUT_DIR}"
    )

    # ========================================================================
    # Verify Kconfiglib
    # ========================================================================
    execute_process(

        COMMAND
            "${Python3_EXECUTABLE}"
            -c
            "import kconfiglib"

        RESULT_VARIABLE
            NXT_KCONFIGLIB_RESULT

        ERROR_VARIABLE
            NXT_KCONFIGLIB_ERROR
    )

    if(NOT NXT_KCONFIGLIB_RESULT EQUAL 0)
        message(
            FATAL_ERROR
            "NxtCore: Python package 'kconfiglib' is not available.\n"
            "\n"
            "Python:\n"
            "  ${Python3_EXECUTABLE}\n"
            "\n"
            "Install with:\n"
            "  ${Python3_EXECUTABLE} -m pip install kconfiglib\n"
            "\n"
            "Error:\n"
            "${NXT_KCONFIGLIB_ERROR}"
        )
    endif()

    # ========================================================================
    # Verify Menuconfig
    # ========================================================================
    #
    # Kconfiglib provides the interactive menuconfig application.
    #
    # ========================================================================
    execute_process(

        COMMAND
            "${Python3_EXECUTABLE}"
            -c
            "import menuconfig"

        RESULT_VARIABLE
            NXT_MENUCONFIG_RESULT

        ERROR_VARIABLE
            NXT_MENUCONFIG_ERROR
    )

    if(NOT NXT_MENUCONFIG_RESULT EQUAL 0)
        message(
            FATAL_ERROR
            "NxtCore: Kconfig menuconfig support is not available.\n"
            "\n"
            "Python:\n"
            "  ${Python3_EXECUTABLE}\n"
            "\n"
            "Install/update Kconfiglib with:\n"
            "  ${Python3_EXECUTABLE} -m pip install --upgrade kconfiglib\n"
            "\n"
            "Error:\n"
            "${NXT_MENUCONFIG_ERROR}"
        )
    endif()

    # ========================================================================
    # Create Default Configuration
    # ========================================================================
    set(NXT_KCONFIG_DEFCONFIG "" CACHE FILEPATH
        "Initial Kconfig values for a new build directory")
    if(NXT_KCONFIG_DEFCONFIG AND NOT EXISTS "${NXT_KCONFIG_DEFCONFIG}")
        message(FATAL_ERROR "Kconfig seed not found: ${NXT_KCONFIG_DEFCONFIG}")
    endif()

    if(NOT EXISTS "${NXT_KCONFIG_CONFIG}" AND NXT_KCONFIG_DEFCONFIG)
        configure_file("${NXT_KCONFIG_DEFCONFIG}" "${NXT_KCONFIG_CONFIG}" COPYONLY)
    endif()

    if(NOT EXISTS "${NXT_KCONFIG_CONFIG}")
        message(
            STATUS
            "NxtCore: creating default Kconfig configuration"
        )

        execute_process(

            COMMAND
                "${CMAKE_COMMAND}"
                -E
                env
                "srctree=${NXT_KCONFIG_SOURCE_DIR}"
                "${Python3_EXECUTABLE}"
                -c
                "import kconfiglib; kconf=kconfiglib.Kconfig('${NXT_KCONFIG_ROOT}'); kconf.write_config('${NXT_KCONFIG_CONFIG}')"

            WORKING_DIRECTORY
                "${NXT_KCONFIG_SOURCE_DIR}"

            RESULT_VARIABLE
                NXT_KCONFIG_RESULT

            OUTPUT_VARIABLE
                NXT_KCONFIG_OUTPUT

            ERROR_VARIABLE
                NXT_KCONFIG_ERROR
        )

        if(NOT NXT_KCONFIG_RESULT EQUAL 0)
            message(
                FATAL_ERROR
                "NxtCore: failed to create default Kconfig configuration.\n"
                "\n"
                "Kconfig:\n"
                "  ${NXT_KCONFIG_ROOT}\n"
                "\n"
                "Source tree:\n"
                "  ${NXT_KCONFIG_SOURCE_DIR}\n"
                "\n"
                "Error:\n"
                "${NXT_KCONFIG_ERROR}"
            )
        endif()
    endif()

    file(GLOB_RECURSE NXT_KCONFIG_INPUTS CONFIGURE_DEPENDS
        "${NXT_KCONFIG_SOURCE_DIR}/kconfig")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${NXT_KCONFIG_INPUTS} "${NXT_KCONFIG_CONFIG}"
        "${NXT_KCONFIG_SOURCE_DIR}/tools/kconfig/generate_config.py")

    # ========================================================================
    # Generate Configuration Header
    # ========================================================================
    message(
        STATUS
        "NxtCore: generating Kconfig configuration header"
    )

    execute_process(

        COMMAND
            "${CMAKE_COMMAND}"
            -E
            env
            "srctree=${NXT_KCONFIG_SOURCE_DIR}"
            "${Python3_EXECUTABLE}"
            "${NXT_KCONFIG_SOURCE_DIR}/tools/kconfig/generate_config.py"
            "${NXT_KCONFIG_ROOT}"
            "${NXT_KCONFIG_CONFIG}"
            "${NXT_KCONFIG_HEADER}"

        WORKING_DIRECTORY
            "${NXT_KCONFIG_SOURCE_DIR}"

        RESULT_VARIABLE
            NXT_KCONFIG_RESULT

        OUTPUT_VARIABLE
            NXT_KCONFIG_OUTPUT

        ERROR_VARIABLE
            NXT_KCONFIG_ERROR
    )

    if(NOT NXT_KCONFIG_RESULT EQUAL 0)
        message(
            FATAL_ERROR
            "NxtCore: failed to generate Kconfig header.\n"
            "\n"
            "Kconfig:\n"
            "  ${NXT_KCONFIG_ROOT}\n"
            "\n"
            "Configuration:\n"
            "  ${NXT_KCONFIG_CONFIG}\n"
            "\n"
            "Source tree:\n"
            "  ${NXT_KCONFIG_SOURCE_DIR}\n"
            "\n"
            "Error:\n"
            "${NXT_KCONFIG_ERROR}"
        )
    endif()

    # ========================================================================
    # Verify Generated Header
    # ========================================================================
    if(NOT EXISTS "${NXT_KCONFIG_HEADER}")
        message(
            FATAL_ERROR
            "NxtCore: Kconfig header was not generated:\n"
            "  ${NXT_KCONFIG_HEADER}"
        )
    endif()

    # ========================================================================
    # Generate Configuration CMake
    # ========================================================================
    message(
        STATUS
        "NxtCore: generating Kconfig CMake configuration"
    )

    execute_process(

        COMMAND
            "${CMAKE_COMMAND}"
            -E
            env
            "srctree=${NXT_KCONFIG_SOURCE_DIR}"

            "${Python3_EXECUTABLE}"

            "${NXT_KCONFIG_SOURCE_DIR}/tools/kconfig/kconfig_to_cmake.py"

            "${NXT_KCONFIG_ROOT}"
            "${NXT_KCONFIG_CONFIG}"
            "${NXT_KCONFIG_CMAKE}"

        WORKING_DIRECTORY
            "${NXT_KCONFIG_SOURCE_DIR}"

        RESULT_VARIABLE
            NXT_KCONFIG_CMAKE_RESULT

        OUTPUT_VARIABLE
            NXT_KCONFIG_CMAKE_OUTPUT

        ERROR_VARIABLE
            NXT_KCONFIG_CMAKE_ERROR
    )

    if(NOT NXT_KCONFIG_CMAKE_RESULT EQUAL 0)

        message(
            FATAL_ERROR
            "NxtCore: failed to generate Kconfig CMake configuration.\n"
            "\n"
            "Error:\n"
            "${NXT_KCONFIG_CMAKE_ERROR}"
        )

    endif()

    if(NOT EXISTS "${NXT_KCONFIG_CMAKE}")

        message(
            FATAL_ERROR
            "NxtCore: generated Kconfig CMake file not found:\n"
            "  ${NXT_KCONFIG_CMAKE}"
        )

    endif()


    # ============================================================================
    # Kconfig Menuconfig Target
    # ============================================================================
    #
    # Provides:
    #
    #     cmake --build <build-dir> --target menuconfig
    #
    # The configuration is stored in:
    #     build/Debug/nxtCore/kconfig/.config
    # ============================================================================
    if(NOT TARGET menuconfig)
        add_custom_target(
            menuconfig

            COMMAND
                "${CMAKE_COMMAND}"
                -E
                env
                "srctree=${NXT_KCONFIG_SOURCE_DIR}"
                "KCONFIG_CONFIG=${NXT_KCONFIG_CONFIG}"
                "${Python3_EXECUTABLE}"
                -m
                menuconfig
                "${NXT_KCONFIG_ROOT}"

            WORKING_DIRECTORY
                "${NXT_KCONFIG_SOURCE_DIR}"

            USES_TERMINAL

            COMMENT
                "Opening NxtCore Kconfig menuconfig..."
        )
    endif()

    # ========================================================================
    # Export Configuration Paths
    # ========================================================================
    set(
        NXT_KCONFIG_ROOT
        "${NXT_KCONFIG_ROOT}"
        PARENT_SCOPE
    )

    set(
        NXT_KCONFIG_SOURCE_DIR
        "${NXT_KCONFIG_SOURCE_DIR}"
        PARENT_SCOPE
    )

    set(
        NXT_KCONFIG_OUTPUT_DIR
        "${NXT_KCONFIG_OUTPUT_DIR}"
        PARENT_SCOPE
    )

    set(
        NXT_KCONFIG_CONFIG
        "${NXT_KCONFIG_CONFIG}"
        PARENT_SCOPE
    )

    set(
        NXT_KCONFIG_CMAKE
        "${NXT_KCONFIG_CMAKE}"
        PARENT_SCOPE
    )

    set(
        NXT_KCONFIG_HEADER
        "${NXT_KCONFIG_HEADER}"
        PARENT_SCOPE
    )


    # ========================================================================
    # Configuration Summary
    # ========================================================================
    message(STATUS "")
    message(STATUS "------------------------------------------------------------")
    message(STATUS "NxtCore Kconfig")
    message(STATUS "------------------------------------------------------------")
    message(STATUS "Source : ${NXT_KCONFIG_SOURCE_DIR}")
    message(STATUS "Root   : ${NXT_KCONFIG_ROOT}")
    message(STATUS "Config : ${NXT_KCONFIG_CONFIG}")
    message(STATUS "Header : ${NXT_KCONFIG_HEADER}")
    message(STATUS "------------------------------------------------------------")
    message(STATUS "")

endfunction()