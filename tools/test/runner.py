
#!/usr/bin/env python3
"""Orchestrate NxtCore-SRT hardware tests."""

import argparse
import hashlib
import shutil
import json
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path


# ---------------------------------------------------------------------------
# Command execution
# ---------------------------------------------------------------------------

def run_command(name, command, cwd, log_path):
    """Execute a command and save combined stdout/stderr to a log."""
    log_path.parent.mkdir(parents=True, exist_ok=True)

    print(f"\n[{name}]")
    print(subprocess.list2cmdline([str(arg) for arg in command]), flush=True)

    try:
        with log_path.open("w", encoding="utf-8", errors="replace") as log:
            process = subprocess.Popen(
                [str(arg) for arg in command],
                cwd=str(cwd),
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
                encoding="utf-8",
                errors="replace",
                bufsize=1,
            )

            assert process.stdout is not None

            for line in process.stdout:
                log.write(line)
                console_encoding = sys.stdout.encoding or "utf-8"
                console_line = line.encode(
                    console_encoding,
                    errors="replace",
                ).decode(console_encoding)
                print(console_line, end="", flush=True)

            return_code = process.wait()

        return {
            "name": name,
            "success": return_code == 0,
            "return_code": return_code,
            "log": str(log_path),
        }

    except OSError as exc:
        message = f"Could not execute command: {exc}"
        log_path.write_text(message, encoding="utf-8")
        print(message, file=sys.stderr)

        return {
            "name": name,
            "success": False,
            "return_code": None,
            "log": str(log_path),
            "error": message,
        }


def write_json(path, data):
    """Write a JSON report, creating its parent directory if needed."""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(data, indent=2), encoding="utf-8")


# ---------------------------------------------------------------------------
# Firmware discovery
# ---------------------------------------------------------------------------

def discover_firmware(args):
    """Discover ELF files from a directory or an explicit list."""
    if args.elf_dir is not None:
        elf_dir = args.elf_dir.resolve()

        if not elf_dir.is_dir():
            raise ValueError(f"ELF directory not found: {elf_dir}")

        firmware_files = sorted(
            path.resolve() for path in elf_dir.rglob("*.elf")
            if path.is_file()
        )

    else:
        firmware_files = [path.resolve() for path in args.elf]

        missing = [path for path in firmware_files if not path.is_file()]
        if missing:
            raise ValueError(
                "ELF file(s) not found:\n"
                + "\n".join(f"  {path}" for path in missing)
            )

        invalid = [
            path for path in firmware_files
            if path.suffix.lower() != ".elf"
        ]
        if invalid:
            raise ValueError(
                "Expected .elf file(s):\n"
                + "\n".join(f"  {path}" for path in invalid)
            )

        # Preserve caller order while removing duplicate paths.
        firmware_files = list(dict.fromkeys(firmware_files))

    if not firmware_files:
        raise ValueError("No ELF files found.")

    return firmware_files


def create_test_names(firmware_files, elf_dir=None):
    """Create stable, unique output names for firmware tests."""
    names = []
    used_names = set()

    for firmware in firmware_files:
        if elf_dir is not None:
            relative = firmware.relative_to(elf_dir.resolve()).with_suffix("")
            name = "__".join(relative.parts)
        else:
            name = firmware.stem

        # Avoid overwriting results if different ELF files have the same name.
        if name in used_names:
            parent_name = firmware.parent.name
            name = f"{parent_name}__{name}"

        base_name = name
        suffix = 2

        while name in used_names:
            name = f"{base_name}__{suffix}"
            suffix += 1

        used_names.add(name)
        names.append(name)

    return names


# ---------------------------------------------------------------------------
# Individual test stages
# ---------------------------------------------------------------------------

def flash_firmware(firmware, args, output_dir):
    """Flash one ELF using the existing flash.py script.

    Assumes flash.py accepts the ELF path as a positional argument.
    """
    command = [
        args.flash_python,
        args.flash_script,
        str(firmware.resolve()),
    ]

    return run_command(
        "Flash firmware",
        command,
        args.flash_script.parent,
        output_dir / "flash.log",
    )


def capture_trace(args, trace_path, output_dir):
    """Capture an NxTrace trace from the target."""
    command = [
        args.nxtrace_python,
        "-m", "nxtrace", "capture",
        "--target", args.target,
        "--frequency", str(args.frequency),
        "--timeout-minutes", str(args.timeout_minutes),
        "--trace-output", str(trace_path.resolve()),
        "--cpu-frequency", str(args.cpu_frequency),
        "--timestamp-frequency", str(args.timestamp_frequency),
    ]

    result = run_command(
        "Capture trace",
        command,
        args.nxtrace_dir,
        output_dir / "capture.log",
    )

    if result["success"] and (
        not trace_path.is_file() or trace_path.stat().st_size == 0
    ):
        result["success"] = False
        result["error"] = "Trace file is missing or empty."

    return result


