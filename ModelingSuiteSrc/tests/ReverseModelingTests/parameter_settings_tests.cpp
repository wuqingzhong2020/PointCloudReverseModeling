/* 文件描述：核对工作台入口、首次默认值、确认持久化和取消操作。 */
#include <QAction>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <gtest/gtest.h>

#include "TestApplication.h"
#include "workbench/ParameterSettingsDialog.h"
#include "workbench/WorkbenchActions.h"

namespace
{
using namespace reverse;
using namespace reverse::workbench;

TEST(ParameterSettings, ActionsAreAvailableWithIconsAndHelp)
{
    tests::ensureTestApplication();
    WorkbenchActions actions(nullptr);
    for (const auto id : {ActionId::ParameterSettings, ActionId::ConvertCloudPrecision})
    {
        auto *action = actions.get(id);
        ASSERT_NE(action, nullptr);
        EXPECT_TRUE(action->isEnabled());
        EXPECT_FALSE(action->icon().isNull());
        EXPECT_TRUE(action->toolTip().contains(QStringLiteral("精度")));
    }
    EXPECT_EQ(actions.get(ActionId::ParameterSettings)->text(), QStringLiteral("参数设置"));
    EXPECT_EQ(actions.get(ActionId::ConvertCloudPrecision)->text(), QStringLiteral("点云文件精度切换"));
}

TEST(ParameterSettings, DefaultSinglePersistsOnlyOnConfirmation)
{
    tests::ensureTestApplication();
    QSettings().remove(QStringLiteral("export/cloudPrecision"));
    ParameterSettingsDialog dialog;
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("参数设置"));
    auto *single = dialog.findChild<QRadioButton *>(QStringLiteral("singlePrecision"));
    auto *dbl = dialog.findChild<QRadioButton *>(QStringLiteral("doublePrecision"));
    ASSERT_NE(single, nullptr);
    ASSERT_NE(dbl, nullptr);
    EXPECT_EQ(single->text(), QStringLiteral("单精度"));
    EXPECT_EQ(dbl->text(), QStringLiteral("双精度"));
    EXPECT_TRUE(single->isChecked());
    EXPECT_EQ(dialog.precision(), CloudPrecision::Single);
    dbl->click();
    EXPECT_EQ(dialog.precision(), CloudPrecision::Double);
    auto *buttons = dialog.findChild<QDialogButtonBox *>();
    ASSERT_NE(buttons, nullptr);
    buttons->button(QDialogButtonBox::Ok)->click();
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    ParameterSettingsDialog reopened;
    EXPECT_EQ(reopened.precision(), CloudPrecision::Double);
    reopened.findChild<QRadioButton *>(QStringLiteral("singlePrecision"))->click();
    reopened.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Cancel)->click();
    EXPECT_EQ(ParameterSettingsDialog::savedPrecision(), CloudPrecision::Double);
    ParameterSettingsDialog conversion(nullptr, ParameterSettingsDialog::Mode::ConvertFile);
    EXPECT_EQ(conversion.windowTitle(), QStringLiteral("点云文件精度切换"));
    conversion.findChild<QRadioButton *>(QStringLiteral("singlePrecision"))->click();
    conversion.accept();
    EXPECT_EQ(conversion.precision(), CloudPrecision::Single);
    EXPECT_EQ(ParameterSettingsDialog::savedPrecision(), CloudPrecision::Double);
    QSettings().remove(QStringLiteral("export/cloudPrecision"));
}
} // namespace
