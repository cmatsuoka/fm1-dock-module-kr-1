#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build KR-1 and run it in fm1-emu's fm1-live.

  scripts/run-emu.py [-i | --interactive] [--play] [--keys SCRIPT] [--ms N]
                     [--out DIR] [--fwsc PKG] [--flash FILE] [--no-build]
                     [--force-deploy | --no-deploy]

Without --interactive it runs headless (--shot/--bench) and writes the
screen, audio and log to --out. With --interactive it opens fm1-live's
window and audio and you play the panel with the mouse, keyboard or MIDI.

The first run deploys build/modules/kr-1.dock into the emulator flash over
the DIN jack and keeps the flash; later runs boot that flash directly. A
rebuild whose .dock changed is deployed again. The deploy script is handed
to fm1-live through FM1_BENCH_KEYS=@FILE, so a .dock past Linux's 128 KiB
per-environment-string limit still installs (tools/dock.py emu --deploy
would fail with E2BIG).

Output (as tools/dock.py emu): DIR/panel.png, DIR/screen.png (when the
panel has a screen), DIR/audio.wav, DIR/ram.bin and DIR/log.txt.

Environment:
  FM1_DOCK   fm1-dock checkout (default: ../fm1-dock)
  FM1_LIVE   fm1-live binary (default: ../fm1-emu/target/release/fm1-live,
             then ~/work/fm1-emu/target/release/fm1-live)
  JIELI_TOOLCHAIN, KRYPTON_SOURCE   passed to build.sh
