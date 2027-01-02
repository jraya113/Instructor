#include "about.hpp"
#include "graphics_check.hpp"
#include "instructor/core/version.hpp"
#include "player.hpp"
#include "preview_mode.hpp"
#include "program_icon.hpp"
#include "startup_screen.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickVTKItem.h>
#include <QQuickWindow>
#include <QSettings>
#include <QTimer>
#include <QUrl>

#include <optional>

int main(int argc, char* argv[]) {
    QQuickVTKItem::setGraphicsApi(); // Qt Quick has to draw with OpenGL, like VTK.
    QGuiApplication app(argc, argv);
    const auto version = instructor::core::Version();
    // Nobody sees these two. They name the folders and settings of the user, so they stay as they were before the new name.
    QGuiApplication::setOrganizationName(QStringLiteral("Instructor"));
    QGuiApplication::setApplicationName(QStringLiteral("Instructor Operator"));
    QGuiApplication::setApplicationVersion(QString::fromUtf8(version.data(), static_cast<qsizetype>(version.size())));
    QGuiApplication::setWindowIcon(instructor::shared::ProgramIcon(QStringLiteral("operator")));
    QQuickStyle::setStyle(QStringLiteral("Basic")); // Looks the same on every system

    // SparkAssemblerOperator [--self-test] [--picture=file.png] [--step=2] [--panel=drawing] [project or model]
    // SparkAssemblerOperator --preview=folder, which only Author uses
    QStringList arguments = QGuiApplication::arguments().mid(1);
    const bool selfTest = arguments.removeAll(QStringLiteral("--self-test")) > 0;
    const auto take = [&arguments](const QString& name) {
        const auto wanted = arguments.filter(name);
        if (wanted.isEmpty()) {
            return QString();
        }
        arguments.removeAll(wanted.first());
        return wanted.first().section(QLatin1Char('='), 1);
    };
    const QString picture = take(QStringLiteral("--picture=")); // Of the screen, once the file is open
    const int step = take(QStringLiteral("--step=")).toInt();   // What the picture shows. All three only with --self-test
    const QString panel = take(QStringLiteral("--panel="));

    if (const QString folder = take(QStringLiteral("--preview=")); !folder.isEmpty()) {
        instructor::shared::SetPreviewFolder(folder);
        // With settings of its own, and none from last time: the look is the one of the instruction.
        QGuiApplication::setApplicationName(QStringLiteral("Instructor Preview"));
        QSettings().clear();
    }

    std::optional<instructor::shared::StartupScreen> startup;
    if (!selfTest && !instructor::shared::IsPreview()) { // The author has already seen one, and waits for the preview.
        startup.emplace(QStringLiteral("operator"), QObject::tr("Operator, version %1").arg(instructor::shared::VersionText()));
        startup->Appear();
    }

    QQmlApplicationEngine engine;
    const bool opensFile = !arguments.isEmpty(); // The self-test without a file needs no 3D.
    if ((!selfTest || opensFile) && !instructor::shared::CanDraw3D()) {
        qCritical("%s", qUtf8Printable(instructor::shared::No3DText()));
        if (!selfTest) {
            if (startup) {
                startup->Leave();
            }
            QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
            engine.setInitialProperties({{QStringLiteral("text"), instructor::shared::No3DText()}});
            engine.loadFromModule("Instructor.Tablet", "MessageWindow");
            QGuiApplication::exec();
        }
        return 1;
    }
    engine.loadFromModule("Instructor.Tablet", "Main");
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
    auto* player = window ? window->findChild<instructor::tablet::Player*>() : nullptr;
    if (!player) {
        return 1;
    }
    if (startup) {
        startup->LeaveAfter(*window);
    }
    if (selfTest) { // The program ends once the screen is there, or once the file is.
        if (arguments.isEmpty()) {
            QTimer::singleShot(0, &app, &QCoreApplication::quit);
        }
        QObject::connect(player, &instructor::tablet::Player::busyChanged, &app, [player, window, picture, step, panel] {
            if (!player->IsBusy()) {
                if (step > 0) {
                    player->goTo(step);
                }
                if (!panel.isEmpty()) {
                    QMetaObject::invokeMethod(window, "showPanel", Q_ARG(QVariant, panel));
                }
                QTimer::singleShot(1000, window, [player, window, picture] {
                    const bool saved = picture.isEmpty() || window->grabWindow().save(picture);
                    QCoreApplication::exit(player->HasProject() && saved ? 0 : 1);
                });
            }
        });
    }
    if (!arguments.isEmpty()) {
        player->open(QUrl::fromLocalFile(arguments.constFirst()));
    }
    return QGuiApplication::exec();
}
