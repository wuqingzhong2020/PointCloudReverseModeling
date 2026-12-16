"""验证相关测试的选择、构建范围、CTest 过滤和命令行约束。"""

from configparser import ConfigParser
from contextlib import redirect_stderr, redirect_stdout
import io
from pathlib import Path
import re
import unittest
from unittest.mock import patch

import envBuild
from pythonProject.environment import SOURCE_DIR, BuildError, Environment
from pythonProject.test_rules import COMMAND_RULES, FILE_RULES
from pythonProject.test_runner import ctest_filter
from pythonProject.test_selection import select_suites


ROOT = Path(__file__).resolve().parents[3]
PLATE = f"{SOURCE_DIR}/ReverseModeling/geometry/PlateThickness.cpp"
REVERSE_TESTS = f"{SOURCE_DIR}/tests/ReverseModelingTests"
PARAMETRIC_TESTS = f"{SOURCE_DIR}/tests/ParametricModelingTests"


class SelectionTests(unittest.TestCase):
    def select(self, files):
        with redirect_stdout(io.StringIO()):
            return select_suites(ROOT, files)

    def test_local_edits_use_business_suites(self):
        plate = self.select({PLATE: "", f"{REVERSE_TESTS}/plate_thickness_tests.cpp": ""})
        self.assertEqual(plate, {"PlateThickness", "PlateThicknessCommands", "ThicknessLabel", "ModelDisplay"})
        reverse = f"{SOURCE_DIR}/ReverseModeling"
        obstacle = self.select({f"{reverse}/commands/CommandBindings.cpp": "o.generateObstacles = true;",
                                f"{reverse}/commandDefinitions/model.rmdef": "name='obstacles'",
                                f"{reverse}/workbench/WorkbenchPanels.h": ""})
        self.assertTrue({"ObstacleReconstruction", "TBarRecognition", "OtherModelRecognition",
                         "CommandGeneratorUnitTests", "ReconstructionPanelTest"} <= obstacle)
        self.assertNotIn("DockWorkspaceTest", obstacle)
        self.assertFalse(plate & obstacle)
        self.assertNotIn("CommandTranscript", obstacle)

    def test_command_names_are_scoped_to_their_module(self):
        commands = f"{SOURCE_DIR}/ReverseModeling/execCommonds"
        model = self.select({f"{commands}/model/DeleteCommand.cpp": ""})
        cloud = self.select({f"{commands}/cloud/DeleteCommand.cpp": ""})
        self.assertIn("ModelDeleteCommands", model)
        self.assertNotIn("ModelDeleteCommands", cloud)
        self.assertIn("CloudEditCommands", cloud)
        binding = self.select({f"{SOURCE_DIR}/ReverseModeling/commands/CommandBindings.cpp": 'bind("model.move")'})
        self.assertTrue({"ModelTransform", "ProjectHistoryTest"} <= binding)

    def test_registration_changes_keep_python_tests_separate(self):
        for source, suite in (("test_*.py", "EnvBuildUnitTests"),
                              ("commandManager/test_generator.py", "CommandGeneratorUnitTests")):
            with self.subTest(source=source):
                self.assertEqual(self.select({f"{SOURCE_DIR}/tests/CMakeLists.txt": source}), {suite})

    def test_product_boundaries_and_shared_runtime(self):
        parametric = self.select({f"{SOURCE_DIR}/ParametricModeling/CMakeLists.txt": ""})
        self.assertEqual(parametric, {"ParametricModelingTests"})
        shared = self.select({f"{SOURCE_DIR}/Shared/commandRuntime/PythonRuntime.cpp": ""})
        self.assertTrue(parametric < shared)
        self.assertIn("PythonCommands", shared)

    def test_product_test_directories_are_isolated(self):
        reverse = self.select({f"{REVERSE_TESTS}/CMakeLists.txt": ""})
        self.assertIn("CommandService", reverse)
        self.assertNotIn("ParametricModelingTests", reverse)
        self.assertEqual(self.select({f"{PARAMETRIC_TESTS}/CMakeLists.txt": ""}),
                         {"ParametricModelingTests"})
        self.assertEqual(self.select({f"{REVERSE_TESTS}/application_log_probe.cpp": ""}),
                         {"ApplicationLog"})
        self.assertEqual(self.select({f"{REVERSE_TESTS}/TestApplication.h": ""}),
                         {"DockWorkspaceTest", "ReconstructionPanelTest", "PointModelingUi", "ThicknessLabelEditor"})

    def test_rules_reference_registered_suites(self):
        tests = ROOT / SOURCE_DIR / "tests"
        registered = set()
        for cmake in tests.rglob("CMakeLists.txt"):
            registered.update(re.findall(r"add_test\(\s*NAME\s+(\w+)",
                                         cmake.read_text(encoding="utf-8-sig")))
        for source in (ROOT / REVERSE_TESTS).rglob("*_tests.cpp"):
            registered.update(re.findall(r"(?m)^\s*TEST(?:_F|_P)?\s*\(\s*(\w+)",
                                         source.read_text(encoding="utf-8-sig")))
        for rules in (FILE_RULES, COMMAND_RULES):
            for pattern, names in rules.items():
                with self.subTest(pattern=pattern):
                    self.assertFalse(set(names.split()) - registered)

    def test_suite_boundaries_and_parameterized_tests(self):
        pattern = ctest_filter({"PlateThickness", "ExportTransactions", "ParametricModelingTests"})
        for name in ("PlateThickness.Updates", "AllFormats/ExportTransactions.Saves/0", "ParametricModelingTests"):
            self.assertRegex(name, pattern)
        for name in ("PlateThicknessCommands.Updates", "ParametricModelingTestsExtra", "Other.PlateThickness"):
            self.assertNotRegex(name, pattern)
        with self.assertRaises(BuildError):
            ctest_filter(set())


