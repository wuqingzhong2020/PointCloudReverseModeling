# 参数化建模

当前提供 `ParametricCommands` 静态库和 `ParametricModelingTests`。这两个目标可单独构建。示例命令只维护会话内的数值参数，尚未接入几何求解、持久化或桌面窗口。

## 命令与宿主

[模块清单](commandDefinitions/modules.json) 选用 `pmcmd` 作为生成代码的 C++ 命名空间。[parameter.rmdef](commandDefinitions/parameter.rmdef) 定义非空参数名和有限数值约束。[命令绑定](commands/CommandBindings.cpp) 使用校验后的强类型参数。完整帮助见 [parameter](docs/commands/parameter.md)。

下面的混合脚本在参数化宿主中将宽度从 120.5 更新为 241。逆向建模命令窗口使用自己的模块清单。

```text
parameter.set width --value 120.5
width = rm.execute("parameter.list")["width"]
rm.execute("parameter.set", "width", value=width * 2)
parameter.list
```

后续宿主链接 `ParametricCommands`，在命令线程初始化会话。下例使用可执行文件旁的 `python/`，`context` 是宿主提供的 `rm::CommandContext`。

```cpp
#include "commandRuntime/PythonRuntime.h"
#include "commands/CommandBindings.h"

rm::Arguments parameters;
rm::CommandManager manager;
parametric::registerCommands(manager, parameters);
manager.freeze();
rm::PythonRuntime runtime(manager);
auto result = runtime.executeConsole("parameter.set width --value 120.5", context);
```

新增命令时修改模块声明和手写绑定，在[参数化测试](../tests/ParametricModelingTests/parametric_commands_tests.cpp)中覆盖原生命令和 Python 调用。新增测试文件登记到 [ParametricModelingTests.cmake](../tests/ParametricModelingTests/ParametricModelingTests.cmake)。CMake 配置会更新 `generated/commands/` 和 `docs/commands/`，也可构建 `pm_command_codegen` 单独刷新。共享层接口和生命周期见[共享命令运行时](../Shared/README.md)。

## 独立构建

从仓库根目录执行。使用 Windows v143 预设和与之匹配的 CPython、pybind11、nlohmann_json、Google Test SDK。生成器需要[构建机 Python 和 Jinja2](../../docs/命令框架与Python使用指南.md#4-构建依赖和生成)。将占位路径替换为实际安装前缀。

```powershell
cmake -S ModelingSuiteSrc --preset vc143-cpp20 -B build/parametric-only -DBUILD_REVERSE_MODELING=OFF -DCMAKE_PREFIX_PATH="<SDK 安装前缀>"
cmake --build build/parametric-only --config Release --target ParametricModelingTests
ctest --test-dir build/parametric-only -C Release --output-on-failure
```

该配置跳过逆向建模、Qt、PCL 和 OCCT。`build/parametric-only/` 存放独立构建的缓存、中间文件和测试信息。`ParametricModelingTests.exe` 及其 Python 运行库仍使用仓库根目录下的 `output/vc143-cpp20/release/`。与全仓构建共用输出时，公共依赖应来自同一套 SDK。

CTest 将此程序注册为单个 `ParametricModelingTests` 测试项。若已配置全仓 SDK，可直接在默认构建目录按产品标签单独运行。

```powershell
python envBuild.py compile release --target ParametricModelingTests
ctest --test-dir build/vc143-cpp20 -C Release --output-on-failure -L '^ParametricModelingTests$'
```

在默认配置下运行 `python envBuild.py packageAll release`，两款产品的测试会与逆向建模桌面程序一同进入[统一发布包](../../docs/envBuild命令使用指南.md#6-产物在哪怎样交付)。后续新增参数化桌面程序时，在其 `CMakeLists.txt` 中用 `rm_deploy_runtime(目标名)` 登记到同一套部署和安装规则。
