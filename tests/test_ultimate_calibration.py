"""UltimateSensor V1/V2 CO2 calibration, integration and self-test regressions."""

from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest

import yaml


ROOT = Path(__file__).resolve().parents[1]
DRIVER = ROOT / "components/mini_scd41"
CONTROLS = ROOT / "common/ultimate-co2.yaml"


def load(path):
    return yaml.load(path.read_text(), Loader=yaml.BaseLoader)


def sensor(base):
    scd, = [s for s in base["sensor"] if s.get("id") == "scd41"]
    return scd


def resolve(value, base):
    return re.sub(r"\$\{(\w+)\}", lambda m: base["substitutions"][m[1]], value)


def inputs():
    """Compile the shared diagnostic predicate and the values from the two actual profiles."""
    lines = []
    reference, = [n for n in load(CONTROLS)["number"] if n["id"] == "co2_calibration_reference"]
    for generation in (1, 2):
        base = load(ROOT / f"ultimatesensor-v{generation}/base.yaml")
        ppm = int(resolve(reference["initial_value"], base))
        offset = float(resolve(sensor(base)["temperature_offset"], base).removesuffix("°C"))
        lines.append(f"constexpr uint16_t V{generation}_REFERENCE = {ppm};")
        lines.append(f"constexpr float V{generation}_OFFSET = {offset}f;")

    diagnostics = load(ROOT / "common/selftest.yaml")
    group, = [a for a in diagnostics["script"] if a["id"] == "shs_run_selftest"]
    checks = group["then"]
    index, = [i for i, a in enumerate(checks)
              if "id(co2_asc_status)" in a.get("if", {}).get("condition", {}).get("lambda", "")]
    start, probe = checks[index - 1:index + 1]
    assert start == {"delay": "3s"}
    predicate = probe["if"]["condition"]["lambda"]
    assert "id(shs_test_failed) = true;" in str(probe["if"]["else"])
    lines += [
        "#define id(x) x",
        "bool factory_ready(const mini_scd41::MiniSCD41 &scd41,",
        "                   const text_sensor::TextSensor &co2_asc_status) {",
        "  (void) co2_asc_status;",
        predicate,
        "}",
        "#undef id",
    ]
    return "\n".join(lines) + "\n"


def build_bus(work, flags=()):
    for path in DRIVER.glob("mini_scd41.*"):
        for header in re.findall(r'#include "(esphome/[^"]+)"', path.read_text()):
            (work / header).parent.mkdir(parents=True, exist_ok=True)
            (work / header).touch()
    (work / "ultimate_inputs.h").write_text(inputs())
    compiler = shutil.which("c++") or shutil.which("clang++")
    if not compiler:
        raise RuntimeError("The host test requires a C++17 compiler")
    exe = work / "driver-test"
    subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", *flags,
                    "-I", str(work), "-I", str(DRIVER), str(ROOT / "tests/mini_scd41_test.cpp"),
                    "-o", str(exe)], check=True)
    subprocess.run([str(exe)], cwd=work, check=True)


