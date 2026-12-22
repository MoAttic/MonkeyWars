#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run MonkeyWars runner scenarios in parallel with a content-hashed warm pack cache."""
import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time

DEFAULT_SCENARIOS = [
    "4bot-demo-hopeless",
    "1p-hopeless",
    "2p-splitscreen-hopeless",
    "4p-splitscreen-hopeless",
    "menus",
]


def compute_cache_key(rom_path, runner_path, source_dir=None):
    """Build a short content hash from the ROM and either packaging/native sources or the runner binary."""
    digest = hashlib.sha256()
    with open(rom_path, "rb") as rom_file:
        while True:
            chunk = rom_file.read(1024 * 1024)
            if not chunk:
                break
            digest.update(chunk)

    pkg_dir = os.path.join(source_dir, "packaging", "native") if source_dir else ""
    if pkg_dir and os.path.isdir(pkg_dir):
        files = []
        for root, _, names in os.walk(pkg_dir):
            for name in names:
                if name.endswith((".c", ".h", ".H")):
                    files.append(os.path.join(root, name))
        for path in sorted(files):
            rel = os.path.relpath(path, pkg_dir)
            digest.update(rel.encode("utf-8"))
            with open(path, "rb") as src_file:
                digest.update(src_file.read())
    else:
        with open(runner_path, "rb") as bin_file:
            while True:
                chunk = bin_file.read(1024 * 1024)
                if not chunk:
                    break
                digest.update(chunk)
    return digest.hexdigest()[:16]


def find_pk3_files(games_dir):
    """Return sorted relative paths of all .pk3 files under games_dir."""
    found = []
    if not os.path.isdir(games_dir):
        return found
    for root, _, names in os.walk(games_dir):
        for name in names:
            if name.endswith(".pk3"):
                found.append(os.path.relpath(os.path.join(root, name), games_dir))
    return sorted(found)


def ensure_warm_packs(runner, rom, cache_root, key, rebuild=False, timeout=180):
    """Extract ROM packs once into cache_root/<key> using --extract-only and return the games directory."""
    entry = os.path.join(cache_root, key)
    marker = os.path.join(entry, ".ready")
    games_dir = os.path.join(entry, "games")
    if not rebuild and os.path.isfile(marker) and find_pk3_files(games_dir):
        return games_dir, False, 0.0

    staging = f"{entry}.tmp.{os.getpid()}"
    if os.path.exists(staging):
        shutil.rmtree(staging)
    os.makedirs(staging, exist_ok=True)
    env = os.environ.copy()
    env["SDL_VIDEODRIVER"] = "offscreen"
    env["SDL_AUDIODRIVER"] = "dummy"

    t0 = time.monotonic()
    res = subprocess.run(
        [runner, "--extract-only", "--rom", rom, "--user-dir", staging, "--no-dialog"],
        env=env,
        capture_output=True,
        text=True,
        timeout=timeout,
    )
    dt = time.monotonic() - t0
    if res.returncode != 0:
        shutil.rmtree(staging, ignore_errors=True)
        raise RuntimeError(
            f"pack extraction failed (rc={res.returncode}):\n{res.stderr.strip() or res.stdout.strip()}"
        )
    staging_games = os.path.join(staging, "games")
    if not find_pk3_files(staging_games):
        shutil.rmtree(staging, ignore_errors=True)
        raise RuntimeError(f"pack extraction succeeded but produced no .pk3 packs under {staging_games}")

    with open(os.path.join(staging, ".ready"), "w", encoding="utf-8") as marker_file:
        marker_file.write(f"{key}\n")

    if os.path.exists(entry):
        shutil.rmtree(entry, ignore_errors=True)
    os.replace(staging, entry)
    return games_dir, True, dt


def prepare_user_dir(user_dir, games_dir):
    """Create an isolated per-scenario user dir with hardlinked .pk3 packs (sandbox-safe, zero extra disk)."""
    if os.path.exists(user_dir):
        shutil.rmtree(user_dir)
    os.makedirs(user_dir, exist_ok=True)
    for rel in find_pk3_files(games_dir):
        src = os.path.join(games_dir, rel)
        dst = os.path.join(user_dir, "games", rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        try:
            os.link(src, dst)
        except OSError:
            shutil.copy2(src, dst)


def run_one_scenario(runner, scenario, work_dir, packs_dir, floors=None, extra_args=None, timeout=180):
    """Execute one runner scenario against a shared warm packs directory."""
    user_dir = os.path.join(work_dir, f"user-{scenario}")
    reports_dir = os.path.join(work_dir, "reports")
    os.makedirs(reports_dir, exist_ok=True)
    prepare_user_dir(user_dir, packs_dir)
    report_path = os.path.join(reports_dir, f"{scenario}.json")

    cmd = [
        runner,
        "--runner", scenario,
        "--runner-report", report_path,
        "--user-dir", user_dir,
        "--offscreen",
        "--no-dialog",
    ]
    if floors:
        cmd.extend(["--runner-floors", floors])
    if extra_args:
        cmd.extend(extra_args)

    env = os.environ.copy()
    env["SDL_VIDEODRIVER"] = "offscreen"
    env["SDL_AUDIODRIVER"] = "dummy"

    t0 = time.monotonic()
    res = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=timeout)
    dt = time.monotonic() - t0
    out_lines = (res.stdout + "\n" + res.stderr).splitlines()
    summary_line = ""
    for line in reversed(out_lines):
        if "runner:" in line:
            summary_line = line.strip()
            break
    return {
        "scenario": scenario,
        "rc": res.returncode,
        "seconds": round(dt, 2),
        "report": report_path,
        "summary": summary_line,
        "tail": "\n".join(out_lines[-20:]) if res.returncode != 0 else "",
    }


