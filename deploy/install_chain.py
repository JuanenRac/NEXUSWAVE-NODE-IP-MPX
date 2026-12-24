#!/usr/bin/env python3
"""NEXUSWAVE-NODE-IP-MPX - builds and installs the simulated MPX chain, with NEXUSWAVE-NODE-MONITOR measuring it.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

    python3 deploy/install_chain.py              # prints what it would do, changes nothing
    sudo python3 deploy/install_chain.py --apply # build, try, install (or update) and start
    sudo python3 deploy/install_chain.py --check # is it running and measuring?
    sudo python3 deploy/install_chain.py --remove --apply

It installs the service nexuswave-chain. As installed it sends the composite nowhere but to the monitor: no sound device,
no network port, no transmitter. Everything it reports is computed by a program and marked as simulated.
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MONITOR = "https://github.com/JuanenRac/NEXUSWAVE-NODE-MONITOR.git"
PREFIX = Path("/opt/nexuswave-chain")
UNIT = Path("/etc/systemd/system/nexuswave-chain.service")
SERVICE = "nexuswave-chain"

RUN = """#!/bin/sh
# Written by deploy/install_chain.py. Settings: config/chain_run.conf and config/audio_input.conf.
cd /opt/nexuswave-chain || exit 1
bin/mpx_chain --config config/chain_run.conf --rtp-config config/audio_input.conf --set output=- |
    bin/mpx_monitor --file - --rate 192000 --config config --every 10 --start-ms "$(date +%s)000" --simulated
"""

SERVICE_TEXT = """[Unit]
Description=NEXUSWAVE simulated MPX chain and monitor (no transmitter)

[Service]
ExecStart=/opt/nexuswave-chain/bin/run.sh
DynamicUser=yes
SupplementaryGroups=audio
NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes
PrivateTmp=yes
Nice=5
Restart=on-failure
RestartSec=5

