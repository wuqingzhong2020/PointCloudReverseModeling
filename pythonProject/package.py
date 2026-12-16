"""调用 CPack 统一发布已启用的程序和测试，核对清单及校验和后归档。"""

from argparse import Namespace
from datetime import UTC, datetime
from pathlib import Path, PurePosixPath
import uuid
from zipfile import BadZipFile, ZipFile

from .build import compile_project
from .deploy import digest
from .environment import BuildError, Environment, checked_path


SUITE_NAME = "ModelingSuite"


def _verify_executables(archive: Path, executables: list[Path]) -> None:
    """仅核对 bin 直属程序，跳过 Python 标准库内的 venv 启动器等运行资源。"""
    expected = sorted(exe.name for exe in executables)
    directory = PurePosixPath(SUITE_NAME, "bin")
    try:
        with ZipFile(archive) as package:
            programs = (PurePosixPath(name) for name in package.namelist()
                        if name.lower().endswith(".exe"))
            actual = sorted(p.name for p in programs if p.parent == directory)
    except BadZipFile as error:
        raise BuildError(f"CPack 发布包不是有效的 ZIP 文件：{archive}") from error
    if actual != expected:
        raise BuildError(f"发布包程序清单不匹配，预期 {expected}，实际 {actual}")


def package_project(env: Environment, options: Namespace) -> None:
    """每种配置生成一个套件包。packageAll 先构建全部默认目标。"""
    if options.command == "packageAll":
        compile_project(env, options)
    config = env.build_dir / "CPackConfig.cmake"
    if not config.is_file() and not options.dry_run:
        raise BuildError("缺少 CPackConfig.cmake，请先 compile")
    for mode in env.modes(options.mode):
        if options.dry_run and not env.info_path(mode).is_file():
            print(f"预览：构建后通过 CPack 收集 {mode} 产物及依赖到独立暂存目录。")
            continue
        data = env.build_info(mode)
        executables = [Path(entry) for entry in data["executables"]]
        missing = [exe.name for exe in executables if not exe.is_file()]
        if missing and not options.dry_run:
            raise BuildError(f"缺少套件程序 {'、'.join(missing)}，请先 compile {mode}")
        stamp = datetime.now(UTC).strftime("%Y%m%d-%H%M%SZ") + "-" + uuid.uuid4().hex[:6]
        commit = data["commit"] + ("-dirty" if data["dirty"] else "")
        name = f"{SUITE_NAME}-{data['version']}-win-x64-{data['tag']}-{mode}-{commit}-{stamp}"
        work = checked_path(env.root / "output/package-staging" / data["tag"] / mode / stamp,
                            env.root / "output")
        env.run([env.tool("cpack"), "--config", config, "-C", mode.title(), "-G", "ZIP",
                 "-B", work, "-D", f"CPACK_PACKAGE_FILE_NAME={SUITE_NAME}",
                 "-D", "RM_PACKAGE_NAMED=TRUE"], options.dry_run)
        if options.dry_run:
            continue
        # CPack 内部用短名称，避免 Windows Qt 部署工具遇到超长暂存路径。
        archive = work / f"{SUITE_NAME}.zip"
        if not archive.is_file():
            raise BuildError(f"CPack 未生成预期文件：{archive}")
        destination = env.root / "output/packages"
        checked_path(destination, env.root / "output")
        destination.mkdir(parents=True, exist_ok=True)
        checksum = archive.with_suffix(".zip.sha256")
        values = checksum.read_text(encoding="utf-8").split() if checksum.is_file() else []
        if not values or values[0] != digest(archive):
            raise BuildError("CPack 发布包 SHA256 校验失败，不归档")
        _verify_executables(archive, executables)
        target = checked_path(destination / f"{name}.zip", destination)
        target_checksum = target.with_suffix(".zip.sha256")
        if target.exists() or target_checksum.exists():
            raise BuildError(f"拒绝覆盖已有发布包：{target}")
        checksum.write_text(f"{values[0]}  {target.name}\n", encoding="utf-8")
        archive.rename(target)
        checksum.rename(target_checksum)
        print(f"发布产物：{target}\n校验文件：{target_checksum}")
