# 逆向建模与参数化建模

本仓库用 CMake 和 C++20 维护两款建模软件。两个产品各自管理业务命令、工程状态和界面，共用命令定义规则、代码生成器和内建 Python 运行时。

| 产品 | 当前入口 | 职责 |
|---|---|---|
| [逆向建模](ModelingSuiteSrc/ReverseModeling/README.md) | `ReverseModeler` 桌面程序 | 点云识别、几何重建、模型编辑与导出 |
| [参数化建模](ModelingSuiteSrc/ParametricModeling/README.md) | `ParametricCommands` 静态库和 `ParametricModelingTests` | 已接入会话参数命令和 Python，尚无独立桌面入口 |

同一构建模式下，所有已启用的程序和 C++ 单元测试共用一个输出目录。交付时，`python envBuild.py packageAll release` 生成一个 `ModelingSuite-*.zip`，共享的 DLL、Python 运行环境和资源各保留一份。

开发者通过 `CMAKE_PREFIX_PATH` 和标准 `find_package()` 接入预先准备的第三方 SDK，可来自 vcpkg 或其他编译方式，也可分布在不同安装目录。使用发布包时无需安装开发 SDK。

## 文档入口

| 入口 | 内容 |
|---|---|
| [逆向建模开发指南](ModelingSuiteSrc/ReverseModeling/README.md) | 运行日志、桌面工作台、代码结构、调用流程与能力边界 |
| [参数化建模接入说明](ModelingSuiteSrc/ParametricModeling/README.md) | 参数命令、业务绑定与单独构建 |
| [共享命令运行时](ModelingSuiteSrc/Shared/README.md) | 依赖方向、命令约束、线程归属和产品接入 |
| [单元测试程序](ModelingSuiteSrc/tests/README.md) | Google Test 构建、运行与用例选择 |
| [启动命令使用指南](docs/启动命令使用指南.md) | Git Bash 启动参数、实际路径示例、启动录制与脚本回放 |
| [命令框架与 Python 使用指南](docs/命令框架与Python使用指南.md) | 命令窗口、help、Python、宏录制、rm_define 和代码生成 |
| [C++ 编码规范](docs/cpp编码规范.md) | C++、Qt、CMake 与测试维护约定 |
| [Python 脚本编码规范](docs/Python脚本编码规范.md) | CPython SDK、脚本写法与宿主接口边界 |
| [envBuild 命令使用指南](docs/envBuild命令使用指南.md) | 首次配置、编译与运行、补部署、清理、打包交付及常见问题 |

## 目录结构

```text
PointCloudReverseModeling/
├── ModelingSuiteSrc/           # C++ 源码和 CMake 工程
│   ├── CMakeLists.txt          # 选择产品、加载共享库和测试
│   ├── CMakePresets.json       # 全仓库共用的 CMake 预设
│   ├── cmake/                  # 编译选项、依赖查找、命令生成、部署与打包
│   ├── commandManager/         # 独立 C++20 命令库、.rmdef 校验器和生成模板
│   ├── Shared/                 # 跨产品公共实现
│   │   └── commandRuntime/     # Python、混合脚本、录制、回显、JSON 转换
│   ├── ReverseModeling/        # 逆向建模
│   │   ├── commandDefinitions/ # 产品声明与模块清单
│   │   ├── execCommonds/       # 生成的逆向建模命令描述
│   │   ├── docs/commands/      # 生成的逆向建模命令帮助
│   │   ├── commands/           # 工程状态、命令绑定、任务队列和回放策略
│   │   ├── core/               # 逆向数据
│   │   ├── geometry/           # 逆向算法
│   │   ├── workbench/          # Qt 工作台
│   │   └── main.cpp            # 桌面程序入口
│   ├── ParametricModeling/     # 参数化建模
│   │   ├── commandDefinitions/ # 独立声明与模块清单
│   │   ├── generated/commands/ # 参数化命令描述
│   │   ├── commands/           # 参数表与业务绑定
│   │   └── docs/commands/      # 生成的参数化命令帮助
│   └── tests/
│       ├── ReverseModelingTests/    # 逆向建模服务、几何和工作台测试
│       ├── ParametricModelingTests/ # 参数化建模测试
│       ├── commandManager/          # 命令生成器的 Python 测试
│       └── python/                  # envBuild 工具测试
├── envBuild.py                 # 构建、测试、启动、清理和打包入口
├── envBuild.example.ini        # 本机配置模板
├── pythonProject/              # 构建工具，不随产品分发
├── docs/                       # 通用开发与使用指南、编码规范
├── build/                      # 本机构建目录和生成器环境
└── output/                     # 编译产物、日志和发布包
```

### 共用代码如何维护

