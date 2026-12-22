#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Unit tests for run_parallel_scenarios.py warm pack cache and parallel execution."""
import json
import os
import stat
import sys
import tempfile
import unittest

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPT_DIR)
import run_parallel_scenarios as rps


MOCK_RUNNER = """#!/usr/bin/env python3
import os
import sys
import time

args = sys.argv[1:]
user_dir = ""
scenario = ""
report = ""
extract_only = False
i = 0
while i < len(args):
    if args[i] == "--extract-only":
        extract_only = True
        i += 1
    elif args[i] == "--user-dir":
        user_dir = args[i + 1]
        i += 2
    elif args[i] == "--runner":
        scenario = args[i + 1]
        i += 2
    elif args[i] == "--runner-report":
        report = args[i + 1]
        i += 2
    else:
        i += 1

if extract_only:
    games = os.path.join(user_dir, "games", "ragewars")
    os.makedirs(games, exist_ok=True)
    with open(os.path.join(games, "us-rev1.pk3"), "wb") as f:
        f.write(b"PK3MOCK")
    with open(os.path.join(user_dir, "extract_called"), "w") as f:
        f.write("1")
    sys.exit(0)

if not os.path.isfile(os.path.join(user_dir, "games", "ragewars", "us-rev1.pk3")):
    print("missing warm packs hardlink", file=sys.stderr)
    sys.exit(3)

if scenario == "fail-me":
    print("runner: scenario fail-me failed", file=sys.stderr)
    sys.exit(1)

time.sleep(0.05)
if report:
    with open(report, "w") as f:
        f.write('{"ok": true}')
print(f"runner: scenario {scenario} passed")
sys.exit(0)
"""


class ParallelRunnerTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = self.tmp.name
        self.rom = os.path.join(self.root, "fake.z64")
        with open(self.rom, "wb") as f:
            f.write(b"ROMDATA-1234")
        self.src = os.path.join(self.root, "src")
        pkg = os.path.join(self.src, "packaging", "native")
        os.makedirs(pkg, exist_ok=True)
        self.pkg_file = os.path.join(pkg, "inst_export.c")
        with open(self.pkg_file, "w") as f:
            f.write("int version = 1;\n")
        self.runner = os.path.join(self.root, "mock_runner.py")
        with open(self.runner, "w") as f:
            f.write(MOCK_RUNNER)
        os.chmod(self.runner, os.stat(self.runner).st_mode | stat.S_IXUSR)

    def tearDown(self):
        self.tmp.cleanup()

    def test_cache_key_invalidates_on_packaging_change(self):
        key1 = rps.compute_cache_key(self.rom, self.runner, self.src)
        key2 = rps.compute_cache_key(self.rom, self.runner, self.src)
        self.assertEqual(key1, key2)
        with open(self.pkg_file, "w") as f:
            f.write("int version = 2;\n")
        key3 = rps.compute_cache_key(self.rom, self.runner, self.src)
        self.assertNotEqual(key1, key3)

    def test_warm_cache_hit_and_parallel_execution(self):
        cache_dir = os.path.join(self.root, "cache")
        work1 = os.path.join(self.root, "work1")
        rc1 = rps.main([
            "--runner", self.runner,
            "--rom", self.rom,
            "--work", work1,
            "--cache-dir", cache_dir,
            "--source-dir", self.src,
            "--no-floors",
            "--jobs", "3",
            "--scenarios", "demo-4bot-hopeless", "split-1p-hopeless", "menus",
        ])
        self.assertEqual(rc1, 0)
        with open(os.path.join(work1, "parallel-summary.json")) as f:
            s1 = json.load(f)
        self.assertTrue(s1["cache_extracted"])
        self.assertEqual(s1["passed"], 3)

        work2 = os.path.join(self.root, "work2")
        rc2 = rps.main([
            "--runner", self.runner,
            "--rom", self.rom,
            "--work", work2,
            "--cache-dir", cache_dir,
            "--source-dir", self.src,
            "--no-floors",
            "--jobs", "3",
            "--scenarios", "demo-4bot-hopeless", "split-1p-hopeless", "menus",
        ])
        self.assertEqual(rc2, 0)
        with open(os.path.join(work2, "parallel-summary.json")) as f:
            s2 = json.load(f)
        self.assertFalse(s2["cache_extracted"])
        self.assertEqual(s2["passed"], 3)

    def test_failure_propagates_nonzero(self):
        cache_dir = os.path.join(self.root, "cache")
        work = os.path.join(self.root, "work-fail")
        rc = rps.main([
            "--runner", self.runner,
            "--rom", self.rom,
            "--work", work,
            "--cache-dir", cache_dir,
            "--source-dir", self.src,
            "--no-floors",
            "--jobs", "2",
            "--scenarios", "menus", "fail-me",
        ])
        self.assertEqual(rc, 1)


if __name__ == "__main__":
    unittest.main()
