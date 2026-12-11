"""Analyze Saleae digital CSV captures from NxtCore benchmark fixtures."""

import argparse
import csv
from decimal import Decimal, InvalidOperation
import json
from pathlib import Path
import statistics
import sys


def read_edges(path, channels):
    edges = {channel: [] for channel in channels}
    levels = {}
    previous_ns = None
    with path.open(newline="", encoding="utf-8-sig") as source:
        reader = csv.DictReader(source)
        columns = {"Time [s]", *(f"Channel {channel}" for channel in channels)}
        if not columns.issubset(reader.fieldnames or ()):
            missing = ", ".join(sorted(columns - set(reader.fieldnames or ())))
            available = ", ".join(
                name for name in reader.fieldnames or () if name.startswith("Channel ")
            )
            raise ValueError(f"CSV is missing: {missing}. Available: {available or 'none'}")
        for row in reader:
            try:
                ns = int(Decimal(row["Time [s]"]) * 1_000_000_000)
                values = {channel: int(row[f"Channel {channel}"]) for channel in channels}
            except (InvalidOperation, OverflowError, TypeError, ValueError) as error:
                raise ValueError(f"Invalid sample on CSV line {reader.line_num}") from error
            if previous_ns is not None and ns < previous_ns:
                raise ValueError(f"Timestamp goes backwards on CSV line {reader.line_num}")
            if any(value not in (0, 1) for value in values.values()):
                raise ValueError(f"Invalid digital level on CSV line {reader.line_num}")
            for channel, value in values.items():
                if channel in levels and value != levels[channel]:
                    edges[channel].append((ns, value))
                levels[channel] = value
            previous_ns = ns
    return edges


def pulse_widths(edges):
    widths = []
    start = None
    incomplete = 0
    for time, level in edges:
        if level:
            start = time
        elif start is None:
            incomplete += 1
        else:
            widths.append(time - start)
            start = None
    return widths, incomplete + int(start is not None)


def summary(samples):
    ordered = sorted(samples)
    if not ordered:
        return {"count": 0}
    p99 = (99 * len(ordered) + 99) // 100 - 1
    return {
        "count": len(ordered),
        "min_us": ordered[0] / 1000,
        "median_us": statistics.median(ordered) / 1000,
        "p99_us": ordered[p99] / 1000,
        "max_us": ordered[-1] / 1000,
    }


def pair(triggers, responses):
    """Use closed inter-trigger windows and count ambiguous matches."""
    samples = []
    missing = duplicate = index = 0
    unmatched = 0
    for start, end in zip(triggers, triggers[1:]):
        while index < len(responses) and responses[index] < start:
            unmatched += 1
            index += 1
        first = index
        while index < len(responses) and responses[index] < end:
            index += 1
        count = index - first
        if count == 1:
            samples.append(responses[first] - start)
        elif count == 0:
            missing += 1
        else:
            duplicate += 1
    return samples, {"missing": missing, "duplicate": duplicate,
                     "unmatched_before_window": unmatched,
                     "unscored_tail_edges": len(responses) - index}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path)
    parser.add_argument("--case", choices=("tick", "pulse", "irq-wakeup"), default="tick")
    parser.add_argument("--channel", default="auto", help="Digital channel or auto for a single-channel CSV")
    parser.add_argument("--trigger-channel", type=int, default=0)
    parser.add_argument("--isr-channel", type=int, default=2)
    parser.add_argument("--worker-channel", type=int, default=3)
    args = parser.parse_args()

    irq = args.case == "irq-wakeup"
    if irq:
        channels = (args.trigger_channel, args.isr_channel, args.worker_channel)
    else:
        try:
            if args.channel == "auto":
                with args.csv.open(newline="", encoding="utf-8-sig") as source:
                    header = next(csv.reader(source), [])
                available = [name[8:] for name in header
                             if name.startswith("Channel ") and name[8:].isdigit()]
                if len(available) != 1:
                    raise ValueError("Select a channel explicitly. Available: " +
                                     (", ".join(available) or "none"))
                args.channel = available[0]
            args.channel = int(args.channel)
        except (OSError, ValueError) as error:
            parser.error(str(error))
        channels = (args.channel,)
    if min(channels) < 0 or len(set(channels)) != len(channels):
        parser.error("Channels must be distinct nonnegative integers")

    try:
        edges = read_edges(args.csv, channels)
    except (OSError, ValueError) as error:
        parser.error(str(error))

    report = {"case": args.case, "channels": channels, "metrics": {}, "issues": {}}
    metrics, issues = report["metrics"], report["issues"]
    if irq:
        trigger, isr, worker = ([time for time, level in edges[ch] if level]
                                for ch in channels)
        for name, responses in (("irq_response", isr), ("irq_to_worker", worker)):
            samples, counts = pair(trigger, responses)
            metrics[name] = summary(samples)
            issues[name] = counts
        issues["last_trigger_window_unscored"] = bool(trigger)
        widths, incomplete = pulse_widths(edges[args.isr_channel])
        metrics["isr_body"] = summary(widths)
    else:
        widths, incomplete = pulse_widths(edges[args.channel])
        metrics["pulse_width"] = summary(widths)
        if args.case == "tick":
            rising = [time for time, level in edges[args.channel] if level]
            metrics["tick_spacing"] = summary([b - a for a, b in zip(rising, rising[1:])])

    issues["partial_pulses"] = incomplete
    issues["channels_without_transitions"] = [
        channel for channel, transitions in edges.items() if not transitions
    ]
    valid = all(metric["count"] for metric in metrics.values())
    if irq:
        valid = valid and all(not (counts["missing"] or counts["duplicate"])
                              for counts in (issues["irq_response"], issues["irq_to_worker"]))
    report["status"] = "complete" if valid else "incomplete"
    output = args.csv.with_name(f"{args.csv.stem}.{args.case}.analysis.json")
    output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))
    print(f"Analysis saved to {output}")
    if not valid:
        flat = issues["channels_without_transitions"]
        if flat:
            names = ", ".join(f"CH{channel}" for channel in flat)
            print(f"No digital transitions on {names} in {args.csv}. "
                  "Select a CSV exported from the recording with the benchmark pulses.",
                  file=sys.stderr)
        elif not irq and not widths:
            print("The selected channel has edges but no complete high pulse.",
                  file=sys.stderr)
        elif not irq:
            print("Tick spacing requires at least two rising edges.", file=sys.stderr)
        else:
            print("IRQ capture lacks complete measurements or has ambiguous responses.",
                  file=sys.stderr)
    return 0 if valid else 1


if __name__ == "__main__":
    raise SystemExit(main())
