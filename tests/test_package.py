"""Installation invariants for the plugin shipped to Tessera."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

import yaml


ROOT = Path(__file__).resolve().parents[1]
FIRMWARE = ("voip_stack", "phone_client", "ldap_directory")


class PackageTest(unittest.TestCase):
    def test_self_contained_phone(self):
        # A plain YAML loader also rejects !include and !secret dependencies.
        config = yaml.safe_load((ROOT / "plugin.yaml").read_text())
        self.assertEqual(set(config), {"voip_stack", "ldap_directory", "voip_phone"})
        phone = config["voip_stack"]
        self.assertEqual(phone["microphone"], "ts_microphone")
        self.assertEqual(phone["speaker"], "ts_speaker")
        self.assertEqual(config["voip_phone"]["speaker"], phone["speaker"])
        self.assertEqual(config["voip_phone"]["phone"], phone["id"])
        self.assertEqual(config["ldap_directory"]["voip_stack_id"], phone["id"])
        self.assertIs(config["ldap_directory"]["managed_by_ha"], True)
        for option in ("auto_register", "compile_custom_services"):
            self.assertIs(phone["ha_integration"][option], True)
        for component in (*FIRMWARE, "voip_phone"):
            self.assertTrue((ROOT / "components" / component / "__init__.py").is_file())
        self.assertTrue((ROOT / "components/voip_phone/sounds/ring.wav").is_file())
        for path in (ROOT / "components").rglob("*"):
            self.assertFalse(path.is_symlink(), str(path))

    def test_editor_and_screen_languages(self):
        manifest = yaml.safe_load((ROOT / "tessera-plugin.yaml").read_text())
        self.assertEqual(manifest["id"], "voip_phone")
        self.assertIn("contacts", [tile["id"] for tile in manifest["tiles"]])
        en, it = (json.loads((ROOT / f"translations/{lang}.json").read_text()) for lang in ("en", "it"))
        for section in ("app", "screen"):
            self.assertEqual(en[section].keys(), it[section].keys())
            for lang in (en, it):
                self.assertTrue(all(value.strip() for value in lang[section].values()))
        self.assertEqual(en["app"]["tile_name"], "Phone contacts")
        self.assertEqual(en["screen"]["answer"], "Answer")
        self.assertEqual(it["app"]["tile_name"], "Contatti telefono")
        self.assertEqual(it["screen"]["answer"], "Rispondi")


class FirmwareSourceTest(unittest.TestCase):
    @unittest.skipUnless(os.getenv("VOIP_STACK_SOURCE"), "set VOIP_STACK_SOURCE to verify the pinned firmware")
    def test_bundle_reproduces_from_pinned_source(self):
        metadata = yaml.safe_load((ROOT / "components/VOIP_STACK_VERSION").read_text())
        self.assertRegex(metadata["commit"], r"^[0-9a-f]{40}$")
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            (folder / "tools").mkdir()
            (folder / "components").mkdir()
            sync = shutil.copy(ROOT / "tools/sync_firmware.sh", folder / "tools")
            subprocess.run([sync, os.environ["VOIP_STACK_SOURCE"], metadata["ref"]], check=True)

            def bundle(root):
                return {
                    p.relative_to(root): p.read_bytes()
                    for p in (root / "components").rglob("*")
                    if p.is_file() and p.relative_to(root).parts[1] != "voip_phone" and "__pycache__" not in p.parts
                }

            expected, actual = bundle(folder), bundle(ROOT)
            self.assertEqual(expected.keys(), actual.keys())
            for path, content in expected.items():
                self.assertTrue(actual[path] == content, f"Firmware differs from its source at {path}")


if __name__ == "__main__":
    unittest.main()
