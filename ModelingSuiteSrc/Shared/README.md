# 共享命令运行时

两个产品使用同一套命令语法和校验规则。每个宿主创建自己的 `rm::CommandManager`，只有显式注册的模块可见。命令名、参数含义、状态变更和撤销策略由产品决定。

| 目标 | 源码和职责 | 依赖 |
|---|---|---|
| `RmCommandManager` | [命令库](../commandManager/include/commandManager/)，管理值类型、定义、校验、帮助、分发 | C++20 标准库，可单独构建 |
| `RmCommandRuntime` | [运行时](commandRuntime/)，提供 Python、原生命令和混合脚本执行、回显、录制与 JSON 转换 | `RmCommandManager`、CPython、pybind11、nlohmann_json、系统线程 |
| `RmCommandDefinitions` / `PmCommandDefinitions` | 从各产品的 `.rmdef` 生成描述类、参数结构和注册入口 | `RmCommandManager` |
| `ReverseModelingServices` / `ParametricCommands` | 各产品的手写业务实现 | 各自的命令定义、共享运行时和产品所需的 SDK |

## 接入与扩展

1. 在产品的 `commandDefinitions/` 中维护 `modules.json` 和 `.rmdef`。两个产品共用[声明校验器](../commandManager/generator/definition_loader.py)和[模板](../commandManager/templates/)。声明只接受字面量。类型、必填、默认值、选项、区间、数组和对象等规则见[添加命令](../../docs/命令框架与Python使用指南.md#5-添加命令)。
2. 在产品 CMake 中调用 [rm_add_command_definitions](../cmake/CommandGeneration.cmake)，为该产品指定清单、生成目录、帮助目录和目标名。生成的 `CommandModules.h` 属于对应定义目标。各产品只在自己的绑定代码中包含本产品的入口。
3. 宿主注册定义，绑定处理器和可选的统一执行回调，最后调用 `manager.freeze()`。原生命令和 `rm.execute()` 都通过该实例校验。产品负责业务校验、提交和错误返回，状态对象应覆盖处理器使用期。示例见[参数化命令绑定](../ParametricModeling/commands/CommandBindings.cpp)。
4. 在同一命令线程创建、使用并销毁 [rm::PythonRuntime](commandRuntime/PythonRuntime.h)。传入命令管理器。部署目录默认为当前可执行文件所在目录，也可显式指定含 `python/Lib`、`python/DLLs` 的目录。纯原生命令按需绕过解释器初始化。一个进程同一时间只有一个运行时可占用解释器。
5. 通过 `executeConsole`、`executeScript` 或 `executeScriptFile` 运行输入。宿主用 `rm::CommandContext` 提供输出、诊断与取消信号，可通过 `setInputReader` 接入交互输入。当前内建模块统一名为 `rm`，支持 `execute`、`execute_line` 和 `help`。脚本以宿主进程权限运行，仅执行可信输入。

[MacroRecorder](commandRuntime/MacroRecorder.h) 负责写入规范化的命令行。录制哪些操作、已有会话如何补写以及退出时的处理由宿主决定。逆向建模的实现见 [CommandService](../ReverseModeling/commands/CommandService.cpp) 和 [ReplayJournal](../ReverseModeling/commands/ReplayJournal.cpp)。

其他共用功能可在 `Shared/` 下按职责新增独立目标，让需要它的产品按需链接。现有点云识别、几何、交付和 Qt 工作台仍由逆向建模维护。
