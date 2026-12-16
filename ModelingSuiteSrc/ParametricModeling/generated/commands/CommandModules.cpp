/* 文件描述：按模块清单顺序注册全部定义，不绑定业务。 */
#include "CommandModules.h"
#include "parameter/ParameterModule.h"
namespace pmcmd
{
void registerAllCommandModules(rm::CommandManager &manager)
{
    parameter::registerParameterModule(manager);
}
}
