/* 文件描述：由 rm_define 生成的声明元数据和类型转换；无产品依赖。 */
#include "parameter/ListCommand.h"
namespace pmcmd::parameter
{
rm::CommandDefinition ListCommand::definition()
{
    rm::CommandDefinition d;
    d.name = name();
    d.module = "parameter";
    d.summary = "查询当前会话中的所有参数";
    d.usage = "parameter.list";
    d.description = "";
    d.returns = "object: 参数名到数值的映射";
    d.examples = { "parameter.list", "parameters = rm.execute(\"parameter.list\")" };
    return d;
}
ListCommand::Args ListCommand::arguments(const rm::Arguments &values)
{
    (void)values;
    Args args;
    return args;
}
}
