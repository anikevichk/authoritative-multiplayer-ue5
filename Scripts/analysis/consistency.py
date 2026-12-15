"""Checks that clients received the same state values as the server and measures the delivery delay.

Usage: python consistency.py [RUN_DIR] [--timeline KEY]   (default: latest run in Saved/Launch)
"""

import argparse
import csv
import re
import statistics
import sys
from pathlib import Path

STATE_LINE = re.compile(r"LogMState: \[(Server|Client)\] State (\S+)=(-?\d+) t=([\d.]+)( initial)?")
CLOCK_TOLERANCE = 0.002


def parse(path):
    """Returns the state entries of one log as (time, key, value, initial) in log order."""
    entries = []
    with open(path, encoding="utf-8", errors="replace") as log:
        for line in log:
            match = STATE_LINE.search(line)
            if match:
                entries.append((float(match[4]), match[2], int(match[3]), bool(match[5])))
    return entries


def by_key(entries):
    """Groups entries by key, keeping their order."""
    grouped = {}
    for time, key, value, initial in entries:
        grouped.setdefault(key, []).append((time, value, initial))
    return grouped


def check_client(server, client):
    """Matches the values received by one client with the server changes; returns delays, unknown values and final mismatches."""
    delays, unknown, initial_count = [], [], 0
    for key, received in client.items():
        changes = server.get(key, [])
        position, last_value = 0, None
        for time, value, initial in received:
            if value == last_value:
                continue
            last_value = value
            index = next((i for i in range(position, len(changes))
                          if changes[i][1] == value and changes[i][0] <= time + CLOCK_TOLERANCE), None)
            if index is None:
                unknown.append((key, value))
                continue
            position = index + 1
            if initial:
                initial_count += 1
            else:
                delays.append((key, value, (time - changes[index][0]) * 1000.0))

    final_mismatches = []
    for key, changes in server.items():
        received = client.get(key)
        final_value = received[-1][1] if received else None
        if final_value != changes[-1][1]:
            final_mismatches.append((key, changes[-1][1], final_value))
    return delays, unknown, initial_count, final_mismatches


def percentile(values, share):
    """Returns the value below which the given share of the sorted values lies."""
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, int(round(share * (len(ordered) - 1))))]


def write_timeline(run_dir, key, server, clients):
    """Writes the value of one key over time for the server and every client, for a step plot."""
    if key not in server:
        print(f"No server changes of {key}", file=sys.stderr)
        return
    start = server[key][0][0] - 1.0
    series = {"server": [(time, value) for time, value, _ in server[key]]}
    for name, client in clients.items():
        series[name] = [(time, value) for time, value, _ in client.get(key, [])]
    for name, points in series.items():
        with open(run_dir / f"consistency_timeline_{name}.csv", "w", newline="") as file:
            writer = csv.writer(file)
            writer.writerow(["t", "value"])
            for time, value in points:
                writer.writerow([f"{time - start:.4f}", value])
    print(f"Timeline of {key} written for: {', '.join(series)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("run_dir", nargs="?", help="launch.sh run folder (default: the latest one)")
    parser.add_argument("--timeline", help="key to export as a timeline (default: the health key with most changes)")
    args = parser.parse_args()

    launch_dir = Path(__file__).resolve().parents[2] / "Saved" / "Launch"
    run_dir = Path(args.run_dir) if args.run_dir else max((d for d in launch_dir.iterdir() if d.is_dir()), key=lambda d: d.name)
    server = by_key(parse(run_dir / "server.log"))
    if not server:
        sys.exit(f"No LogMState lines in {run_dir / 'server.log'} (is the build older than the state logging?)")
    clients = {path.stem: by_key(parse(path)) for path in sorted(run_dir.glob("*.log")) if path.stem != "server"}

    print(f"Run {run_dir.name}: {sum(len(v) for v in server.values())} server changes in {len(server)} keys")
    summary, all_delays = [], []
    for name, client in clients.items():
        delays, unknown, initial_count, final_mismatches = check_client(server, client)
        values = [delay for _, _, delay in delays]
        all_delays += [(name, key, value, delay) for key, value, delay in delays]
        row = {
            "process": name,
            "received": len(values) + initial_count,
            "initial": initial_count,
            "unknown": len(unknown),
            "final_ok": len(server) - len(final_mismatches),
            "keys": len(server),
            "delay_mean_ms": round(statistics.mean(values), 1) if values else "",
            "delay_median_ms": round(statistics.median(values), 1) if values else "",
            "delay_p95_ms": round(percentile(values, 0.95), 1) if values else "",
            "delay_max_ms": round(max(values), 1) if values else "",
        }
        summary.append(row)
        print(f"  {name}: {row['received']} values ({initial_count} initial), unknown {len(unknown)}, "
              f"final {row['final_ok']}/{len(server)}, delay mean {row['delay_mean_ms']} ms, "
              f"p95 {row['delay_p95_ms']} ms, max {row['delay_max_ms']} ms")
        for key, value in unknown:
            print(f"    unknown value {key}={value}")
        for key, expected, got in final_mismatches:
            print(f"    final {key}: server {expected}, client {got}")

    with open(run_dir / "consistency_summary.csv", "w", newline="") as file:
        writer = csv.DictWriter(file, fieldnames=list(summary[0].keys()) if summary else ["process"])
        writer.writeheader()
        writer.writerows(summary)
    with open(run_dir / "consistency_delays.csv", "w", newline="") as file:
        writer = csv.writer(file)
        writer.writerow(["process", "key", "value", "delay_ms"])
        writer.writerows([name, key, value, f"{delay:.2f}"] for name, key, value, delay in all_delays)

    types = {}
    for _, key, _, delay in all_delays:
        types.setdefault(key.split(".")[0], []).append(delay)
    with open(run_dir / "consistency_types.csv", "w", newline="") as file:
        writer = csv.writer(file)
        writer.writerow(["type", "count", "delay_mean_ms", "delay_p95_ms", "delay_max_ms"])
        for state_type, values in sorted(types.items()):
            writer.writerow([state_type, len(values), round(statistics.mean(values), 1),
                             round(percentile(values, 0.95), 1), round(max(values), 1)])
            print(f"  {state_type}: {len(values)} deliveries, delay mean {statistics.mean(values):.1f} ms, max {max(values):.1f} ms")

    health_keys = [key for key in server if key.startswith("Health.")]
    timeline_key = args.timeline or (max(health_keys, key=lambda k: len(server[k])) if health_keys else None)
    if timeline_key:
        write_timeline(run_dir, timeline_key, server, clients)

    consistent = all(row["unknown"] == 0 and row["final_ok"] == row["keys"] for row in summary)
    print("State consistent on all clients" if consistent else "State NOT consistent, see above")
    return 0 if consistent else 1


if __name__ == "__main__":
    sys.exit(main())