class TestCommandTests(unittest.TestCase):
    def setUp(self):
        self.output = self.enterContext(redirect_stdout(io.StringIO()))
        self.errors = self.enterContext(redirect_stderr(io.StringIO()))
        self.changes = self.enterContext(patch("pythonProject.test_runner.changed_files", return_value={PLATE: ""}))
        self.configure = self.enterContext(patch("pythonProject.test_runner.configure_project"))
        self.cache = self.enterContext(patch("pythonProject.test_runner.read_cache", return_value={}))
        self.enterContext(patch.object(Environment, "tool", side_effect=Path))
        self.run_tool = self.enterContext(patch.object(Environment, "run"))
        env = Environment(ROOT, ConfigParser(), {}, "test", ROOT / "build/test", ())
        self.enterContext(patch.object(Environment, "read", return_value=env))

    def commands(self):
        return [call.args[0] for call in self.run_tool.call_args_list]

    def test_default_is_related_with_only_needed_build_target(self):
        self.assertEqual(envBuild.main(["test", "--jobs", "3"]), 0)
        self.changes.assert_called_once_with(ROOT, None)
        build, deploy, run = self.commands()
        self.assertEqual(deploy[-1].name, "deploy-ReverseModelingTests.cmake")
        self.assertEqual(build[build.index("--target"):], ["--target", "ReverseModelingTests", "--parallel", "3"])
        self.assertIn("-R", run)
        self.assertIn("--no-tests=error", run)
        self.assertEqual(run[-2:], ["-j", "3"])
        self.assertIn(PLATE, self.output.getvalue())

    def test_full_mode_uses_no_git_or_filter_and_honors_product_config(self):
        self.cache.return_value = {"BUILD_PARAMETRIC_MODELING": "OFF"}
        self.assertEqual(envBuild.main(["test", "all", "--mode", "debug", "--dry-run"]), 0)
        self.changes.assert_not_called()
        self.assertTrue(self.configure.call_args.args[-1])
        build, deploy, run = self.commands()
        self.assertEqual(deploy[-1].name, "deploy-ReverseModelingTests.cmake")
        self.assertIn("Debug", build)
        self.assertEqual(build[build.index("--target"):], ["--target", "ReverseModelingTests"])
        self.assertNotIn("ParametricModelingTests", build)
        self.assertNotIn("-R", run)
        self.assertTrue(all(call.args[-1] for call in self.run_tool.call_args_list))

    def test_files_override_and_no_build(self):
        self.assertEqual(envBuild.main(["test", "--no-build", "--files",
                                        rf"{SOURCE_DIR}\tests\ReverseModelingTests\dock_workspace_tests.cpp",
                                        f"{PARAMETRIC_TESTS}/parametric_commands_tests.cpp"]), 0)
        self.changes.assert_not_called()
        self.configure.assert_not_called()
        run, = self.commands()
        self.assertRegex("DockWorkspaceTest.InitialLayout", run[-1])
        self.assertRegex("ReconstructionPanelTest.UsesDefaults", run[-1])
        self.assertRegex("ParametricModelingTests", run[-1])
        self.assertNotRegex("PlateThickness.Test", run[-1])

    def test_dock_only_selects_reverse_target_and_dock_cases(self):
        self.changes.return_value = {f"{SOURCE_DIR}/ReverseModeling/workbench/DockWorkspace.cpp": ""}
        self.assertEqual(envBuild.main(["test"]), 0)
        build, deploy, run = self.commands()
        self.assertEqual(build[build.index("--target"):], ["--target", "ReverseModelingTests"])
        self.assertEqual(deploy[-1].name, "deploy-ReverseModelingTests.cmake")
        self.assertRegex("DockWorkspaceTest.InitialLayout", run[-1])
        self.assertNotRegex("ReconstructionPanelTest.UsesDefaults", run[-1])

    def test_parametric_only_builds_and_deploys_its_own_target(self):
        self.changes.return_value = {f"{PARAMETRIC_TESTS}/ParametricModelingTests.cmake": ""}
        self.assertEqual(envBuild.main(["test"]), 0)
        build, deploy, run = self.commands()
        self.assertEqual(build[build.index("--target"):], ["--target", "ParametricModelingTests"])
        self.assertEqual(deploy[-1].name, "deploy-ParametricModelingTests.cmake")
        self.assertRegex("ParametricModelingTests", run[-1])
        self.assertNotRegex("DockWorkspaceTest.InitialLayout", run[-1])

    def test_base_and_script_only_do_not_build_cpp(self):
        self.changes.return_value = {"envBuild.py": ""}
        self.assertEqual(envBuild.main(["test", "related", "--base", "HEAD~1"]), 0)
        self.changes.assert_called_once_with(ROOT, "HEAD~1")
        run, = self.commands()
        self.assertEqual(run[0], Path("ctest"))
        self.assertRegex("EnvBuildUnitTests", run[-1])

    def test_bad_combinations_never_start_tools(self):
        for args in (["all", "--files", PLATE], ["all", "--base", "HEAD"],
                     ["--base", "HEAD", "--files", PLATE], ["--jobs", "0"]):
            with self.subTest(args=args), self.assertRaises(SystemExit) as error:
                envBuild.main(["test", *args])
            self.assertEqual(error.exception.code, 2)
        self.configure.assert_not_called()
        self.run_tool.assert_not_called()

    def test_empty_docs_and_unknown_changes_do_not_run_all(self):
        for files, code in (({}, 0), ({"README.md": ""}, 0), ({PLATE: "", "new.cpp": ""}, 1)):
            self.changes.return_value = files
            self.assertEqual(envBuild.main(["test"]), code)
        self.assertIn("new.cpp", self.errors.getvalue())
        self.assertEqual(envBuild.main(["test", "--files", "../outside.cpp"]), 1)
        self.configure.assert_not_called()
        self.run_tool.assert_not_called()

    def test_tool_failure_stops_next_configuration(self):
        self.run_tool.side_effect = BuildError("测试失败")
        self.assertEqual(envBuild.main(["test", "all", "--no-build", "--mode", "release_debug"]), 1)
        self.run_tool.assert_called_once()
        self.assertIn("测试失败", self.errors.getvalue())
