
# =============================================================================
# ChronOS Kconfig Integration
#
# Project : ChronOS
#
# Purpose:
#   - Locate Python.
#   - Verify Kconfiglib.
#   - Load the top-level ChronOS Kconfig tree.
#   - Create a default .config.
#   - Generate chronos_config.h.
#   - Generate chronos_config.cmake.
#   - Expose generated configuration paths to the parent CMake scope.
#
# Configuration hierarchy:
#
#   ChronOS/Kconfig
#       |
#       +-- Kernel configuration
#       |
#       +-- System configuration
#       |
#       +-- Architecture configuration
#       |
#       +-- Modules
#
# =============================================================================

include_guard(GLOBAL)


# =============================================================================
# 1. Python
# =============================================================================

find_package(
    Python3
    REQUIRED
    COMPONENTS Interpreter
)


# =============================================================================
# 2. Kconfig Configuration
# =============================================================================

set(
    CHRONOS_KCONFIG_DEFCONFIG
    ""
    CACHE FILEPATH
    "Initial ChronOS Kconfig configuration"
)


# =============================================================================
# 3. Kconfig Configuration Function
# =============================================================================

function(chronos_configure_kconfig)

    # =========================================================================
    # 3.1 Paths
    # =========================================================================

    set(
        CHRONOS_KCONFIG_ROOT
        "${CMAKE_CURRENT_SOURCE_DIR}/kconfig"
    )

    set(
        CHRONOS_KCONFIG_SOURCE_DIR
        "${CMAKE_CURRENT_SOURCE_DIR}"
    )

    set(
        CHRONOS_KCONFIG_OUTPUT_DIR
        "${CMAKE_CURRENT_BINARY_DIR}/kconfig"
    )

    set(
        CHRONOS_KCONFIG_CONFIG
        "${CHRONOS_KCONFIG_OUTPUT_DIR}/.config"
    )

    set(
        CHRONOS_KCONFIG_HEADER
        "${CHRONOS_KCONFIG_OUTPUT_DIR}/chronos_config.h"
    )

    set(
        CHRONOS_KCONFIG_CMAKE
        "${CHRONOS_KCONFIG_OUTPUT_DIR}/chronos_config.cmake"
    )

    set(
        CHRONOS_KCONFIG_GENERATOR
        "${CHRONOS_KCONFIG_SOURCE_DIR}/tools/kconfig/generate_config.py"
    )

    set(
        CHRONOS_KCONFIG_CMAKE_GENERATOR
        "${CHRONOS_KCONFIG_SOURCE_DIR}/tools/kconfig/kconfig_to_cmake.py"
    )


    # =========================================================================
    # 3.2 Validate Kconfig
    # =========================================================================

    if(NOT EXISTS "${CHRONOS_KCONFIG_ROOT}")
        message(FATAL_ERROR
            "ChronOS: top-level Kconfig not found:\n"
            "  ${CHRONOS_KCONFIG_ROOT}"
        )
    endif()

    if(NOT EXISTS "${CHRONOS_KCONFIG_GENERATOR}")
        message(FATAL_ERROR
            "ChronOS: Kconfig header generator not found:\n"
            "  ${CHRONOS_KCONFIG_GENERATOR}"
        )
    endif()

    if(NOT EXISTS "${CHRONOS_KCONFIG_CMAKE_GENERATOR}")
        message(FATAL_ERROR
            "ChronOS: Kconfig CMake generator not found:\n"
            "  ${CHRONOS_KCONFIG_CMAKE_GENERATOR}"
        )
    endif()


    # =========================================================================
    # 3.3 Create Output Directory
    # =========================================================================

    file(
        MAKE_DIRECTORY
        "${CHRONOS_KCONFIG_OUTPUT_DIR}"
    )


    # =========================================================================
    # 3.4 Verify Kconfiglib
    # =========================================================================

    execute_process(
        COMMAND
            "${Python3_EXECUTABLE}"
            -c
            "import kconfiglib"

        RESULT_VARIABLE
            CHRONOS_KCONFIGLIB_RESULT

        ERROR_VARIABLE
            CHRONOS_KCONFIGLIB_ERROR
    )

    if(NOT CHRONOS_KCONFIGLIB_RESULT EQUAL 0)
        message(FATAL_ERROR
            "ChronOS: Python package 'kconfiglib' is not available.\n"
            "\n"
            "Python:\n"
            "  ${Python3_EXECUTABLE}\n"
            "\n"
            "Install with:\n"
            "  ${Python3_EXECUTABLE} -m pip install kconfiglib\n"
            "\n"
            "Error:\n"
            "${CHRONOS_KCONFIGLIB_ERROR}"
        )
    endif()


    # =========================================================================
    # 3.5 Verify Menuconfig
    # =========================================================================

    execute_process(
        COMMAND
            "${Python3_EXECUTABLE}"
            -c
            "import menuconfig"

        RESULT_VARIABLE
            CHRONOS_MENUCONFIG_RESULT

        ERROR_VARIABLE
            CHRONOS_MENUCONFIG_ERROR
    )

    if(NOT CHRONOS_MENUCONFIG_RESULT EQUAL 0)
        message(FATAL_ERROR
            "ChronOS: Kconfig menuconfig support is not available.\n"
            "\n"
            "Python:\n"
            "  ${Python3_EXECUTABLE}\n"
            "\n"
            "Install/update Kconfiglib with:\n"
            "  ${Python3_EXECUTABLE} -m pip install --upgrade kconfiglib\n"
            "\n"
            "Error:\n"
            "${CHRONOS_MENUCONFIG_ERROR}"
        )
    endif()


    # =========================================================================
    # 3.6 Validate Defconfig
    # =========================================================================

    if(CHRONOS_KCONFIG_DEFCONFIG
       AND NOT EXISTS "${CHRONOS_KCONFIG_DEFCONFIG}")

        message(FATAL_ERROR
            "ChronOS: Kconfig seed configuration not found:\n"
            "  ${CHRONOS_KCONFIG_DEFCONFIG}"
        )

    endif()


    # =========================================================================
    # 3.7 Create Default Configuration
    # =========================================================================

    if(NOT EXISTS "${CHRONOS_KCONFIG_CONFIG}"
       AND CHRONOS_KCONFIG_DEFCONFIG)

        configure_file(
            "${CHRONOS_KCONFIG_DEFCONFIG}"
            "${CHRONOS_KCONFIG_CONFIG}"
            COPYONLY
        )

    endif()


    if(NOT EXISTS "${CHRONOS_KCONFIG_CONFIG}")

        message(STATUS
            "ChronOS: creating default Kconfig configuration"
        )

        execute_process(
            COMMAND
                "${CMAKE_COMMAND}"
                -E
                env
                "srctree=${CHRONOS_KCONFIG_SOURCE_DIR}"
                "${Python3_EXECUTABLE}"
                -c
                "import kconfiglib; kconf=kconfiglib.Kconfig('${CHRONOS_KCONFIG_ROOT}'); kconf.write_config('${CHRONOS_KCONFIG_CONFIG}')"

            WORKING_DIRECTORY
                "${CHRONOS_KCONFIG_SOURCE_DIR}"

            RESULT_VARIABLE
                CHRONOS_KCONFIG_RESULT

            OUTPUT_VARIABLE
                CHRONOS_KCONFIG_OUTPUT

            ERROR_VARIABLE
                CHRONOS_KCONFIG_ERROR
        )

        if(NOT CHRONOS_KCONFIG_RESULT EQUAL 0)
            message(FATAL_ERROR
                "ChronOS: failed to create default Kconfig configuration.\n"
                "\n"
                "Kconfig:\n"
                "  ${CHRONOS_KCONFIG_ROOT}\n"
                "\n"
                "Error:\n"
                "${CHRONOS_KCONFIG_ERROR}"
            )
        endif()

    endif()


    # =========================================================================
    # 3.8 Track Kconfig Inputs
    # =========================================================================

    file(
        GLOB_RECURSE
        CHRONOS_KCONFIG_INPUTS
        CONFIGURE_DEPENDS
        LIST_DIRECTORIES FALSE
        "${CHRONOS_KCONFIG_SOURCE_DIR}/Kconfig"
        "${CHRONOS_KCONFIG_SOURCE_DIR}/kconfig"
    )

    set_property(
        DIRECTORY
        APPEND
        PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${CHRONOS_KCONFIG_INPUTS}
        "${CHRONOS_KCONFIG_CONFIG}"
        "${CHRONOS_KCONFIG_GENERATOR}"
        "${CHRONOS_KCONFIG_CMAKE_GENERATOR}"
    )


    # =========================================================================
    # 3.9 Generate Configuration Header
    # =========================================================================

    message(STATUS
        "ChronOS: generating Kconfig configuration header"
    )

    execute_process(
        COMMAND
            "${CMAKE_COMMAND}"
            -E
            env
            "srctree=${CHRONOS_KCONFIG_SOURCE_DIR}"
            "${Python3_EXECUTABLE}"
            "${CHRONOS_KCONFIG_GENERATOR}"
            "${CHRONOS_KCONFIG_ROOT}"
            "${CHRONOS_KCONFIG_CONFIG}"
            "${CHRONOS_KCONFIG_HEADER}"

        WORKING_DIRECTORY
            "${CHRONOS_KCONFIG_SOURCE_DIR}"

        RESULT_VARIABLE
            CHRONOS_KCONFIG_RESULT

        OUTPUT_VARIABLE
            CHRONOS_KCONFIG_OUTPUT

        ERROR_VARIABLE
            CHRONOS_KCONFIG_ERROR
    )

    if(NOT CHRONOS_KCONFIG_RESULT EQUAL 0)
        message(FATAL_ERROR
            "ChronOS: failed to generate Kconfig header.\n"
            "\n"
            "Kconfig:\n"
            "  ${CHRONOS_KCONFIG_ROOT}\n"
            "\n"
            "Configuration:\n"
            "  ${CHRONOS_KCONFIG_CONFIG}\n"
            "\n"
            "Error:\n"
            "${CHRONOS_KCONFIG_ERROR}"
        )
    endif()

    if(NOT EXISTS "${CHRONOS_KCONFIG_HEADER}")
        message(FATAL_ERROR
            "ChronOS: generated Kconfig header not found:\n"
            "  ${CHRONOS_KCONFIG_HEADER}"
        )
    endif()


    # =========================================================================
    # 3.10 Generate CMake Configuration
    # =========================================================================

    message(STATUS
        "ChronOS: generating Kconfig CMake configuration"
    )

    execute_process(
        COMMAND
            "${CMAKE_COMMAND}"
            -E
            env
            "srctree=${CHRONOS_KCONFIG_SOURCE_DIR}"
            "${Python3_EXECUTABLE}"
            "${CHRONOS_KCONFIG_CMAKE_GENERATOR}"
            "${CHRONOS_KCONFIG_ROOT}"
            "${CHRONOS_KCONFIG_CONFIG}"
            "${CHRONOS_KCONFIG_CMAKE}"

        WORKING_DIRECTORY
            "${CHRONOS_KCONFIG_SOURCE_DIR}"

        RESULT_VARIABLE
            CHRONOS_KCONFIG_CMAKE_RESULT

        OUTPUT_VARIABLE
            CHRONOS_KCONFIG_CMAKE_OUTPUT

        ERROR_VARIABLE
            CHRONOS_KCONFIG_CMAKE_ERROR
    )

    if(NOT CHRONOS_KCONFIG_CMAKE_RESULT EQUAL 0)
        message(FATAL_ERROR
            "ChronOS: failed to generate Kconfig CMake configuration.\n"
            "\n"
            "Error:\n"
            "${CHRONOS_KCONFIG_CMAKE_ERROR}"
        )
    endif()

    if(NOT EXISTS "${CHRONOS_KCONFIG_CMAKE}")
        message(FATAL_ERROR
            "ChronOS: generated Kconfig CMake file not found:\n"
            "  ${CHRONOS_KCONFIG_CMAKE}"
        )
    endif()


    # =========================================================================
    # 3.11 Menuconfig Target
    # =========================================================================

    if(NOT TARGET menuconfig)

        add_custom_target(
            menuconfig

            COMMAND
                "${CMAKE_COMMAND}"
                -E
                env
                "srctree=${CHRONOS_KCONFIG_SOURCE_DIR}"
                "KCONFIG_CONFIG=${CHRONOS_KCONFIG_CONFIG}"
                "${Python3_EXECUTABLE}"
                -m
                menuconfig
                "${CHRONOS_KCONFIG_ROOT}"

            WORKING_DIRECTORY
                "${CHRONOS_KCONFIG_SOURCE_DIR}"

            USES_TERMINAL

            COMMENT
                "Opening ChronOS Kconfig menuconfig..."
        )

    endif()


    # =========================================================================
    # 3.12 Export Configuration Paths
    # =========================================================================

    set(
        CHRONOS_KCONFIG_ROOT
        "${CHRONOS_KCONFIG_ROOT}"
        PARENT_SCOPE
    )

    set(
        CHRONOS_KCONFIG_SOURCE_DIR
        "${CHRONOS_KCONFIG_SOURCE_DIR}"
        PARENT_SCOPE
    )

    set(
        CHRONOS_KCONFIG_OUTPUT_DIR
        "${CHRONOS_KCONFIG_OUTPUT_DIR}"
        PARENT_SCOPE
    )

    set(
        CHRONOS_KCONFIG_CONFIG
        "${CHRONOS_KCONFIG_CONFIG}"
        PARENT_SCOPE
    )

    set(
        CHRONOS_KCONFIG_HEADER
        "${CHRONOS_KCONFIG_HEADER}"
        PARENT_SCOPE
    )

    set(
        CHRONOS_KCONFIG_CMAKE
        "${CHRONOS_KCONFIG_CMAKE}"
        PARENT_SCOPE
    )


    # =========================================================================
    # 3.13 Configuration Summary
    # =========================================================================

    message(STATUS "")
    message(STATUS "------------------------------------------------------------")
    message(STATUS "ChronOS Kconfig")
    message(STATUS "------------------------------------------------------------")
    message(STATUS "Source : ${CHRONOS_KCONFIG_SOURCE_DIR}")
    message(STATUS "Root   : ${CHRONOS_KCONFIG_ROOT}")
    message(STATUS "Config : ${CHRONOS_KCONFIG_CONFIG}")
    message(STATUS "Header : ${CHRONOS_KCONFIG_HEADER}")
    message(STATUS "CMake  : ${CHRONOS_KCONFIG_CMAKE}")
    message(STATUS "------------------------------------------------------------")
    message(STATUS "")

endfunction()