- [RmCommandManager](ModelingSuiteSrc/commandManager/) 只依赖 C++20 标准库。它统一处理命令注册、参数类型与范围、帮助和执行分发。[RmCommandRuntime](ModelingSuiteSrc/Shared/commandRuntime/) 在此基础上提供内建 `rm` 模块和脚本执行。
- 两个产品各自通过 [CommandGeneration.cmake](ModelingSuiteSrc/cmake/CommandGeneration.cmake) 读取本目录的 `commandDefinitions/modules.json`。逆向建模注册 `cloud`、`model`、`project`、`file`，参数化建模注册 `parameter`。现有的 `model.parametric` 仍属于逆向建模。
- 新业务先放在对应产品目录。两款产品都需要、接口能独立于产品状态的实现可放进 `ModelingSuiteSrc/Shared/`，通过独立 CMake 目标链接。共享层无需包含任一产品的头文件。
- 手写 C++ 目录使用同名 `.cmake` 清单，按文件追加到 `RM_SOURCES` 和 `RM_HEARDERS`。每个产品在自己的 `commandDefinitions/` 下维护 `.rmdef` 和 `modules.json`，生成器据此更新 C++ 命令描述和该产品的 `docs/commands/`。可分别查阅[逆向建模命令帮助](ModelingSuiteSrc/ReverseModeling/docs/commands/)和[参数化建模命令帮助](ModelingSuiteSrc/ParametricModeling/docs/commands/)。

## 构建与运行

### 选择构建范围

