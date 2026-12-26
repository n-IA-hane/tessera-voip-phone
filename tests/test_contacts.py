"""Run with python3 tests/test_contacts.py and a C++17 compiler."""

import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class ContactTest(unittest.TestCase):
    def test_contacts(self):
        source = Path(__file__).with_name("contacts.cpp").resolve()
        with tempfile.TemporaryDirectory() as work:
            # contacts.cpp supplies these platform interfaces before including the plugin.
            for name in (
                "core/component", "core/hal", "core/defines",
                "components/smart_display/plugin_api", "components/smart_display/plugin_sound",
                "components/speaker/speaker", "components/voip_stack/voip_stack",
                "components/ldap_directory/ldap_directory", "components/font/font",
            ):
                header = Path(work) / "esphome" / f"{name}.h"
                header.parent.mkdir(parents=True, exist_ok=True)
                header.touch()
            binary = Path(work) / "contacts"
            for mode in ("ha", "pbx"):
                with self.subTest(mode=mode):
                    defines = ["-DUSE_VOIP_HA_AUTO_REGISTER"] if mode == "ha" else []
                    subprocess.run(
                        [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
                         *defines, "-I", work, source, "-o", binary],
                        check=True,
                    )
                    subprocess.run([binary], check=True, cwd=work)


if __name__ == "__main__":
    unittest.main()
