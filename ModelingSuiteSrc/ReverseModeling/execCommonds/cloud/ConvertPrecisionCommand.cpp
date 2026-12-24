/* 文件描述：由 rm_define 生成的声明元数据和类型转换；无产品依赖。 */
#include "cloud/ConvertPrecisionCommand.h"
namespace rmcmd::cloud
{
rm::CommandDefinition ConvertPrecisionCommand::definition()
{
    rm::CommandDefinition d;
    d.name = name();
    d.module = "cloud";
    d.summary = "点云文件精度切换";
    d.usage = "cloud.convert_precision <input.pcd> <output.pcd> [--precision single|double]";
    d.description = "省略目标时自动在单精度与双精度之间切换。转换浮点 XYZ 和浮点强度，保留其他字段及点阵，另存为二进制 PCD。降为单精度可能舍入，升为双精度无法恢复已舍入的小数。不修改工程或覆盖文件。";
    d.returns = "object: 当前工程摘要，转换结果写入日志";
    {
        rm::Parameter p;
        p.name = "input";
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
        p.name = "output";
        p.binding = rm::Binding::Positional;
        p.option = "";
        p.position = 2;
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
        p.description = "single 转为单精度，double 转为双精度。省略时按输入 XYZ 精度反向切换。";
        p.unit = "";
        d.parameters.push_back(std::move(p));
    }
    d.examples = { "cloud.convert_precision \"D:/data/source.pcd\" \"D:/data/single.pcd\" --precision single", "rm.execute(\"cloud.convert_precision\", \"D:/data/single.pcd\", \"D:/data/double.pcd\", precision=\"double\")" };
    return d;
}
ConvertPrecisionCommand::Args ConvertPrecisionCommand::arguments(const rm::Arguments &values)
{
    (void)values;
    Args args;
    if (const auto it = values.find("input"); it != values.end())
    {
        args.input = it->second.as<std::string>();
    }
    else { throw std::invalid_argument("Missing normalized argument: input"); }
    if (const auto it = values.find("output"); it != values.end())
    {
        args.output = it->second.as<std::string>();
    }
    else { throw std::invalid_argument("Missing normalized argument: output"); }
    if (const auto it = values.find("precision"); it != values.end())
    {
        if (it->second.as<std::string>() == "single") { args.precision = PrecisionValue::Value0; }
        else if (it->second.as<std::string>() == "double") { args.precision = PrecisionValue::Value1; }
        else { throw std::invalid_argument("Unvalidated enum value"); }
    }
    return args;
}
}
