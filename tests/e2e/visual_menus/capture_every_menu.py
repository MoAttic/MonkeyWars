#!/usr/bin/env python3
"""Exhaustive every menu visual capture for MonkeyWars on a Wayland host.

What it does
  * starts a headless labwc with a fully transparent cursor theme, so the OS cursor never shows,
  * records every group with wf-recorder (video plus the PipeWire monitor audio),
  * drives the game with wtype keystrokes along the keyboard path of every menu screen, tab, submenu and modal,
  * takes a grim still per screen,
  * builds labelled 3 column multi page contact sheets (the screen name is drawn on each tile),
  * transcodes each recording to H.264 and AAC with faststart and verifies it with ffprobe and volumedetect,
  * writes report.json with the full matrix, the status of each shot, the media checks and the wall time.

The matrix is data. Each entry is a shot (a screen the keys reach) or an absent entry (a screen the build has no way to
reach, with the reason and the source files that prove it). Every key path below was read from code/ui/screens and the
menu action handlers under code/game/src/MENU, and each scene names those files in its source list.

Keyboard map (the factory binds of code/input/in_keymap.c): Up, Down, Left and Right move, Return confirms,
BackSpace goes back, Escape pauses a match, grave opens the console. Each scene starts a fresh game process with
g_skipIntro 1, so it starts on the Main Menu with its first row focused. Main Menu rows: Trials 0, Arcade Mode 1,
Player Stats 2, Options 3, Quit Game 4. Real AI comes from +demo only. The scenario runner is never used.

Usage
  capture_every_menu.py --list                      print the whole menu matrix as JSON, no display needed
  capture_every_menu.py --list --only options       print one group of it
  capture_every_menu.py --sha S --bin B --rom R     run every group
  capture_every_menu.py --sha S --bin B --rom R --only trials --only demos
"""
import argparse
import glob
import json
import os
import shutil
import signal
import struct
import subprocess
import sys
import time

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))

KEY_GAP = 0.75      # seconds after a key press (menu whoosh and transitions)
SETTLE = 1.4        # seconds a screen settles before its still
LAUNCH_WAIT = 7.0   # seconds from process start to the Main Menu with g_skipIntro 1
TILE_W, TILE_H = 640, 360
COLS, ROWS = 3, 3   # three columns, three rows per page, as many pages as the tiles need
FONT_PATTERN = "sans:bold"

DOWN, UP, LEFT, RIGHT = "Down", "Up", "Left", "Right"
OK, BACK, PAUSE, CONSOLE_KEY = "Return", "BackSpace", "Escape", "grave"

GROUPS = ["boot", "trials", "arcade", "create", "options", "ingame", "demos"]
GROUP_TITLES = {
    "boot": "First run, boot and Main Menu",
    "trials": "Trials, Controller Pak and Player Stats",
    "arcade": "Arcade Mode Multiplayer, Quickmatch and the Rumble Pak notice",
    "create": "Create Match for 1 to 4 players and the game modes",
    "options": "Every Options category and tab",
    "ingame": "TAB console, Pause Menu, Pause Options and Match Results",
    "demos": "Real AI with +demo",
}

# Source files that prove each path, relative to the repository root.
SRC_TITLE = ["code/ui/screens/title_screens.c", "code/game/src/MENU/TITLE/MENU_TITLEACTION.c"]
SRC_TRIALS = ["code/ui/screens/trials_screens.c", "code/game/src/MENU/LEVEL/TRIALS/TRIALS_ACTION.c"]
SRC_PAK = ["code/ui/screens/pak_screens.c", "code/ui/screens/pak_model.c", "code/ui/screens/pak_pages.h"]
SRC_MATCH = ["code/ui/screens/match_screens.c", "code/game/src/FRONTEND/MATCH/MATCH.c"]
SRC_SELECT = ["code/ui/screens/select_screens.c", "code/game/src/MENU/SELECTION/SELECT_ACTION.c"]
SRC_OPTIONS = ["code/ui/screens/options_rows.c", "code/ui/screens/options_screens.c", "code/game/src/MENU/OPTIONS/OPTIONS.c"]
SRC_PLAYERS = ["code/ui/screens/players_screens.c", "code/game/src/MENU/PLAYER/PLAYER_ACTION.c"]
SRC_PAUSE = ["code/ui/screens/pause_screens.c", "code/ui/screens/pause_ids.h", "code/game/src/MENU/SETTINGS/SETTINGS_ACTION.c"]
SRC_CONSOLE = ["code/qcommon/com_matchcmd.c", "code/qcommon/com_matchspec.c"]
SRC_KINDS = ["code/client/cl_quick_match.h", "code/client/cl_quick_match.c"]
SRC_DEMO = ["code/qcommon/com_matchspec.h", "code/sys/sys_options.c"]
SRC_PREPACK = ["code/sys/sys_prepack.c", "code/sys/sys_options.c"]
SRC_RESULTS = ["code/ui/screens/results_screens.c"]
SRC_EXPANSIONS = ["code/ui/screens/expansions_screen.c"]


# A step is a tuple:
#   ("keys", [names], gap)   wtype -k per name, gap seconds after each
#   ("type", text)           wtype the text as typed characters
#   ("shot", slug, label)    settle, then grim. The label is drawn on the contact sheet tile.
#   ("absent", slug, label, reason)  a screen this build cannot reach: no keys, the reason is in the report
#   ("wait", seconds)
#   ("console_open",), ("console_line", text), ("console_close",)   the in game console
def k(*names, gap=KEY_GAP):
    return ("keys", list(names), gap)


