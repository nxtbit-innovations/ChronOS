
# =============================================================================
# ChronOS ARM Cortex-M4 Architecture Port
#
# Architecture : ARM
# CPU Variant  : Cortex-M4
# =============================================================================


# -----------------------------------------------------------------------------
# 1. Architecture port source files
# -----------------------------------------------------------------------------

target_sources(chronos_kernel
    PRIVATE
        nxt_port.c
        nxt_port_panic.c
        nxt_port_context.S
        nxt_port_fault.S
        nxt_port_svc.S
)


# -----------------------------------------------------------------------------
# 2. Architecture port include directories
# -----------------------------------------------------------------------------

target_include_directories(chronos_kernel
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)


# -----------------------------------------------------------------------------
# 3. Architecture port configuration
# -----------------------------------------------------------------------------

message(STATUS "ChronOS architecture port:")
message(STATUS "  Architecture : ARM")
message(STATUS "  CPU variant  : Cortex-M4")
