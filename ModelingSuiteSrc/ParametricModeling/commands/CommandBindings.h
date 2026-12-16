/* 文件描述：注册参数化建模命令并绑定宿主持有的会话参数。 */
#pragma once

#include "commandManager/CommandManager.h"

namespace parametric
{
// 处理器持有参数表的引用，宿主应让该表在命令管理器的整个使用期间保持有效。
void registerCommands(rm::CommandManager &manager, rm::Arguments &parameters);
} // namespace parametric