def typed(text):
    return ("type", text)


def shot(slug, label):
    return ("shot", slug, label)


def absent(slug, label, reason):
    return ("absent", slug, label, reason)


def wait(seconds):
    return ("wait", seconds)


def console_open():
    return ("console_open",)


def console_line(text):
    return ("console_line", text)


def console_close():
    return ("console_close",)


def downs(n):
    return [DOWN] * n


def down_steps(n):
    """n Down presses as one step, or no step at all for zero."""
    return [k(*downs(n))] if n > 0 else []


class Scene:
    """One fresh game process and the steps it takes.

    boot: no g_skipIntro, the boot screens play. first_run: a fresh user folder and the cartridge dump, so the first
    run extraction screen shows. extra: more game command line words. fresh_card: a new Controller Pak file for this
    scene. The Controller Pak is off unless fresh_card is set.
    """

    def __init__(self, group, name, steps, source, boot=False, first_run=False, fresh_card=False, cpak_off=False):
        self.group, self.name, self.steps, self.source = group, name, steps, list(source)
        self.boot, self.first_run, self.fresh_card, self.cpak_off = boot, first_run, fresh_card, cpak_off

    def shots(self):
        return [(s[1], s[2]) for s in self.steps if s[0] == "shot"]

    def absents(self):
        return [(s[1], s[2], s[3]) for s in self.steps if s[0] == "absent"]


ARCADE = [k(DOWN), k(OK)]                    # Main Menu row 1, Arcade Mode: Multiplayer (20018)
CREATE_MATCH = ARCADE + [k(DOWN), k(OK)]     # Multiplayer rows: Quickmatch 0, Create Match 1, Back 2
QUICKMATCH = ARCADE + [k(OK)]
OPTIONS_ROOT = [k(*downs(3)), k(OK)]         # Main Menu row 3. Rows: Video 0, Sound 1, Player 2, Game 3, Cheats 4,
TAB_STRIP = [k(UP)]                          # Expansions 5, Back 6. A tabbed page focuses its first row, Up is the strip.
START_QUICKMATCH_1P = QUICKMATCH + [k(OK, gap=2.0), k(OK, gap=9.0)]  # count screen, 1 Player, Rumble Pak notice, play

NO_ROUTE_HUB = ("no UI_ScreenOpen call site opens screen 5 or 20031 (the Player settings hub), and the Options page "
                "row PLAYER OPTIONS opens screen 20004, the sliders page, so this page has no way in")


