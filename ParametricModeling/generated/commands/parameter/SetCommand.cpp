/* 文件描述：由 rm_define 生成的声明元数据和类型转换；无产品依赖。 */
#include "parameter/SetCommand.h"
namespace pmcmd::parameter
{
rm::CommandDefinition SetCommand::definition()
{
    rm::CommandDefinition d;
    d.name = name();
    d.module = "parameter";
    d.summary = "设置当前会话中的数值参数";
    d.usage = "parameter.set <name> --value <number>";
    d.description = "首次设置时创建参数，再次设置同名参数时更新其值。";
    d.returns = "float: 设置后的参数值";
    {
        rm::Parameter p;
        p.name = "name";
        p.binding = rm::Binding::Positional;
        p.option = "";
        p.position = 1;
        p.rule = [] { rm::Rule r; r.type = rm::ValueType::String; r.minSize = 1; return r; }();
        p.required = true;
        p.description = "非空参数名";
        p.unit = "";
        d.parameters.push_back(std::move(p));
    }
    {
        rm::Parameter p;
        p.name = "value";
        p.binding = rm::Binding::Option;
        p.option = "--value";
        p.position = 0;
        p.rule = [] { rm::Rule r; r.type = rm::ValueType::Number; return r; }();
        p.required = true;
        p.description = "有限数值";
        p.unit = "";
        d.parameters.push_back(std::move(p));
    }
    d.examples = { "parameter.set width --value 120.5", "rm.execute(\"parameter.set\", \"width\", value=120.5)" };
    return d;
}
SetCommand::Args SetCommand::arguments(const rm::Arguments &values)
{
    (void)values;
    Args args;
    if (const auto it = values.find("name"); it != values.end())
    {
        args.name = it->second.as<std::string>();
    }
    else { throw std::invalid_argument("Missing normalized argument: name"); }
    if (const auto it = values.find("value"); it != values.end())
    {
        args.value = it->second.as<double>();
    }
    else { throw std::invalid_argument("Missing normalized argument: value"); }
    return args;
}
}