[Install]
WantedBy=multi-user.target
"""


def say(text: str) -> None:
    print(f"[nexuswave-chain] {text}", flush=True)


def readings_are_good(lines: list[str]) -> bool:
    """True when a message of the monitor shows the pilot of the composite and a deviation within limits."""
    for line in lines:
        start = line.find('{"schema_version"')
        if start < 0:
            continue
        try:
            message = json.loads(line[start:])
            metrics = message["payload"]["metrics"]
        except (ValueError, KeyError, TypeError):
            continue
        if (message.get("source") == "mpx-monitor-sim" and 8.0 <= metrics.get("pilot_percent", 0) <= 10.0
                and 0.0 < metrics.get("deviation_khz", 0) <= 75.0 and metrics.get("rds_percent", 0) > 1.0):
            return True
    return False


def compile_program(source: Path, target: Path, extra: list[str]) -> None:
    say(f"compiling {source.name} (a minute or two on a compute module)")
    subprocess.run(["g++", "-std=c++17", "-O2", *extra, str(source), "-o", str(target)], check=True)


def build(work: Path, monitor: Path | None) -> tuple[Path, Path]:
    """Compiles both programs into work/bin and returns that folder and the monitor repository."""
    if monitor is None:
        monitor = work / "monitor"
        subprocess.run(["git", "clone", "-q", "--depth", "1", MONITOR, str(monitor)], check=True)
    programs = work / "bin"
    programs.mkdir()
    compile_program(ROOT / "tools" / "mpx_chain.cpp", programs / "mpx_chain", ["-pthread"])
    compile_program(monitor / "tools" / "mpx_monitor.cpp", programs / "mpx_monitor", [])
    return programs, monitor


def try_chain(programs: Path, monitor: Path) -> bool:
    """Eight seconds of the simulated chain into the monitor, before anything is installed."""
    say("trying the chain for 8 seconds, simulated")
    chain = subprocess.Popen([str(programs / "mpx_chain"), "--config", str(ROOT / "config" / "chain_run.conf"),
                              "--set", "output=-", "--set", "seconds=8"], stdout=subprocess.PIPE)
    measured = subprocess.run([str(programs / "mpx_monitor"), "--file", "-", "--rate", "192000", "--config",
                               str(monitor / "config"), "--simulated"],
                              stdin=chain.stdout, capture_output=True, text=True, timeout=300, check=False)
    chain.stdout.close()
    lines = measured.stdout.splitlines()
    for line in lines[-1:] + measured.stderr.splitlines()[-3:]:
        say(line)
    return chain.wait(timeout=60) == 0 and measured.returncode == 0 and readings_are_good(lines)


def install(programs: Path, monitor: Path) -> None:
    for folder in ("bin", "config", "tools"):
        (PREFIX / folder).mkdir(parents=True, exist_ok=True)
    for name in ("mpx_chain", "mpx_monitor"):
        shutil.copy2(programs / name, PREFIX / "bin" / (name + ".new"))
        os.replace(PREFIX / "bin" / (name + ".new"), PREFIX / "bin" / name)
    (PREFIX / "bin" / "run.sh").write_text(RUN, encoding="utf-8", newline="\n")
    (PREFIX / "bin" / "run.sh").chmod(0o755)
    shutil.copy2(ROOT / "tools" / "send_rtp.py", PREFIX / "tools" / "send_rtp.py")
    for source in (ROOT / "config" / "chain_run.conf", ROOT / "config" / "audio_input.conf"):
        target = PREFIX / "config" / source.name
        if target.exists():
            say(f"kept the settings of {target}")
        else:
            shutil.copy2(source, target)
    for name in ("thresholds.conf", "broadcast.conf"):
        shutil.copy2(monitor / "config" / name, PREFIX / "config" / name)
    for path in [PREFIX, *PREFIX.rglob("*")]:
        path.chmod(0o755 if path.is_dir() or path.parent.name == "bin" else 0o644)
    UNIT.write_text(SERVICE_TEXT, encoding="utf-8", newline="\n")
    subprocess.run(["systemctl", "daemon-reload"], check=True)
    subprocess.run(["systemctl", "enable", "-q", SERVICE], check=True)
    subprocess.run(["systemctl", "restart", SERVICE], check=True)


def check(wait_s: int = 60) -> bool:
    """Waits for a good reading in the journal of the running service."""
    since = subprocess.run(["systemctl", "show", "-p", "ActiveEnterTimestamp", "--value", SERVICE],
                           capture_output=True, text=True, check=False).stdout.strip()
    deadline = time.monotonic() + wait_s
    good = False
    while True:
        active = subprocess.run(["systemctl", "is-active", "-q", SERVICE], check=False).returncode == 0
        command = ["journalctl", "-u", SERVICE, "-o", "cat", "--no-pager", "-n", "40"]
        if since:
            command += ["--since", " ".join(since.split()[1:3])]
        lines = subprocess.run(command, capture_output=True, text=True, check=False).stdout.splitlines()
        good = active and readings_are_good(lines)
        if good or not active or time.monotonic() > deadline:
            break
        time.sleep(3)
    say("service active and measuring (SIMULATED)" if good else
        "no good reading: sudo journalctl -u nexuswave-chain -n 50 --no-pager")
    say(f"CHECK={'PASS' if good else 'FAIL'}")
    return good


def main(arguments: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--apply", action="store_true", help="do it; without it nothing is changed")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--remove", action="store_true", help="stop and remove the service; the files stay")
    parser.add_argument("--monitor", type=Path, help="a copy of NEXUSWAVE-NODE-MONITOR instead of downloading it")
    options = parser.parse_args(arguments)
    if options.check:
        return 0 if check() else 1
    if not options.apply:
        say("plan (nothing is changed without --apply):")
        if options.remove:
            say(f"stop and disable {SERVICE} and remove {UNIT}; {PREFIX} stays")
        else:
            say("compile the chain and NEXUSWAVE-NODE-MONITOR with g++ and try them for 8 seconds, simulated")
            say(f"install them in {PREFIX}, keeping the settings already there")
            say(f"write {UNIT}, enable it and start it; no sound device, no network port, no transmitter")
        return 0
    if os.name != "posix" or os.geteuid() != 0:
        say("run it with sudo on Linux")
        return 2
    if options.remove:
        subprocess.run(["systemctl", "disable", "--now", "-q", SERVICE], check=False)
        UNIT.unlink(missing_ok=True)
        subprocess.run(["systemctl", "daemon-reload"], check=True)
        say(f"service removed; {PREFIX} stays")
        return 0
    missing = [name for name in ("g++", "git", "systemctl") if shutil.which(name) is None]
    if missing:
        say(f"missing: {', '.join(missing)} (sudo apt install g++ git)")
        return 2
    with tempfile.TemporaryDirectory() as temporary:
        programs, monitor = build(Path(temporary), options.monitor)
        if not try_chain(programs, monitor):
            say("the trial failed: nothing was installed")
            say("CHECK=FAIL")
            return 1
        install(programs, monitor)
    return 0 if check() else 1


if __name__ == "__main__":
    sys.exit(main())