def build_scenes():
    scenes = []

    # 1. First run, boot, Main Menu
    scenes.append(Scene("boot", "first_run", first_run=True, source=SRC_PREPACK, steps=[
        wait(0.8), shot("firstrun_01_start", "First Run: Prepack extraction (start)"),
        wait(2.5), shot("firstrun_02_progress", "First Run: Prepack extraction (progress)"),
    ]))
    main_rows = [("trials", "Trials"), ("arcade", "Arcade Mode"), ("stats", "Player Stats"), ("options", "Options"),
                 ("quit", "Quit Game")]
    main_steps = [
        wait(3.0), shot("boot_01_legal", "Boot: Legal"),
        wait(16.8), shot("boot_02_expak", "Boot: 3D Expansion Pak"),
        wait(6.0), shot("boot_03_acclaim", "Boot: Acclaim Iguana"),
        wait(9.5), shot("boot_04_title", "Title: Press Any Button"),
        wait(1.2), k(OK, gap=3.0),
    ]
    for i, (slug, label) in enumerate(main_rows):
        main_steps += ([k(DOWN)] if i else []) + [shot(f"main_{i}_{slug}", f"Main Menu: {label} highlighted")]
    scenes.append(Scene("boot", "boot_title_main", boot=True, source=SRC_TITLE, steps=main_steps))

    # 2. Trials, Controller Pak, Player Stats
    scenes.append(Scene("trials", "trials_root", source=SRC_TRIALS, steps=[
        k(OK), shot("trials_root", "Trials root"),
        k(DOWN), shot("trials_two_player_row", "Trials root: 2 Player Trials highlighted"),
        k(OK), shot("trials_two_player_notice", "Trials: 2 Player needs two controllers notice"),
    ]))
    scenes.append(Scene("trials", "pak_no_card", cpak_off=True, source=SRC_PAK + SRC_TRIALS, steps=[
        k(OK), k(OK, gap=2.0), shot("pak_slots", "Controller Pak Slots (screen 19)"),
        k(OK), shot("pak_no_players", "Controller Pak: no players, Create Player and Import Player"),
        k(DOWN), shot("pak_import_player", "Controller Pak: Import Player highlighted"),
        k(UP), k(OK), shot("pak_create_no_card", "Controller Pak: Create Player with no card"),
    ]))
    scenes.append(Scene("trials", "pak_new_card", fresh_card=True, source=SRC_PAK + SRC_TRIALS, steps=[
        k(OK), k(OK, gap=2.0), k(OK), shot("pak_card_no_players", "Controller Pak: empty card, Create Player"),
        k(OK, gap=1.5), shot("pak_profiles", "Controller Pak: player profiles"),
        k(OK), shot("pak_name_keyboard", "Create Player: naming keyboard"),
        typed("MO"), shot("pak_name_typed", "Create Player: naming keyboard with a name"),
        k(OK, gap=1.5), shot("pak_name_saved", "Create Player: name saved to the card"),
    ]))
    scenes.append(Scene("trials", "play_without_saving", cpak_off=True, source=SRC_PAK + SRC_TRIALS + SRC_SELECT, steps=[
        k(OK), k(OK, gap=2.0), k(BACK, gap=2.0), shot("trials_play_no_save", "Trials: Play Without Saving"),
        wait(2.5), shot("trials_roster_one", "Trials Character Select"),
        k(OK, gap=2.5), shot("trials_catalog", "Trial Catalog"),
    ]))
    scenes.append(Scene("trials", "player_stats", source=SRC_TITLE, steps=[
        k(*downs(2)), k(OK), shot("player_stats", "Badges and Player Stats (screen 16)"),
    ]))

    # 3. Arcade Mode Multiplayer, Quickmatch, Rumble Pak
    scenes.append(Scene("arcade", "arcade_root", source=SRC_MATCH, steps=ARCADE + [
        shot("arcade_multiplayer", "Arcade Mode: Multiplayer (Quickmatch and Create Match)"),
    ]))
    for n in range(1, 5):
        scenes.append(Scene("arcade", f"quickmatch_{n}p", source=SRC_MATCH + SRC_PAUSE, steps=QUICKMATCH + down_steps(n - 1) + [
            shot(f"quickmatch_{n}p_count", f"Quickmatch: {n} Player{'s' if n > 1 else ''} highlighted"),
            k(OK, gap=2.0), shot(f"quickmatch_{n}p_notice", f"Rumble Pak Screen 25: Quickmatch {n}P match notice"),
        ]))

    # 4. Create Match, game modes
    for n in range(1, 5):
        scenes.append(Scene("create", f"create_match_{n}p", source=SRC_MATCH + SRC_SELECT, steps=CREATE_MATCH + down_steps(n - 1) + [
            shot(f"create_{n}p_count", f"Create Match: {n} Player{'s' if n > 1 else ''} highlighted"),
            k(OK, gap=2.5), shot(f"create_{n}p_character", f"Create Match {n}P: Character Select"),
            k(OK, gap=2.5), shot(f"create_{n}p_weapon", f"Create Match {n}P: Weapon Select"),
            k(OK, gap=2.5), shot(f"create_{n}p_arena", f"Create Match {n}P: Arena Select"),
            k(OK, gap=2.5), shot(f"create_{n}p_setup", f"Create Match {n}P: Match Setup"),
        ]))
    scenes.append(Scene("create", "mode_bloodlust", source=SRC_CONSOLE, steps=[
        console_open(), console_line("mode bloodlust"), console_line("players 2"), console_line("map hopeless"),
        shot("mode_bloodlust", "Game Mode: Bloodlust (match notice)"),
    ]))
    scenes.append(Scene("create", "mode_fragtag", source=SRC_CONSOLE, steps=[
        console_open(), console_line("mode fragtag"), console_line("players 2"), console_line("map hopeless"),
        shot("mode_fragtag", "Game Mode: Frag Tag (match notice)"),
    ]))
    scenes.append(Scene("create", "mode_absent", source=SRC_CONSOLE + SRC_KINDS + SRC_SELECT + SRC_MATCH, steps=[
        absent("mode_team_bloodlust", "Game Mode: Team Bloodlust",
               "the mode command takes fragtag and bloodlust only (Com_MatchModeFind), and Team Blood Lust is a random "
               "Quickmatch preset kind with no selector in any menu"),
        absent("mode_capture_the_monkey", "Game Mode: Capture the Monkey",
               "no Capture the Monkey mode exists in the code: the Quickmatch kinds are Capture the Flag, Frag Tag, "
               "Blood Lust and Team Blood Lust (cl_quick_match.h) and the mode command takes two of them"),
        absent("create_handicap", "Create Match: Handicap option",
               "no screen under code/ui/screens has a handicap row: Match Setup (21) holds Start and Back only"),
        absent("create_bot_options", "Create Match: Bot options (Alternate player setup, screen 12)",
               "screen 12 is only ever closed in SELECT_ACTION.c: no UI_ScreenOpen call site opens it"),
    ]))

    # 5. Options
    scenes.append(Scene("options", "opt_root", source=SRC_OPTIONS, steps=OPTIONS_ROOT + [
        shot("options_root", "Options root"),
    ]))
    scenes.append(Scene("options", "opt_video", source=SRC_OPTIONS, steps=OPTIONS_ROOT + [k(OK)] + [
        shot("video_display", "Options Video: Display tab"),
    ] + TAB_STRIP + [k(RIGHT), shot("video_graphics", "Options Video: Graphics tab"),
                     k(RIGHT), shot("video_interface", "Options Video: Interface tab"),
                     absent("video_advanced", "Options Video: Advanced tab",
                            "Video has three tabs, Display, Graphics and Interface. Advanced video (20007) has no link "
                            "row and no UI_ScreenOpen call site in the options menus")]))
    scenes.append(Scene("options", "opt_audio", source=SRC_OPTIONS, steps=OPTIONS_ROOT + [
        k(DOWN), k(OK), shot("audio_volume", "Options Audio: Volume"),
        k(*downs(2)), k(OK), shot("audio_output", "Options Audio: Output"),
    ]))
    scenes.append(Scene("options", "opt_controls", source=SRC_OPTIONS + SRC_PLAYERS, steps=OPTIONS_ROOT + [
        k(*downs(2)), k(OK), shot("controls_player_options", "Options Controls: Player Options"),
        absent("controls_select_players", "Options Controls: Select Players", NO_ROUTE_HUB),
        absent("controls_menu_bindings", "Options Controls: Menu Bindings", NO_ROUTE_HUB),
    ] + [absent(f"controls_input_devices_p{p}", f"Options Controls: Input Devices P{p}", NO_ROUTE_HUB)
         for p in range(1, 5)]))
    scenes.append(Scene("options", "opt_game", source=SRC_OPTIONS, steps=OPTIONS_ROOT + [
        k(*downs(3)), k(OK), shot("game_match", "Options Game: Match tab"),
    ] + TAB_STRIP + [k(RIGHT), shot("game_content", "Options Game: Content tab (General)"),
                     k(RIGHT), shot("game_n64", "Options Game: N64 tab")]))
    scenes.append(Scene("options", "opt_cheats", source=SRC_OPTIONS, steps=OPTIONS_ROOT + [
        k(*downs(4)), k(OK), shot("cheats", "Options: Cheats"),
        k(*downs(6)), k(OK), shot("credits", "Options: Credits (Cheats page row 6)"),
    ]))
    scenes.append(Scene("options", "opt_expansions", source=SRC_OPTIONS + SRC_EXPANSIONS, steps=OPTIONS_ROOT + [
        k(*downs(5)), k(OK), shot("expansions", "Options: Expansions"),
    ]))

    # 6. In game: TAB console, Pause Menu, Pause Options, Quit confirmation, Match Results
    scenes.append(Scene("ingame", "match_console_pause", source=SRC_PAUSE + SRC_CONSOLE, steps=START_QUICKMATCH_1P + [
        shot("quickmatch_in_play", "Quickmatch: match in play"),
        console_open(), console_line("help"), shot("console_help", "TAB console: help output"),
        console_line("help map"), shot("console_help_map", "TAB console: help map"),
        console_close(),
        k(PAUSE, gap=1.5), shot("pause_menu", "Pause Menu"),
        k(DOWN), k(OK, gap=2.0), shot("pause_options_sound", "Pause Options: Sound tab"),
        k(RIGHT), shot("pause_options_controls", "Pause Options: Controls tab"),
        k(RIGHT), shot("pause_options_game", "Pause Options: Game tab"),
        k(RIGHT), shot("pause_options_video", "Pause Options: Video tab"),
        k(BACK, gap=1.5), k(DOWN, DOWN), k(OK, gap=1.5), shot("pause_skip_confirm", "Pause: Skip Map confirmation"),
        k(BACK, gap=1.0), k(DOWN), k(OK, gap=1.5), shot("pause_quit_confirm", "Pause: Quit confirmation"),
    ]))
    scenes.append(Scene("ingame", "match_game_bindings", source=SRC_PAUSE + SRC_PLAYERS, steps=START_QUICKMATCH_1P + [
        k(PAUSE, gap=1.5), k(DOWN), k(OK, gap=2.0), k(RIGHT), k(DOWN), k(OK, gap=2.0),
        k(UP, UP), shot("bindings_p1", "Game Bindings: Player 1"),
        k(RIGHT), shot("bindings_p2", "Game Bindings: Player 2"),
        k(RIGHT), shot("bindings_p3", "Game Bindings: Player 3"),
        k(RIGHT), shot("bindings_p4", "Game Bindings: Player 4"),
        k(DOWN), k(RIGHT), shot("bindings_combat", "Game Bindings: Combat page"),
        k(RIGHT), shot("bindings_camera", "Game Bindings: Camera page"),
    ]))
    scenes.append(Scene("ingame", "match_results", source=SRC_CONSOLE + SRC_RESULTS, steps=[
        console_open(), console_line("mode fragtag"), console_line("players 2"), console_line("timelimit 1"),
        console_line("map hopeless"), k(OK, gap=2.0), wait(72.0), shot("match_results", "Match Results (top)"),
        k(DOWN), shot("match_results_down", "Match Results (scrolled)"),
    ]))
    return scenes


