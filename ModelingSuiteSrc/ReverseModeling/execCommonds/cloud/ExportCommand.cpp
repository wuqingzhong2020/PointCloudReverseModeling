/* 文件描述：由 rm_define 生成的声明元数据和类型转换；无产品依赖。 */
#include "cloud/ExportCommand.h"
namespace rmcmd::cloud
{
rm::CommandDefinition ExportCommand::definition()
{
    rm::CommandDefinition d;
    d.name = name();
    d.module = "cloud";
    d.summary = "导出当前点云为 PCD";
    d.usage = "cloud.export <path> [--precision single|double]";
    d.description = "按毫米导出当前完整点云的 XYZ 和可用的强度。省略精度时使用参数设置，初始为单精度。不覆盖已有文件。";
    d.returns = "object: 结果摘要；执行失败返回错误码";
    {
        rm::Parameter p;
        p.name = "path";
        p.binding = rm::Binding::Positional;
        p.option = "";
        p.position = 1;
        p.rule = [] { rm::Rule r; r.type = rm::ValueType::Path; r.minSize = 1; return r; }();
        p.required = true;
        p.description = "";
        p.unit = "";
        d.parameters.push_back(std::move(p));
    }
    {
        rm::Parameter p;
        p.name = "precision";
        p.binding = rm::Binding::Option;
        p.option = "--precision";
        p.position = 0;
        p.rule = [] { rm::Rule r; r.type = rm::ValueType::Enum; r.choices = {"single", "double"}; return r; }();
        p.required = false;
        p.description = "本次导出的精度。single 为单精度，double 为双精度。";
        p.unit = "";
        d.parameters.push_back(std::move(p));
    }
    d.examples = { "cloud.export \"D:/data/result.pcd\"", "rm.execute(\"cloud.export\", \"D:/data/result64.pcd\", precision=\"double\")" };
    return d;
}
ExportCommand::Args ExportCommand::arguments(const rm::Arguments &values)
{
    (void)values;
    Args args;
    if (const auto it = values.find("path"); it != values.end())
    {
        args.path = it->second.as<std::string>();
    }
    else { throw std::invalid_argument("Missing normalized argument: path"); }
    if (const auto it = values.find("precision"); it != values.end())
    {
        if (it->second.as<std::string>() == "single") { args.precision = PrecisionValue::Value0; }
        else if (it->second.as<std::string>() == "double") { args.precision = PrecisionValue::Value1; }
        else { throw std::invalid_argument("Unvalidated enum value"); }
    }
    return args;
}
}
