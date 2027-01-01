"""Host-only checks for the request-gated V2 speaker/mic path."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

import yaml


ROOT = Path(__file__).resolve().parents[1]
V2 = ROOT / "ultimatesensor-v2"


def read(path):
    return yaml.load(path.read_text(), Loader=yaml.BaseLoader)


class AcousticCheck(unittest.TestCase):
    def test_detector_and_transport(self):
        compiler = shutil.which("c++") or shutil.which("clang++")
        self.assertTrue(compiler, "Install a C++17 host compiler for the acoustic check")
        with tempfile.TemporaryDirectory() as work:
            exe = Path(work) / "acoustic"
            subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-O2",
                            "-I", ROOT / "components/shs_acoustic", ROOT / "tests/acoustic_test.cpp",
                            "-o", exe], cwd=work, check=True)
            subprocess.run([exe], cwd=work, check=True)

    def test_passive_capture_and_dedicated_mixer(self):
        audio = read(V2 / "base.yaml")
        mic, = audio["microphone"]
        self.assertEqual((mic["id"], mic["channel"], mic["sample_rate"], mic["bits_per_sample"]),
                         ("microphone_01", "right", "16000", "32bit"))
        dac, = [s for s in audio["speaker"] if s["id"] == "speaker_output"]
        self.assertEqual((dac["channel"], dac["sample_rate"], dac["bits_per_sample"]),
                         ("mono", "48000", "16bit"))
        mixer, = [s for s in audio["speaker"] if s["platform"] == "mixer"]
        self.assertEqual([s["id"] for s in mixer["source_speakers"]],
                         ["announcement_spk_mixer_input", "media_spk_mixer_input", "shs_tone_input"])
        board = read(V2 / "selftest-board.yaml")
        self.assertEqual(board["shs_acoustic"], {"id": "shs_audio_probe",
                         "microphone": mic["id"], "speaker": "shs_tone_input"})
        for path in (ROOT / "ultimatesensor-v1").rglob("*.yaml"):
            self.assertNotIn("shs_acoustic", path.read_text(), path.name)
        self.assertNotIn("shs_audio_probe", str(audio["esphome"]["on_boot"]))
        self.assertNotIn("shs_test_audio_seen", str(audio))
        source = (ROOT / "components/shs_acoustic/shs_acoustic.h").read_text()
        self.assertNotRegex(source, r"mic_->(start|stop)|set_volume|set_mute|http_request|publish_state")
        self.assertIn("get_mute_state()", source)
        self.assertIn("source_->get_volume()", source)

    def test_request_guard_and_results(self):
        board = read(V2 / "selftest-board.yaml")
        script, = [s for s in board["script"] if s["id"] == "shs_check_board"]
        actions = script["then"]
        self.assertEqual(script["mode"], "single")
        self.assertNotIn("esphome", board)
        self.assertIn("play_boot_sound_and_animation", str(actions[:-3]))
        self.assertEqual(actions[-3]["lambda"], "id(shs_audio_probe).arm();")
        wait = actions[-2]["wait_until"]
        self.assertEqual(wait["timeout"], "4s")
        guard = wait["condition"]["lambda"]
        for condition in ("use_wake_word", "voice_assistant_phase", "boot_animation_active",
                          "media_player_01).is_muted()", "MEDIA_PLAYER_STATE_IDLE",
                          "media_spk_mixer_input", "announcement_spk_mixer_input",
                          "media_spk_resampling_input", "announcement_spk_resampling_input",
                          "shs_audio_probe).advance(allowed, faulty)"):
            self.assertIn(condition, guard)
        output = actions[-1]["lambda"].replace(r'\"', '"')
        self.assertIn("id(shs_audio_probe).close()", output)
        self.assertIn("id(shs_test_failed) = true;", output)
        for key in ("microphone", "speaker"):
            for status in ("pass", "fail", "skip"):
                self.assertEqual(output.count(f'"id":"{key}","status":"{status}"'), 1)
        self.assertNotIn("volume_set", str(actions))


if __name__ == "__main__":
    unittest.main()