SCENES = build_scenes()

# 7. Real AI with +demo PLAYERS CAMERAS, never the cartridge runner. The bots are 2 to 4 and the cameras 1 to the bots
# (COM_MATCH_BOTS_MAX is the four seats), so 8 8 is a combination the build refuses and is listed as absent.
DEMOS = [(4, 1), (2, 2), (4, 4)]
DEMO_REFUSED = [(8, 8)]
DEMO_REFUSAL = ("+demo takes 2 to 4 bots and 1 to bots cameras (COM_MATCH_BOTS_MIN and COM_MATCH_BOTS_MAX in "
                "code/qcommon/com_matchspec.h), the four seats of the cartridge")
DEMO_SHOTS = [("01_start", 5.5, "start"), ("02_mid", 5.0, "mid"), ("03_action", 5.0, "action")]


def demo_slug(players, cams):
    return f"demo_{players}p_{cams}cam"


def inventory(only=None):
    """The whole menu matrix: groups, scenes, shots and absent entries, with the totals."""
    groups = {}
    for sc in SCENES:
        if only and sc.group not in only:
            continue
        entries = [{"slug": s, "label": lab, "status": "shot"} for s, lab in sc.shots()]
        entries += [{"slug": s, "label": lab, "status": "absent", "reason": why} for s, lab, why in sc.absents()]
        groups.setdefault(sc.group, []).append({"scene": sc.name, "source": sc.source, "entries": entries})
    if not only or "demos" in only:
        scenes = []
        for p, c in DEMOS:
            scenes.append({"scene": demo_slug(p, c), "source": SRC_DEMO, "entries": [
                {"slug": f"{demo_slug(p, c)}_{n}", "label": f"Demo {p} players {c} cameras: {w}", "status": "shot"}
                for n, _t, w in DEMO_SHOTS]})
        for p, c in DEMO_REFUSED:
            scenes.append({"scene": demo_slug(p, c), "source": SRC_DEMO, "entries": [
                {"slug": demo_slug(p, c), "label": f"Demo {p} players {c} cameras", "status": "absent",
                 "reason": DEMO_REFUSAL}]})
        groups["demos"] = scenes
    totals = {"groups": len(groups), "scenes": 0, "shots": 0, "absent": 0, "combinations": 0}
    for scenes in groups.values():
        for sc in scenes:
            totals["scenes"] += 1
            for e in sc["entries"]:
                totals["shots" if e["status"] == "shot" else "absent"] += 1
                totals["combinations"] += 1
    return {"groups": groups, "totals": totals}


