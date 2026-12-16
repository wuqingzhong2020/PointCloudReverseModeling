/* 文件描述：模块只聚合命令定义，业务回调由使用方绑定。 */
#include "parameter/ParameterModule.h"
#include "parameter/SetCommand.h"
#include "parameter/ListCommand.h"
namespace pmcmd::parameter
{
void registerParameterModule(rm::CommandManager &manager)
{
    SetCommand::registerDefinition(manager);
    ListCommand::registerDefinition(manager);
}
}
