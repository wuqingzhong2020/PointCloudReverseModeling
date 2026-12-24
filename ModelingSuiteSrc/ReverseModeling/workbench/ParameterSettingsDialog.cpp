/* 文件描述：设置 PCD 导出精度，首次使用和未知配置均使用单精度。 */
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QVBoxLayout>

#include "workbench/ParameterSettingsDialog.h"
#include "workbench/WorkbenchTheme.h"

namespace reverse::workbench
{
namespace
{
const auto precisionKey = QStringLiteral("export/cloudPrecision");
}

CloudPrecision ParameterSettingsDialog::savedPrecision()
{
    return QSettings().value(precisionKey).toString() == QStringLiteral("double")
               ? CloudPrecision::Double : CloudPrecision::Single;
}

ParameterSettingsDialog::ParameterSettingsDialog(QWidget *parent, Mode mode) : QDialog(parent), mode_(mode)
{
    const bool settings = mode == Mode::Settings;
    setObjectName(settings ? QStringLiteral("parameterSettings") : QStringLiteral("convertCloudPrecision"));
    setWindowTitle(settings ? QStringLiteral("参数设置") : QStringLiteral("点云文件精度切换"));
    setWindowIcon(WorkbenchTheme::icon(settings ? QStringLiteral("settings") : QStringLiteral("precision")));
    setMinimumWidth(380);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 20, 20, 16);
    layout->setSpacing(14);
    auto *form = new QFormLayout;
    form->setHorizontalSpacing(20);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto *choices = new QWidget(this);
    choices->setObjectName(QStringLiteral("cloudExportPrecision"));
    auto *row = new QHBoxLayout(choices);
    row->setContentsMargins(0, 0, 0, 0);
    auto *single = new QRadioButton(QStringLiteral("单精度"), choices);
    doublePrecision_ = new QRadioButton(QStringLiteral("双精度"), choices);
    single->setObjectName(QStringLiteral("singlePrecision"));
    doublePrecision_->setObjectName(QStringLiteral("doublePrecision"));
    row->addWidget(single);
    row->addWidget(doublePrecision_);
    (savedPrecision() == CloudPrecision::Double ? doublePrecision_ : single)->setChecked(true);
    form->addRow(settings ? QStringLiteral("点云导出精度") : QStringLiteral("目标精度"), choices);
    layout->addLayout(form);

    auto *hint = new QLabel(this);
    hint->setProperty("muted", true);
    hint->setWordWrap(true);
    const auto updateHint = [this, hint]
    {
        hint->setText(precision() == CloudPrecision::Single
            ? QStringLiteral("每个坐标占 4 字节，文件较小，数值可能舍入。")
            : QStringLiteral("每个坐标占 8 字节，可保留更多有效数字。"));
    };
    connect(doublePrecision_, &QRadioButton::toggled, this, updateHint);
    updateHint();
    layout->addWidget(hint);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(settings ? QStringLiteral("确定") : QStringLiteral("另存为…"));
    buttons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    connect(buttons, &QDialogButtonBox::accepted, this, &ParameterSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

CloudPrecision ParameterSettingsDialog::precision() const
{
    return doublePrecision_->isChecked() ? CloudPrecision::Double : CloudPrecision::Single;
}

void ParameterSettingsDialog::accept()
{
    if (mode_ == Mode::ConvertFile)
    {
        QDialog::accept();
        return;
    }
    QSettings settings;
    settings.setValue(precisionKey, QString::fromLatin1(cloudPrecisionName(precision())));
    settings.sync();
    if (settings.status() != QSettings::NoError)
    {
        QMessageBox::warning(this, windowTitle(), QStringLiteral("无法保存参数，请检查设置目录的写入权限。"));
        return;
    }
    QDialog::accept();
}
} // namespace reverse::workbench
