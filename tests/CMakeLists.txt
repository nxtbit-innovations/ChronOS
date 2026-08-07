
add_library(
    nxtTests STATIC
)


target_sources(
    nxtTests
    PRIVATE

    # Test framework
    ${CMAKE_CURRENT_SOURCE_DIR}/common/nxt_test.c
    ${CMAKE_CURRENT_SOURCE_DIR}/common/nxt_test_task.c

    # Kernel tests
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/event_flags/test_event_flags.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mutex/test_mutex.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/task/test_task.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer/test_timer.c
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler/test_scheduler.c

    # RTT control
    ${CMAKE_CURRENT_SOURCE_DIR}/rtt/nxt_test_command.c

)


target_include_directories(
    nxtTests
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/event_flags
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/mutex
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/timer
    ${CMAKE_CURRENT_SOURCE_DIR}/kernel/scheduler
    ${CMAKE_CURRENT_SOURCE_DIR}/rtt
)

target_link_libraries(
    nxtTests
    PUBLIC
    nxtCore
)

# =========================
# Size report 
# =========================
add_custom_command(TARGET nxtTests POST_BUILD
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:nxtTests>
)