def parse_args(argv):
    script_dir = os.path.dirname(os.path.abspath(__file__))
    default_floors = os.path.join(script_dir, "fps-floors.txt")
    default_source = os.path.abspath(os.path.join(script_dir, "..", "..", ".."))
    parser = argparse.ArgumentParser(description="Run MonkeyWars runner scenarios in parallel with a warm pack cache.")
    parser.add_argument("--runner", required=True, help="Path to monkeywars_runner binary")
    parser.add_argument("--rom", required=True, help="Path to N64 ROM file")
    parser.add_argument("--work", required=True, help="Working directory for scenario user dirs and reports")
    parser.add_argument("--cache-dir", default="", help="Shared warm pack cache directory (default: <work>/pack-cache)")
    parser.add_argument("--source-dir", default=default_source, help="Source tree root for packaging/native cache hashing")
    parser.add_argument("--floors", default=default_floors if os.path.isfile(default_floors) else "", help="Path to fps-floors.txt")
    parser.add_argument("--no-floors", action="store_true", help="Skip fps-floors.txt enforcement")
    parser.add_argument("--rebuild-cache", action="store_true", help="Force re-extraction of the warm pack cache")
    parser.add_argument("--jobs", type=int, default=0, help="Parallel worker count (default: min(scenarios, JOBS or 4))")
    parser.add_argument("--timeout", type=int, default=180, help="Per-scenario timeout in seconds")
    parser.add_argument("--scenarios", nargs="+", default=DEFAULT_SCENARIOS, help="Scenario names to execute")
    parser.add_argument("--extra", nargs=argparse.REMAINDER, default=[], help="Extra arguments forwarded to monkeywars_runner")
    return parser.parse_args(argv)


def main(argv=None):
    args = parse_args(argv if argv is not None else sys.argv[1:])
    t_total = time.monotonic()
    os.makedirs(args.work, exist_ok=True)
    cache_dir = args.cache_dir or os.path.join(args.work, "pack-cache")
    os.makedirs(cache_dir, exist_ok=True)

    key = compute_cache_key(args.rom, args.runner, args.source_dir or None)
    packs_dir, extracted, extract_s = ensure_warm_packs(
        args.runner, args.rom, cache_dir, key, rebuild=args.rebuild_cache, timeout=args.timeout
    )
    cache_state = f"extracted in {extract_s:.2f}s" if extracted else "cache hit (0.00s)"
    print(f"pack cache {key}: {cache_state} ({packs_dir})", flush=True)

    env_jobs = int(os.environ.get("JOBS", "4") or "4")
    jobs = args.jobs if args.jobs > 0 else max(1, min(len(args.scenarios), max(env_jobs, 4)))
    floors = None if args.no_floors or not args.floors else args.floors

    results = {}
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        future_map = {
            pool.submit(
                run_one_scenario,
                args.runner,
                sc,
                args.work,
                packs_dir,
                floors,
                args.extra,
                args.timeout,
            ): sc
            for sc in args.scenarios
        }
        for fut in as_completed(future_map):
            res = fut.result()
            results[res["scenario"]] = res
            status = "PASS" if res["rc"] == 0 else f"FAIL(rc={res['rc']})"
            print(f"  {status:12s} {res['scenario']:26s} {res['seconds']:6.2f}s  {res['summary']}", flush=True)
            if res["rc"] != 0 and res["tail"]:
                print(res["tail"], file=sys.stderr, flush=True)

    total_s = round(time.monotonic() - t_total, 2)
    ordered = [results[sc] for sc in args.scenarios]
    failed = [r for r in ordered if r["rc"] != 0]
    summary = {
        "cache_key": key,
        "cache_extracted": extracted,
        "extract_seconds": round(extract_s, 2),
        "jobs": jobs,
        "wall_seconds": total_s,
        "passed": len(ordered) - len(failed),
        "failed": len(failed),
        "scenarios": ordered,
    }
    summary_path = os.path.join(args.work, "parallel-summary.json")
    with open(summary_path, "w", encoding="utf-8") as out:
        json.dump(summary, out, indent=2)
    print(
        f"parallel runner: {summary['passed']}/{len(ordered)} passed in {total_s:.2f}s (jobs={jobs})",
        flush=True,
    )
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