# Plumbing
def run(cmd, env=None, check=True, timeout=120):
    return subprocess.run(cmd, env=env, check=check, timeout=timeout, capture_output=True, text=True)


def stop_proc(proc, sig=signal.SIGTERM, wait_s=5):
    try:
        proc.send_signal(sig)
    except ProcessLookupError:
        return
    try:
        proc.wait(timeout=wait_s)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait()


def wait_for_new_wayland(runtime_dir, existing, timeout=10.0):
    deadline = time.time() + timeout
    while time.time() < deadline:
        cur = set(glob.glob(os.path.join(runtime_dir, "wayland-*")))
        new_socks = [p for p in sorted(cur - existing) if not p.endswith(".lock")]
        if new_socks:
            return os.path.basename(new_socks[0])
        time.sleep(0.1)
    raise RuntimeError("labwc did not create a new wayland socket")


def get_audio_source(env):
    res = run(["pactl", "list", "short", "sources"], env=env, check=False)
    for line in res.stdout.splitlines():
        parts = line.split("\t")
        if len(parts) >= 2 and "monitor" in parts[1]:
            return parts[1]
    raise RuntimeError("no PipeWire monitor source: the recordings would carry no audio")


CURSOR_NAMES = ["default", "arrow", "pointer", "hand1", "hand2", "text", "xterm", "watch", "wait", "crosshair", "fleur",
                "grabbing", "grab", "move", "all-scroll", "not-allowed", "left_ptr_watch", "ibeam", "context-menu",
                "sb_h_double_arrow", "sb_v_double_arrow"]


def write_blank_cursor_theme(root):
    """A cursor theme whose every cursor is one fully transparent pixel, so the OS cursor never shows."""
    cur_dir = os.path.join(root, "icons", "blank", "cursors")
    os.makedirs(cur_dir, exist_ok=True)
    chunk = struct.pack("<IIIIIIIII", 36, 0xFFFD0002, 1, 1, 1, 1, 0, 0, 0) + struct.pack("<I", 0)
    header = struct.pack("<4sIII", b"Xcur", 16, 0x10000, 1) + struct.pack("<III", 0xFFFD0002, 1, 28)
    with open(os.path.join(cur_dir, "left_ptr"), "wb") as f:
        f.write(header + chunk)
    for name in CURSOR_NAMES:
        dest = os.path.join(cur_dir, name)
        if not os.path.lexists(dest):
            os.symlink("left_ptr", dest)
    with open(os.path.join(root, "icons", "blank", "index.theme"), "w") as f:
        f.write("[Icon Theme]\nName=blank\nComment=transparent cursors\n")
    return os.path.join(root, "icons")


def font_file():
    res = run(["fc-match", "-f", "%{file}", FONT_PATTERN], check=False)
    path = res.stdout.strip()
    if not path or not os.path.exists(path):
        raise RuntimeError("no sans font file found through fc-match, drawtext cannot label tiles")
    return path


def key(env, name):
    run(["wtype", "-k", name], env=env, check=False, timeout=10)


def type_text(env, text):
    run(["wtype", "--", text], env=env, check=False, timeout=10)


def grim(env, out_png):
    run(["grim", out_png], env=env, check=False, timeout=15)


# Contact sheets: labelled tiles, 3 columns, multi page
def label_tile(png, label, out_png, font, work):
    txt = os.path.join(work, os.path.basename(out_png) + ".txt")
    with open(txt, "w") as f:
        f.write(label)
    vf = (f"scale={TILE_W}:{TILE_H}:force_original_aspect_ratio=decrease,pad={TILE_W}:{TILE_H}:(ow-iw)/2:(oh-ih)/2:black,"
          f"drawtext=fontfile={font}:textfile={txt}:fontcolor=white:fontsize=20:box=1:boxcolor=black@0.75:boxborderw=6:x=8:y=8")
    run(["ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-i", png, "-vf", vf, "-frames:v", "1", out_png],
        check=True, timeout=60)
    return out_png


def make_sheets(tiles, prefix, font, work):
    """tiles: list of (png, label). Writes prefix_pNN.png pages of COLS x ROWS tiles. Returns the page paths."""
    labelled = []
    for i, (png, label) in enumerate(tiles):
        if not os.path.exists(png):
            raise RuntimeError(f"tile image missing: {png}")
        labelled.append(label_tile(png, label, os.path.join(work, f"tile_{os.path.basename(prefix)}_{i:03d}.png"), font, work))
    per_page = COLS * ROWS
    pages = []
    for p in range(0, len(labelled), per_page):
        chunk = labelled[p:p + per_page]
        out = f"{prefix}_p{p // per_page + 1:02d}.png"
        page_size = f"{COLS * TILE_W}:{ROWS * TILE_H}"
        if len(chunk) == 1:
            run(["ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-i", chunk[0],
                 "-vf", f"pad={page_size}:0:0:black", "-frames:v", "1", out], check=True, timeout=60)
        else:
            inputs = []
            for c in chunk:
                inputs += ["-i", c]
            layout = "|".join(f"{(i % COLS) * TILE_W}_{(i // COLS) * TILE_H}" for i in range(len(chunk)))
            fc = ("".join(f"[{i}:v]" for i in range(len(chunk))) +
                  f"xstack=inputs={len(chunk)}:layout={layout}:fill=black,pad={page_size}:0:0:black[o]")
            run(["ffmpeg", "-y", "-hide_banner", "-loglevel", "error", *inputs, "-filter_complex", fc, "-map", "[o]",
                 "-frames:v", "1", out], check=True, timeout=90)
        pages.append(out)
    return pages


