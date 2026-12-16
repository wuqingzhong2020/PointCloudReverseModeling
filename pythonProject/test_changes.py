"""收集与指定 Git 版本相比的工作区变更，供相关测试选择使用。"""

from pathlib import Path
import re
import subprocess

from .environment import SOURCE_DIR, BuildError


# 这些文件同时服务多个功能，只有它们需要读取实际改动内容。
_SHARED_FILES = {"ReverseModeling/core/Types.h", "tests/CMakeLists.txt"} | {
    f"ReverseModeling/commands/{name}.{ext}"
    for name in ("CommandBindings", "CommandSubmission", "Json", "ProjectOperations")
    for ext in ("cpp", "h")
}


def _git(root: Path, *args: str) -> bytes:
    try:
        result = subprocess.run(["git", "--literal-pathspecs", *args], cwd=root, capture_output=True)
    except OSError as error:
        raise BuildError(f"无法运行 Git，请检查安装和工作区路径。{error}") from error
    if result.returncode:
        reason = result.stderr.decode("utf-8", errors="replace").strip()
        raise BuildError(f"git {args[0]} 失败（退出码 {result.returncode}）。{reason}")
    return result.stdout


def _layout_move(old: str, new: str) -> bool:
    """同一源码移入源码根，或测试从公共目录移入产品目录。"""
    old = old.removeprefix(f"{SOURCE_DIR}/")
    new = new.removeprefix(f"{SOURCE_DIR}/")
    if old == new:
        return True
    if not old.startswith("tests/"):
        return False
    relative = old.removeprefix("tests/")
    return new in (f"tests/ReverseModelingTests/{relative}", f"tests/ParametricModelingTests/{relative}")


def _tracked_paths(root: Path, revision: str) -> dict[str, str]:
    """记录新旧路径，跨源码根迁移时跳过内容未变的文件。"""
    tracked = _git(root, "diff", "--name-status", "-z", "--find-renames", "--no-ext-diff",
                   revision, "--")
    fields = iter(tracked.decode("utf-8", errors="surrogateescape").split("\0")[:-1])
    paths = {}
    for status in fields:
        name = next(fields)
        if status.startswith("R"):
            old, name = name, next(fields)
            if _layout_move(old, name):
                if status != "R100":
                    paths[name] = old
                continue
            paths[old] = old
        paths[name] = name
    return paths


def _changed_lines(root: Path, revision: str, name: str, old: str) -> str:
    paths = (name,) if old == name else (old, name)
    patch = _git(root, "diff", "--no-color", "--no-ext-diff", "--no-textconv", "--find-renames",
                 "--unified=0", revision, "--", *paths)
    # 从首个差异块开始读取，保留代码本身以 ++ 或 -- 开头的行。
    lines = patch.decode("utf-8", errors="replace").splitlines()
    start = next((i for i, line in enumerate(lines) if line.startswith("@@ ")), len(lines))
    edits = [line[1:] for line in lines[start:] if line.startswith(("+", "-"))]
    # .rmdef 的默认值或说明行可能没有命令名，按差异块所在的声明补上模块和命令。
    file = root / name
    if file.suffix == ".rmdef" and file.is_file() and not file.is_symlink():
        source = file.read_text(encoding="utf-8-sig")
        declarations = [(source.count("\n", 0, m.start()) + 1, m.group(1))
                        for m in re.finditer(r"""(?m)^rm_define\(\s*name\s*=\s*['"](\w+)""", source)]
        for line in lines[start:]:
            hunk = re.match(r"^@@ -[\d,]+ \+(\d+)", line)
            if hunk:
                for number, command in reversed(declarations):
                    if number <= int(hunk.group(1)):
                        edits.append(f"{file.stem}.{command}")
                        break
    return "\n".join(edits)


def changed_files(root: Path, base: str | None = None) -> dict[str, str]:
    """返回暂存、未暂存与未跟踪文件的并集。普通重命名同时报告旧路径和新路径。"""
    ref = "HEAD" if base is None else base
    if not ref.strip() or ref.startswith("-"):
        raise BuildError("请提供有效的 Git 基准版本，例如 HEAD~1 或 origin/main。")
    revision = _git(root, "rev-parse", "--verify", "--end-of-options",
                    f"{ref}^{{commit}}").decode("ascii").strip()
    tracked = _tracked_paths(root, revision)
    untracked = _git(root, "ls-files", "--others", "--exclude-standard", "-z", "--")
    new = set(untracked.decode("utf-8", errors="surrogateescape").split("\0"))
    result = {}
    for name in sorted(new.union(tracked) - {""}):
        result[name] = ""
        relative = name.removeprefix(f"{SOURCE_DIR}/")
        if relative in _SHARED_FILES or (relative.startswith("ReverseModeling/commandDefinitions/")
                                         and relative.endswith(".rmdef")):
            if name not in new:
                result[name] = _changed_lines(root, revision, name, tracked[name])
            elif not (root / name).is_symlink():
                result[name] = (root / name).read_text(encoding="utf-8-sig", errors="replace")
    return result
