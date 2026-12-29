import importlib.machinery
import importlib.util
import json
import os
import stat
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.join(ROOT, "system_files/usr/bin/oyun-optimizer")
sys.dont_write_bytecode = True
loader = importlib.machinery.SourceFileLoader("oyun", TOOL)
spec = importlib.util.spec_from_loader("oyun", loader)
oyun = importlib.util.module_from_spec(spec)
loader.exec_module(oyun)

SCREEN = (1920, 1080)


def gpu(vram=6000, vendor="nvidia"):
    return {"vendor": vendor, "name": "test", "vram": vram, "dev": ""}


def play(profile, gpu_fps, cpu_fps, know_load=True, temp=70):
    """Simulated machine: gpu_fps is what it renders at step 0."""
    possible = gpu_fps * oyun.STEPS[profile["step"]][2]
    fps = min(profile["target"], possible, cpu_fps)
    return {"fps": fps, "low": fps * 0.97,
            "load": round(100 * fps / possible) if know_load else None,
            "temp": temp}


def settle(profile, *args, runs=12, **kw):
    history = []
    for _ in range(runs):
        profile = oyun.decide(profile, play(profile, *args, **kw))
        history.append((profile["target"], profile["step"]))
    return profile, history


class Decisions(unittest.TestCase):
    def test_light_game_gets_60_at_full_quality(self):
        p, _ = settle(oyun.new_profile(gpu(), SCREEN), 200, 300)
        self.assertEqual((p["target"], p["step"]), (60, 0))

    def test_medium_game_is_upscaled_to_60(self):
        p, _ = settle(oyun.new_profile(gpu(), SCREEN), 35, 200)
        self.assertEqual(p["target"], 60)
        self.assertLessEqual(p["step"], oyun.LAST_STEP_FOR_60)
        self.assertGreaterEqual(35 * oyun.STEPS[p["step"]][2], 60 * 0.92)

    def test_heavy_game_gets_30(self):
        p, _ = settle(oyun.new_profile(gpu(), SCREEN), 18, 200)
        self.assertEqual(p["target"], 30)
        self.assertGreaterEqual(18 * oyun.STEPS[p["step"]][2], 30)

    def test_weak_gpu_light_game_reaches_60(self):
        for known in (True, False):
            p, _ = settle(oyun.new_profile(gpu(0, "intel"), SCREEN), 60, 200,
                          know_load=known)
            self.assertEqual(p["target"], 60)

    def test_slow_processor_is_not_blamed_on_gpu(self):
        p, _ = settle(oyun.new_profile(gpu(), SCREEN), 150, 40)
        self.assertEqual((p["target"], p["step"]), (30, 0))

    def test_hot_gpu_is_not_pushed_to_60(self):
        p = oyun.decide(oyun.new_profile(gpu(), SCREEN),
                        play(oyun.new_profile(gpu(), SCREEN), 200, 300,
                             temp=90))
        self.assertEqual(p["target"], 30)
        p, _ = settle(p, 200, 300)
        self.assertEqual(p["target"], 30)

    def test_impossible_game_is_reported(self):
        p, _ = settle(oyun.new_profile(gpu(), SCREEN), 4, 200)
        self.assertEqual(p["step"], len(oyun.STEPS) - 1)
        self.assertIn("çox ağır", p["status"])

    def test_always_settles_and_never_flips_back_and_forth(self):
        for vram, vendor in ((8000, "amd"), (6000, "nvidia"), (0, "intel")):
            for g in range(3, 200, 3):
                for c in (25, 45, 70, 200):
                    for known in (True, False):
                        _, h = settle(oyun.new_profile(gpu(vram, vendor),
                                                       SCREEN),
                                      g, c, know_load=known, runs=20)
                        self.assertEqual(len(set(h[-6:])), 1, (g, c, h))

    def test_render_size_has_a_floor(self):
        self.assertEqual(oyun.render_size(SCREEN, 0), SCREEN)
        self.assertEqual(oyun.render_size(SCREEN, 3), (1280, 720))
        self.assertGreaterEqual(oyun.render_size((1366, 768), 6)[1], 538)


