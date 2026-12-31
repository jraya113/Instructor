#pragma once

#include "instructor/core/project.hpp"
#include "instructor/tools/tool_library.hpp"

#include <QByteArray>
#include <QDialog>

class QComboBox;
class QLabel;
class QListWidget;

namespace instructor::desktop {

/// The picture (JPEG) of a tool in the built-in library
[[nodiscard]] QByteArray PictureOfTool(const tools::ToolChoice& tool);

/// Lets the author choose a tool from the built-in library.
class ToolDialog final : public QDialog {
    Q_OBJECT

public:
    explicit ToolDialog(QWidget* parent);

    [[nodiscard]] tools::ToolChoice Choice() const;

private:
    void ShowSizes();
    void ShowPicture();

    QListWidget* kinds_ = nullptr;
    QComboBox* sizes_ = nullptr;
    QLabel* picture_ = nullptr;
};

} // namespace instructor::desktop
