#!/usr/bin/env python3
"""NEXUSWAVE-NODE-IP-MPX - builds and installs the simulated MPX chain, with NEXUSWAVE-NODE-MONITOR measuring it.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

    python3 deploy/install_chain.py              # prints what it would do, changes nothing
    sudo python3 deploy/install_chain.py --apply # build, try and install (or update); it is left stopped
    sudo python3 deploy/install_chain.py --check # installed and able to run? if it is running, is it measuring?
    sudo python3 deploy/install_chain.py --link-studio --apply    # take the RDS settings edited in NEXUSWAVE-STUDIO
    sudo python3 deploy/install_chain.py --unlink-studio --apply
    sudo python3 deploy/install_chain.py --remove --apply

It installs the service nexuswave-chain. It never starts by itself: not on installation and not when the computer starts.
Start it with `sudo systemctl start nexuswave-chain` and stop it with `sudo systemctl stop nexuswave-chain`. As installed
it sends the composite nowhere but to the monitor: no sound device, no network port, no transmitter. Everything it reports
is computed by a program and marked as simulated.

--link-studio needs mosquitto and a NEXUSWAVE-SERVER installed on the same computer. It runs a broker of its own, on the
loopback only, with one account for the server and one for the chain, and writes the MQTT settings of the server when it
has none. It does not touch any other broker.
"""
from __future__ import annotations

import argparse
import json
import os
import secrets
import shutil
import socket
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
DROP_IN = Path("/etc/systemd/system/nexuswave-chain.service.d/link.conf")
ETC = Path("/etc/nexuswave-chain")
BROKER = "nexuswave-broker"
BROKER_UNIT = Path("/etc/systemd/system/nexuswave-broker.service")
# A port of its own: 1883, 8883 and 18883 are used by brokers of other software that may share the computer.
BROKER_PORT = 18885
BROKER_URL = f"mqtt://127.0.0.1:{BROKER_PORT}"
# The port of an earlier version of this script: what it wrote with it is still recognised as its own.
EARLIER_BROKER_URL = "mqtt://127.0.0.1:18883"
NODE_ID = "ip-mpx-sim"
SERVER_USER = "nexuswave-server"
SERVER_ETC = Path("/opt/nexuswave/etc")
SERVER_SERVICE = "nexuswave-server"

RUN = """#!/bin/sh
# Written by deploy/install_chain.py. Settings: config/chain_run.conf and config/audio_input.conf.
cd /opt/nexuswave-chain || exit 1
link=
if [ -n "$CREDENTIALS_DIRECTORY" ] && [ -f "$CREDENTIALS_DIRECTORY/link_password" ]; then
    link="--link config/link.conf --link-password-file $CREDENTIALS_DIRECTORY/link_password"
fi
# $link is left unquoted on purpose: it holds several arguments, none with a space.
bin/mpx_chain --config config/chain_run.conf --rtp-config config/audio_input.conf \\
    --rds-file "${STATE_DIRECTORY:-/var/lib/nexuswave-chain}/rds.conf" $link --set output=- |
    bin/mpx_monitor --file - --rate 192000 --config config --every 10 --start-ms "$(date +%s)000" --simulated
"""

SERVICE_TEXT = """[Unit]
Description=NEXUSWAVE simulated MPX chain and monitor (no transmitter)

[Service]
ExecStart=/opt/nexuswave-chain/bin/run.sh
DynamicUser=yes
SupplementaryGroups=audio
StateDirectory=nexuswave-chain
NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes
PrivateTmp=yes
Nice=5
Restart=on-failure
RestartSec=5
"""

DROP_IN_TEXT = """# Written by deploy/install_chain.py --link-studio.
[Unit]
Wants=nexuswave-broker.service
After=nexuswave-broker.service

[Service]
LoadCredential=link_password:/etc/nexuswave-chain/link.password
"""

LINK_TEXT = f"""# Written by deploy/install_chain.py --link-studio: how the chain joins the broker of this computer.
node_id = {NODE_ID}
port = {BROKER_PORT}
user = {NODE_ID}
"""