def analyze_trace(args, trace_path, output_dir):
    """Analyze a trace against an NxTrace specification."""
    command = [
        args.nxtrace_python,
        "-m", "nxtrace", "analyze",
        str(trace_path.resolve()),
        # "--spec-root", str(args.spec_root.resolve()),
        "--spec", args.spec,
        # "--test", args.test,
    ]

    return run_command(
        "Analyze trace",
        command,
        args.nxtrace_dir,
        output_dir / "analyze.log",
    )


def plot_trace(args, trace_path, output_dir):
    """Run the configured NxTrace plot command."""
    command = [
        str(args.nxtrace_python),
        "-m", "nxtrace", "plot",
        str(trace_path.resolve()),
        "--unit", "ms",
        # "--no-browser",
    ]

    return run_command(
        "Plot trace",
        command,
        args.nxtrace_dir,
        output_dir / "plot.log",
    )


# ---------------------------------------------------------------------------
# Test orchestration
# ---------------------------------------------------------------------------

def run_test(firmware, test_name, args):
    """Run one firmware test and write its summary."""
    output_dir = args.output_dir / test_name
    output_dir.mkdir(parents=True, exist_ok=True)

    if args.spec and Path(args.spec).is_file():
        shutil.copyfile(args.spec, output_dir / "specification.yml")
    for parent in firmware.parents:
        config = parent / "nxtCore" / "kconfig" / ".config"
        if config.is_file():
            shutil.copyfile(config, output_dir / "firmware.config")
            break

    trace_path = output_dir / f"{test_name}.nxttrace"
    started_at = datetime.now(timezone.utc).isoformat()
    stages = []

    print(f"\n{'=' * 60}")
    print(f"TEST: {test_name}")
    print(f"FIRMWARE: {firmware}")
    print(f"{'=' * 60}")

    try:
        # Stage 1: Flash firmware.
        result = flash_firmware(firmware, args, output_dir)
        stages.append(result)

        # Stage 2: Capture only if flashing succeeded.
        if result["success"]:
            result = capture_trace(args, trace_path, output_dir)
            stages.append(result)

        capture_succeeded = any(
            stage["name"] == "Capture trace" and stage["success"]
            for stage in stages
        )

        # Stage 3: Analyze only if capture succeeded.
        if capture_succeeded and args.spec:
            stages.append(analyze_trace(args, trace_path, output_dir))

        # Stage 4: Plot only if capture succeeded.
        if capture_succeeded and args.plot:
            stages.append(plot_trace(args, trace_path, output_dir))

    except Exception as exc:
        message = f"Test setup error: {exc}"
        print(message, file=sys.stderr)
        stages.append({
            "name": "Runner",
            "success": False,
            "error": message,
        })

    success = bool(stages) and all(
        stage["success"] for stage in stages
    )

    summary = {
        "test_name": test_name,
        "firmware": str(firmware.resolve()),
        "firmware_sha256": hashlib.sha256(firmware.read_bytes()).hexdigest(),
        "specification": args.spec,
        "target": args.target,
        "cpu_frequency_hz": args.cpu_frequency,
        "timestamp_frequency_hz": args.timestamp_frequency,
        "timeout_minutes": args.timeout_minutes,
        "started_at_utc": started_at,
        "finished_at_utc": datetime.now(timezone.utc).isoformat(),
        "success": success,
        "stages": stages,
    }

    write_json(output_dir / "summary.json", summary)

    print(f"\n{test_name}: {'PASS' if success else 'FAIL'}")
    return summary


# ---------------------------------------------------------------------------
# Argument parsing
# ---------------------------------------------------------------------------