class Files(unittest.TestCase):
    VDF = ('"UserLocalConfigStore"\n{\n\t"Software"\n\t{\n\t\t"Valve"\n\t\t{\n'
           '\t\t\t"Steam"\n\t\t\t{\n\t\t\t\t"apps"\n\t\t\t\t{\n'
           '\t\t\t\t\t"10"\n\t\t\t\t\t{\n\t\t\t\t\t\t"LaunchOptions"\t\t'
           '"-novid \\"a b\\""\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n'
           '\t"note"\t\t"x \\\\ {y}"\n}\n')

    def test_vdf_round_trip(self):
        self.assertEqual(oyun.vdf_write(oyun.vdf_parse(self.VDF)), self.VDF)

    def test_vdf_adds_only_missing_options(self):
        new = oyun.vdf_attach(self.VDF, ["10", "20"])
        self.assertIn('-novid \\"a b\\"', new)
        self.assertEqual(new.count("oyun-optimizer"), 1)
        self.assertIsNone(oyun.vdf_attach(new, ["10", "20"]))

    def test_damaged_vdf_is_refused(self):
        with self.assertRaises(ValueError):
            oyun.vdf_attach(self.VDF[:-3], ["20"])

    def test_unreal_settings(self):
        text = ("[ScalabilityGroups]\r\nsg.ResolutionQuality=100\r\n"
                "sg.ShadowQuality=3\r\nsg.TextureQuality=3\r\n"
                "[Other]\r\nsg.ShadowQuality=3\r\n")
        new = oyun.unreal_edit(text, 1, 4000)
        self.assertIn("sg.ResolutionQuality=100\r\nsg.ShadowQuality=1\r\n"
                      "sg.TextureQuality=1\r\n", new)
        self.assertTrue(new.endswith("[Other]\r\nsg.ShadowQuality=3\r\n"))

    def test_unreal_only_touches_the_right_game(self):
        with tempfile.TemporaryDirectory() as t:
            paths = []
            for name in ("GameA", "GameB"):
                d = os.path.join(t, "drive_c/users/u/AppData/Local", name,
                                 "Saved/Config/WindowsNoEditor")
                os.makedirs(d)
                paths.append(os.path.join(d, "GameUserSettings.ini"))
                with open(paths[-1], "w") as f:
                    f.write("[ScalabilityGroups]\nsg.ShadowQuality=3\n")
            oyun.apply_unreal({"WINEPREFIX": t},
                              "/x/GameA/Binaries/Win64/A.exe", 6, 4000)
            self.assertIn("ShadowQuality=0", oyun.read(paths[0]))
            self.assertIn("ShadowQuality=3", oyun.read(paths[1]))
            self.assertTrue(os.path.exists(paths[0] + ".oyunbak"))

    def test_heroic(self):
        data = {"defaultSettings": {"winePrefix": "x"},
                "Game": {"wrapperOptions": []}, "version": "v0"}
        self.assertTrue(oyun.heroic_attach(data))
        self.assertFalse(oyun.heroic_attach(data))

    def test_anticheat_and_installers(self):
        with tempfile.TemporaryDirectory() as t:
            self.assertFalse(oyun.has_anticheat(t))
            os.makedirs(os.path.join(t, "Bin", "EasyAntiCheat"))
            self.assertTrue(oyun.has_anticheat(t))
        self.assertFalse(oyun.is_game_exe("/a/Setup.exe"))
        self.assertTrue(oyun.is_game_exe("/a/Witcher3.exe"))


@unittest.skipUnless(hasattr(os, "mkfifo"), "needs Linux")
class EndToEnd(unittest.TestCase):
    """Runs the real tool against a stand-in for gamescope."""

    def run_tool(self, fake):
        with tempfile.TemporaryDirectory() as t:
            path = os.path.join(t, "gamescope")
            with open(path, "w") as f:
                f.write("#!/usr/bin/env python3\n" + fake)
            os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR)
            env = dict(os.environ, HOME=t, PATH=t + ":" + os.environ["PATH"],
                       SteamAppId="42")
            env.pop("GAMESCOPE_WAYLAND_DISPLAY", None)
            code = subprocess.call(
                [sys.executable, "-c",
                 "import importlib.machinery as m, sys\n"
                 "o = m.SourceFileLoader('o', %r).load_module()\n"
                 "o.WARMUP_SECONDS = 0\n"
                 "sys.argv = ['x', 'run', '--', 'touch', %r]\n"
                 "sys.exit(o.main())" % (TOOL, t + "/played")], env=env)
            with open(t + "/.local/share/oyun-optimizer/profiles/"
                      "steam-42.json") as f:
                return code, json.load(f), os.path.exists(t + "/played")

    def test_measures_and_saves(self):
        code, p, played = self.run_tool(
            "import subprocess, sys, time\n"
            "a = sys.argv\n"
            "f = open(a[a.index('-T') + 1], 'w')\n"
            "for _ in range(100): f.write('fps=30.0\\n')\n"
            "f.flush(); time.sleep(1)\n"
            "sys.exit(subprocess.call(a[a.index('--') + 1:]))\n")
        self.assertEqual((code, played, p["runs"]), (0, True, 1))
        self.assertEqual(p["last"]["fps"], 30.0)

    def test_falls_back_when_gamescope_fails(self):
        code, p, played = self.run_tool("import sys; sys.exit(1)\n")
        self.assertEqual((code, played, p["direct"]), (0, True, True))


if __name__ == "__main__":
    unittest.main()