# Video: transcode and verify
def transcode_faststart(mkv_path, mp4_path):
    run(["ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-i", mkv_path,
         "-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-pix_fmt", "yuv420p",
         "-c:a", "aac", "-b:a", "192k", "-ar", "48000", "-ac", "2", "-movflags", "+faststart", mp4_path],
        check=True, timeout=600)
    os.remove(mkv_path)


def moov_before_mdat(path):
    """True when the moov atom precedes mdat (faststart), read from the top level atoms."""
    with open(path, "rb") as f:
        pos = 0
        size_total = os.fstat(f.fileno()).st_size
        while pos + 8 <= size_total:
            f.seek(pos)
            size, kind = struct.unpack(">I4s", f.read(8))
            if size == 1:
                size = struct.unpack(">Q", f.read(8))[0]
            if kind == b"moov":
                return True
            if kind == b"mdat" or size < 8:
                return False
            pos += size
    return False


def probe_media(path):
    res = run(["ffprobe", "-v", "error", "-show_entries", "stream=codec_type,codec_name,width,height,r_frame_rate,sample_rate,channels",
               "-show_entries", "format=duration,size", "-of", "json", path], check=False)
    info = json.loads(res.stdout) if res.stdout.strip() else {}
    vol = run(["ffmpeg", "-hide_banner", "-i", path, "-af", "volumedetect", "-vn", "-f", "null", "-"], check=False)
    mean_db = max_db = None
    for line in vol.stderr.splitlines():
        if "mean_volume:" in line:
            mean_db = line.split("mean_volume:")[-1].strip()
        if "max_volume:" in line:
            max_db = line.split("max_volume:")[-1].strip()
    codecs = {s.get("codec_type"): s.get("codec_name") for s in info.get("streams", [])}
    checks = {"h264": codecs.get("video") == "h264", "aac": codecs.get("audio") == "aac",
              "faststart": moov_before_mdat(path), "volumedetect": mean_db is not None,
              "has_sound": mean_db is not None and not mean_db.startswith("-91")}
    return {"path": path, "ffprobe": info, "mean_volume": mean_db, "max_volume": max_db, "checks": checks,
            "verified": all(checks.values())}