"""
from __future__ import annotations

import argparse
import hashlib
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build"


def fm1_dock() -> Path:
    p = Path(os.environ.get("FM1_DOCK", ROOT.parent / "fm1-dock"))
    if not (p / "tools" / "dock.py").exists():
        raise SystemExit(f"no fm1-dock checkout at {p} (set FM1_DOCK)")
    return p


def fm1_live() -> Path:
    env = os.environ.get("FM1_LIVE")
    if env:
        p = Path(env)
    else:
        for p in (ROOT.parent / "fm1-emu" / "target" / "release" / "fm1-live",
                  Path.home() / "work" / "fm1-emu" / "target" / "release" / "fm1-live"):
            if p.exists():
                break
    if not p.exists():
        raise SystemExit(f"no fm1-live at {p} (build fm1-emu: cargo build --release -p fm1-live, "
                         "or set FM1_LIVE)")
    return p


def default_fwsc(dock: Path) -> Path:
    built = dock / "build" / "fm1-dock.fwsc"
    if built.exists():
        return built
    docs = sorted((dock / "docs").glob("fm1-dock-*.fwsc"))
    if docs:
        return docs[-1]
    raise SystemExit(f"no fm1-dock package in {dock} (build fm1-dock or pass --fwsc)")


def build() -> Path:
    env = dict(os.environ)
    if "JIELI_TOOLCHAIN" not in env:
        for p in (Path("/opt/jieli"), Path.home() / ".jieli" / "toolchain"):
            if (p / "pi32v2" / "bin" / "clang").exists():
                env["JIELI_TOOLCHAIN"] = str(p)
                break
    r = subprocess.run([str(ROOT / "build.sh")], cwd=ROOT, env=env)
    if r.returncode:
        raise SystemExit("build.sh failed")
    module = fm1_dock() / "build" / "modules" / "kr-1.dock"
    if not module.exists():
        raise SystemExit(f"no module after the build at {module}")
    return module


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    h.update(path.read_bytes())
    return h.hexdigest()


def deploy(dock: Path, live: Path, fwsc: Path, flash: Path, module: Path) -> None:
    sys.path.insert(0, str(dock / "tools"))
    import dock as dockmod  # noqa: E402
    import hbdeploy  # noqa: E402

    entries, done = hbdeploy.din_script(module.read_bytes(), 1000)
    with tempfile.TemporaryDirectory() as wd:
        (Path(wd) / "work").mkdir()
        script = Path(wd) / "keys.txt"
        script.write_text(",".join(entries))
        ram = Path(wd) / "ram.bin"
        env = dict(os.environ, FM1_BENCH_KEYS="@" + str(script),
                   FM1_DUMPRAM=str(ram))
        # the deploy starts the module and ~2 s later fm1-dock saves the new
        # selection; run past that so the next boot comes up in KR-1
        ms = int(done) + 3500
        print(f"deploy {module.name} into {flash} (COMMIT by {done:.0f} ms)",
              flush=True)
        r = subprocess.run([str(live), "--fwsc", str(fwsc), "--shot", str(ms),
                            "--flash", str(flash)], cwd=wd, capture_output=True,
                           text=True, env=env)
        log = dockmod.read_log(ram.read_bytes()) if ram.exists() else ""
        if r.returncode or "deploy: done" not in log:
            sys.stderr.write(r.stdout + r.stderr + log)
            raise SystemExit("deploy failed")
    flash.with_suffix(flash.suffix + ".kr1-sha256").write_text(sha256(module) + "\n")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--fwsc", type=Path, help="fm1-dock package (default: build/, then docs/)")
    ap.add_argument("--flash", type=Path, default=BUILD / "emu-kr1-flash.bin",
                    help="the emulator flash kept between runs")
    ap.add_argument("--ms", type=int, default=4000, help="run length after the boot, ms")
    ap.add_argument("--out", type=Path, default=BUILD / "emu-kr1")
    ap.add_argument("--keys", default="", help="fm1-live FM1_BENCH_KEYS script (buttons, encoders, MIDI)")
    ap.add_argument("-i", "--interactive", action="store_true",
                    help="open fm1-live's window and audio instead of a headless run")
    ap.add_argument("--play", action="store_true", help="press PLAY shortly after the boot (headless)")
    ap.add_argument("--no-build", action="store_true", help="use the existing build/modules/kr-1.dock")
    ap.add_argument("--force-deploy", action="store_true", help="deploy even if the flash has this module")
    ap.add_argument("--no-deploy", action="store_true", help="never deploy (boot the existing flash)")
    a = ap.parse_args()

    dock = fm1_dock()
    live = fm1_live()
    fwsc = (a.fwsc or default_fwsc(dock)).resolve()
    flash = a.flash.resolve()
    flash.parent.mkdir(parents=True, exist_ok=True)
    a.out.mkdir(parents=True, exist_ok=True)

    if a.no_build:
        module = dock / "build" / "modules" / "kr-1.dock"
        if not module.exists():
            raise SystemExit(f"no module at {module} (build it, or drop --no-build)")
    else:
        module = build()
    stamp = flash.with_suffix(flash.suffix + ".kr1-sha256")
    want = sha256(module)
    stale = not flash.exists() or not stamp.exists() or stamp.read_text().strip() != want
    if a.force_deploy:
        stale = True
    if a.no_deploy:
        stale = False
    if stale:
        deploy(dock, live, fwsc, flash, module)
    else:
        print(f"{flash} already has this {module.name}")

    if a.interactive:
        env = dict(os.environ)
        env.pop("FM1_BENCH_KEYS", None)
        r = subprocess.run([str(live), "--fwsc", str(fwsc), "--flash", str(flash)],
                           env=env)
        raise SystemExit(r.returncode)

    keys = [k for k in (a.keys or "").split(",") if k]
    if a.play:
        keys.insert(0, "1200:12")
    cmd = [sys.executable, str(dock / "tools" / "dock.py"), "emu",
           "--fwsc", str(fwsc), "--flash", str(flash),
           "--ms", str(a.ms), "--out", str(a.out)]
    if keys:
        cmd += ["--keys", ",".join(keys)]
    r = subprocess.run(cmd, env=dict(os.environ, FM1_LIVE=str(live)))
    raise SystemExit(r.returncode)


if __name__ == "__main__":
    main()
