/* 文件描述：在独立的参数化建模会话中验证命令隔离、参数约束和 Python 混合脚本。 */
#include <limits>
#include <string>

#include <gtest/gtest.h>

#include "commandRuntime/PythonRuntime.h"
#include "commands/CommandBindings.h"

namespace
{
class ParametricCommands : public testing::Test
{
  protected:
    void SetUp() override
    {
        parametric::registerCommands(manager, parameters);
        manager.freeze();
    }

    rm::Arguments parameters;
    rm::CommandManager manager;
};

TEST_F(ParametricCommands, HelpAndValidationDoNotModifyParameters)
{
    const auto help = manager.executeLine("help parameter.set");
    EXPECT_EQ(help.kind, rm::ResultKind::Help);
    EXPECT_NE(help.message.find("--value"), std::string::npos);
    EXPECT_EQ(manager.executeLine("cloud.import sample.pcd").code, "unknown_command");
    EXPECT_EQ(manager.executeLine("parameter.set width").code, "missing_argument");
    EXPECT_EQ(manager.executeLine("parameter.set width --value abc").code, "invalid_value");
    EXPECT_EQ(manager.execute("parameter.set", {""}, {{"value", 1}}).code, "invalid_value");
    const auto nonFinite = manager.execute("parameter.set", {"width"},
                                           {{"value", std::numeric_limits<double>::infinity()}});
    EXPECT_EQ(nonFinite.code, "invalid_value");
    EXPECT_TRUE(parameters.empty());
}

TEST_F(ParametricCommands, NativeAndPythonCommandsShareSessionAndRules)
{
    rm::PythonRuntime python(manager);
    const auto script = python.executeScript(R"PY(
parameter.set width --value 120.5
width = rm.execute("parameter.list")["width"]
updated = rm.execute("parameter.set", "width", value=width * 2)
assert updated == 241
assert "--value" in rm.help("parameter.set")
)PY", {});
    ASSERT_TRUE(script.ok()) << script.message;
    const auto rejected = python.execute(R"(rm.execute("parameter.set", "width", value=True))", {});
    EXPECT_EQ(rejected.code, "invalid_value");
    EXPECT_FALSE(rejected.committed);
    ASSERT_TRUE(rejected.value.is<rm::Arguments>());
    EXPECT_EQ(rejected.value.as<rm::Arguments>().at("parameter"), rm::Value("value"));

    const auto listed = manager.executeLine("parameter.list");
    ASSERT_TRUE(listed.ok()) << listed.message;
    EXPECT_FALSE(listed.committed);
    EXPECT_DOUBLE_EQ(listed.value.as<rm::Arguments>().at("width").as<double>(), 241.0);
}
} // namespace