def parse_args():
    parser = argparse.ArgumentParser(
        description="Run NxtCore-SRT firmware hardware tests."
    )

    firmware_group = parser.add_mutually_exclusive_group(required=True)

    firmware_group.add_argument(
        "--elf-dir",
        type=Path,
        help="Recursively discover all ELF files in this directory.",
    )

    firmware_group.add_argument(
        "--elf",
        type=Path,
        nargs="+",
        help="One or more ELF files to test explicitly.",
    )

    parser.add_argument(
        "--flash-script",
        type=Path,
        required=True,
        help="Path to the existing flash.py script.",
    )

    parser.add_argument(
        "--flash-python",
        type=Path,
        default=Path(sys.executable),
        help="Python interpreter for flash.py.",
    )

    parser.add_argument("--nxtrace-python", type=Path, required=True)
    parser.add_argument("--nxtrace-dir", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)

    parser.add_argument("--target", default="stm32f401re")
    parser.add_argument("--frequency", type=int, default=4_000_000)
    parser.add_argument("--timeout-minutes", type=int, default=1)
    parser.add_argument("--cpu-frequency", type=int, default=84_000_000)
    parser.add_argument("--timestamp-frequency", type=int, default=84_000_000)

    parser.add_argument("--spec-root", type=Path)
    parser.add_argument("--spec")
    parser.add_argument("--test")

    parser.add_argument(
        "--plot",
        action="store_true",
        help="Generate an NxTrace plot using milliseconds without opening a browser.",
    )

    parser.add_argument(
        "--stop-on-failure",
        action="store_true",
        help="Stop before testing the next ELF after a failed test.",
    )

    args = parser.parse_args()

    # Parse plot arguments only. Flashing no longer needs JSON.
    # try:
    #     args.plot_args = (
    #         json.loads(args.plot_args_json)
    #         if args.plot_args_json is not None
    #         else None
    #     )

    #     if args.plot_args is not None and (
    #         not isinstance(args.plot_args, list)
    #         or not all(isinstance(item, str) for item in args.plot_args)
    #     ):
    #         raise ValueError("Plot arguments must be a JSON string array.")

    # except (ValueError, json.JSONDecodeError) as exc:
    #     parser.error(str(exc))

    # if any((args.spec_root, args.spec, args.test)) and not all(
    #     (args.spec_root, args.spec, args.test)
    # ):
    #     parser.error("Provide --spec-root, --spec, and --test together.")

    if args.spec_root is not None and not args.spec_root.is_dir():
        parser.error(f"Specification directory not found: {args.spec_root}")

    for path, label in (
        (args.flash_script, "Flash script"),
        (args.flash_python, "Flash Python"),
        (args.nxtrace_python, "NxTrace Python"),
        (args.nxtrace_dir, "NxTrace directory"),
    ):
        if not path.exists():
            parser.error(f"{label} not found: {path}")

    if not args.flash_script.is_file():
        parser.error(f"Flash script is not a file: {args.flash_script}")

    if not args.flash_python.is_file():
        parser.error(f"Flash Python is not a file: {args.flash_python}")

    if not args.nxtrace_python.is_file():
        parser.error(f"NxTrace Python is not a file: {args.nxtrace_python}")

    if not args.nxtrace_dir.is_dir():
        parser.error(f"NxTrace directory is not a directory: {args.nxtrace_dir}")

    if args.frequency <= 0:
        parser.error("--frequency must be greater than zero.")

    if args.timeout_minutes <= 0:
        parser.error("--timeout-minutes must be greater than zero.")

    if args.cpu_frequency <= 0 or args.timestamp_frequency <= 0:
        parser.error("CPU and timestamp frequencies must be greater than zero.")

    return args


# ---------------------------------------------------------------------------
# Entry point
# ---------------------------------------------------------------------------

def main():
    args = parse_args()

    args.flash_script = args.flash_script.resolve()
    args.flash_python = args.flash_python.resolve()
    args.nxtrace_python = args.nxtrace_python.resolve()
    args.nxtrace_dir = args.nxtrace_dir.resolve()
    args.output_dir = args.output_dir.resolve()

    if args.spec is not None:
        args.spec = str(Path(args.spec).resolve())

    if args.spec_root is not None:
        args.spec_root = args.spec_root.resolve()

    try:
        firmware_files = discover_firmware(args)
    except ValueError as exc:
        print(f"Firmware discovery error: {exc}", file=sys.stderr)
        return 2

    elf_dir = args.elf_dir.resolve() if args.elf_dir is not None else None
    test_names = create_test_names(firmware_files, elf_dir)

    args.output_dir.mkdir(parents=True, exist_ok=True)
    test_results = []

    print(f"Discovered {len(firmware_files)} ELF file(s).")

    for firmware, test_name in zip(firmware_files, test_names):
        result = run_test(firmware, test_name, args)
        test_results.append(result)

        if not result["success"] and args.stop_on_failure:
            print("Stopping because --stop-on-failure was specified.")
            break

    overall_success = (
        len(test_results) == len(firmware_files)
        and all(result["success"] for result in test_results)
    )

    report = {
        "success": overall_success,
        "total_discovered": len(firmware_files),
        "total_run": len(test_results),
        "passed": sum(result["success"] for result in test_results),
        "failed": sum(not result["success"] for result in test_results),
        "tests": test_results,
    }

    write_json(args.output_dir / "summary.json", report)

    print("\nOverall results:")
    print(json.dumps({
        key: report[key]
        for key in (
            "success",
            "total_discovered",
            "total_run",
            "passed",
            "failed",
        )
    }, indent=2))
    print(f"Results: {args.output_dir}")

    return 0 if overall_success else 1


if __name__ == "__main__":
    raise SystemExit(main())
