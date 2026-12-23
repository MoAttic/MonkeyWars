#!/usr/bin/env python3
"""Fast unit test of the every menu capture: the menu matrix, the CLI flags, the media checks and the repo hygiene.

It needs no display, no game binary and no cartridge. The media tests build tiny synthetic files with ffmpeg.
"""
import contextlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import capture_every_menu as cap  # noqa: E402

SCRIPT = os.path.join(HERE, "capture_every_menu.py")
KEY_NAMES = {"Up", "Down", "Left", "Right", "Return", "BackSpace", "Escape", "grave", "space"}

# Every screen the menu matrix must hold, by the slug of its entry.
REQUIRED_SHOTS = {
    "firstrun_01_start", "boot_01_legal", "boot_02_expak", "boot_03_acclaim", "boot_04_title",
    "main_0_trials", "main_1_arcade", "main_2_stats", "main_3_options", "main_4_quit",
    "trials_root", "pak_slots", "pak_name_keyboard", "pak_no_players", "pak_import_player", "trials_play_no_save",
    "trials_roster_one", "trials_catalog", "player_stats",
    "arcade_multiplayer", "quickmatch_1p_count", "quickmatch_2p_count", "quickmatch_3p_count", "quickmatch_4p_count",
    "quickmatch_1p_notice", "quickmatch_4p_notice",
    "create_1p_count", "create_2p_count", "create_3p_count", "create_4p_count", "create_1p_character",
    "create_4p_weapon", "create_2p_arena", "create_3p_setup", "mode_bloodlust", "mode_fragtag",
    "options_root", "video_display", "video_graphics", "video_interface", "audio_volume", "audio_output",
    "controls_player_options", "game_match", "game_content", "game_n64", "cheats", "credits", "expansions",
    "bindings_p1", "bindings_p2", "bindings_p3", "bindings_p4",
    "console_help", "pause_menu", "pause_options_sound", "pause_options_controls", "pause_options_game",
    "pause_options_video", "pause_quit_confirm", "match_results", "match_results_down",
    "demo_4p_1cam_01_start", "demo_2p_2cam_01_start", "demo_4p_4cam_03_action",
}
REQUIRED_ABSENT = {
    "mode_team_bloodlust", "mode_capture_the_monkey", "create_handicap", "create_bot_options", "video_advanced",
    "controls_select_players", "controls_menu_bindings", "controls_input_devices_p1", "controls_input_devices_p2",
    "controls_input_devices_p3", "controls_input_devices_p4", "demo_8p_8cam",
}
FULL_COMBINATIONS = 110


def all_entries(inv=None):
    inv = inv or cap.inventory()
    return [(g, sc, e) for g, scenes in inv["groups"].items() for sc in scenes for e in sc["entries"]]


def run_cli(*args):
    return subprocess.run([sys.executable, SCRIPT, *args], capture_output=True, text=True, timeout=30)


def read(rel):
    with open(os.path.join(cap.REPO_ROOT, rel)) as f:
        return f.read()


