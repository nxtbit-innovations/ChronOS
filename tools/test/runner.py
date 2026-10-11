
#!/usr/bin/env python3
"""Orchestrate NxtCore-SRT hardware tests."""

import argparse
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
    print(subprocess.list2cmdline(command), flush=True)

    try:
        with log_path.open("w", encoding="utf-8", errors="replace") as log:
            process = subprocess.Popen(
                command,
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
                print(line, end="", flush=True)
                log.write(line)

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
# Individual test stages
# ---------------------------------------------------------------------------

def flash_firmware(firmware, args, output_dir):
    """Flash one ELF using the existing flash.py script."""
    flash_arguments = [
        item.replace("{elf}", str(firmware.resolve()))
        for item in args.flash_args
    ]

    command = [
        str(args.flash_python),
        str(args.flash_script),
        *flash_arguments,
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
        str(args.nxtrace_python),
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
        str(args.nxtrace_python),
        "-m", "nxtrace", "analyze",
        str(trace_path.resolve()),
        "--spec-root", str(args.spec_root.resolve()),
        "--spec", args.spec,
        "--test", args.test,
    ]

    return run_command(
        "Analyze trace",
        command,
        args.nxtrace_dir,
        output_dir / "analyze.log",
    )


def plot_trace(args, trace_path, output_dir):
    """Run the configured NxTrace plot command."""
    plot_dir = output_dir / "plots"
    plot_dir.mkdir(parents=True, exist_ok=True)

    arguments = [
        item.replace("{trace}", str(trace_path.resolve()))
            .replace("{output_dir}", str(plot_dir.resolve()))
        for item in args.plot_args
    ]

    command = [
        str(args.nxtrace_python),
        "-m", "nxtrace", "plot",
        *arguments,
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

    trace_path = output_dir / f"{test_name}.nxttrace"
    started_at = datetime.now(timezone.utc).isoformat()
    stages = []

    print(f"\n{'=' * 60}")
    print(f"TEST: {test_name}")
    print(f"FIRMWARE: {firmware}")
    print(f"{'=' * 60}")

    try:
        # Stage 1: Flash.
        result = flash_firmware(firmware, args, output_dir)
        stages.append(result)

        # Do not capture unless flashing succeeded.
        if result["success"]:
            result = capture_trace(args, trace_path, output_dir)
            stages.append(result)

        # Do not analyze or plot unless capture succeeded.
        capture_succeeded = any(
            stage["name"] == "Capture trace" and stage["success"]
            for stage in stages
        )

        if capture_succeeded and args.spec:
            stages.append(analyze_trace(args, trace_path, output_dir))

        if capture_succeeded and args.plot_args is not None:
            stages.append(plot_trace(args, trace_path, output_dir))

    except Exception as exc:
        print(f"Test setup error: {exc}", file=sys.stderr)
        stages.append({
            "name": "Runner",
            "success": False,
            "error": str(exc),
        })

    success = bool(stages) and all(
        stage["success"] for stage in stages
    )

    summary = {
        "test_name": test_name,
        "firmware": str(firmware.resolve()),
        "started_at_utc": started_at,
        "finished_at_utc": datetime.now(timezone.utc).isoformat(),
        "success": success,
        "stages": stages,
    }

    write_json(output_dir / "summary.json", summary)

    print(f"\n{test_name}: {'PASS' if success else 'FAIL'}")
    return summary


# ---------------------------------------------------------------------------
# Entry point
# ---------------------------------------------------------------------------

def parse_args():
    parser = argparse.ArgumentParser(
        description="Run NxtCore-SRT firmware hardware tests."
    )

    parser.add_argument("--elf-dir", type=Path, required=True)
    parser.add_argument("--flash-script", type=Path, required=True)
    parser.add_argument(
        "--flash-args-json",
        required=True,
        help='JSON array of flash.py arguments containing "{elf}".',
    )
    parser.add_argument(
        "--flash-python",
        type=Path,
        default=Path(sys.executable),
        help="Python interpreter for flash.py (defaults to this runner's Python).",
    )

    parser.add_argument("--nxtrace-python", type=Path, required=True)
    parser.add_argument("--nxtrace-dir", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)

    parser.add_argument("--target", default="stm32f401re")
    parser.add_argument("--frequency", type=int, default=1_000_000)
    parser.add_argument("--timeout-minutes", type=int, default=1)
    parser.add_argument("--cpu-frequency", type=int, default=84_000_000)
    parser.add_argument("--timestamp-frequency", type=int, default=84_000_000)

    parser.add_argument("--spec-root", type=Path)
    parser.add_argument("--spec")
    parser.add_argument("--test")

    parser.add_argument(
        "--plot-args-json",
        help='Plot CLI arguments as JSON; supports "{trace}" and "{output_dir}".',
    )

    parser.add_argument(
        "--stop-on-failure",
        action="store_true",
        help="Stop before testing the next ELF after a failed test.",
    )

    args = parser.parse_args()

    try:
        args.flash_args = json.loads(args.flash_args_json)
        if (
            not isinstance(args.flash_args, list)
            or not all(isinstance(item, str) for item in args.flash_args)
            or not any("{elf}" in item for item in args.flash_args)
        ):
            raise ValueError(
                'Flash arguments must be a JSON string array containing "{elf}".'
            )

        args.plot_args = (
            json.loads(args.plot_args_json)
            if args.plot_args_json is not None
            else None
        )

        if args.plot_args is not None and (
            not isinstance(args.plot_args, list)
            or not all(isinstance(item, str) for item in args.plot_args)
        ):
            raise ValueError("Plot arguments must be a JSON string array.")

    except (ValueError, json.JSONDecodeError) as exc:
        parser.error(str(exc))

    if any((args.spec_root, args.spec, args.test)) and not all(
        (args.spec_root, args.spec, args.test)
    ):
        parser.error("Provide --spec-root, --spec, and --test together.")

    if args.spec_root and not args.spec_root.is_dir():
        parser.error(f"Specification directory not found: {args.spec_root}")

    for path, label in (
        (args.elf_dir, "ELF directory"),
        (args.flash_script, "Flash script"),
        (args.flash_python, "Flash Python"),
        (args.nxtrace_python, "NxTrace Python"),
        (args.nxtrace_dir, "NxTrace directory"),
    ):
        if not path.exists():
            parser.error(f"{label} not found: {path}")

    return args


def main():
    args = parse_args()

    elf_dir = args.elf_dir.resolve()
    args.flash_script = args.flash_script.resolve()
    args.flash_python = args.flash_python.resolve()
    args.nxtrace_python = args.nxtrace_python.resolve()
    args.nxtrace_dir = args.nxtrace_dir.resolve()
    args.output_dir = args.output_dir.resolve()

    firmware_files = sorted(elf_dir.rglob("*.elf"))

    if not firmware_files:
        print(f"No ELF files found in {elf_dir}", file=sys.stderr)
        return 2

    args.output_dir.mkdir(parents=True, exist_ok=True)
    test_results = []

    print(f"Discovered {len(firmware_files)} ELF file(s).")

    for firmware in firmware_files:
        # Include relative path to avoid collisions when ELFs share a filename.
        relative = firmware.relative_to(elf_dir).with_suffix("")
        test_name = "_".join(relative.parts)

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
        for key in ("success", "total_discovered", "total_run", "passed", "failed")
    }, indent=2))
    print(f"Results: {args.output_dir}")

    return 0 if overall_success else 1


if __name__ == "__main__":
    raise SystemExit(main())
