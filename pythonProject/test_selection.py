"""从仓库相对路径和改动内容选取测试套件，不依赖构建产物。"""

from fnmatch import fnmatchcase
from pathlib import Path
import re

from .environment import SOURCE_DIR, BuildError
from .test_rules import COMMAND_RULES, FILE_RULES


def explicit_files(root: Path, paths: list[str]) -> dict[str, str]:
    """显式指定的文件只按路径匹配，不混入工作区的其他改动。"""
    result = {}
    for path in paths:
        file = (root / path.replace("\\", "/")).resolve()
        if not file.is_relative_to(root) or not file.is_file():
            raise BuildError(f"请指定工程内存在的文件，无法使用 {path}")
        result[file.relative_to(root).as_posix()] = ""
    return result


def _file_suites(root: Path, path: str, changes: str) -> set[str]:
    # 规则相对源码根匹配，读取文件及打印选择理由时仍使用实际仓库路径。
    name = path.removeprefix(f"{SOURCE_DIR}/")
    if name == "tests/CMakeLists.txt" and changes:
        # 仅调整独立测试的注册时，不扩大到所有测试程序。
        registrations = {
            "ParametricModelingTests": "ParametricModelingTests",
            "test_*.py": "EnvBuildUnitTests", "test_envbuild.py": "EnvBuildUnitTests",
            "EnvBuildUnitTests": "EnvBuildUnitTests", "test_generator.py": "CommandGeneratorUnitTests",
            "CommandGeneratorUnitTests": "CommandGeneratorUnitTests",
        }
        selected = {suite for token, suite in registrations.items() if token in changes}
        if selected and "ReverseModelingTests" not in changes:
            return selected

    selected = set()
    for patterns, suites in FILE_RULES.items():
        if any(fnmatchcase(name, pattern) for pattern in patterns.split()):
            selected.update(suites.split())
    if name.startswith("tests/") and name.endswith(".cpp") and not selected:
        source = root / path
        if source.is_file():
            return set(re.findall(r"(?m)^\s*TEST(?:_F|_P)?\s*\(\s*(\w+)",
                                  source.read_text(encoding="utf-8-sig")))

    generated = name.startswith("ReverseModeling/execCommonds/")
    definition = name.startswith("ReverseModeling/commandDefinitions/")
    if generated or definition:
        if "/cloud" in name:
            selected.update(("CloudCommands", "CloudImportCommands", "CloudEditCommands"))
        elif "/project" in name:
            selected.update(("ProjectHistoryTest", "ProjectReplayPolicy"))
        elif "/file" in name:
            selected.add("FileExchange")
        if generated:
            command = Path(name)
            changes = f"{command.parent.name}.{command.stem.removesuffix('Command')}"
    if changes and name.startswith("ReverseModeling/"):
        text = changes.lower().replace("_", "").replace("-", "")
        topics = {suite for pattern, suites in COMMAND_RULES.items()
                  if re.search(pattern, text) for suite in suites.split()}
        if topics and not (generated or definition):
            return topics
        selected.update(topics)
    return selected


def select_suites(root: Path, files: dict[str, str]) -> set[str]:
    """合并每个文件的测试范围，未匹配的代码不能被当作通过。"""
    selected, missing = set(), []
    for name, changes in files.items():
        if name == "LICENSE" or name.endswith((".md", ".gitignore", "/.rm-generated.json",
                                               "/commands/commands.help.json")):
            continue
        suites = _file_suites(root, name, changes)
        if not suites:
            missing.append(name)
            continue
        print(f"  {name} -> {' '.join(sorted(suites))}")
        selected.update(suites)
    if missing:
        raise BuildError("以下文件没有匹配的测试规则，请补充规则、用 --files 指定相关文件，"
                         "或运行 python envBuild.py test all。\n  " + "\n  ".join(missing))
    return selected
