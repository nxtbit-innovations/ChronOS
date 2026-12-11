"""Flash, capture, and analyze one NxtCore Saleae benchmark."""

import argparse
import hashlib
import json
import math
from pathlib import Path
import shutil
import socket
import subprocess
import sys

from capture_saleae import create_run_folder, main as capture_main


TOOLS = Path(__file__).resolve().parent
PROJECT = TOOLS.parents[2]
CASES = {
    "tick-idle-debug": ("BenchmarkDebug", "tick_idle", "tick"),
    "tick-idle-release": ("BenchmarkRelease", "tick_idle", "tick"),
    "tick-one-expiry": ("BenchmarkExpiry", "tick_one_expiry", "tick"),
    "tick-expiry-burst": ("BenchmarkExpiry", "tick_expiry_burst", "tick"),
    "irq-wakeup": ("BenchmarkIRQ", "irq_wakeup", "irq-wakeup"),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("case", choices=CASES)
    parser.add_argument("--seconds", type=float, default=15)
    parser.add_argument("--sample-rate", type=int, default=50_000_000)
    parser.add_argument("--tick-channel", type=int, choices=(0, 1), default=0)
    parser.add_argument("--port", type=int, default=10430)
    parser.add_argument("--out", type=Path)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()
    if not math.isfinite(args.seconds) or args.seconds <= 0 or args.sample_rate <= 0:
        parser.error("Duration and sample rate must be positive")

    build, target, analysis = CASES[args.case]
    elf = PROJECT / "build" / build / "nxtCore/tests/firmware" / f"test_bench_{target}.elf"
    if not elf.is_file():
        parser.error(f"Missing benchmark ELF: {elf}. Build test_bench_{target} first.")
    channels = "0,1,2,3" if analysis == "irq-wakeup" else str(args.tick_channel)
    base = args.out or PROJECT.parent / "hardware-test-results/benchmarks" / args.case
    print(f"Firmware: {elf}\nChannels: {channels}\nAnalysis: {analysis}\nRun folder base: {base}", flush=True)
    if args.dry_run:
        return 0

    try:
        import saleae.automation  # Ensure the dependency is available before flashing.
        with socket.create_connection(("127.0.0.1", args.port), timeout=3):
            pass
    except ImportError:
        parser.error("Install logic2-automation in the Python environment running this task")
    except OSError:
        parser.error(f"Open Logic 2 and enable its Automation Server on port {args.port}")

    output = create_run_folder(base.resolve())
    build_dir = PROJECT / "build" / build
    config = build_dir / "nxtCore/kconfig/.config"
    if config.is_file():
        shutil.copyfile(config, output / "firmware.config")

    manifest = build_dir / "build.ninja"
    if manifest.is_file():
        blocks = manifest.read_text(encoding="utf-8").split("\n\n")
        relevant = [
            block for block in blocks
            if block.startswith("build ") and
            ("nxt_kernel.c.obj:" in block or f"CMakeFiles/test_bench_{target}.dir/" in block)
            and "  FLAGS =" in block
        ]
        if relevant:
            (output / "build-flags.txt").write_text(
                "\n\n".join(relevant) + "\n", encoding="utf-8"
            )

    result = {"case": args.case, "elf": str(elf),
              "elf_sha256": hashlib.sha256(elf.read_bytes()).hexdigest(),
              "channels": [int(ch) for ch in channels.split(",")],
              "stages": dict.fromkeys(("flash", "capture", "analyze"), "skipped")}

    def record(stage, code):
        result["stages"][stage] = "passed" if code == 0 else "failed"
        (output / "pipeline.json").write_text(
            json.dumps(result, indent=2) + "\n", encoding="utf-8"
        )
        if code:
            print(f"{stage} failed. See {output}", file=sys.stderr)
        return code

    def finish(code):
        analysis_path = output / f"digital.{analysis}.analysis.json"
        if analysis_path.is_file():
            result["analysis"] = json.loads(analysis_path.read_text(encoding="utf-8"))
        result["status"] = "failed" if code else "complete"
        result["performance_qualification"] = "not_evaluated"
        lines = [
            "NxtCore Saleae benchmark report",
            f"Case: {args.case}",
            f"Firmware: {elf}",
            f"ELF SHA-256: {result['elf_sha256']}",
            f"Channels: {channels}",
            f"Sample rate: {args.sample_rate} samples/s",
            f"Run folder: {output}",
            "",
        ]
        lines.extend(f"{stage.capitalize()}: {status}"
                     for stage, status in result["stages"].items())
        if "analysis" in result:
            lines.append("")
            for name, metric in result["analysis"]["metrics"].items():
                if metric["count"]:
                    lines.append(
                        f"{name}: {metric['count']} samples, "
                        f"min {metric['min_us']:.3f} us, "
                        f"median {metric['median_us']:.3f} us, "
                        f"p99 {metric['p99_us']:.3f} us, "
                        f"max observed {metric['max_us']:.3f} us"
                    )
                else:
                    lines.append(f"{name}: no samples")
            lines.append("Capture and pairing details: " +
                         json.dumps(result["analysis"]["issues"], sort_keys=True))
        lines.extend(("", f"Result: {result['status'].upper()}",
                      "Performance limits: not evaluated"))
        report = "\n".join(lines) + "\n"
        report_path = output / "report.txt"
        report_path.write_text(report, encoding="utf-8")
        (output / "pipeline.json").write_text(
            json.dumps(result, indent=2) + "\n", encoding="utf-8"
        )
        print("\n" + report, end="")
        print(f"Report saved to {report_path}")
        return code

    print("Flashing benchmark firmware", flush=True)
    code = subprocess.call([sys.executable, str(TOOLS / "flash.py"), str(elf)])
    if record("flash", code):
        return finish(code)

    if analysis == "irq-wakeup":
        print("Start the external PA0 trigger after 'Capture started'.", flush=True)
    code = capture_main([
        "--channels", channels, "--sample-rate", str(args.sample_rate),
        "--seconds", str(args.seconds), "--port", str(args.port),
        "--firmware", str(elf), "--out", str(output)
    ], run_folder=output)
    if record("capture", code):
        return finish(code)

    code = subprocess.call([
        sys.executable, str(TOOLS / "analyze_saleae.py"), str(output / "digital.csv"),
        "--case", analysis, "--channel", str(args.tick_channel)
    ])
    record("analyze", code)
    return finish(code)


if __name__ == "__main__":
    raise SystemExit(main())
