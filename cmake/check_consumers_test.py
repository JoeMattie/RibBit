import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


class CheckConsumers(unittest.TestCase):
    def test_shared_interface(self):
        self.check_plan("/")

    def test_windows_object_paths(self):
        self.check_plan("\\")

    def check_plan(self, separator):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            sources = {
                "app/app.h": '#include "shell/AppContext.h"',
                "app/shell/AppContext.h": "struct AppContext {};",
                "app/page.cpp": "AppContext page;",
                "app/tests/grid/TestGrid.h": "AppContext context;",
                "app/tests/grid/Grid.cpp": '#include "TestGrid.h"',
                "app/tests/grid/LineInSong.cpp": "AppContext context;",
                "app/tests/files/Fixture.h": "AppContext app;",
                "app/tests/files/Open.cpp": '#include "Fixture.h"',
                "app/tests/logo/Logo.cpp": '#include "app.h"\nLogo logo;',
            }
            commands = []
            for name, text in sources.items():
                file = root / name
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_text(text)
                if file.suffix == ".cpp":
                    area = file.parent.name
                    target = "iconsequence_ui" if area == "app" else f"app_{area}_tests"
                    output = f"CMakeFiles/{target}.dir/{name}.o".replace("/", separator)
                    commands.append(dict(file=str(file), output=output))
            build = root / "build/app"
            build.mkdir(parents=True)
            (build / "compile_commands.json").write_text(json.dumps(commands))
            script = Path(__file__).resolve().with_name("check_consumers.py")
            result = subprocess.run([sys.executable, script, "--plan", "AppContext"],
                                    cwd=root, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout.split(), [
                "cmake", "--build", "--preset", "app", "--target",
                "app_files_tests", "app_grid_tests", "iconsequence_ui",
            ])


if __name__ == "__main__":
    unittest.main()
