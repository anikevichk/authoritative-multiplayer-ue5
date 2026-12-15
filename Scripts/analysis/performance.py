"""Prints one CSV row with the server load and attack response averages of one run.

Usage: python performance.py RUN_DIR [--header]
"""
import glob
import os
import re
import statistics
import sys

SERVER_LINE = re.compile(r"LogMPerf: \[Server\] Perf (.*)")
CLIENT_LINE = re.compile(r"LogMPerf: \[Client\] Perf response_ms=([\d.]+)")
COLUMNS = ["seconds", "clients", "frame_ms", "frame_max_ms", "busy_ms", "busy_max_ms", "cpu_pct", "mem_mb",
           "in_kbps", "out_kbps", "responses", "response_ms", "response_p95_ms", "response_max_ms"]


def percentile(values, share):
    """Returns the value below which the given share of the sorted values lies."""
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, int(round(share * (len(ordered) - 1))))]


def server_entries(path):
    """Returns the server performance entries as dictionaries of numbers; the first one covers a partial interval and is skipped, entries after the end of the match are ignored."""
    entries = []
    with open(path, encoding="utf-8", errors="replace") as file:
        for line in file:
            if "Match over" in line:
                break
            match = SERVER_LINE.search(line)
            if match:
                entries.append({key: float(value) for key, value in
                                (pair.split("=") for pair in match.group(1).split())})
    return entries[1:]


def client_responses(run_dir):
    """Returns the response times logged by all clients of the run."""
    times = []
    for path in glob.glob(os.path.join(run_dir, "*.log")):
        if os.path.basename(path) == "server.log":
            continue
        with open(path, encoding="utf-8", errors="replace") as file:
            times += [float(m.group(1)) for m in map(CLIENT_LINE.search, file) if m]
    return times


def main():
    run_dir = sys.argv[1]
    if "--header" in sys.argv:
        print(",".join(COLUMNS))
        return
    entries = server_entries(os.path.join(run_dir, "server.log"))
    responses = client_responses(run_dir)
    if not entries:
        print(",".join([""] * len(COLUMNS)))
        return
    mean = lambda key: statistics.mean(e[key] for e in entries)
    peak = lambda key: max(e[key] for e in entries)
    row = [len(entries), mean("clients"), mean("frame_ms"), peak("frame_max_ms"), mean("busy_ms"), peak("busy_max_ms"),
           mean("cpu"), peak("mem_mb"), mean("in_bps") / 1024.0, mean("out_bps") / 1024.0, len(responses),
           statistics.mean(responses) if responses else 0.0,
           percentile(responses, 0.95) if responses else 0.0, max(responses) if responses else 0.0]
    print(",".join(f"{value:.2f}" if isinstance(value, float) else str(value) for value in row))


if __name__ == "__main__":
    main()