默认开启 `BUILD_REVERSE_MODELING` 和 `BUILD_PARAMETRIC_MODELING`。可以用 `python envBuild.py compile release --target ParametricModelingTests` 只编译参数化测试及其依赖。若机器只准备了参数化所需的 SDK，请按[独立构建说明](ModelingSuiteSrc/ParametricModeling/README.md#独立构建)在单独的构建目录关闭 `BUILD_REVERSE_MODELING`。仅维护逆向建模时可同样设置 `-DBUILD_PARAMETRIC_MODELING=OFF`。

`release` 和 `debug` 当前启动 `ReverseModeler`。安装和打包覆盖当前配置中已启用的程序、测试和测试辅助程序。

### 环境与依赖

当前 Windows 预设使用 CMake 3.25+、Visual Studio 2022 MSVC v143、x64 和 C++20。依赖库需与工具链、架构及 Debug/Release 运行库匹配：

| 依赖 | 用途 |
|---|---|
| Eigen3 | PCA 与线性代数 |
| PCL 1.15+，common/io | PCD 点云读取 |
| Qhull（qhullcpp / qhull_r） | 障碍物扫描点的封闭凸包包络 |
| OpenSSL 3，Crypto | CWRM v2 文件编解码；分发时包含匹配的 Crypto 运行库及其 Apache-2.0 许可证 |
| OCCT 8+ | 几何建模、显示及 STEP 交换 |
| Qt6 Core/Gui/Widgets | 桌面界面 |
| SARibbon 2.8.0+ | 顶部 Ribbon 功能区 |
| Qt Advanced Docking System 4.5.0+（Qt6） | 工具窗口停靠、浮动、显隐与布局恢复 |
| nlohmann_json 3.11+ | JSON 数据契约 |
| Google Test | 逆向建模与参数化建模测试程序 |
| CPython / pybind11 | 产品内建 Python；采用 SDK 的 `CPython::Python` 和匹配的自由线程 ABI |
| Python / Jinja2（仅构建机） | `RmCommandGen` 生成参数描述类与文档，安装方法见命令框架指南 |

当前 SDK 的 Qt 为 6.12.1。SARibbon 上游 2.8.0 最低要求 Qt 5.12；SDK 的 SARibbon 包在导出配置中按构建所用 Qt 版本写入 `find_dependency(Qt6 6.12 ...)`，所以使用这份 SDK 时实际要求 Qt 6.12+。这是 SDK 包配置的约束，不是 SARibbon 本身的版本要求。

所有第三方包由 [Dependencies.cmake](ModelingSuiteSrc/cmake/Dependencies.cmake) 统一查找，系统线程通过 `Threads::Threads` 接入。库可由 vcpkg 或其他方式预先构建；本工程不负责下载或编译第三方库。

C++ 编译约束统一在 [CompilerOptions.cmake](ModelingSuiteSrc/cmake/CompilerOptions.cmake) 维护，所有项目目标调用 `rm_apply_compiler_options(目标名)`。MSVC 使用 `/W4`、标准一致性模式和标准预处理器，GCC/Clang 使用 `-Wall -Wextra -Wpedantic`；默认 `RM_WARNINGS_AS_ERRORS=ON`，项目告警会阻止编译。诊断时可用 `-DRM_WARNINGS_AS_ERRORS=OFF` 暂时降为普通告警，不应以此代替修复。

vcpkg 等 `find_package()` 导入库的头文件保持 `SYSTEM`，MSVC 通过 `/external:I` 与 `/external:W0` 忽略其内部告警，GCC/Clang 使用 `-isystem`；工程头文件仍正常检查。不要全局禁用告警编号或修改 SDK 来消除告警，工程自身调用过时 API 等问题仍需修正。

[ModelingSuiteSrc/CMakePresets.json](ModelingSuiteSrc/CMakePresets.json) 保留通用工具链设置。先执行 `python envBuild.py init`，再在未纳入 Git 的 `envBuild.local.ini` 中填写本机 SDK 的实际安装前缀 `dependencies.prefix_paths`，可每行填写一个前缀；填写安装根目录，而非 `bin` 子目录。工程和 SDK 可以放在各自选择的位置，无需采用固定盘符或目录结构。已有构建时 init 会采用缓存中的 SDK；已有本地配置不覆盖。

`envBuild.py` 入口使用 SDK 的 Python 3.15t 和标准库，无需 pip。下文的 `python` 应指向该解释器；也可使用其完整路径。命令代码生成器另需构建机 Jinja2 环境，见[命令框架指南](docs/命令框架与Python使用指南.md#4-构建依赖和生成)。CMake/CPack 从 PATH 或本地配置定位，CDB 仅 `debug` 启动命令需要，填写原生 `cdb.exe` 路径。脚本不下载或编译第三方 SDK。

### 命令行

在仓库根目录运行 `envBuild.py`。脚本会从 `ModelingSuiteSrc/` 加载 CMake 工程。完整参数和示例见 [envBuild 命令使用指南](docs/envBuild命令使用指南.md)。

如果沿用迁移前的 `build/vc143-cpp20/`，首次编译时执行 `python envBuild.py compile release --fresh`，让 CMake 按新源码路径重建缓存。

```powershell
python envBuild.py -h
python envBuild.py init
python envBuild.py info
python envBuild.py compile release
python envBuild.py release
python envBuild.py packageAll release
```

| 命令 | 作用 |
|---|---|
| `info` / `init` | 查看环境 / 创建缺失的本地配置 |
| `compile [模式]` | 默认编译两个产品及测试，自动部署可执行程序的依赖，不运行测试 |
| `test` / `test all` | 默认按 Git 改动运行相关测试，`test all` 运行全部已启用的测试 |
| `release` / `debug` | 直接运行 Release / 用 CDB 调试 Debug；均不编译 |
| `prepareRun [模式]` | 为已生成的程序和测试补齐运行依赖，不编译 |
| `package [模式]` | 将当前配置的全部程序、测试和共享依赖打成一个 ZIP，需已编译 |
| `packageAll [模式]` | 编译全部默认目标、自动部署并打包，不运行测试 |
| `clean [类别] [模式]` | 默认仅清理编译产物；具体删除与保留范围见 `clean -h` |

模式支持 `release`、`debug`、`release_debug`，初始默认 Release。全部命令支持 `-h/--help`；空命令显示总帮助，输错命令或参数显示相关帮助并返回 2。有副作用的命令支持 `--dry-run`。`compile` 可用 `--target` 选择 `ReverseModeler`、`ReverseModelingTests`、`ParametricCommands` 或 `ParametricModelingTests`，也支持 `--jobs`、`--rebuild`、`--fresh`。更换 SDK 后需显式 `--fresh` 重建缓存。

局部修改后运行 `python envBuild.py test`。想先看选中了哪些测试及原因，可加 `--dry-run`。跨模块改动或发版前建议运行 `python envBuild.py test all`。指定文件或 Git 对照版本的示例见[选择测试范围](ModelingSuiteSrc/tests/README.md#选择测试范围)。

[common.cmake](ModelingSuiteSrc/cmake/common.cmake) 将编译产物统一写入 `output/<编译器>-cpp<标准>/<构建模式>/`。以当前预设为例，Release 的程序、测试和依赖都在 `output/vc143-cpp20/release/`，Debug 使用同级的 `debug/`。单独配置某款产品时，CMake 缓存和中间文件仍放在各自的 `build/` 子目录中。写入同一输出目录的构建应使用同一套 SDK。

构建、测试和手工验证时留存的日志及配套诊断记录统一放在 `output/log/`，不散放在 `output/` 根目录；日志不提交 Git、不进入发布包。命令默认输出到终端，保存示例见 [命令使用指南](docs/envBuild命令使用指南.md#6-产物在哪怎样交付)。

### 统一发布

`envBuild.py` 将 ZIP 和 SHA256 校验文件放在 `output/packages/`。默认构建的 [发布包](docs/envBuild命令使用指南.md#6-产物在哪怎样交付) 解压后，`ModelingSuite/bin/` 同时包含 `ReverseModeler.exe`、`ReverseModelingTests.exe`、`ParametricModelingTests.exe` 和日志测试需要的 `ApplicationLogProbe.exe`。`ModelingSuite/manifest.json` 记录版本和校验信息。可直接启动桌面程序或[按套件运行测试](ModelingSuiteSrc/tests/README.md#按产品或套件运行)。

安装规则只收集已登记的程序和所需文件，排除用户点云、模型、日志及未登记的 EXE。Release 包不含 PDB，内部调试用的 Debug 包包含对应的 PDB。

也可在仓库根目录直接调用 CMake。`-S` 指定 C++ 源码目录，命令生成仍使用带 Jinja2 的构建机 Python。

```powershell
cmake -S ModelingSuiteSrc --preset vc143-cpp20 -DCMAKE_PREFIX_PATH="<SDK 安装前缀>"
cmake --build build/vc143-cpp20 --config Release
cmake --build build/vc143-cpp20 --config Release --target prepare_runtime
cmake --install build/vc143-cpp20 --config Release --prefix output/install/release
cpack --config build/vc143-cpp20/CPackConfig.cmake -C Release -G ZIP -B output/package-staging/manual-release
```

`cmake --install` 和直接 `cpack` 均不编译。请先构建当前配置的全部默认目标，并保留匹配的 SDK。完整部署规则见 [Runtime.cmake](ModelingSuiteSrc/cmake/Runtime.cmake)，安装/打包规则见 [Packaging.cmake](ModelingSuiteSrc/cmake/Packaging.cmake)。

### VS Code

在仓库根目录打开工作区时，将 CMake Tools 的 `cmake.sourceDirectory` 设为 `${workspaceFolder}/ModelingSuiteSrc`。原有的 `build/` 和 `output/` 仍位于工作区根目录。

### Qt Creator

打开 [ModelingSuiteSrc/CMakeLists.txt](ModelingSuiteSrc/CMakeLists.txt)，选择 `Windows / Qt desktop + Google Test / MSVC v143 / C++20` 预设，并在运行配置中选择 `ReverseModeler`、`ReverseModelingTests` 或 `ParametricModelingTests`。桌面程序使用默认本机部署配置；若部署步骤选中了 Application Manager，应在 **Deploy Settings** 中切换为默认部署或停用其安装步骤。

在 Qt Creator 的 **CMake → Initial Configuration（初始配置）** 中填写本机 SDK 的 `CMAKE_PREFIX_PATH`；自动生成的预设 Kit 若没有关联 Qt 版本，不要保留未展开的 `%{Qt:QT_INSTALL_PREFIX}`。Qt Creator 不读取 `envBuild.local.ini`，这里须填写同一 SDK 安装前缀。首次链接及默认增量构建均会检查部署；只构建主目标且未重新链接时，可构建 `prepare_runtime` 补齐运行文件。VS 多配置目录共用缓存，`--fresh` 会重新配置 Debug/Release 的共同构建信息。

在 **项目 → 构建设置** 中选择 `Debug` 或 `Release`，确认“构建的步骤”已启用，命令中的 `--config` 与所选模式一致；命令行预设分别为 `windows-debug`、`windows-release`。若出现 `No CMake configuration for build type "Debug" found`，先查看 **概要信息** 中本次 CMake 的原始错误；配置已经成功但 IDE 仍无构建目标时，执行 **构建 → 执行CMake** 重新加载工程信息。`QColor` 等 Clazy 警告是代码检查提示，应与 CMake 配置失败分别处理。

新增源码后若出现 `reverse::logging::*` 等未解析符号，先执行 **构建 → 执行CMake** 更新源码清单，再重新构建。若报 `C1041`、提示无法打开 `vc143.pdb`，先结束同一构建目录、同一配置下重复启动的构建，再保留一个入口构建；工程已为 MSVC 启用 `/FS` 来协调 PDB 写入，仍不要同时从 Qt Creator 和命令行编译同一目标。

调试输出中的 `0xe06d7363 ... (first chance)` 表示调试器先收到 C++ 异常通知，随后程序才执行异常处理，不能仅凭这条消息判断崩溃。`DWrite`、`UIAutomationCore` 表示异常来自 Windows 字体/无障碍组件；查看后续是否继续运行、是否出现未处理异常及崩溃日志。工程抛出的 `GeometryError` 会在命令服务边界转成失败结果，例如封板优化误选腹板时返回 `cap_invalid_connections`，应改选梁端肋板。Qt Creator 的 **首选项 → 调试器 → CDB** 可控制 C++ 异常断点和是否将异常加入问题列表；排查实际崩溃时保留未处理异常断点。详见 [Windows 异常通知机制](https://learn.microsoft.com/en-us/windows/win32/debug/debugger-exception-handling) 与 [Qt Creator CDB 设置](https://doc.qt.io/qtcreator/creator-preferences-debugger-cdb.html)。
