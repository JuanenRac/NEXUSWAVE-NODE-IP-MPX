# NEXUSWAVE-NODE-IP-MPX - every reading and simulation the node gives the web panel has a name in the eight languages.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class PanelNames(unittest.TestCase):
    def test_every_reading_and_simulation_has_a_name(self):
        app = (ROOT / "core" / "ip_mpx_link_app.hpp").read_text(encoding="utf-8")
        script = (ROOT / "components" / "nexuswave_platform" / "panel.js").read_text(encoding="utf-8")
        texts = json.loads("{" + script.split("const TEXTS = {", 1)[1].split("\n};", 1)[0] + "}")
        shown = app.split("bool panel_view", 1)[1].split("std::vector<NodeAlarm> alarms")[0]
        names = set(re.findall(r'\{"([a-z_]+)",', shown)) | {"path_a", "path_b"}
        self.assertGreater(len(names), 10)
        modes = re.search(r'sim_modes\(\) override \{ return \{([^}]*)\}', app).group(1)
        wanted = ["n_" + n for n in names] + ["m_" + m for m in re.findall(r'"([a-z_]+)"', modes)]
        for language, table in texts.items():
            self.assertEqual([k for k in sorted(wanted) if k not in table], [], language)


if __name__ == "__main__":
    unittest.main()
