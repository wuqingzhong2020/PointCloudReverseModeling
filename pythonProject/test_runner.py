"""增量构建需要的测试程序，并通过现有 CTest 注册运行相关或全量测试。"""

from argparse import Namespace
from pathlib import Path
import re

from .build import build_targets, configure_project
from .environment import BuildError, Environment, read_cache
from .test_changes import changed_files
from .test_selection import explicit_files, select_suites


# 这些测试在 CTest 中各自注册为一个条目，其余套件由 Google Test 发现。
_PYTHON = {"CommandGeneratorUnitTests", "EnvBuildUnitTests"}
_STANDALONE = _PYTHON | {"WorkbenchDockTests", "ParametricCommandTests"}
_TARGETS = {"ReverseServiceTests", "WorkbenchDockTests", "ParametricCommandTests"}


def ctest_filter(suites: set[str]) -> str:
    """精确区分同前缀套件，并支持 AllFormats/ExportTransactions 等参数化名称。"""
    patterns = []
    for names, prefix, suffix in ((suites & _STANDALONE, "", "$"),
                                  (suites - _STANDALONE, "([^/]+/)?", "[.]")):
        if names:
            patterns.append(prefix + "(" + "|".join(map(re.escape, sorted(names))) + ")" + suffix)
    if not patterns:
        raise BuildError("没有可执行的测试套件")
    return "^(" + "|".join(patterns) + ")"


def _target(suite: str) -> str:
    if suite in _PYTHON:
        return ""
    return suite if suite in _TARGETS else "ReverseServiceTests"


def _enabled_targets(env: Environment) -> set[str]:
    enabled = _TARGETS.copy()
    cache = read_cache(env.build_dir / "CMakeCache.txt")
    for option, targets in (("BUILD_REVERSE_MODELING", {"ReverseServiceTests", "WorkbenchDockTests"}),
                            ("BUILD_PARAMETRIC_MODELING", {"ParametricCommandTests"})):
        if cache.get(option, "ON").upper() in ("OFF", "NO", "FALSE", "0"):
            enabled -= targets
            print(f"{option} 已关闭，跳过该产品的测试")
    return enabled


def run_tests(env: Environment, options: Namespace) -> None:
    """先确定范围，再按配置增量构建并运行测试。工具失败时立即停止。"""
    related = options.scope == "related"
    if related:
        if options.files:
            print("按指定文件选择相关测试")
            files = explicit_files(env.root, options.files)
        else:
            print(f"按工作区相对 {options.base or 'HEAD'} 的改动选择相关测试")
            files = changed_files(env.root, options.base)
        suites = select_suites(env.root, files)
        if not suites:
            print("没有需要测试的改动，未运行测试。可用 --base HEAD~1 或 --files 指定范围。")
            return
    else:
        print("全量测试，运行当前配置中所有已启用的 CTest 测试")
    if not options.no_build:
        configure_project(env, False, options.dry_run)

    enabled = _enabled_targets(env)
    if related:
        suites = {s for s in suites if _target(s) in enabled or s in _PYTHON}
        targets = {_target(s) for s in suites} & enabled
        pattern = ctest_filter(suites)
        print(f"已选 {len(suites)} 个套件或独立测试项")
    else:
        targets = enabled
    jobs = options.jobs or env.config.getint("build", "parallel_jobs", fallback=0)
    for mode in env.modes(options.mode):
        if targets and not options.no_build:
            build_targets(env, mode, sorted(targets), jobs, options.dry_run)
        command: list[str | Path] = [env.tool("ctest"), "--test-dir", env.build_dir,
                                    "-C", mode.title(), "--output-on-failure", "--no-tests=error"]
        if related:
            command.extend(["-R", pattern])
        if jobs:
            command.extend(["-j", str(jobs)])
        env.run(command, options.dry_run)
