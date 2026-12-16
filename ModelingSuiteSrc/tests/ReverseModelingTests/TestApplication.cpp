/* 文件描述：控件测试共用一个 QApplication，布局配置仅写入临时目录。 */
#include "TestApplication.h"

#include <QApplication>
#include <QSettings>
#include <QTemporaryDir>

#include "workbench/WorkbenchTheme.h"

namespace reverse::tests
{
namespace
{
struct TestApplication
{
    int argc = 1;
    char name[sizeof("ReverseModelingTests")] = "ReverseModelingTests";
    char *argv[2] = {name, nullptr};
    QTemporaryDir settings;
    QApplication app{argc, argv};

    TestApplication()
    {
        if (!settings.isValid()) qFatal("Cannot create temporary test settings directory");
        QCoreApplication::setOrganizationName("ReverseModelingTests");
        QCoreApplication::setApplicationName("ReverseModelingTests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        workbench::WorkbenchTheme::apply(app);
    }
};
} // namespace

void ensureTestApplication()
{
    static TestApplication instance;
}
} // namespace reverse::tests
