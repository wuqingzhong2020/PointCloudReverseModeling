"""用独立临时仓库核对相关测试的 Git 变更输入。"""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from pythonProject.environment import SOURCE_DIR, BuildError
from pythonProject.test_changes import changed_files


TYPES = f"{SOURCE_DIR}/ReverseModeling/core/Types.h"
TESTS_CMAKE = f"{SOURCE_DIR}/tests/CMakeLists.txt"


@unittest.skipUnless(shutil.which("git"), "Git 未安装")
class GitChangesTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        # 从 Git 钩子执行时也不得沿用外部仓库的工作树或暂存区。
        env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
        env.update(GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1")
        self.enterContext(patch.dict(os.environ, env, clear=True))
        self.git("init", "-q")
        self.write(".gitignore", "*.log\n")
        self.write(TYPES, "unchanged\noldValue\n")
        self.write("原 文件.cpp", "original")
        self.commit()

    def git(self, *args):
        subprocess.run(["git", *args], cwd=self.root, check=True, capture_output=True)

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def commit(self):
        self.git("add", "-A")
        self.git("-c", "user.name=Unit Test", "-c", "user.email=test@example.invalid",
                 "commit", "-q", "-m", "fixture")

    def test_staged_unstaged_untracked_renamed_and_ignored(self):
        self.assertEqual(changed_files(self.root), {})
        self.git("mv", "原 文件.cpp", "新 文件.cpp")
        self.write("staged.cpp", "staged")
        self.git("add", "staged.cpp")
        self.write(TYPES, "unchanged\n++newValue\n")
        definition = f"{SOURCE_DIR}/ReverseModeling/commandDefinitions/新 命令.rmdef"
        self.write(definition, "newCommand")
        self.write("临时 目录/工具.py", "untracked")
        self.write("ignored.log", "ignored")
        self.assertEqual(changed_files(self.root), {
            "原 文件.cpp": "", "新 文件.cpp": "", "staged.cpp": "", "临时 目录/工具.py": "",
            TYPES: "oldValue\n++newValue", definition: "newCommand",
        })

    def test_base_includes_commits_and_current_worktree(self):
        (self.root / TYPES).unlink()
        self.commit()
        self.write(TESTS_CMAKE, "newTest")
        self.git("add", TESTS_CMAKE)
        self.write(TESTS_CMAKE, "newTest\nsecondTest")
        self.assertEqual(changed_files(self.root), {TESTS_CMAKE: "newTest\nsecondTest"})
        self.assertEqual(changed_files(self.root, "HEAD~1"), {
            TYPES: "unchanged\noldValue", TESTS_CMAKE: "newTest\nsecondTest",
        })

    def test_source_tree_move_selects_only_edited_files_and_lines(self):
        source = "add_executable(ReverseModelingTests service_tests.cpp)\n"
        self.write("tests/service_tests.cpp", "TEST(Geometry, Example) {}\n")
        self.write("tests/CMakeLists.txt", source)
        self.commit()
        self.git("mv", "tests", SOURCE_DIR)
        self.assertEqual(changed_files(self.root), {})
        self.write(TESTS_CMAKE, source + "add_test(NAME EnvBuildUnitTests)\n")
        self.assertEqual(changed_files(self.root), {TESTS_CMAKE: "add_test(NAME EnvBuildUnitTests)"})

    def test_product_test_move_keeps_only_changed_sources(self):
        source = "TEST(DockWorkspaceTest, Existing) {}\n"
        self.write("tests/dock_workspace_tests.cpp", source)
        self.write("tests/commandManager/command_manager_tests.cpp", "TEST(CommandParsing, Test) {}\n")
        self.write("tests/parametric_commands_tests.cpp", "TEST(Parameters, Existing) {}\n")
        self.commit()
        reverse = f"{SOURCE_DIR}/tests/ReverseModelingTests"
        parametric = f"{SOURCE_DIR}/tests/ParametricModelingTests"
        (self.root / parametric).mkdir(parents=True)
        self.git("mv", "tests/parametric_commands_tests.cpp", parametric)
        self.git("mv", "tests", reverse)
        self.assertEqual(changed_files(self.root), {})
        edited = f"{reverse}/dock_workspace_tests.cpp"
        self.write(edited, source + "TEST(DockWorkspaceTest, New) {}\n")
        self.assertEqual(changed_files(self.root), {edited: ""})

    def test_change_inside_a_definition_preserves_command_context(self):
        path = f"{SOURCE_DIR}/ReverseModeling/commandDefinitions/model.rmdef"
        source = "rm_define(name='delete')\nrm_define(\n    name='set_thickness',\n    default=8)\n"
        self.write(path, source)
        self.commit()
        self.write(path, source.replace("default=8", "default=9"))
        changes = changed_files(self.root)[path]
        self.assertIn("model.set_thickness", changes)
        self.assertNotIn("model.delete", changes)

    def test_invalid_reference_fails_instead_of_reporting_no_changes(self):
        for base in ("missing-ref", "--help", ""):
            with self.subTest(base=base), self.assertRaises(BuildError):
                changed_files(self.root, base)
