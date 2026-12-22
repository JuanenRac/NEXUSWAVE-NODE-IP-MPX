"""NEXUSWAVE-NODE-IP-MPX - the chain status written by the C++ model follows the contract of the server.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

The contract is a copy of the OpenAPI file of NEXUSWAVE-API kept in tests/contract with its digest. The program
test_chain_status is built with the host tests into build/tests; without it the check against the files it writes is skipped,
except in CI. Simulation on a PC: no node, no network.
"""
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
import schema_check

CONTRACT = ROOT / "tests" / "contract" / "nexuswave-server.openapi.json"
DIGEST = ROOT / "tests" / "contract" / "nexuswave-server.openapi.sha256"
BUILD = ROOT / "build" / "tests"
GOOD = {
    "node_id": "ip-mpx-1", "level_dbfs": -12.5, "clock_drift_ppm": 3.2,
    "rtp": {"received": 100, "lost": 1, "reordered": 2}, "peak_limiter": {"enabled": True, "active": False},
    "rds": {"pi": "C0DE", "ps": "NEXUS"}, "updated_ms": 1700000000000,
}


def document():
    return json.loads(CONTRACT.read_text(encoding="utf-8"))


def chain_node_schema():
    return {"$ref": "#/components/schemas/ChainNode"}


def program():
    for folder in (BUILD, BUILD / "Debug", BUILD / "Release"):
        for name in ("test_chain_status", "test_chain_status.exe"):
            if (folder / name).is_file():
                return folder / name
    return None


class ContractCopyTest(unittest.TestCase):
    def test_copy_matches_its_digest(self):
        data = CONTRACT.read_bytes().replace(b"\r\n", b"\n")
        self.assertEqual(hashlib.sha256(data).hexdigest(), DIGEST.read_text(encoding="ascii").strip())

    def test_copy_matches_the_api_repository_when_it_is_next_to_this_one(self):
        api = ROOT.parent / "NEXUSWAVE-API" / "openapi" / "nexuswave-server.openapi.json"
        if not api.is_file():
            self.skipTest("NEXUSWAVE-API is not next to this repository")
        self.assertEqual(json.loads(api.read_text(encoding="utf-8")), document())

    def test_the_checker_accepts_a_good_node_and_refuses_bad_ones(self):
        doc = document()
        self.assertEqual(schema_check.errors(doc, chain_node_schema(), GOOD), [])
        for change in ({"extra": 1}, {"level_dbfs": 1}, {"node_id": "Bad"}, {"rtp": {"received": 1, "lost": 0}},
                       {"rds": {"pi": "c0de", "ps": ""}}, {"rds": {"pi": "C0DE", "ps": "123456789"}}, {"updated_ms": -1},
                       {"peak_limiter": {"enabled": 1, "active": False}}):
            self.assertTrue(schema_check.errors(doc, chain_node_schema(), {**GOOD, **change}), change)


class ModelMatchesContractTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.program = program()
        if cls.program is None:
            if os.environ.get("CI"):
                raise AssertionError("test_chain_status is not built: the chain status was not checked against the contract")
            raise unittest.SkipTest("test_chain_status is not built")

    def test_every_status_the_model_writes_follows_the_schema(self):
        with tempfile.TemporaryDirectory() as folder:
            done = subprocess.run([str(self.program), folder], capture_output=True, text=True, check=False)
            self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
            files = sorted(Path(folder).glob("*.json"))
            self.assertGreaterEqual(len(files), 3)
            doc = document()
            for path in files:
                value = json.loads(path.read_text(encoding="utf-8"))
                self.assertEqual(schema_check.errors(doc, chain_node_schema(), value), [], path.name)

    def test_the_whole_answer_of_the_server_can_be_built_from_them(self):
        with tempfile.TemporaryDirectory() as folder:
            subprocess.run([str(self.program), folder], capture_output=True, text=True, check=True)
            nodes = [json.loads(path.read_text(encoding="utf-8")) for path in sorted(Path(folder).glob("*.json"))]
        answer = {"simulated": False, "nodes": nodes}
        self.assertEqual(schema_check.errors(document(), {"$ref": "#/components/schemas/ChainStatus"}, answer), [])


if __name__ == "__main__":
    unittest.main()