class Session:
    def __init__(self, args):
        self.args = args
        self.out = args.out
        self.work = args.work
        self.font = None
        self.labwc = None
        self.env = None
        self.audio_src = None
        self.bin_dir = os.path.join(self.work, "bin")
        self.user_dir = os.path.join(self.work, "user")
        self.first_run_dir = os.path.join(self.work, "user_first_run")
        self.bin_env = None

    def start_compositor(self):
        os.makedirs(self.work, exist_ok=True)
        self.font = font_file()
        runtime_dir = os.environ.get("XDG_RUNTIME_DIR", f"/run/user/{os.getuid()}")
        existing = set(glob.glob(os.path.join(runtime_dir, "wayland-*")))
        icons = write_blank_cursor_theme(self.work)
        cfg = os.path.join(self.work, "labwc-cfg")
        os.makedirs(cfg, exist_ok=True)
        with open(os.path.join(cfg, "rc.xml"), "w") as f:
            f.write('<?xml version="1.0"?>\n<labwc_config>\n</labwc_config>\n')
        lenv = os.environ.copy()
        lenv.update({"XDG_RUNTIME_DIR": runtime_dir, "WLR_BACKENDS": "headless", "WLR_LIBINPUT_NO_DEVICES": "1",
                     "WLR_HEADLESS_OUTPUTS": "1", "XCURSOR_PATH": icons, "XCURSOR_THEME": "blank", "XCURSOR_SIZE": "1"})
        if self.args.render_node:
            lenv["WLR_RENDER_DRM_DEVICE"] = self.args.render_node
        self.labwc = subprocess.Popen(["labwc", "-C", cfg], env=lenv, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        wl = wait_for_new_wayland(runtime_dir, existing)
        env = os.environ.copy()
        env.update({"XDG_RUNTIME_DIR": runtime_dir, "WAYLAND_DISPLAY": wl, "SDL_VIDEODRIVER": "wayland",
                    "XCURSOR_PATH": icons, "XCURSOR_THEME": "blank", "XCURSOR_SIZE": "1"})
        env.pop("SDL_AUDIODRIVER", None)
        time.sleep(0.8)
        rr = run(["wlr-randr"], env=env, check=True)
        out_name = next((line.split()[0] for line in rr.stdout.splitlines() if line and not line[0].isspace()), None)
        if not out_name:
            raise RuntimeError("wlr-randr lists no output")
        run(["wlr-randr", "--output", out_name, "--custom-mode", "1920x1080@60Hz"], env=env, check=True)
        time.sleep(0.5)
        self.env = env
        self.audio_src = get_audio_source(env)
        print(f"WAYLAND={wl} OUTPUT={out_name} AUDIO_SRC={self.audio_src} CURSOR=blank", flush=True)

    def stage_game(self):
        shutil.rmtree(self.bin_dir, ignore_errors=True)
        shutil.rmtree(self.user_dir, ignore_errors=True)
        os.makedirs(self.bin_dir)
        os.makedirs(self.user_dir)
        bin_path = os.path.join(self.bin_dir, "monkeywars")
        shutil.copy2(self.args.bin, bin_path)
        os.chmod(bin_path, 0o755)
        idir = self.args.install_dir
        if idir:
            if os.path.exists(os.path.join(idir, "default.cfg")):
                shutil.copy2(os.path.join(idir, "default.cfg"), os.path.join(self.bin_dir, "default.cfg"))
            if os.path.isdir(os.path.join(idir, "lib")):
                shutil.copytree(os.path.join(idir, "lib"), os.path.join(self.bin_dir, "lib"))
        self.bin_env = self.env.copy()
        if os.path.isdir(os.path.join(self.bin_dir, "lib")):
            self.bin_env["LD_LIBRARY_PATH"] = os.path.join(self.bin_dir, "lib")
        pre_log = os.path.join(self.out, f"preextract_{self.args.sha}.log")
        res = subprocess.run([bin_path, "--user-dir", self.user_dir, "--rom", self.args.rom, "--no-dialog", "--extract-only"],
                             cwd=self.bin_dir, env=self.bin_env, capture_output=True, text=True, timeout=300)
        with open(pre_log, "w") as pf:
            pf.write(res.stdout + res.stderr)
        if res.returncode != 0:
            raise RuntimeError(f"the extraction exited {res.returncode}, see {pre_log}")
        print("PREEXTRACT ok", flush=True)

    def launch(self, log_path, scene=None, extra=(), skip_intro=True):
        user = self.user_dir
        argv = [os.path.join(self.bin_dir, "monkeywars"), "--user-dir", user, "--no-dialog"]
        if scene is not None and scene.first_run:
            shutil.rmtree(self.first_run_dir, ignore_errors=True)
            os.makedirs(self.first_run_dir)
            argv[2] = self.first_run_dir
            argv += ["--rom", self.args.rom]
        if scene is not None and scene.cpak_off:
            argv += ["--cpak", "off"]
        if scene is not None and scene.fresh_card:
            card = os.path.join(self.work, f"card_{scene.name}.mpk")
            if os.path.exists(card):
                os.remove(card)
            argv += ["--cpak", card]
        if skip_intro:
            argv += ["+set", "g_skipIntro", "1"]
        argv += list(extra)
        logf = open(log_path, "a")
        proc = subprocess.Popen(argv, cwd=self.bin_dir, env=self.bin_env, stdout=logf, stderr=subprocess.STDOUT)
        return proc, logf

    def start_recorder(self, mkv):
        return subprocess.Popen(["wf-recorder", "-a" + self.audio_src, "-D", "-r", "60", "-c", "libx264", "-p", "preset=veryfast",
                                 "-f", mkv], env=self.env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def finish_video(self, rec, mkv, mp4):
        stop_proc(rec, signal.SIGINT, 10)
        transcode_faststart(mkv, mp4)
        return probe_media(mp4)

    def paths(self, tag):
        out = [os.path.join(self.out, f"{tag}.{e}") for e in ("mkv", "mp4", "log")]
        for p in out:
            if os.path.exists(p):
                os.remove(p)
        return out

    def run_scene(self, scene, shot_dir, log_path):
        record = {"scene": scene.name, "status": "ok", "shots": [], "absent": [], "error": None}
        proc, logf = self.launch(log_path, scene=scene, skip_intro=not (scene.boot or scene.first_run))
        try:
            if not (scene.boot or scene.first_run):
                time.sleep(LAUNCH_WAIT)
            for step in scene.steps:
                kind = step[0]
                if kind == "keys":
                    for name in step[1]:
                        key(self.env, name)
                        time.sleep(step[2])
                elif kind == "type":
                    type_text(self.env, step[1])
                    time.sleep(0.6)
                elif kind == "wait":
                    time.sleep(step[1])
                elif kind == "console_open":
                    key(self.env, CONSOLE_KEY)
                    time.sleep(0.5)
                elif kind == "console_line":
                    type_text(self.env, step[1])
                    key(self.env, OK)
                    time.sleep(1.0)
                elif kind == "console_close":
                    key(self.env, CONSOLE_KEY)
                    time.sleep(0.5)
                elif kind == "absent":
                    record["absent"].append({"slug": step[1], "label": step[2], "reason": step[3]})
                elif kind == "shot":
                    time.sleep(SETTLE)
                    path = os.path.join(shot_dir, f"{step[1]}.png")
                    grim(self.env, path)
                    record["shots"].append({"slug": step[1], "label": step[2], "path": path, "captured": os.path.exists(path)})
                if proc.poll() is not None:
                    raise RuntimeError(f"game exited with {proc.returncode} during scene {scene.name}")
        except Exception as exc:  # isolate: one scene never blocks the rest
            record["status"] = "error"
            record["error"] = str(exc)
        finally:
            stop_proc(proc, signal.SIGTERM, 4)
            logf.close()
            time.sleep(0.4)
        return record

    def run_group(self, group):
        shot_dir = os.path.join(self.out, "shots")
        os.makedirs(shot_dir, exist_ok=True)
        mkv, mp4, log = self.paths(f"menus_{group}_{self.args.sha}")
        rec = self.start_recorder(mkv)
        time.sleep(0.6)
        scenes = []
        try:
            for sc in [s for s in SCENES if s.group == group]:
                scenes.append(self.run_scene(sc, shot_dir, log))
        finally:
            media = self.finish_video(rec, mkv, mp4)
        tiles = [(s["path"], s["label"]) for sc in scenes for s in sc["shots"] if s["captured"]]
        sheets = make_sheets(tiles, os.path.join(self.out, f"sheet_{group}_{self.args.sha}"), self.font, self.work)
        return {"group": group, "scenes": scenes, "media": media, "sheets": sheets, "log": log, "tiles": tiles}

    def run_demos(self):
        shot_dir = os.path.join(self.out, "shots")
        os.makedirs(shot_dir, exist_ok=True)
        results, tiles = [], []
        for players, cams in DEMOS:
            slug = demo_slug(players, cams)
            mkv, mp4, log = self.paths(f"menus_{slug}_{self.args.sha}")
            rec = self.start_recorder(mkv)
            time.sleep(0.6)
            shots, error = [], None
            proc, logf = self.launch(log, extra=["+demo", str(players), str(cams)])
            try:
                for n, delay, what in DEMO_SHOTS:
                    time.sleep(delay)
                    path = os.path.join(shot_dir, f"{slug}_{n}.png")
                    grim(self.env, path)
                    label = f"Demo {players} players {cams} cameras: {what}"
                    shots.append({"slug": f"{slug}_{n}", "label": label, "path": path, "captured": os.path.exists(path)})
                    tiles.append((path, label))
                time.sleep(1.5)
                if proc.poll() is not None:
                    error = f"game exited with {proc.returncode}"
            finally:
                stop_proc(proc, signal.SIGTERM, 4)
                logf.close()
                time.sleep(0.4)
                media = self.finish_video(rec, mkv, mp4)
            results.append({"scene": slug, "players": players, "cameras": cams, "shots": shots, "media": media,
                            "log": log, "error": error})
        sheets = make_sheets(tiles, os.path.join(self.out, f"sheet_demos_{self.args.sha}"), self.font, self.work)
        return {"group": "demos", "scenes": results, "sheets": sheets, "tiles": tiles}

    def stop(self):
        if self.labwc:
            stop_proc(self.labwc, signal.SIGTERM, 5)


def collect_failures(results):
    failures = []
    for g, r in results.items():
        for sc in r["scenes"]:
            if sc.get("status") == "error" or sc.get("error"):
                failures.append(f"{g}/{sc['scene']}: {sc.get('error')}")
            for s in sc.get("shots", []):
                if not s["captured"]:
                    failures.append(f"{g}/{sc['scene']}/{s['slug']}: no still")
        medias = [r["media"]] if r.get("media") else [sc["media"] for sc in r["scenes"]]
        for m in medias:
            if not m["verified"]:
                failures.append(f"{g}: media {m['path']} failed verification {m['checks']}")
    return failures


def parse_args(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--list", action="store_true", help="print the menu matrix as JSON and exit")
    ap.add_argument("--sha", help="build sha, names the output directory and files")
    ap.add_argument("--bin", help="the monkeywars binary to run")
    ap.add_argument("--rom", help="the cartridge dump the game installs on its first run")
    ap.add_argument("--out", help="output directory, default ./menu-captures-<sha>")
    ap.add_argument("--work", help="scratch directory, default <out>/work")
    ap.add_argument("--render-node", help="DRM render node for the compositor, default the one wlroots picks")
    ap.add_argument("--install-dir", help="a game install folder whose default.cfg and lib are staged beside the binary")
    ap.add_argument("--only", choices=GROUPS, action="append", help="run only this group, repeatable")
    return ap, ap.parse_args(argv)


def main(argv=None):
    ap, args = parse_args(argv)
    if args.list:
        print(json.dumps(inventory(args.only), indent=2))
        return 0
    for need in ("sha", "bin", "rom"):
        if not getattr(args, need):
            ap.error(f"--{need} is required to capture")
    for need in (args.bin, args.rom):
        if not os.path.exists(need):
            print(f"missing input {need}", file=sys.stderr)
            return 2
    args.out = os.path.abspath(args.out or f"menu-captures-{args.sha}")
    args.work = os.path.abspath(args.work or os.path.join(args.out, "work"))
    os.makedirs(args.out, exist_ok=True)

    t0 = time.time()
    sess = Session(args)
    results, all_tiles, all_sheets = {}, [], []
    try:
        sess.start_compositor()
        sess.stage_game()
        for g in args.only or GROUPS:
            results[g] = sess.run_demos() if g == "demos" else sess.run_group(g)
            all_tiles += results[g]["tiles"]
            print(f"{g}: done", flush=True)
        all_sheets = make_sheets(all_tiles, os.path.join(args.out, f"sheet_all_{args.sha}"), sess.font, sess.work)
    finally:
        sess.stop()

    failures = collect_failures(results)
    report = {"sha": args.sha, "out": args.out, "wall_seconds": round(time.time() - t0, 1),
              "matrix": inventory(args.only),
              "groups": {g: {kk: vv for kk, vv in r.items() if kk != "tiles"} for g, r in results.items()},
              "sheet_all": all_sheets, "failures": failures, "ok": not failures}
    with open(os.path.join(args.out, "report.json"), "w") as f:
        json.dump(report, f, indent=2)
    print("ALL_DONE" if not failures else f"DONE_WITH_{len(failures)}_FAILURES", flush=True)
    return 0 if not failures else 1


if __name__ == "__main__":
    sys.exit(main())
