#pragma once

#include <QDialog>

class QTabWidget;

namespace instructor::desktop {

/// Shows the version of Author, and the open source software in it with the license texts.
class AboutDialog final : public QDialog {
    Q_OBJECT

public:
    /// The license texts are in `licenses`. Without any, that page says where they are.
    AboutDialog(const QString& licenses, QWidget* parent);

private:
    void AddSoftware(QTabWidget& pages);
    void AddLicenses(QTabWidget& pages, const QString& folder);
};

} // namespace instructor::desktop
