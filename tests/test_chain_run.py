"""NEXUSWAVE-NODE-IP-MPX - the chain runner (tools/mpx_chain.cpp) on files and the loopback, and the reading of its monitor.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

The program is the one ctest builds in build/tests; without it (before a build, or on Windows) those tests are skipped.
"""
import json
import math
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PROGRAM = ROOT / "build" / "tests" / "mpx_chain"
sys.path.insert(0, str(ROOT / "deploy"))
import install_chain  # noqa: E402
sys.path.insert(0, str(ROOT / "tests"))
import schema_check  # noqa: E402

CONTRACT = ROOT / "tests" / "contract" / "nexuswave-server.openapi.json"


def packet(head, body):
    length, left = bytearray(), len(body)
    while True:
        left, byte = left // 128, left % 128
        length.append(byte | (0x80 if left else 0))
        if not left:
            return bytes([head]) + bytes(length) + body


def text(value):
    data = value.encode()
    return len(data).to_bytes(2, "big") + data


class Broker(threading.Thread):
    """A double of a broker for one client: it accepts it, gives it one order and keeps what it publishes."""

    def __init__(self, settings):
        super().__init__(daemon=True)
        self.settings, self.connect, self.subscribed, self.published = settings, b"", "", []
        self.server = socket.socket()
        self.server.bind(("127.0.0.1", 0))
        self.server.listen(1)
        self.port = self.server.getsockname()[1]

    def run(self):
        self.server.settimeout(60)
        with self.server:
            connection, _ = self.server.accept()
        with connection:
            self.talk(connection)

    def talk(self, connection):
        connection.settimeout(60)
        data = b""
        while True:
            try:
                more = connection.recv(4096)
            except OSError:
                return
            if not more:
                return
            data += more
            while len(data) >= 2:
                length, at, shift = 0, 1, 0
                while at < len(data):
                    length |= (data[at] & 0x7F) << shift
                    shift += 7
                    at += 1
                    if not data[at - 1] & 0x80:
                        break
                if len(data) < at + length:
                    break
                head, body, data = data[0], data[at:at + length], data[at + length:]
                self.take(connection, head, body)

    def take(self, connection, head, body):
        if head >> 4 == 1:
            self.connect = body
            connection.sendall(packet(0x20, bytes([0, 0])))
        elif head >> 4 == 8:
            self.subscribed = body[4:-1].decode()
            connection.sendall(packet(0x90, body[:2] + bytes([1])))
            now = int(time.time() * 1000)
            order = {"schema_version": "0.0.1", "msg_type": "node.command", "msg_id": "o1", "timestamp_ms": now,
                     "source": "nexuswave-server", "destination": "ip-mpx-sim",
                     "payload": {"request_id": "o1", "name": "rds.apply", "expires_ms": now + 30000,
                                 "arguments": {"settings": self.settings}}}
            connection.sendall(packet(0x32, text(self.subscribed) + bytes([0, 7]) + json.dumps(order).encode()))
        elif head >> 4 == 3:
            size = int.from_bytes(body[:2], "big")
            topic, rest = body[2:2 + size].decode(), body[2 + size:]
            if head & 6:
                connection.sendall(packet(0x40, rest[:2]))
                rest = rest[2:]
            self.published.append((topic, json.loads(rest)))


def amplitude(samples, hz):
    real = sum(value * math.cos(2 * math.pi * hz * index / 192000) for index, value in enumerate(samples))
    imaginary = sum(value * math.sin(2 * math.pi * hz * index / 192000) for index, value in enumerate(samples))
    return 2 * math.hypot(real, imaginary) / len(samples)


