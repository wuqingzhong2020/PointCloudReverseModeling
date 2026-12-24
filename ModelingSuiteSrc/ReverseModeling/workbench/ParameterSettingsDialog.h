/* 文件描述：工作区参数设置，在确认时保存偏好，不改变工程或已有文件。 */
#pragma once

#include <QDialog>

#include "core/Types.h"

class QRadioButton;

namespace reverse::workbench
{
class ParameterSettingsDialog final : public QDialog
{
  public:
    enum class Mode { Settings, ConvertFile };
    explicit ParameterSettingsDialog(QWidget *parent = nullptr, Mode mode = Mode::Settings);
    [[nodiscard]] static CloudPrecision savedPrecision();
    [[nodiscard]] CloudPrecision precision() const;
    void accept() override;

  private:
    Mode mode_;
    QRadioButton *doublePrecision_;
};
} // namespace reverse::workbench