class UltimateCalibrationTests(unittest.TestCase):
    def test_driver_on_virtual_bus(self):
        with tempfile.TemporaryDirectory() as work:
            build_bus(Path(work))

    def test_persistent_controls_and_status(self):
        package = load(CONTROLS)
        external, = package["external_components"]
        self.assertEqual(external["components"], ["mini_scd41"])
        self.assertEqual(external["source"]["type"], "local")
        self.assertEqual((CONTROLS.parent / external["source"]["path"]).resolve(), DRIVER.parent)
        asc, = package["switch"]
        self.assertEqual((asc["id"], asc["restore_mode"], asc["optimistic"]),
                         ("co2_asc_switch", "RESTORE_DEFAULT_ON", "true"))
        controls = {n["id"]: n for n in package["number"]}
        for key, maximum in (("co2_asc_target", 600), ("co2_calibration_reference", 2000)):
            n = controls[key]
            self.assertEqual([int(n[k]) for k in ("min_value", "max_value", "step")],
                             [400, maximum, 1])
            self.assertEqual((n["restore_value"], n["optimistic"]), ("true", "true"))
        self.assertEqual(controls["co2_asc_target"]["initial_value"], "400")
        self.assertEqual({s["id"] for s in package["text_sensor"]},
                         {"co2_asc_status", "co2_calibration_status"})
        self.assertNotRegex(CONTROLS.read_text() + (DRIVER / "mini_scd41.cpp").read_text(),
                            r"safe_reboot|App\.reboot|esp_restart")

    def test_original_entities_offsets_pressure_and_manual_action(self):
        ref, = [n for n in load(CONTROLS)["number"] if n["id"] == "co2_calibration_reference"]
        for gen, default, label in ((1, 419, "CO2 manual calibration"), (2, 420, "CO2 Manual Calibration")):
            folder = ROOT / f"ultimatesensor-v{gen}"
            base = load(folder / "base.yaml")
            self.assertEqual((folder / base["packages"]["calibration"]).resolve(), CONTROLS)
            self.assertEqual(int(resolve(ref["initial_value"], base)), default)
            scd = sensor(base)
            self.assertEqual((scd["platform"], scd["update_interval"], scd["measurement_mode"]),
                             ("mini_scd41", "30s", "low_power_periodic"))
            self.assertNotIn("automatic_self_calibration", scd)
            for key, name in (("co2", "CO2"), ("temperature", "Temperature"), ("humidity", "Humidity")):
                self.assertEqual((scd[key]["id"], scd[key]["name"]), ("scd41_" + key, "SCD41 " + name))
            manual, = [b for b in base["button"] if b.get("id") == "co2_calibration_button"]
            self.assertEqual(manual["name"], label)
            self.assertEqual(manual.get("disabled_by_default", "false"), "true" if gen == 2 else "false")
            self.assertEqual(manual["on_press"]["then"], [{"lambda": "id(scd41).request_calibration();"}])
            self.assertEqual(str(base).count("request_calibration()"), 1)
            pressure, = [a for a in base["api"]["actions"] if a["action"] == "set_ambient_pressure"]
            self.assertEqual(pressure["variables"], {"pressure_mbar": "int"})
            self.assertIn("set_ambient_pressure_compensation(pressure_mbar)", str(pressure["then"]))
            if gen == 1:
                for key in ("co2", "temperature", "humidity"):
                    self.assertIn(f"id(scd41_{key}).state", str(base["display"]))
            else:
                sgp, = [s for s in base["sensor"] if s.get("id") == "sgp41"]
                for key in ("temperature", "humidity"):
                    self.assertIn(f"id(scd41_{key}_correction).state", str(scd[key]["filters"]))
                    self.assertEqual(sgp["compensation"][key + "_source"], "scd41_" + key)

    def test_profile_boundaries_and_cloud(self):
        for gen in (1, 2):
            folder = ROOT / f"ultimatesensor-v{gen}"
            cloud = (folder / "cloud.yaml").read_text()
            for field, key in (("co2_ppm", "co2"), ("humidity_pct", "humidity"),
                               ("temperature_c", "temperature")):
                self.assertIn(f'root["{field}"]', cloud)
                self.assertIn(f"id(scd41_{key}).has_state()", cloud)
            self.assertIn("id(scd41_co2).state", (folder / "led-lighting.yaml").read_text())
            customer, factory = set(), set()
            for path in folder.glob("ultimatesensor-*.yaml"):
                package = load(path)["packages"]
                if path.stem.endswith("-factory-hardware-test"):
                    self.assertEqual(package, {"product": path.name.replace("-factory-hardware-test", "")})
                    factory.add(package["product"])
                    continue
                customer.add(path.name)
                self.assertNotIn("factory_hardware_test", package)
                self.assertEqual(package["base"], "base.yaml")
                self.assertEqual("cloud" in package, "-cloud" in path.stem)
                self.assertEqual("complete.yaml" in package.values(), "complete" in path.stem)
                self.assertNotIn("request_calibration()", path.read_text())
            self.assertEqual(len(customer), 8 if gen == 1 else 16)
            self.assertEqual(factory, set() if gen == 1 else customer)


if __name__ == "__main__":
    unittest.main()
