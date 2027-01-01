import json
import re
import unittest
from pathlib import Path

import yaml


ROOT = Path(__file__).resolve().parents[1]
V2 = ROOT / "ultimatesensor-v2"


class FactoryHardwareTest(unittest.TestCase):
    def test_start_messages_fit_in_logger_buffer(self):
        # Check the shipped entry points, not a separate boot-only diagnostic.
        from importlib.util import module_from_spec, spec_from_file_location
        spec = spec_from_file_location("selftest", ROOT / "tests/test_selftest.py")
        module = module_from_spec(spec)
        spec.loader.exec_module(module)
        variants = sorted(V2.glob("*-factory-hardware-test.yaml"))
        self.assertEqual(len(variants), 16)
        for variant in variants:
            path = variant.with_name(variant.name.replace("-factory-hardware-test", ""))
            with self.subTest(path=path):
                self.assertEqual(module.read(variant)["packages"], {"product": path.name})
                module.SelfTest().check_profile(path)
                self.assertGreaterEqual(int(module.read(module.COMMON)["logger"]["tx_buffer_size"]), 1024)


class PirHardwareTest(unittest.TestCase):
    def run_pir(self, samples):
        package = yaml.load((ROOT / "common/selftest.yaml").read_text().replace(
            "${shs_pir_id}","pir_motion"), Loader=yaml.BaseLoader)
        boot, = [x for x in package["script"] if x["id"] == "shs_check_pir"]
        clock = [0]
        messages = []
        def condition(value):
            code = value['lambda']
            self.assertIn('id(pir_motion).has_state()', code)
            state = samples(clock[0])
            return state is not None and (not state if '!id(pir_motion).state' in code else state)
        def actions(items):
            for action in items:
                if 'delay' in action:
                    clock[0] += int(action['delay'][:-1])
                elif 'wait_until' in action:
                    wait = action['wait_until']
                    end = clock[0] + int(wait['timeout'][:-1])
                    while not condition(wait['condition']) and clock[0] < end:
                        clock[0] += 1
                elif 'if' in action:
                    branch = action['if']
                    actions(branch['then'] if condition(branch['condition']) else branch.get('else', []))
                elif 'lambda' in action and 'SHS_TEST/1' in action['lambda']:
                    match = re.search(r'ESP_LOGI\("shs_test", "((?:\\.|[^"\\])*)"\)', action['lambda'])
                    payload = json.loads('"' + match.group(1) + '"')
                    messages.append(json.loads(payload.removeprefix('SHS_TEST/1 ')))
                    if messages[-1]['status'] == 'fail':
                        self.assertIn('id(shs_test_failed) = true;', action['lambda'])
        actions(boot['then'])
        self.assertLessEqual(clock[0], 33)
        self.assertEqual(len(messages), 1)
        final, = [x for x in package["script"] if x["id"] == "shs_run_selftest"]
        self.assertIn({"script.wait": "shs_check_pir"}, final["then"][:-1])
        return messages[0]

    def test_real_motion_transition_passes(self):
        result = self.run_pir(lambda t: t >= 10)
        self.assertEqual((result['status'], result['value']), ('pass', 'Ja'))

    def test_no_motion_is_inconclusive_with_retry_instruction(self):
        result = self.run_pir(lambda t: False)
        self.assertEqual((result['status'], result['value']), ('skip', 'Nee'))
        self.assertIn('test opnieuw', result['detail'])

    def test_constant_high_or_missing_input_never_passes(self):
        for state in (True, None):
            with self.subTest(state=state):
                self.assertEqual(self.run_pir(lambda t: state)['status'], 'skip')


if __name__ == "__main__":
    unittest.main()
