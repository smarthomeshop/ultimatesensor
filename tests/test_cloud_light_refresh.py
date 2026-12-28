"""Exercise the V2 cloud handlers and LED timer without an ESP32 or network."""

import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import yaml


TESTS = Path(__file__).resolve().parent
V2 = TESTS.parent / "ultimatesensor-v2"


def yaml_actions(steps):
    """Emit the real conditions in order. Unsupported light actions must fail the test."""
    result = []
    for step in steps:
        if "lambda" in step:
            result.append(step["lambda"])
        elif step.get("light.turn_off") == "rgb_front_led":
            result.append("rgb_front_led.turn_off().perform();")
        elif "if" in step:
            branch = step["if"]
            result.extend([
                "if ([&]() -> bool {", branch["condition"]["lambda"], "}()) {",
                yaml_actions(branch["then"]), "} else {",
                yaml_actions(branch.get("else", [])), "}",
            ])
        else:
            raise AssertionError(f"Unhandled callback action: {list(step)}")
    return "\n".join(result)


def function(name, body, result="void"):
    return f"{result} {name}() {{\n{body}\n}}\n"


class CloudLightRefresh(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.cloud = yaml.load((V2 / "cloud.yaml").read_text(), Loader=yaml.BaseLoader)
        cls.voice = yaml.load((V2 / "cloud-voice.yaml").read_text(), Loader=yaml.BaseLoader)
        scripts = {s["id"]: s["then"] for s in cls.cloud["script"]}
        cls.configure = scripts["cloud_sync_configuration"]
        cls.callback = cls.configure[-1]["http_request.get"]["on_response"]["then"]
        cls.ack = scripts["cloud_ack_configuration"][-1]["http_request.post"]
        cls.voice_get = scripts["cloud_sync_voice_settings"][-1]["http_request.get"]

    def test_timer_and_ack_wiring(self):
        periodic, = [a for a in self.cloud["interval"] if a["interval"] == "6h"]
        self.assertIn({"script.execute": "cloud_sync_configuration"}, periodic["then"])
        self.assertIn({"script.execute": "cloud_sync_voice_settings"}, self.callback)
        self.assertIn({"script.execute": "cloud_ack_configuration"}, self.ack_branch()["then"])
        self.assertIn('root["configuration_version"] = id(cloud_configuration_ack_version);',
                      self.ack["json"])
        self.assertIn('root["applied"] = id(cloud_configuration_ack_applied);', self.ack["json"])
        self.assertNotRegex(str(self.callback[1:]), r"rgb_front_led|light\.|cloud_flash|publish_state")

    def ack_branch(self):
        return next(a["if"] for a in self.callback if "cloud_ack_configuration" in str(a))

    def test_light_and_co2_behaviour(self):
        compiler = shutil.which("c++") or shutil.which("clang++") or shutil.which("g++")
        if not compiler:
            self.skipTest("Host regression test needs a C++17 compiler")
        tick, = [a["then"][0]["lambda"] for a in self.cloud["interval"]
                 if a["interval"] == "1s" and
                 "cloud_led_runtime_state" in a["then"][0].get("lambda", "")]
        code = (
            function("start_request", self.configure[-2]["lambda"])
            + function("receive", self.callback[0]["lambda"])
            + function("should_ack", self.ack_branch()["condition"]["lambda"], "bool")
            + function("ack_response", yaml_actions(self.ack["on_response"]["then"]))
            + function("voice_idle", yaml_actions(self.voice["cloud_voice"]["on_idle"]))
            + function("voice_response", yaml_actions(self.voice_get["on_response"]["then"]))
            + function("tick", tick)
        )
        subs = dict(self.voice["substitutions"], tracking_motion_sensor_id="tracking_motion")
        code = re.sub(r"\$\{(\w+)\}", lambda m: subs[m[1]], code)
        names = set(re.findall(r"\bid\((\w+)\)", code))
        declarations = [f'{g["type"]} {g["id"]}{{}};' for g in self.cloud["globals"]
                        if g["id"] in names]
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            (folder / "handlers.inc").write_text("\n".join(declarations) + "\n" + code)
            cmd = [compiler, "-std=c++17", "-I", str(folder), "-I", str(V2)]
            if "cloud_local_light_schedule" in names:
                cmd.append("-DHAS_LOCAL_SCHEDULE")
            exe = folder / "check"
            subprocess.run([*cmd, str(TESTS / "cloud_light_refresh.cpp"), "-o", str(exe)],
                           check=True)
            result = subprocess.run([str(exe)], text=True, capture_output=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("checks, 0 failures", result.stdout)


if __name__ == "__main__":
    unittest.main()
