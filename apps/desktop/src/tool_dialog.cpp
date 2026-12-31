#include "tool_dialog.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace instructor::desktop {

QByteArray PictureOfTool(const tools::ToolChoice& tool) {
    QFile file(QStringLiteral(":/tools/") + QString::fromStdString(tools::PictureFile(tool)));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

ToolDialog::ToolDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Tool library"));
    kinds_ = new QListWidget(this);
    kinds_->setObjectName(QStringLiteral("toolKinds"));
    for (const auto& kind : tools::ToolKinds()) {
        kinds_->addItem(QString::fromStdString(kind.name));
    }
    kinds_->setMinimumWidth(kinds_->sizeHintForColumn(0) + 2 * kinds_->frameWidth() + 24); // Wide enough for every name
    sizes_ = new QComboBox(this);
    sizes_->setObjectName(QStringLiteral("toolSizes"));
    picture_ = new QLabel(this);
    picture_->setFixedSize(480, 360);
    picture_->setAlignment(Qt::AlignCenter);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    buttons->addButton(tr("Add to step"), QDialogButtonBox::AcceptRole)->setDefault(true);

    auto* right = new QVBoxLayout;
    right->addWidget(sizes_);
    right->addWidget(picture_);
    auto* columns = new QHBoxLayout;
    columns->addWidget(kinds_);
    columns->addLayout(right);
    auto* rows = new QVBoxLayout(this);
    rows->addLayout(columns);
    rows->addWidget(buttons);

    connect(kinds_, &QListWidget::currentRowChanged, this, &ToolDialog::ShowSizes);
    connect(kinds_, &QListWidget::itemDoubleClicked, this, &QDialog::accept);
    connect(sizes_, &QComboBox::currentIndexChanged, this, &ToolDialog::ShowPicture);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    kinds_->setCurrentRow(0);
}

tools::ToolChoice ToolDialog::Choice() const {
    const auto& kind = tools::ToolKinds().at(static_cast<std::size_t>(kinds_->currentRow()));
    return {kind.id, kind.sizes.at(static_cast<std::size_t>(sizes_->currentIndex()))};
}

void ToolDialog::ShowSizes() {
    {
        const QSignalBlocker quiet(sizes_);
        sizes_->clear();
        for (const auto& size : tools::ToolKinds().at(static_cast<std::size_t>(kinds_->currentRow())).sizes) {
            sizes_->addItem(QString::fromStdString(size));
        }
    }
    ShowPicture();
}

void ToolDialog::ShowPicture() {
    QPixmap picture;
    picture.loadFromData(PictureOfTool(Choice()));
    picture_->setPixmap(picture);
}

} // namespace instructor::desktop
