# NxtCore/CMakeLists.txt

add_library(nxtCore STATIC)

target_sources(nxtCore
    PRIVATE

    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/nxt_kernel.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/nxt_task.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/nxt_scheduler.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/nxt_tick.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/nxt_list.c

    ${CMAKE_CURRENT_SOURCE_DIR}/port/nxt_port.c

    # ${CMAKE_CURRENT_SOURCE_DIR}/arch/cortex_m/nxt_context.s
)

target_include_directories(nxtCore
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/port
        ${STM32CUBE_F4_DIR}/Drivers/CMSIS/Core/Include
        ${STM32CUBE_F4_DIR}/Drivers/CMSIS/Device/ST/STM32F4xx/Include
)

# nxCore library size and post-build commands
add_custom_command(TARGET nxtCore POST_BUILD
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:nxtCore>
)