class InstallerTest(unittest.TestCase):
    def test_a_good_reading_is_recognised(self):
        line = ('{"schema_version":"0.0.1","source":"mpx-monitor-sim","payload":{"metrics":'
                '{"deviation_khz":40.8,"pilot_percent":9.0,"rds_percent":2.6}}}')
        self.assertTrue(install_chain.readings_are_good(["noise", line]))
        self.assertFalse(install_chain.readings_are_good([line.replace("9.0", "0.0")]))
        self.assertFalse(install_chain.readings_are_good([line.replace("mpx-monitor-sim", "mpx-monitor")]))

    def test_the_service_never_starts_by_itself(self):
        source = (ROOT / "deploy" / "install_chain.py").read_text(encoding="utf-8")
        self.assertNotIn("[Install]", install_chain.SERVICE_TEXT)
        self.assertNotIn('"enable", "-q", SERVICE', source)

    def test_the_server_is_linked_only_when_it_has_no_broker(self):
        empty = "PORT=1\nNEXUSWAVE_MQTT_URL=\nNEXUSWAVE_MQTT_USERNAME=\nNEXUSWAVE_MQTT_PASSWORD_FILE=\n"
        linked = install_chain.server_settings_with_link(empty)
        self.assertIn("NEXUSWAVE_MQTT_URL=mqtt://127.0.0.1:18885\n", linked)
        self.assertEqual(install_chain.server_settings_with_link(linked), linked)
        self.assertEqual(linked.count("NEXUSWAVE_MQTT_URL="), 1)
        undone = install_chain.server_settings_without_link(linked)
        self.assertIn("PORT=1\n", undone)
        self.assertIn("NEXUSWAVE_MQTT_URL=\n", undone)
        other = "NEXUSWAVE_MQTT_URL=mqtts://broker.example:8883\n"
        with self.assertRaises(ValueError):
            install_chain.server_settings_with_link(other)
        self.assertEqual(install_chain.server_settings_without_link(other), other)

    def test_the_link_written_by_an_earlier_version_is_moved_and_taken_away(self):
        earlier = ("NEXUSWAVE_MQTT_URL=mqtt://127.0.0.1:18883\nNEXUSWAVE_MQTT_USERNAME=nexuswave-server\n"
                   "NEXUSWAVE_MQTT_PASSWORD_FILE=/opt/nexuswave/etc/mqtt.password\n")
        self.assertIn("NEXUSWAVE_MQTT_URL=mqtt://127.0.0.1:18885\n", install_chain.server_settings_with_link(earlier))
        self.assertIn("NEXUSWAVE_MQTT_URL=\n", install_chain.server_settings_without_link(earlier))
        # The same address with another account is the broker of other software: left as it is.
        foreign = earlier.replace("nexuswave-server", "armor")
        with self.assertRaises(ValueError):
            install_chain.server_settings_with_link(foreign)
        self.assertEqual(install_chain.server_settings_without_link(foreign), foreign)

    def test_a_port_held_by_another_program_is_seen(self):
        with socket.socket() as held:
            held.bind(("127.0.0.1", 0))
            held.listen()
            self.assertFalse(install_chain.port_is_free(held.getsockname()[1]))

    def test_nothing_is_switched_on_as_it_is_delivered(self):
        settings = (ROOT / "config" / "chain_run.conf").read_text(encoding="utf-8").splitlines()
        self.assertIn("output = off", settings)
        self.assertIn("device = off", settings)
        network = (ROOT / "config" / "audio_input.conf").read_text(encoding="utf-8").splitlines()
        self.assertIn("udp_listen = off", network)


