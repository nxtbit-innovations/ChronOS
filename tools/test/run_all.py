#!/usr/bin/env python3

"""
Run the complete NxtCore hardware test suite sequentially.

Each test is executed through the existing runner.py so that firmware
flashing, trace capture, analysis, and report generation remain unchanged.
"""

import argparse
from pathlib import Path
import subprocess
import sys

from capture_saleae import create_run_folder


SCRIPT_DIR = Path(__file__).resolve().parent
NXTCORE_DIR = SCRIPT_DIR.parents[1]
PROJECT_DIR = NXTCORE_DIR.parent
WORKSPACE_DIR = PROJECT_DIR.parent

RUNNER = SCRIPT_DIR / "runner.py"
FLASH_SCRIPT = SCRIPT_DIR / "flash.py"

NXTRACE_PYTHON = Path(
    r"D:/Engineering/Projects/NxTrace/NxTrace/trace-env/Scripts/python.exe"
)

NXTRACE_DIR = Path(r"D:/Engineering/Projects/NxTrace/NxTrace")

OUTPUT_DIR = WORKSPACE_DIR / "hardware-test-results"


# Explicit firmware-to-specification mapping.
TESTS = [
    # Event flags, timers, task lifecycle, and synchronization/IPC components
    ("test_event_flags_wait_set_timeout.elf", "event_flags/wait_set_timeout.yml"),
    ("test_timer_one_shot_periodic.elf", "timer/one_shot_periodic.yml"),
    ("test_task_suspend_resume_delete.elf", "task/suspend_resume_delete.yml"),
    ("test_semaphore_counting_saturation_timeout.elf", "semaphore/counting_saturation_timeout.yml"),
    ("test_mailbox_overwrite_peek_clear.elf", "mailbox/overwrite_peek_clear.yml"),
    ("test_queue_fifo_capacity_reset.elf", "queue/fifo_capacity_reset.yml"),
    ("test_stream_buffer_partial_wrap_reset.elf", "stream_buffer/partial_wrap_reset.yml"),

    # Mutex tests
    ("test_mutex_basic_lock_unlock.elf", "mutex/basic_lock_unlock.yml"),
    ("test_mutex_contention.elf", "mutex/contention.yml"),
    ("test_mutex_recursive_lock.elf", "mutex/recursive_lock.yml"),
    ("test_mutex_timeout.elf", "mutex/timeout.yml"),

    # Scheduler tests
    ("test_scheduler.elf", "scheduler/basic.yml"),
    ("test_scheduler_basic_priority.elf", "scheduler/basic_priority.yml"),
    ("test_scheduler_delay_wakeup.elf", "scheduler/delay_wakeup.yml"),
    ("test_scheduler_equal_priority.elf", "scheduler/equal_priority.yml"),
    ("test_scheduler_idle.elf", "scheduler/idle.yml"),
    ("test_scheduler_many_task.elf", "scheduler/many_task.yml"),
    ("test_scheduler_mixed_work_load.elf", "scheduler/mixed_workload.yml"),
    ("test_scheduler_preemption.elf", "scheduler/preemption.yml"),
    ("test_scheduler_priority_chain.elf", "scheduler/priority_chain.yml"),
    ("test_scheduler_rapid_switch.elf", "scheduler/rapid_switch.yml"),
]


# These STM32F401 images use the board startup's nominal 16 MHz HSI clock.
CPU_HZ = 16_000_000
REGRESSION_CASES = {
    Path(elf).stem: ("ReleaseSoak", elf, spec, 1) for elf, spec in TESTS
}
REGRESSION_CASES.update({
    "test_ipc_concurrent_producer_consumer": (
        "ReleaseSoak", "test_ipc_concurrent_producer_consumer.elf",
        "ipc/concurrent_producer_consumer.yml", 1),
    "test_syscall_isr_policy": (
        "ReleaseSoak", "test_syscall_isr_policy.elf",
        "syscall/isr_policy.yml", 1),
})
SOAK_CASES = {
    "soak-smoke-2m": ("ReleaseSoak", "test_system_soak.elf",
                     "integration/system_soak_smoke.yml", 2),
    "soak-24h": ("ReleaseSoak", "test_system_soak.elf",
                 "integration/system_soak.yml", 1440),
    "soak-idle": ("SoakReal", "test_system_soak_idle.elf",
                  "integration/system_soak_idle.yml", 1),
}


def main() -> int:
    catalog = {**REGRESSION_CASES, **SOAK_CASES}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", choices=catalog, help="Run a single hardware test")
    parser.add_argument("--dry-run", action="store_true", help="Validate and display the selected cases")
    args = parser.parse_args()
    selected = {args.case: catalog[args.case]} if args.case else REGRESSION_CASES
    output = OUTPUT_DIR / (args.case or "regression-suite")
    if not args.dry_run:
        output = create_run_folder(output)
        print(f"Run folder: {output}", flush=True)

    passed = 0
    failed = 0
    skipped = 0

    print("=" * 72)
    print("NxtCore Hardware Test Suite")
    print("=" * 72)

    for index, (case, (build, firmware_name, spec_name, minutes)) in enumerate(selected.items(), start=1):

        firmware = (
            PROJECT_DIR / "build" / build /
            "nxtCore" / "tests" / "firmware" / firmware_name
        )

        spec = NXTCORE_DIR / "tests" / "specifications" / spec_name

        print(f"\n[{index}/{len(selected)}] {firmware_name}")
        print(f"Case: {case} | Specification: {spec_name} | {minutes} min | {CPU_HZ} Hz")

        if not firmware.is_file():
            print(f"SKIPPED: Firmware not found: {firmware}")
            skipped += 1
            continue

        if not spec.is_file():
            print(f"SKIPPED: Specification not found: {spec}")
            skipped += 1
            continue

        if args.dry_run:
            passed += 1
            continue

        command = [
            sys.executable,
            "-u",
            str(RUNNER),
            "--elf", str(firmware),
            "--spec", str(spec),
            "--flash-script", str(FLASH_SCRIPT),
            "--nxtrace-python", str(NXTRACE_PYTHON),
            "--nxtrace-dir", str(NXTRACE_DIR),
            "--output-dir", str(output),
            "--target", "stm32f401re",
            "--frequency", "4000000",
            "--cpu-frequency", str(CPU_HZ),
            "--timestamp-frequency", str(CPU_HZ),
            "--timeout-minutes", str(minutes),
            "--plot",
        ]

        try:
            result = subprocess.run(command, cwd=WORKSPACE_DIR)

            if result.returncode == 0:
                print(f"PASS: {firmware_name}")
                passed += 1
            else:
                print(
                    f"FAIL: {firmware_name} "
                    f"(exit code {result.returncode})"
                )
                failed += 1

        except KeyboardInterrupt:
            print("\nTest execution interrupted.")
            return 130

    print("\n" + "=" * 72)
    print("NxtCore Hardware Test Summary")
    print("=" * 72)
    print(f"Total:   {len(selected)}")
    print(f"Passed:  {passed}")
    print(f"Failed:  {failed}")
    print(f"Skipped: {skipped}")
    print("=" * 72)

    return 1 if failed or skipped else 0


if __name__ == "__main__":
    sys.exit(main())