BROKER_CONF = f"""# Written by deploy/install_chain.py --link-studio. Loopback only, accounts required.
listener {BROKER_PORT} 127.0.0.1
allow_anonymous false
password_file /etc/nexuswave-chain/broker.passwd
acl_file /etc/nexuswave-chain/broker.acl
persistence false
"""

BROKER_ACL = f"""user {SERVER_USER}
topic read nexuswave/#
topic write nexuswave/+/node/command/#

user {NODE_ID}
topic readwrite nexuswave/{NODE_ID}/#
"""

BROKER_SERVICE_TEXT = """[Unit]
Description=NEXUSWAVE MQTT broker, on the loopback only

[Service]
ExecStart=/usr/sbin/mosquitto -c /etc/nexuswave-chain/mosquitto.conf
User=mosquitto
NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes
PrivateTmp=yes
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


def try_chain(programs: Path, monitor: Path, settings: Path | None = None) -> bool:
    """Eight seconds of the simulated chain into the monitor, before anything is installed."""
    say("trying the chain for 8 seconds, simulated")
    settings = settings or ROOT / "config" / "chain_run.conf"
    chain = subprocess.Popen([str(programs / "mpx_chain"), "--config", str(settings),
                              "--set", "input=tone", "--set", "output=-", "--set", "device=off", "--set", "seconds=8"],
                             stdout=subprocess.PIPE)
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
    # An earlier version started it with the computer: that is taken back, and a running one is stopped.
    subprocess.run(["systemctl", "disable", "--now", "-q", SERVICE], check=False, capture_output=True)
    subprocess.run(["systemctl", "daemon-reload"], check=True)


def running() -> bool:
    return subprocess.run(["systemctl", "is-active", "-q", SERVICE], check=False).returncode == 0


def check_installed() -> bool:
    """The chain is stopped: what is installed is tried for a few seconds, without starting the service."""
    good = (UNIT.is_file() and (PREFIX / "bin" / "mpx_chain").is_file() and (PREFIX / "bin" / "mpx_monitor").is_file()
            and try_chain(PREFIX / "bin", PREFIX, PREFIX / "config" / "chain_run.conf"))
    say("installed and stopped; start it with: sudo systemctl start nexuswave-chain" if good else
        "not installed, or it does not work: run --apply again")
    say(f"CHECK={'PASS' if good else 'FAIL'}")
    return good


def check(wait_s: int = 60) -> bool:
    """Waits for a good reading in the journal of the running service; a stopped one is tried instead."""
    if not running():
        return check_installed()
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


def ours(present: dict[str, str]) -> bool:
    """True for the MQTT settings an earlier version of --link-studio wrote: its address and its account."""
    return (present.get("NEXUSWAVE_MQTT_URL", "").strip() == EARLIER_BROKER_URL
            and present.get("NEXUSWAVE_MQTT_USERNAME", "").strip() == SERVER_USER)


def port_is_free(port: int) -> bool:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
        probe.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            probe.bind(("127.0.0.1", port))
        except OSError:
            return False
    return True


def server_settings_with_link(text: str) -> str:
    """server.env with the MQTT settings of the broker of this computer. Refuses to replace those of another one."""
    wanted = {"NEXUSWAVE_MQTT_URL": BROKER_URL, "NEXUSWAVE_MQTT_USERNAME": SERVER_USER,
              "NEXUSWAVE_MQTT_PASSWORD_FILE": str(SERVER_ETC.as_posix()) + "/mqtt.password", "NEXUSWAVE_MQTT_CA_FILE": ""}
    lines = text.splitlines()
    present = dict(line.split("=", 1) for line in lines if "=" in line and not line.startswith("#"))
    address = present.get("NEXUSWAVE_MQTT_URL", "").strip()
    if address and address != BROKER_URL and not ours(present):
        raise ValueError("the server is already set to another MQTT broker")
    kept = [line for line in lines if line.split("=", 1)[0] not in wanted]
    return "\n".join(kept + [f"{key}={value}" for key, value in wanted.items()]) + "\n"


def server_settings_without_link(text: str) -> str:
    """server.env with the MQTT settings emptied, only when they are the ones of --link-studio."""
    lines = text.splitlines()
    present = dict(line.split("=", 1) for line in lines if "=" in line and not line.startswith("#"))
    if present.get("NEXUSWAVE_MQTT_URL", "").strip() != BROKER_URL and not ours(present):
        return text
    names = ("NEXUSWAVE_MQTT_URL", "NEXUSWAVE_MQTT_USERNAME", "NEXUSWAVE_MQTT_PASSWORD_FILE", "NEXUSWAVE_MQTT_CA_FILE")
    return "\n".join(line.split("=", 1)[0] + "=" if line.split("=", 1)[0] in names else line for line in lines) + "\n"


def private_file(path: Path, text: str, group: str | None = None) -> None:
    """Writes a file that only root reads, or root and one group."""
    handle = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(handle, "w", encoding="utf-8") as file:
        file.write(text)
    if group is not None:
        shutil.chown(path, "root", group)
        path.chmod(0o640)


def read(path: Path) -> str:
    try:
        return path.read_text(encoding="utf-8")
    except OSError:
        return ""


def link_studio() -> int:
    settings = SERVER_ETC / "server.env"
    missing = [name for name in ("mosquitto", "mosquitto_passwd") if shutil.which(name, path="/usr/sbin:/usr/bin:/bin") is None]
    if missing:
        say(f"missing: {', '.join(missing)} (sudo apt install mosquitto)")
        return 2
    if not settings.is_file():
        say("NEXUSWAVE-SERVER is not installed on this computer: install it first")
        return 2
    if not UNIT.is_file():
        say("the chain is not installed: run --apply first")
        return 2
    before = settings.read_text(encoding="utf-8")
    try:
        after = server_settings_with_link(before)
    except ValueError as refusal:
        say(f"{refusal}: nothing was changed")
        return 1
    # A broker of this script that already listens there is the one being renewed.
    listening = BROKER_UNIT.is_file() and f"listener {BROKER_PORT} " in read(ETC / "mosquitto.conf") and \
        subprocess.run(["systemctl", "is-active", "-q", BROKER], check=False).returncode == 0
    if not listening and not port_is_free(BROKER_PORT):
        say(f"port 127.0.0.1:{BROKER_PORT} is taken by another program: nothing was changed")
        return 1
    ETC.mkdir(parents=True, exist_ok=True)
    ETC.chmod(0o755)
    passwords = {SERVER_USER: secrets.token_urlsafe(24), NODE_ID: secrets.token_urlsafe(24)}
    accounts = ETC / "broker.passwd"
    private_file(accounts, "".join(f"{name}:{value}\n" for name, value in passwords.items()))
    # Hashed in place, so that no password appears on a command line.
    subprocess.run(["mosquitto_passwd", "-U", str(accounts)], check=True)
    shutil.chown(accounts, "root", "mosquitto")
    accounts.chmod(0o640)
    private_file(ETC / "broker.acl", BROKER_ACL, "mosquitto")
    private_file(ETC / "mosquitto.conf", BROKER_CONF, "mosquitto")
    private_file(ETC / "link.password", passwords[NODE_ID] + "\n")
    private_file(SERVER_ETC / "mqtt.password", passwords[SERVER_USER] + "\n", "nexuswave")
    (PREFIX / "config" / "link.conf").write_text(LINK_TEXT, encoding="utf-8", newline="\n")
    (PREFIX / "config" / "link.conf").chmod(0o644)
    BROKER_UNIT.write_text(BROKER_SERVICE_TEXT, encoding="utf-8", newline="\n")
    DROP_IN.parent.mkdir(parents=True, exist_ok=True)
    DROP_IN.write_text(DROP_IN_TEXT, encoding="utf-8", newline="\n")
    subprocess.run(["systemctl", "daemon-reload"], check=True)
    subprocess.run(["systemctl", "enable", "-q", BROKER], check=True)
    subprocess.run(["systemctl", "restart", BROKER], check=True)
    if after != before:
        kept = settings.with_name("server.env.before-chain-link")
        private_file(kept, before)
        settings.write_text(after, encoding="utf-8", newline="\n")  # the owner and the mode stay
    subprocess.run(["systemctl", "restart", SERVER_SERVICE], check=True)
    if running():
        subprocess.run(["systemctl", "restart", SERVICE], check=True)
    time.sleep(3)
    good = all(subprocess.run(["systemctl", "is-active", "-q", name], check=False).returncode == 0
               for name in (BROKER, SERVER_SERVICE))
    say(f"linked: with the chain running, Studio lists the node {NODE_ID}" if good else
        f"sudo journalctl -u {BROKER} -u {SERVER_SERVICE} -n 30 --no-pager")
    say(f"CHECK={'PASS' if good else 'FAIL'}")
    return 0 if good else 1


def unlink_studio() -> int:
    was_running = running()
    settings = SERVER_ETC / "server.env"
    if settings.is_file():
        before = settings.read_text(encoding="utf-8")
        after = server_settings_without_link(before)
        if after != before:
            settings.write_text(after, encoding="utf-8", newline="\n")
            (SERVER_ETC / "mqtt.password").unlink(missing_ok=True)
            subprocess.run(["systemctl", "restart", SERVER_SERVICE], check=False)
    subprocess.run(["systemctl", "disable", "--now", "-q", BROKER], check=False, capture_output=True)
    for path in (BROKER_UNIT, DROP_IN, ETC / "broker.passwd", ETC / "broker.acl", ETC / "mosquitto.conf",
                 ETC / "link.password", PREFIX / "config" / "link.conf"):
        path.unlink(missing_ok=True)
    subprocess.run(["systemctl", "daemon-reload"], check=True)
    if was_running:
        subprocess.run(["systemctl", "restart", SERVICE], check=True)
    say("unlinked from NEXUSWAVE-SERVER")
    return 0


def main(arguments: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--apply", action="store_true", help="do it; without it nothing is changed")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--remove", action="store_true", help="stop and remove the service; the files stay")
    parser.add_argument("--link-studio", action="store_true", help="join the server of this computer through a broker")
    parser.add_argument("--unlink-studio", action="store_true")
    parser.add_argument("--monitor", type=Path, help="a copy of NEXUSWAVE-NODE-MONITOR instead of downloading it")
    options = parser.parse_args(arguments)
    if options.check:
        return 0 if check() else 1
    if not options.apply:
        say("plan (nothing is changed without --apply):")
        if options.link_studio:
            say(f"run a broker of its own on 127.0.0.1:{BROKER_PORT} ({BROKER}), started with the computer")
            say(f"set NEXUSWAVE-SERVER to it (only if it has no MQTT broker) and restart {SERVER_SERVICE}")
            say(f"give the chain its account: it appears as the node {NODE_ID} while it runs")
        elif options.unlink_studio:
            say(f"remove {BROKER}, the accounts and the MQTT settings that --link-studio wrote")
        elif options.remove:
            say(f"stop and disable {SERVICE} and remove {UNIT}; {PREFIX} stays")
        else:
            say("compile the chain and NEXUSWAVE-NODE-MONITOR with g++ and try them for 8 seconds, simulated")
            say(f"install them in {PREFIX}, keeping the settings already there")
            say(f"write {UNIT} and leave it stopped, not started with the computer; no sound device, no network port, "
                "no transmitter")
        return 0
    if os.name != "posix" or os.geteuid() != 0:
        say("run it with sudo on Linux")
        return 2
    if options.link_studio:
        return link_studio()
    if options.unlink_studio:
        return unlink_studio()
    if options.remove:
        if BROKER_UNIT.exists():
            unlink_studio()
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
    say("installed; it is left stopped and does not start with the computer")
    say("start: sudo systemctl start nexuswave-chain    stop: sudo systemctl stop nexuswave-chain")
    say("CHECK=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