@unittest.skipUnless(PROGRAM.is_file(), "mpx_chain is not built")
class ChainRunTest(unittest.TestCase):
    def run_chain(self, *settings, **options):
        command = [str(PROGRAM)]
        for setting in settings:
            command += ["--set", setting]
        return subprocess.run(command, cwd=ROOT, capture_output=True, timeout=120, check=False, **options)

    def test_a_wav_file_becomes_a_composite_with_a_pilot(self):
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "in.wav"
            target = Path(folder) / "out.f32"
            with wave.open(str(source), "wb") as audio:
                audio.setnchannels(2)
                audio.setsampwidth(2)
                audio.setframerate(44100)
                frames = (int(12000 * math.sin(2 * math.pi * 1000 * n / 44100)) for n in range(22050))
                audio.writeframes(b"".join(struct.pack("<hh", value, value) for value in frames))
            done = self.run_chain("input=wav", f"file={source}", f"output={target}", "seconds=5")
            self.assertEqual(done.returncode, 0, done.stderr)
            self.assertIn(b"SIMULATED", done.stderr)
            data = target.read_bytes()
            samples = struct.unpack(f"<{len(data) // 4}f", data)
            # Half a second of audio, then the end of the file.
            self.assertAlmostEqual(len(samples) / 192000, 0.5, delta=0.02)
            middle = samples[38400:57600]
            self.assertAlmostEqual(amplitude(middle, 19000), 0.09, delta=0.003)
            self.assertGreater(amplitude(middle, 1000), 0.1)
            self.assertLessEqual(max(abs(value) for value in samples), 1.0)

    def test_without_an_output_nothing_is_written(self):
        done = self.run_chain("seconds=1")
        self.assertEqual((done.returncode, done.stdout), (0, b""), done.stderr)

    @unittest.skipUnless(sys.platform.startswith("linux"), "the link is for Linux")
    def test_the_order_of_studio_reaches_the_modulator_and_is_kept(self):
        settings = "nexuswave-rds=1\npi=C201\nps=EDITADA\nradiotext=Texto editado en Studio\n"
        broker = Broker(settings)
        broker.start()
        with tempfile.TemporaryDirectory() as folder:
            link, password, kept = Path(folder) / "link.conf", Path(folder) / "password", Path(folder) / "rds.conf"
            link.write_text(f"node_id = ip-mpx-sim\nport = {broker.port}\nuser = ip-mpx-sim\n", encoding="utf-8")
            password.write_text("made-up-for-this-test\n", encoding="utf-8")
            command = [str(PROGRAM), "--link", str(link), "--link-password-file", str(password), "--rds-file", str(kept),
                       "--set", "seconds=4", "--set", "report_s=4"]
            done = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=120, check=False)
            self.assertEqual(done.returncode, 0, done.stderr)
            self.assertIn("RDS settings in use (at start): pi=E123 ps=\"NEXUSSIM\"", done.stderr)
            self.assertIn("(order rds.apply): pi=C201 ps=\"EDITADA\" radiotext=\"Texto editado en Studio\"", done.stderr)
            self.assertEqual(kept.read_text(encoding="utf-8"), settings)
            self.assertIn(b"ip-mpx-sim", broker.connect)
            # The password ends the packet: without the end of line of its file.
            self.assertTrue(broker.connect.endswith(text("made-up-for-this-test")), broker.connect)
            self.assertEqual(broker.subscribed, "nexuswave/ip-mpx-sim/node/command")
            results = [message["result"] for topic, message in broker.published if topic.endswith("/command/result")]
            self.assertEqual(results, ["ack", "done"])
            kinds = {message.get("msg_type") for _, message in broker.published}
            self.assertLessEqual({"node.capabilities.report", "state.heartbeat", "node.health.report"}, kinds)
            # The status of the chain with its level meters, marked as simulated; no telemetry.
            self.assertFalse([topic for topic, _ in broker.published if "/audio/" in topic])
            chain = [message for topic, message in broker.published if topic == "nexuswave/ip-mpx-sim/chain"]
            self.assertGreaterEqual(len(chain), 3)
            document = json.loads(CONTRACT.read_text(encoding="utf-8"))
            for message in chain:
                self.assertEqual(schema_check.errors(document, {"$ref": "#/components/schemas/ChainNode"}, message), [])
                self.assertIs(message["simulated"], True)
            last = chain[-1]["meters"]
            # The tone: 0.5 on the left and 0.3 on the right.
            self.assertAlmostEqual(last["input"]["left"]["peak_dbfs"], -6.02, delta=0.1)
            self.assertAlmostEqual(last["input"]["right"]["peak_dbfs"], -10.46, delta=0.1)
            self.assertIs(last["input"]["silence"], False)
            self.assertAlmostEqual(last["mpx"]["pilot_percent"], 9.0, delta=0.4)
            self.assertGreater(last["mpx"]["rds_percent"], 1.5)
            self.assertIn("input=L -6.0 R -10.5 dBFS", done.stderr)

            again = subprocess.run([str(PROGRAM), "--rds-file", str(kept), "--set", "seconds=1"], cwd=ROOT,
                                   capture_output=True, text=True, timeout=120, check=False)
            self.assertIn("(at start): pi=C201 ps=\"EDITADA\"", again.stderr)

    def test_what_is_not_accepted_is_refused(self):
        for settings in (["output=x.f32"], ["processor=loud"], ["unknown=1"], ["input=pcm", "file="], ["rds_pi=zz"], ["rds_clock=maybe"],
                         ["device=hw:0;reboot", "seconds=1"]):
            self.assertEqual(self.run_chain(*settings).returncode, 2, settings)

    def test_rtp_on_the_loopback_reaches_the_chain(self):
        chain = subprocess.Popen([str(PROGRAM), "--set", "input=rtp", "--set", "seconds=3", "--set", "report_s=3"],
                                 cwd=ROOT, stderr=subprocess.PIPE, text=True)
        time.sleep(0.5)
        subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "send_rtp.py"), "127.0.0.1", "5004", "1.5"],
                       capture_output=True, timeout=60, check=True)
        _, messages = chain.communicate(timeout=60)
        self.assertEqual(chain.returncode, 0, messages)
        self.assertRegex(messages, r"rtp_packets=1[0-9]{2} rtp_lost=0")


if __name__ == "__main__":
    unittest.main()
