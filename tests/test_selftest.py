"""Verify the request-only diagnostic contract on customer and CI routes."""

import json
from pathlib import Path
import re
import unittest

import yaml


ROOT = Path(__file__).resolve().parents[1]
COMMON = ROOT / "common/selftest.yaml"


def read(path):
    return yaml.load(path.read_text(), Loader=yaml.BaseLoader)


def expand(text, values):
    for _ in range(5):
        if "${" not in text:
            return text
        text = re.sub(r"\$\{(\w+)\}", lambda m: values[m[1]], text)
    raise AssertionError("Unresolved diagnostic substitution")


class SelfTest(unittest.TestCase):
    def test_request_only(self):
        config = read(COMMON)
        self.assertEqual(config["shs_selftest"], {"id": "selftest_console", "on_request": {
            "then": [{"script.execute": "shs_run_selftest"}]}})
        scripts = config["script"]
        run, = [s for s in scripts if s["id"] == "shs_run_selftest"]
        self.assertEqual(run["mode"], "single")
        actions = run["then"]
        self.assertIn("id(shs_test_failed) = false;", actions[0]["lambda"])
        self.assertIn(r'\"begin\"', actions[0]["lambda"])
        self.assertIn(r'\"result\"', actions[-1]["lambda"])
        children = [a["script.execute"] for a in actions if "script.execute" in a]
        self.assertEqual(len(children), 4)
        self.assertCountEqual(children, [a["script.wait"] for a in actions if "script.wait" in a])
        for pattern in ("common/selftest*.yaml", "ultimatesensor-v?/selftest-board.yaml"):
            for path in ROOT.glob(pattern):
                text = path.read_text()
                self.assertNotRegex(text, r"on_boot:|sps30\.(start|stop)|light\.turn|speaker\.play")
                self.assertNotIn("sps30_apply_operating_mode", text)
                for flag in read(path).get("globals", []):
                    self.assertEqual(flag["restore_value"], "false")
                    reset = {"bool": "false", "int": "0", "uint32_t": r"millis\(\)"}[flag["type"]]
                    self.assertRegex(text, rf'id\({flag["id"]}\) = (?:id\(\w+\) = )*{reset};')
        pir, = [s for s in scripts if s["id"] == "shs_check_pir"]
        self.assertNotIn("shs_test_failed", str(pir))
        self.assertIn("skip", str(pir))

    def test_pipeline_and_manifests(self):
        jobs = read(ROOT / ".github/workflows/publish.yml")["jobs"]
        seen = set()
        for job in jobs.values():
            fields = job.get("with", {})
            if "files" not in fields:
                continue
            path = ROOT / fields["files"]
            if path.stem.endswith("-factory-hardware-test"):
                product = path.name.replace("-factory-hardware-test", "")
                self.assertEqual(read(path), {"packages": {"product": product}})
                path = path.with_name(product)
            self.assertEqual(path.stem, fields["directory_name"])
            self.assertEqual(ROOT / fields["version_file"], path.parent / "base.yaml")
            self.assertNotIn(path, seen)
            seen.add(path)
            with self.subTest(profile=path.stem):
                if path.parent.name == "ultimatesensor-v2":
                    self.check_profile(path)
                else:
                    self.assertEqual(path.parent.name, "ultimatesensor-v1")
        self.assertEqual(len(seen), 24)
        self.assertEqual(seen, {p for p in ROOT.glob("ultimatesensor-v?/ultimatesensor-*.yaml")
                                if not p.stem.endswith("-factory-hardware-test")})

    def check_profile(self, path):
        profile = read(path)
        packages = profile["packages"]
        folder = path.parent
        base = read(folder / packages["base"])
        variant = folder / packages["selftest_variant"]
        board = folder / base["packages"]["selftest_board"]
        self.assertEqual((folder / base["packages"]["selftest"]).resolve(), COMMON)
        values = {}
        # The acoustic guard uses phase IDs from the active voice package.
        if "voice" in packages:
            values.update(read(folder / packages["voice"])["substitutions"])
        for part in (base, read(variant), read(board), read(folder / packages["tracking"]), profile):
            values.update(part["substitutions"])
        text = expand("\n".join(p.read_text() for p in (COMMON, board, variant)), values)
        messages = re.findall(r'ESP_LOGI\("shs_test", "SHS_TEST/1 (\{.*?\})"[,)]', text)
        # A combined profile can mix escaped and C++ raw JSON literals.
        messages += re.findall(r'ESP_LOGI\("shs_test", R"shs\(SHS_TEST/1 (\{.*?\})\)shs"[,)]', text)
        self.assertEqual(len(messages), text.count("SHS_TEST/1 "))
        records = [json.loads(m.replace(r'\"', '"').replace('%.1f', '0')) for m in messages]
        start, = [r for r in records if r["type"] == "begin"]
        self.assertEqual(start["profile"], path.stem)
        self.assertTrue(values["update_manifest_url"].endswith("/" + path.stem + "-manifest.json"))
        self.assertTrue(profile["dashboard_import"]["package_import_url"].endswith(
            f"/{folder.name}/{path.name}@main"))
        self.assertLessEqual(len(json.dumps(start).encode()) + 100, int(read(COMMON)["logger"]["tx_buffer_size"]))
        self.assertTrue(46 < start["timeout"] <= 60)
        self.assertEqual(sum(r["type"] == "result" for r in records), 1)
        v2 = path.stem.startswith("ultimatesensor-v2-")
        upgraded = "ld2460" in path.stem
        expected = {"firmware", "ld2460" if upgraded else "ld2450", "scd41", "bh1750", "pir"}
        expected.update({"ld2412", "microphone", "speaker", "front_leds", "sgp41"}
                        if v2 else {"oled", "back_led", "sgp4x"})
        if "complete" in path.stem:
            expected.add("sps30")
        self.assertEqual(values["shs_tracking_sensor_id"],
                         "tracking_target_count" if upgraded else "radar_target_count")
        self.assertCountEqual([row["id"] for row in start["tests"]], expected)
        self.assertTrue(all(row["label"].strip() for row in start["tests"]))
        self.assertEqual({r["id"] for r in records if r["type"] == "test"}, expected)
        self.assertEqual(base["logger"]["hardware_uart"], "USB_SERIAL_JTAG" if v2 else "UART0")
        self.assertEqual(base["logger"]["baud_rate"], "115200")
        self.assertEqual(expand(base["logger"]["level"], values), "INFO")


if __name__ == "__main__":
    unittest.main()
