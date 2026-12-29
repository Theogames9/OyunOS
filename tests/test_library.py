import importlib.machinery
import importlib.util
import json
import os
import shutil
import sys
import tempfile
import threading
import time
import unittest
import unittest.mock
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.join(ROOT, "kitabxana/oyun-kitabxana")
sys.dont_write_bytecode = True
loader = importlib.machinery.SourceFileLoader("lib", TOOL)
spec = importlib.util.spec_from_loader("lib", loader)
lib = importlib.util.module_from_spec(spec)
loader.exec_module(lib)


class Sandbox(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        t = self.dir = tmp.name
        for name, value in {
                "HOME": t, "GAMES": t + "/games", "CACHE": t + "/cache.json",
                "JOBS": t + "/jobs.json", "STEAM": t + "/steam",
                "HEROIC": t + "/heroic", "PROFILES": t + "/profiles",
                "PLAYSTATION": t + "/ps", "PS1_CORE": t + "/core.so",
                "PS2_CONFIG": t + "/pcsx2", "flatpak_installed": lambda: set(),
                "spawn": lambda cmd, env=None: self.ran.append(cmd)}.items():
            old = getattr(lib, name)
            self.addCleanup(setattr, lib, name, old)
            setattr(lib, name, value)
        self.ran = []

    def write(self, path, text):
        path = os.path.join(self.dir, path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(text)


class Progress(unittest.TestCase):
    def test_aria2(self):
        p = lib.parse_progress("[#20 1.0GiB/1.6GiB(63%) CN:9 SD:3 "
                               "DL:5.5MiB UL:1KiB(2MiB) ETA:1m51s]")
        self.assertEqual((p["pct"], p["eta"]), (63, "1m51s"))
        self.assertAlmostEqual(p["speed"], 5.5 * 1024**2)

    def test_flatpak(self):
        p = lib.parse_progress("Installing 2/4… ██████  50%  12.5 MB/s")
        self.assertEqual(p["pct"], 37)
        self.assertGreater(p["speed"], 1e7)

    def test_noise(self):
        self.assertEqual(lib.parse_progress("Looking for matches…"), {})


class Sources(Sandbox):
    def test_catalog_is_complete(self):
        for g in lib.Library().games().values():
            self.assertEqual(g["status"]["state"], "absent")
            self.assertTrue(g["name"] and g["about"])

    def test_weak_card_gets_only_light_games(self):
        old = lib.optimizer, lib.subprocess.call
        lib.optimizer = lambda: "tune"
        lib.subprocess.call = lambda *a, **k: 1
        try:
            library = lib.Library()
        finally:
            lib.optimizer, lib.subprocess.call = old
        self.assertTrue(library.light)
        self.assertGreater(len(library.catalog), 8)
        self.assertTrue(all(g["light"] for g in library.catalog))

    def test_steam_states_and_history(self):
        acf = ('"AppState"\n{\n\t"appid"\t\t"%s"\n\t"name"\t\t"%s"\n'
               '\t"StateFlags"\t\t"%s"\n\t"BytesToDownload"\t\t"200"\n'
               '\t"BytesDownloaded"\t\t"50"\n}\n')
        for args in (("10", "Done", "4"), ("20", "Loading", "1026"),
                     ("30", "Proton 10", "4")):
            self.write("steam/steamapps/appmanifest_%s.acf" % args[0],
                       acf % args)
        self.write("steam/userdata/1/config/localconfig.vdf",
                   '"U"\n{\n\t"Steam"\n\t{\n\t\t"apps"\n\t\t{\n\t\t\t"40"\n'
                   '\t\t\t{\n\t\t\t\t"99"\t\t"1"\n\t\t\t}\n\t\t}\n\t}\n}\n')
        self.assertEqual(lib.steam_played_ids(), {"40"})
        library = lib.Library()
        library.cache["steam:40"] = {"name": "Owned"}
        g = library.games()
        self.assertEqual(g["steam:10"]["status"], {"state": "installed"})
        self.assertEqual(g["steam:20"]["status"],
                         {"state": "downloading", "pct": 25})
        self.assertNotIn("steam:30", g)
        self.assertEqual(g["steam:40"]["name"], "Owned")

    def test_epic_and_gog(self):
        self.write("heroic/store_cache/legendary_library.json", json.dumps(
            {"library": [{"app_name": "A", "title": "Epic A"},
                         {"app_name": "B", "title": "Epic B"}]}))
        self.write("heroic/legendaryConfig/legendary/installed.json",
                   '{"A": {}}')
        library = lib.Library()
        g = library.games()
        self.assertEqual(g["epic:A"]["status"]["state"], "installed")
        self.assertEqual(g["epic:B"]["status"]["state"], "absent")
        library.act("epic:B", "install")
        self.assertIn("appName=B&runner=legendary", self.ran[0][-1])

    def test_measured_speed_is_shown(self):
        self.write("profiles/steam-570.json", '{"last": {"fps": 58}}')
        self.write("profiles/flathub_org_wesnoth_Wesnoth.json",
                   '{"last": {"fps": 14}}')
        g = lib.Library().games()
        self.assertEqual(g["steam:570"]["measured"],
                         {"fps": 58, "smooth": True})
        self.assertFalse(g["flathub:org.wesnoth.Wesnoth"]["measured"]["smooth"])
        self.assertIsNone(g["steam:440"]["measured"])

    def test_own_discs(self):
        self.write("ps/PS1/Racer (Europe)/Racer (Europe).cue", "x")
        self.write("ps/PS1/Racer (Europe)/Racer (Europe).bin", "x")
        self.write("ps/PS2/Quest.iso", "x")
        library = lib.Library()
        library.light = True
        discs = [g for g in library.games().values() if g["source"] == "ps"]
        self.assertEqual([g["name"] for g in discs], ["Racer", "Quest"])
        self.assertEqual({g["status"]["state"] for g in discs}, {"absent"})
        library.flatpaks = {lib.RETROARCH, lib.PCSX2}
        self.write("core.so", "x")
        library.act(discs[0]["id"], "play")
        self.assertIn(discs[0]["path"], self.ran[0])
        with self.assertRaises(OSError):
            library.act(discs[1]["id"], "play")
        self.write("ps/BIOS/mine.bin", "x" * 4 * 1024**2)
        library.act(discs[1]["id"], "play")
        self.assertIn("-nogui", self.ran[1])
        with open(self.dir + "/pcsx2/inis/PCSX2.ini") as f:
            self.assertIn("BIOS = mine.bin", f.read())

    def test_play_uses_the_optimizer(self):
        old = lib.optimizer
        lib.optimizer = lambda: "/opt/tune"
        self.addCleanup(setattr, lib, "optimizer", old)
        with unittest.mock.patch.object(lib.subprocess, "call",
                                        return_value=0):
            library = lib.Library()
        library.flatpaks = {"net.supertuxkart.SuperTuxKart"}
        library.act("flathub:net.supertuxkart.SuperTuxKart", "play")
        self.assertEqual(self.ran[0][:3], ["/opt/tune", "run", "--"])


class Server(Sandbox):
    def setUp(self):
        super().setUp()
        self.server = lib.make_server(lib.Library(), "secret", lambda: None)
        self.base = "http://127.0.0.1:%d" % self.server.server_address[1]
        threading.Thread(target=self.server.serve_forever,
                         daemon=True).start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)

    def ask(self, path, headers=None, data=None):
        req = urllib.request.Request(self.base + path, data, headers or {})
        try:
            with urllib.request.urlopen(req, timeout=10) as r:
                return r.status, r.read()
        except urllib.error.HTTPError as e:
            e.close()
            return e.code, b""

    def test_only_our_page_gets_in(self):
        ok = {"X-Token": "secret"}
        self.assertEqual(self.ask("/")[0], 200)
        self.assertEqual(self.ask("/api/games")[0], 403)
        self.assertEqual(self.ask("/api/games",
                                  dict(ok, Host="evil.example"))[0], 403)
        code, body = self.ask("/api/games", ok)
        self.assertEqual(code, 200)
        self.assertGreater(len(json.loads(body)["games"]), 15)
        self.assertEqual(self.ask("/api/action", ok, b"{}")[0], 400)
        self.assertEqual(self.ask("/api/action", ok, json.dumps(
            {"id": "x:y", "action": "play"}).encode())[0], 400)


@unittest.skipUnless(shutil.which("aria2c") and os.name == "posix",
                     "needs aria2c on Linux")
class RealDownload(Sandbox):
    def finish(self, library):
        for _ in range(300):
            if not library.jobs:
                return
            time.sleep(0.1)
        self.fail("download did not finish")

    def library(self, url):
        library = lib.Library()
        library.catalog = [{"source": "torrent", "ref": "g", "name": "G",
                            "about": "x", "file": "catalog.json",
                            "torrent": url}]
        return library

    def test_background_download(self):
        import functools
        import http.server
        handler = functools.partial(http.server.SimpleHTTPRequestHandler,
                                    directory=os.path.join(ROOT, "kitabxana"))
        web = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
        threading.Thread(target=web.serve_forever, daemon=True).start()
        self.addCleanup(web.server_close)
        self.addCleanup(web.shutdown)
        library = self.library("http://127.0.0.1:%d/catalog.json"
                               % web.server_address[1])
        library.act("torrent:g", "install")
        self.finish(library)
        self.assertEqual(library.errors, {})
        self.assertEqual(library.games()["torrent:g"]["status"],
                         {"state": "installed"})

    def test_failure_is_shown(self):
        library = self.library("http://127.0.0.1:9/none")
        library.act("torrent:g", "install")
        self.finish(library)
        status = library.games()["torrent:g"]["status"]
        self.assertEqual(status["state"], "absent")
        self.assertTrue(status["error"])


if __name__ == "__main__":
    unittest.main()