class MatrixTest(unittest.TestCase):
    def test_every_group_is_present_and_titled(self):
        inv = cap.inventory()
        self.assertEqual(list(inv["groups"]), cap.GROUPS)
        self.assertEqual(set(cap.GROUP_TITLES), set(cap.GROUPS))

    def test_required_screens_are_in_the_matrix(self):
        entries = {e["slug"]: e for _g, _s, e in all_entries()}
        for slug in REQUIRED_SHOTS:
            self.assertEqual(entries.get(slug, {}).get("status"), "shot", slug)
        for slug in REQUIRED_ABSENT:
            self.assertEqual(entries.get(slug, {}).get("status"), "absent", slug)

    def test_slugs_and_labels_are_unique(self):
        slugs = [e["slug"] for _g, _s, e in all_entries()]
        labels = [e["label"] for _g, _s, e in all_entries()]
        self.assertEqual(len(slugs), len(set(slugs)))
        self.assertEqual(len(labels), len(set(labels)))

    def test_totals_add_up(self):
        inv = cap.inventory()
        totals = inv["totals"]
        entries = all_entries(inv)
        self.assertEqual(totals["combinations"], len(entries))
        self.assertEqual(totals["shots"] + totals["absent"], totals["combinations"])
        self.assertEqual(totals["shots"], sum(1 for _g, _s, e in entries if e["status"] == "shot"))
        self.assertEqual(totals["scenes"], sum(len(v) for v in inv["groups"].values()))
        self.assertEqual(totals["combinations"], FULL_COMBINATIONS)

    def test_every_player_count_has_every_create_match_page(self):
        slugs = {e["slug"] for _g, _s, e in all_entries()}
        for n in range(1, 5):
            for page in ("count", "character", "weapon", "arena", "setup"):
                self.assertIn(f"create_{n}p_{page}", slugs)
            for page in ("count", "notice"):
                self.assertIn(f"quickmatch_{n}p_{page}", slugs)

    def test_every_key_in_every_scene_is_a_known_key(self):
        for sc in cap.SCENES:
            for step in sc.steps:
                if step[0] == "keys":
                    self.assertTrue(step[1], sc.name)
                    for name in step[1]:
                        self.assertIn(name, KEY_NAMES, f"{sc.name}: {name}")
                    self.assertGreater(step[2], 0)

    def test_scene_shape(self):
        for sc in cap.SCENES:
            self.assertIn(sc.group, cap.GROUPS)
            self.assertTrue(sc.source, sc.name)
            self.assertTrue(sc.steps, sc.name)
            self.assertFalse(sc.boot and sc.first_run)
            self.assertFalse(sc.cpak_off and sc.fresh_card)

    def test_scenes_leave_the_console_closed_or_start_a_match(self):
        for sc in cap.SCENES:
            opens = sum(1 for s in sc.steps if s[0] == "console_open")
            closes = sum(1 for s in sc.steps if s[0] == "console_close")
            starts = any(s[0] == "console_line" and s[1].startswith("map") for s in sc.steps)
            self.assertTrue(opens == closes or starts, sc.name)

    def test_absent_entries_name_a_reason_and_real_sources(self):
        for _g, sc, e in all_entries():
            if e["status"] == "absent":
                self.assertGreater(len(e["reason"]), 40, e["slug"])
            for src in sc["source"]:
                self.assertTrue(os.path.exists(os.path.join(cap.REPO_ROOT, src)), f"{sc['scene']}: {src}")

    def test_main_menu_rows_follow_the_title_screen(self):
        order = re.findall(r"TITLE_ID_MAIN_(\w+), \.text_key", read("code/ui/screens/title_screens.c"))
        self.assertEqual(order, ["TRIALS", "ARCADE", "STATS", "OPTIONS", "QUIT"])
        slugs = [e["slug"] for _g, sc, e in all_entries() if sc["scene"] == "boot_title_main" and e["slug"].startswith("main_")]
        self.assertEqual(len(slugs), len(order))

    def test_options_paths_follow_the_options_tables(self):
        text = read("code/ui/screens/options_rows.c")
        root = re.search(r"k_options_rows\[\] = \{(.*?)\};", text, re.S).group(1)
        self.assertEqual(re.findall(r'LINK\("([A-Z ]+)"', root),
                         ["VIDEO OPTIONS", "SOUND OPTIONS", "PLAYER OPTIONS", "GAME OPTIONS", "CHEATS", "EXPANSIONS"])
        self.assertIn('k_video_tabs[] = {"DISPLAY", "GRAPHICS", "INTERFACE"}', text)
        self.assertIn('k_game_tabs[] = {"MATCH", "GENERAL", "N64"}', text)
        cheats = re.search(r"k_cheats_rows\[\] = \{(.*?)\};", text, re.S).group(1)
        rows = [r for r in cheats.split("\n") if r.strip().startswith(("CHEAT(", "OPT_TOGGLE(", "LINK("))]
        self.assertEqual(len(rows) - 1, 6)  # Credits is the row at index 6, six Downs from the first row
        self.assertIn("CREDITS", rows[-1])
        sound = re.search(r"k_sound_rows\[\] = \{(.*?)\};", text, re.S).group(1)
        self.assertIn("AUDIO OUTPUT", sound.split("\n")[3])

    def test_demos_stay_inside_what_the_build_accepts(self):
        self.assertIn("COM_MATCH_BOTS_MAX = COM_MATCH_SEATS", read("code/qcommon/com_matchspec.h"))
        for players, cams in cap.DEMOS:
            self.assertTrue(2 <= players <= 4 and 1 <= cams <= players, (players, cams))
        for players, cams in cap.DEMO_REFUSED:
            self.assertFalse(2 <= players <= 4 and 1 <= cams <= players)
        self.assertEqual(cap.DEMOS + cap.DEMO_REFUSED, [(4, 1), (2, 2), (4, 4), (8, 8)])

    def test_game_modes_match_the_console_table(self):
        text = read("code/qcommon/com_matchspec.c")
        self.assertEqual(sorted(set(re.findall(r'!strcmp\(slug, "(fragtag|bloodlust)"\)', text))), ["bloodlust", "fragtag"])
        self.assertNotIn("teambloodlust", text)


