"""Release guards for the v0.6.0 failures (run 53260842050 /
logs okhor-v060-*.log) and v0.7.0 consistency.

- Arch: pacman target is `libxkbcommon`, never bare `xkbcommon`
  (pacman: "target not found: xkbcommon" killed the v0.6.0
  Arch job; apt's libxkbcommon-dev / libxkbcommon0 are fine).
- Android: Gradle must run with working-directory android/
  via an explicit run step (the deprecated
  gradle/gradle-build-action silently ignored the input and
  Gradle ran at the repo root: "does not contain a Gradle build").
- Version: package.blood, linux/okhor.xml, the Arch PKGBUILD
  and .SRCINFO, and the download page must agree.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(rel):
    return (ROOT / rel).read_text(encoding="utf-8")


class TestArchPayload(unittest.TestCase):
    def test_no_bare_xkbcommon_pacman_target(self):
        # Only real install lines count (comments explaining the
        # v0.6.0 bug legitimately mention the bare word).
        for rel in (".github/workflows/release.yml",
                    ".github/workflows/ci.yml"):
            for line in read(rel).splitlines():
                if "pacman" in line and "install" not in line.split("pacman")[0]:
                    self.assertNotRegex(
                        line, r"(?<![\w-])xkbcommon(?![\w-])",
                        f"{rel} pacman line: {line}")
        for rel in ("packaging/arch/PKGBUILD", "packaging/linux/PKGBUILD"):
            for line in read(rel).splitlines():
                if "depends=" in line:
                    self.assertNotRegex(
                        line, r"(?<![\w-])xkbcommon(?![\w-])",
                        f"{rel} depends line: {line}")

    def test_arch_depends_use_libxkbcommon(self):
        for rel in ("packaging/arch/PKGBUILD", "packaging/arch/.SRCINFO"):
            self.assertIn("libxkbcommon", read(rel), rel)


class TestAndroidGradle(unittest.TestCase):
    def test_no_deprecated_gradle_build_action(self):
        for rel in (".github/workflows/release.yml",
                    ".github/workflows/ci.yml"):
            for line in read(rel).splitlines():
                if "uses:" in line:
                    self.assertNotIn("gradle/gradle-build-action",
                                     line, rel)

    def test_gradle_runs_in_android_dir(self):
        for rel in (".github/workflows/release.yml",
                    ".github/workflows/ci.yml"):
            text = read(rel)
            self.assertIn("gradle/actions/setup-gradle", text, rel)
            self.assertRegex(text, r"working-directory:\s*android\b", rel)


class TestVersionConsistency(unittest.TestCase):
    def test_versions_agree(self):
        pkg = re.search(r'version:\s*"([^"]+)"', read("package.blood"))
        self.assertIsNotNone(pkg)
        ver = pkg.group(1)
        self.assertIn(f"<version>{ver}</version>", read("linux/okhor.xml"))
        self.assertIn(f"pkgver={ver}", read("packaging/arch/PKGBUILD"))
        self.assertIn(f"pkgver = {ver}", read("packaging/arch/.SRCINFO"))
        self.assertIn(f"v{ver}.tar.gz", read("docs/index.html"))


class TestSystemKeyboardHeadline(unittest.TestCase):
    def test_readme_leads_with_system_keyboard(self):
        readme = read("README.md")
        self.assertIn("headline product is the system keyboard", readme)
        self.assertNotIn("GUI app (headline", readme)

    def test_installers_register_gnome_source(self):
        for rel in ("linux/install-linux.sh",
                    "packaging/linux/install.sh",
                    "packaging/appimage/install-ibus.sh"):
            self.assertIn("register-ibus.sh", read(rel), rel)


if __name__ == "__main__":
    unittest.main(verbosity=2)
