#include "about.hpp"
#include "app_look.hpp"
#include "graphics_check.hpp"
#include "instructor/core/version.hpp"
#include "main_window.hpp"
#include "program_icon.hpp"
#include "startup_screen.hpp"

#include <QApplication>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QStyleHints>
#include <QSurfaceFormat>
#include <QTimer>
#include <QVTKOpenGLNativeWidget.h>
#include <QWindow>

#include <optional>

int main(int argc, char* argv[]) {
    // VTK needs this format. Without samples, because some Windows graphics drivers show a black view with them.
    QSurfaceFormat format = QVTKOpenGLNativeWidget::defaultFormat();
    format.setSamples(0);
    QSurfaceFormat::setDefaultFormat(format);

    QApplication app(argc, argv);
    const auto version = instructor::core::Version();
    // Nobody sees these two. They name the folders and settings of the user, so they stay as they were before the new name.
    QApplication::setOrganizationName(QStringLiteral("Instructor"));
    QApplication::setApplicationName(QStringLiteral("Instructor Author"));
    QApplication::setApplicationVersion(QString::fromUtf8(version.data(), static_cast<qsizetype>(version.size())));
    QApplication::setWindowIcon(instructor::shared::ProgramIcon(QStringLiteral("author")));
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion"))); // Looks the same on every system

    const auto applyLook = [] { instructor::desktop::Apply(instructor::desktop::LoadAppLook()); };
    applyLook();
    // Queued, because Qt changes its colors after this signal when the system turns dark or light.
    QObject::connect(QApplication::styleHints(), &QStyleHints::colorSchemeChanged, &app, applyLook, Qt::QueuedConnection);

    // SparkAssemblerAuthor [--self-test] [--picture=file.png] [--publish=file.html] [--pdf=file.pdf] [model]
    QStringList arguments = QApplication::arguments().mid(1);
    const bool selfTest = arguments.removeAll(QStringLiteral("--self-test")) > 0;
    const auto take = [&arguments](const QString& name) {
        const auto wanted = arguments.filter(name);
        if (wanted.isEmpty()) {
            return QString();
        }
        arguments.removeAll(wanted.first());
        return wanted.first().section(QLatin1Char('='), 1);
    };
    const QString picture = take(QStringLiteral("--picture=")); // Of the window, once the model is open
    const QString page = take(QStringLiteral("--publish="));    // The instruction for browsers
    const QString pdf = take(QStringLiteral("--pdf="));         // The instruction for paper. All three only with --self-test

    std::optional<instructor::shared::StartupScreen> startup;
    if (!selfTest) {
        startup.emplace(QStringLiteral("author"), QObject::tr("Author, version %1").arg(instructor::shared::VersionText()));
        startup->Appear();
    }

    const bool opensFile = !arguments.isEmpty(); // The self-test without a file needs no 3D.
    if ((!selfTest || opensFile) && !instructor::shared::CanDraw3D()) {
        qCritical("%s", qUtf8Printable(instructor::shared::No3DText()));
        if (!selfTest) {
            QMessageBox::critical(nullptr, QStringLiteral("Spark Assembler Author"), instructor::shared::No3DText());
        }
        return 1;
    }

    instructor::desktop::MainWindow window;
    window.show();
    if (startup) {
        startup->LeaveAfter(*window.windowHandle());
    }

    // Used by the tests: the program ends once the window is there, or once the model is.
    if (selfTest) {
        if (arguments.isEmpty()) {
            QTimer::singleShot(0, &app, [&window] { QApplication::exit(window.isVisible() ? 0 : 1); });
        }
        QObject::connect(&window, &instructor::desktop::MainWindow::opened, &app,
                         [&window, picture, page, pdf](const QString& problem) {
                             QTimer::singleShot(500, &window, [&window, picture, page, pdf, problem] {
                                 const bool saved = (picture.isEmpty() || window.grab().save(picture)) &&
                                                    (page.isEmpty() || window.PublishTo(page, true)) &&
                                                    (pdf.isEmpty() || window.ExportPdfTo(pdf, {}).isEmpty());
                                 QApplication::exit(problem.isEmpty() && saved ? 0 : 1);
                             });
                         });
    } else {
        QObject::connect(&window, &instructor::desktop::MainWindow::opened, &window, [&window](const QString& problem) {
            if (!problem.isEmpty()) {
                QMessageBox box(QMessageBox::Warning, QObject::tr("The model cannot be opened"), problem, QMessageBox::Ok, &window);
                box.setTextFormat(Qt::PlainText);
                box.exec();
            }
        });
        window.StartRecovery(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/recovery"));
        window.StartAssistantIfWanted();
        window.OfferRecovery(arguments.value(0)); // Opens the file afterwards.
    }
    if (selfTest && !arguments.isEmpty()) {
        window.OpenFile(arguments.first());
    }
    return QApplication::exec();
}