class CliTest(unittest.TestCase):
    def test_list_prints_the_whole_matrix(self):
        res = run_cli("--list")
        self.assertEqual(res.returncode, 0, res.stderr)
        data = json.loads(res.stdout)
        self.assertEqual(list(data["groups"]), cap.GROUPS)
        self.assertEqual(data["totals"], cap.inventory()["totals"])

    def test_list_with_only_narrows_the_groups(self):
        res = run_cli("--list", "--only", "options", "--only", "demos")
        self.assertEqual(res.returncode, 0, res.stderr)
        data = json.loads(res.stdout)
        self.assertEqual(list(data["groups"]), ["options", "demos"])
        self.assertEqual(data["totals"]["combinations"], 30)

    def test_only_refuses_an_unknown_group(self):
        res = run_cli("--list", "--only", "nonsense")
        self.assertEqual(res.returncode, 2)
        self.assertIn("invalid choice", res.stderr)

    def test_sha_is_required_to_capture(self):
        res = run_cli()
        self.assertEqual(res.returncode, 2)
        self.assertIn("--sha is required", res.stderr)

    def test_bin_and_rom_are_required_to_capture(self):
        res = run_cli("--sha", "abc")
        self.assertEqual(res.returncode, 2)
        self.assertIn("--bin is required", res.stderr)
        res = run_cli("--sha", "abc", "--bin", "x")
        self.assertIn("--rom is required", res.stderr)

    def test_a_missing_binary_fails_before_anything_starts(self):
        res = run_cli("--sha", "abc", "--bin", os.path.join(HERE, "nope"), "--rom", SCRIPT)
        self.assertEqual(res.returncode, 2)
        self.assertIn("missing input", res.stderr)

    def test_parse_args_reads_the_flags(self):
        _ap, args = cap.parse_args(["--sha", "s", "--only", "boot", "--only", "ingame", "--render-node", "n"])
        self.assertEqual((args.sha, args.only, args.render_node, args.list), ("s", ["boot", "ingame"], "n", False))

    def test_main_list_runs_in_process(self):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(cap.main(["--list", "--only", "boot"]), 0)
        self.assertEqual(json.loads(out.getvalue())["totals"]["combinations"], 11)


