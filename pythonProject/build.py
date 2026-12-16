"""CMake 配置/编译及按明确范围清理构建产物。"""

from argparse import Namespace
import os
from pathlib import Path
import shutil

from .environment import BuildError, Environment, checked_path, read_cache


def check_cache(env: Environment, fresh: bool) -> None:
    """缓存不匹配时要求显式 fresh，避免静默换 SDK 或工具链。"""
    cache = read_cache(env.build_dir / "CMakeCache.txt")
    if not cache or fresh:
        return
    expected = {
        "CMAKE_HOME_DIRECTORY": env.source_dir.as_posix(),
        "CMAKE_GENERATOR": env.preset["generator"],
        "CMAKE_GENERATOR_PLATFORM": env.preset.get("architecture", "x64"),
        "CMAKE_GENERATOR_TOOLSET": env.preset.get("toolset", "v143"),
    }
    for key, value in expected.items():
        if cache.get(key, "").replace("\\", "/").lower() != value.lower():
            raise BuildError(f"缓存 {key} 与当前预设不符，请运行 python envBuild.py compile --fresh 或使用另一构建目录")
    normalize = lambda values: tuple(os.path.normcase(str(Path(p).resolve())) for p in values if p)
    old = normalize(cache.get("CMAKE_PREFIX_PATH", "").split(";"))
    if env.prefixes and old != normalize(env.prefixes):
        raise BuildError("缓存 SDK 与本地配置不符，请显式使用 --fresh")


def configure_project(env: Environment, fresh: bool, dry: bool) -> None:
    """配置构建目录，编译和测试共用同一套预设及 SDK 参数。"""
    check_cache(env, fresh)
    command: list[str | Path] = [env.tool("cmake"), "-S", env.source_dir, "--preset", env.preset_name]
    if fresh:
        command.append("--fresh")
    if env.prefixes:
        command.append("-DCMAKE_PREFIX_PATH=" + ";".join(env.prefixes))
    elif not dry:
        raise BuildError("尚未配置 SDK，请 init 后填写 dependencies.prefix_paths")
    for key, variable in (("release_dll_dirs", "RM_RUNTIME_RELEASE_DIRS"),
                          ("debug_dll_dirs", "RM_RUNTIME_DEBUG_DIRS"),
                          ("occt_resource_dir", "RM_OCCT_RESOURCE_DIR")):
        value = env.config.get("runtime", key, fallback="").strip()
        if value:
            command.append(f"-D{variable}=" + ";".join(value.splitlines()))
    env.run(command, dry)


def build_targets(env: Environment, mode: str, targets: list[str], jobs: int,
                  dry: bool, rebuild: bool = False) -> None:
    """构建指定配置和目标，空列表表示 CMake 默认目标。"""
    cmake = env.tool("cmake")
    build: list[str | Path] = [cmake, "--build", env.build_dir, "--config", mode.title()]
    if targets:
        build.extend(["--target", *targets])
    if jobs:
        build.extend(["--parallel", str(jobs)])
    if rebuild:
        build.append("--clean-first")
    env.run(build, dry)
    # 只清理运行库后可执行文件无需重新链接，仍要检查所选目标的部署。
    for target in targets:
        if target in ("ReverseModeler", "ReverseModelingTests", "ParametricModelingTests"):
            script = env.build_dir / "envbuild" / mode.title() / f"deploy-{target}.cmake"
            env.run([cmake, "-P", script], dry)


def compile_project(env: Environment, options: Namespace) -> None:
    """编译指定配置，按可执行目标核对运行部署。"""
    configure_project(env, options.fresh, options.dry_run)
    jobs = options.jobs or env.config.getint("build", "parallel_jobs", fallback=0)
    target = getattr(options, "target", None)
    for mode in env.modes(options.mode):
        build_targets(env, mode, [target] if target else [], jobs, options.dry_run, options.rebuild)


def remove_tree(path: Path, boundary: Path, dry_run: bool) -> None:
    """预先验证整个删除树，不跨目录联接，不删除边界本身。"""
    target = checked_path(path, boundary)
    if not target.exists():
        return
    for item in target.rglob("*"):
        checked_path(item, boundary)
    print(f"删除目录：{target}")
    if not dry_run:
        shutil.rmtree(target)


def clean(env: Environment, kind: str, mode: str | None, dry_run: bool = False) -> None:
    """清理选定类别；最终 ZIP、本地配置及用户文件不在默认范围内。"""
    from .deploy import clean_runtime

    modes = ("release", "debug") if kind == "all" else env.modes(mode)
    if kind in ("3rd", "out_3rd", "all"):
        for item in modes:
            if env.info_path(item).is_file():
                clean_runtime(env, item, dry_run)
            else:
                print(f"{item} 缺少部署信息，保留未知运行文件")
    if kind in ("out", "out_3rd", "all"):
        if not (env.build_dir / "CMakeCache.txt").is_file() and not dry_run:
            if kind != "all":
                raise BuildError("缺少 CMake 构建目录，无法确定编译产物；未删除未知文件")
        else:
            for item in modes:
                env.run([env.tool("cmake"), "--build", env.build_dir, "--config", item.title(),
                         "--target", "clean"], dry_run)
    if kind in ("build", "all"):
        remove_tree(env.build_dir, env.root / "build", dry_run)
    if kind in ("package", "all"):
        remove_tree(env.root / "output/package-staging", env.root / "output", dry_run)
