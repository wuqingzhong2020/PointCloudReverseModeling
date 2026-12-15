/* 文件描述：使用生成的强类型参数读写会话参数表，输入校验由共享命令管理器完成。 */
#include "CommandModules.h"
#include "commands/CommandBindings.h"
#include "parameter/ListCommand.h"
#include "parameter/SetCommand.h"

namespace parametric
{
void registerCommands(rm::CommandManager &manager, rm::Arguments &parameters)
{
    using pmcmd::parameter::ListCommand;
    using pmcmd::parameter::SetCommand;

    pmcmd::registerAllCommandModules(manager);
    manager.bindHandler<SetCommand>([&parameters](const rm::CommandContext &, const SetCommand::Args &args) {
        parameters.insert_or_assign(args.name, args.value);
        return rm::CommandResult{rm::ResultKind::Success, {}, {}, args.value, true};
    });
    manager.bindHandler<ListCommand>([&parameters](const rm::CommandContext &, const ListCommand::Args &) {
        return rm::CommandResult{rm::ResultKind::Success, {}, {}, parameters, false};
    });
}
} // namespace parametric
