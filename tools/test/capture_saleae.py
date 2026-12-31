"""Capture benchmark GPIO edges through the Saleae Automation API."""

import argparse
import json
import math
from pathlib import Path
import sys


def channels(value):
    try:
        result = [int(part) for part in value.split(",")]
    except ValueError as error:
        raise argparse.ArgumentTypeError("Use comma-separated digital channels") from error
    if min(result) < 0 or len(set(result)) != len(result):
        raise argparse.ArgumentTypeError("Channels must be distinct nonnegative integers")
    return result


def create_run_folder(base):
    """Reserve a unique capture directory without overwriting a previous run."""
    for index in range(1, 10000):
        candidate = base if index == 1 else base.with_name(f"{base.name}-{index:02d}")
        try:
            candidate.mkdir(parents=True, exist_ok=False)
        except FileExistsError:
            continue
        return candidate
    raise FileExistsError(f"No free capture folder for {base}")


def main(argv=None, *, run_folder=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--channels", type=channels, required=True)
    parser.add_argument("--sample-rate", type=int, required=True)
    parser.add_argument("--seconds", type=float, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--port", type=int, default=10430)
    parser.add_argument("--device-id")
    parser.add_argument("--firmware")
    args = parser.parse_args(argv)
    if args.sample_rate <= 0 or not math.isfinite(args.seconds) or args.seconds <= 0:
        parser.error("Sample rate and duration must be positive")

    try:
        from grpc import RpcError, StatusCode
        from saleae import automation
    except ImportError:
        parser.error("Install logic2-automation in the NxTrace Python environment")

    try:
        output = run_folder if run_folder is not None else create_run_folder(args.out.resolve())
    except OSError as error:
        parser.error(f"Cannot create a new capture folder: {error}")
    print(f"Capture folder: {output}", flush=True)

    metadata = {
        "channels": args.channels,
        "sample_rate_hz": args.sample_rate,
        "requested_duration_seconds": args.seconds,
        "automation_port": args.port,
        "firmware": args.firmware,
        "status": "failed",
    }
    connecting = True
    try:
        with automation.Manager.connect(
            port=args.port, connect_timeout_seconds=5
        ) as manager:
            connecting = False
            devices = [
                device for device in manager.get_devices()
                if not device.is_simulation
                and (args.device_id is None or device.device_id == args.device_id)
            ]
            if len(devices) != 1:
                raise RuntimeError("Connect one physical Saleae or select it with --device-id")
            metadata["device_id"] = devices[0].device_id
            config = automation.LogicDeviceConfiguration(
                enabled_digital_channels=args.channels,
                digital_sample_rate=args.sample_rate,
            )
            mode = automation.CaptureConfiguration(
                capture_mode=automation.TimedCaptureMode(duration_seconds=args.seconds)
            )
            with manager.start_capture(
                device_id=devices[0].device_id,
                device_configuration=config,
                capture_configuration=mode,
            ) as capture:
                print("Capture started", flush=True)
                capture.wait()
                capture.save_capture(filepath=str(output / "capture.sal"))
                capture.export_raw_data_csv(
                    directory=str(output), digital_channels=args.channels
                )
                if not (output / "digital.csv").is_file():
                    raise RuntimeError("Saleae did not produce digital.csv")
        metadata["status"] = "complete"
    except (Exception, KeyboardInterrupt) as error:
        if connecting and isinstance(error, RpcError) and error.code() in (
            StatusCode.UNAVAILABLE, StatusCode.DEADLINE_EXCEEDED
        ):
            metadata["error"] = (
                f"Cannot connect to Logic 2 at 127.0.0.1:{args.port}. "
                "Open Logic 2 and enable the Automation Server in Preferences. "
                "Check that Logic 2 uses the same port."
            )
        else:
            metadata["error"] = str(error) or type(error).__name__
        print(f"Saleae capture failed: {metadata['error']}", file=sys.stderr)
    finally:
        (output / "capture.json").write_text(
            json.dumps(metadata, indent=2) + "\n", encoding="utf-8"
        )

    if metadata["status"] != "complete":
        return 1
    print(f"Capture saved in {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
