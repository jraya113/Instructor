#include "about_dialog.hpp"

#include "about.hpp"
#include "program_icon.hpp"

#include <QApplication>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QSplitter>
#include <QTabWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace instructor::desktop {

AboutDialog::AboutDialog(const QString& licenses, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("About Spark Assembler Author"));
    resize(860, 560);
    auto* rows = new QVBoxLayout(this);
    auto* top = new QHBoxLayout();
    top->setSpacing(20);
    auto* logo = new QLabel(this);
    logo->setObjectName(QStringLiteral("aboutLogo"));
    logo->setPixmap(shared::ProgramLogo(104, devicePixelRatio()));
    top->addWidget(logo);
    auto* names = new QVBoxLayout();
    top->addLayout(names, 1);
    rows->addLayout(top);
    auto* name = new QLabel(QStringLiteral("Spark Assembler Author"), this);
    QFont large = name->font();
    large.setPointSizeF(1.6 * large.pointSizeF());
    large.setBold(true);
    name->setFont(large);
    names->addStretch();
    names->addWidget(name);
    auto* version = new QLabel(tr("Version %1").arg(shared::VersionText()), this);
    version->setObjectName(QStringLiteral("version"));
    version->setTextInteractionFlags(Qt::TextSelectableByMouse); // For a message about a mistake
    names->addWidget(version);
    names->addStretch();
    auto* text = new QLabel(tr("Writes work instructions for assembly, made from 3D models.") + QStringLiteral("\n\n") + shared::OpenSourceText(), this);
    text->setTextFormat(Qt::PlainText);
    text->setTextInteractionFlags(Qt::TextSelectableByMouse);
    text->setWordWrap(true);
    rows->addWidget(text);

    auto* pages = new QTabWidget(this);
    AddSoftware(*pages);
    AddLicenses(*pages, licenses);
    rows->addWidget(pages, 1);
    auto* end = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(end, &QDialogButtonBox::rejected, this, &QDialog::reject);
    rows->addWidget(end);
}

void AboutDialog::AddSoftware(QTabWidget& pages) {
    auto* list = new QTreeWidget(&pages);
    list->setObjectName(QStringLiteral("software"));
    list->setHeaderLabels({tr("Software"), tr("Version"), tr("License"), tr("Used for")});
    list->setRootIsDecorated(false);
    list->setAlternatingRowColors(true);
    for (const auto& each : shared::OpenSourceSoftware()) {
        const QStringList cells{each.name, each.version, each.license, each.use};
        auto* row = new QTreeWidgetItem(list, cells);
        for (int column = 0; column < cells.size(); ++column) {
            row->setToolTip(column, cells[column]); // Some are longer than their column.
        }
    }
    const int widths[]{230, 130, 190};
    for (int column = 0; column < 3; ++column) {
        list->setColumnWidth(column, widths[column]);
    }
    pages.addTab(list, tr("Open source software"));
}

void AboutDialog::AddLicenses(QTabWidget& pages, const QString& folder) {
    auto* page = new QSplitter(&pages);
    auto* names = new QListWidget(page);
    names->setObjectName(QStringLiteral("licenses"));
    names->addItems(shared::LicensesIn(folder));
    auto* text = new QPlainTextEdit(page);
    text->setObjectName(QStringLiteral("licenseText"));
    text->setReadOnly(true);
    page->setStretchFactor(1, 1);
    page->setSizes({200, 600});
    connect(names, &QListWidget::currentTextChanged, text, [text, folder](const QString& name) { text->setPlainText(shared::LicenseText(folder, name)); });
    if (names->count() > 0) {
        names->setCurrentRow(0);
    } else {
        text->setPlainText(tr("The license texts are in the folder \"licenses\" of the download. This copy of the program does not have it."));
    }
    pages.addTab(page, tr("License texts"));
}

} // namespace instructor::desktop
