#!/usr/bin/env python3
"""Flash an ELF firmware image using STM32CubeProgrammer.

This utility is independent of NxTrace and can be called by runner.py (test runner).

Examples:
    python nxtCore/tools/test/flash.py build/Debug/test_scheduler_basic_priority.elf

    python nxtCore/tools/test/flash.py firmware.elf \
        --programmer "C:/Program Files/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/STM32_Programmer_CLI.exe"

    python nxtCore/tools/test/flash.py firmware.elf --frequency 4000
    python nxtCore/tools/test/flash.py firmware.elf --dry-run

Environment variable:
    STM32_PROGRAMMER_CLI
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path
from typing import Sequence


DEFAULT_PROGRAMMER_PATHS = (
    Path(
        r"C:\Program Files\STMicroelectronics\STM32Cube"
        r"\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe"
    ),
    Path(
        r"C:\Program Files (x86)\STMicroelectronics\STM32Cube"
        r"\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe"
    ),
)


def resolve_programmer(explicit_path: str | None) -> Path:
    """Locate STM32_Programmer_CLI.exe."""

    candidates: list[Path] = []

    if explicit_path:
        candidates.append(Path(explicit_path).expanduser())

    env_path = os.environ.get("STM32_PROGRAMMER_CLI")
    if env_path:
        candidates.append(Path(env_path).expanduser())

    path_executable = shutil.which("STM32_Programmer_CLI")
    if path_executable:
        candidates.append(Path(path_executable))

    candidates.extend(DEFAULT_PROGRAMMER_PATHS)

    for candidate in candidates:
        if candidate.is_file():
            return candidate.resolve()

    checked = "\n".join(f"  - {path}" for path in candidates)

    raise FileNotFoundError(
        "STM32CubeProgrammer CLI was not found.\n"
        "Specify --programmer, set STM32_PROGRAMMER_CLI, "
        "or add the executable to PATH.\n"
        f"Checked paths:\n{checked}"
    )


def build_command(
    programmer: Path,
    elf: Path,
    port: str,
    frequency_mhz: int | None,
    verify: bool,
    reset: bool,
) -> list[str]:
    """Construct the STM32CubeProgrammer command."""

    command = [
        str(programmer),
        "-c",
        f"port={port}",
    ]

    if frequency_mhz is not None:
        command.append(f"frequency={frequency_mhz}")

    command.extend(["-w", str(elf)])

    if verify:
        command.append("-v")

    if reset:
        command.append("-rst")

    return command


def parse_args(argv: Sequence[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description=(
            "Flash an ELF firmware image using STM32CubeProgrammer."
        )
    )

    parser.add_argument(
        "elf",
        type=Path,
        help="Path to the ELF firmware image.",
    )

    parser.add_argument(
        "--programmer",
        help=(
            "Path to STM32_Programmer_CLI.exe. "
            "Can also be configured through STM32_PROGRAMMER_CLI."
        ),
    )

    parser.add_argument(
        "--port",
        choices=("SWD", "JTAG"),
        default="SWD",
        help="Debug interface (default: SWD).",
    )

    parser.add_argument(
        "--frequency",
        type=int,
        metavar="MHZ",
        help="Optional ST-LINK debug frequency in MHz.",
    )

    parser.add_argument(
        "--no-verify",
        action="store_true",
        help="Skip post-write verification.",
    )

    parser.add_argument(
        "--no-reset",
        action="store_true",
        help="Do not reset the target after flashing.",
    )

    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Print the command without executing it.",
    )

    parser.add_argument(
        "--timeout",
        type=float,
        default=120.0,
        metavar="SECONDS",
        help="Maximum flashing duration (default: 120 seconds).",
    )

    return parser.parse_args(argv)


def main(argv: Sequence[str] | None = None) -> int:
    args = parse_args(argv)

    elf = args.elf.expanduser().resolve()

    # Validate inputs before interacting with the debug probe.
    if not elf.is_file():
        print(f"ERROR: ELF file does not exist: {elf}", file=sys.stderr)
        return 2

    if elf.suffix.lower() != ".elf":
        print(
            f"WARNING: Expected an ELF file, received: {elf.name}",
            file=sys.stderr,
        )

    if args.frequency is not None and args.frequency <= 0:
        print(
            "ERROR: --frequency must be a positive value in MHz.",
            file=sys.stderr,
        )
        return 2

    if args.timeout <= 0:
        print("ERROR: --timeout must be greater than zero.", file=sys.stderr)
        return 2

    try:
        programmer = resolve_programmer(args.programmer)
    except FileNotFoundError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2

    command = build_command(
        programmer=programmer,
        elf=elf,
        port=args.port,
        frequency_mhz=args.frequency,
        verify=not args.no_verify,
        reset=not args.no_reset,
    )

    print("NxtCore-SRT Firmware Flash")
    print(f"  ELF        : {elf}")
    print(f"  Programmer : {programmer}")
    print(f"  Interface  : {args.port}")
    print(f"  Verify     : {'no' if args.no_verify else 'yes'}")
    print(f"  Reset      : {'no' if args.no_reset else 'yes'}")
    print(f"  Command    : {subprocess.list2cmdline(command)}")

    if args.dry_run:
        print("Dry run: command was not executed.")
        return 0

    try:
        result = subprocess.run(
            command,
            check=False,
            timeout=args.timeout,
        )

    except subprocess.TimeoutExpired:
        print(
            f"ERROR: Flash operation timed out after "
            f"{args.timeout:g} seconds.",
            file=sys.stderr,
        )
        return 124

    except OSError as exc:
        print(
            f"ERROR: Failed to start STM32CubeProgrammer: {exc}",
            file=sys.stderr,
        )
        return 2

    if result.returncode != 0:
        print(
            f"ERROR: STM32CubeProgrammer exited with "
            f"code {result.returncode}.",
            file=sys.stderr,
        )
        return result.returncode if result.returncode > 0 else 1

    print("Flash operation completed successfully.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