@unittest.skipUnless(shutil.which("ffmpeg") and shutil.which("ffprobe"), "ffmpeg and ffprobe are needed for the media checks")
class MediaTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.mkdtemp(prefix="visual_menus_test_")

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.dir, ignore_errors=True)

    def ff(self, *args):
        subprocess.run(["ffmpeg", "-y", "-hide_banner", "-loglevel", "error", *args], check=True, timeout=60)

    def png(self, name, color):
        path = os.path.join(self.dir, name)
        self.ff("-f", "lavfi", "-i", f"color=c={color}:s=320x180", "-frames:v", "1", path)
        return path

    def size(self, path):
        res = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=width,height", "-of", "csv=p=0", path],
                             capture_output=True, text=True)
        return res.stdout.strip()

    def test_contact_sheet_pages_hold_three_columns_and_nine_tiles(self):
        font = cap.font_file()
        tiles = [(self.png(f"t{i}.png", "red" if i % 2 else "blue"), f"Tile {i}") for i in range(11)]
        pages = cap.make_sheets(tiles, os.path.join(self.dir, "sheet"), font, self.dir)
        self.assertEqual([os.path.basename(p) for p in pages], ["sheet_p01.png", "sheet_p02.png"])
        self.assertEqual(self.size(pages[0]), f"{cap.COLS * cap.TILE_W},{cap.ROWS * cap.TILE_H}")
        self.assertEqual(self.size(pages[1]), self.size(pages[0]))  # a short page keeps the full 3 column size

    def test_a_missing_tile_fails_fast(self):
        with self.assertRaises(RuntimeError):
            cap.make_sheets([(os.path.join(self.dir, "none.png"), "x")], os.path.join(self.dir, "bad"), cap.font_file(), self.dir)

    def test_faststart_h264_aac_with_sound_verifies(self):
        mkv = os.path.join(self.dir, "good.mkv")
        mp4 = os.path.join(self.dir, "good.mp4")
        self.ff("-f", "lavfi", "-i", "testsrc=s=320x180:d=1:r=10", "-f", "lavfi", "-i", "sine=f=440:d=1",
                "-c:v", "libx264", "-c:a", "aac", "-shortest", mkv)
        cap.transcode_faststart(mkv, mp4)
        self.assertFalse(os.path.exists(mkv))
        media = cap.probe_media(mp4)
        self.assertTrue(media["verified"], media["checks"])
        self.assertEqual(media["checks"], {"h264": True, "aac": True, "faststart": True, "volumedetect": True, "has_sound": True})

    def test_silent_or_unoptimised_media_does_not_verify(self):
        silent = os.path.join(self.dir, "silent.mp4")
        self.ff("-f", "lavfi", "-i", "testsrc=s=320x180:d=1:r=10", "-f", "lavfi", "-i", "anullsrc=r=48000:cl=stereo",
                "-c:v", "libx264", "-c:a", "aac", "-shortest", "-movflags", "+faststart", silent)
        media = cap.probe_media(silent)
        self.assertFalse(media["checks"]["has_sound"])
        self.assertFalse(media["verified"])
        slow = os.path.join(self.dir, "slow.mp4")
        self.ff("-f", "lavfi", "-i", "testsrc=s=320x180:d=1:r=10", "-f", "lavfi", "-i", "sine=f=440:d=1",
                "-c:v", "libx264", "-c:a", "aac", "-shortest", slow)
        media = cap.probe_media(slow)
        self.assertFalse(media["checks"]["faststart"])
        self.assertFalse(media["verified"])

    def test_the_cursor_theme_is_transparent_and_complete(self):
        icons = cap.write_blank_cursor_theme(self.dir)
        cursors = os.path.join(icons, "blank", "cursors")
        with open(os.path.join(cursors, "left_ptr"), "rb") as f:
            data = f.read()
        self.assertEqual(data[:4], b"Xcur")
        self.assertEqual(data[-4:], b"\x00\x00\x00\x00")  # the one pixel is fully transparent
        for name in cap.CURSOR_NAMES:
            self.assertTrue(os.path.islink(os.path.join(cursors, name)), name)


def banned_patterns():
    """Patterns that portable public test files must not hardcode."""
    return ["/m" + "nt/", "/ho" + "me/", r"\b\d{1,3}\.\d{1,3}\.\d{1,3}\.\d{1,3}\b"]


class HygieneTest(unittest.TestCase):
    def suite_files(self):
        out = []
        for name in sorted(os.listdir(HERE)):
            path = os.path.join(HERE, name)
            if os.path.isfile(path):
                out.append(path)
        out.append(os.path.join(cap.REPO_ROOT, "tests", "e2e", "README.md"))
        return out

    def test_no_internal_references_in_the_suite_files(self):
        for path in self.suite_files():
            with open(path, errors="replace") as f:
                text = f.read()
            for pat in banned_patterns():
                self.assertIsNone(re.search(pat, text), f"{path} matches {pat}")

    def test_no_bytecode_in_the_suite(self):
        tracked = subprocess.run(["git", "-C", cap.REPO_ROOT, "ls-files", "tests/e2e/visual_menus"], capture_output=True, text=True)
        for rel in tracked.stdout.split():
            self.assertFalse(rel.endswith(".pyc") or "__pycache__" in rel, rel)


if __name__ == "__main__":
    unittest.main(verbosity=2)
