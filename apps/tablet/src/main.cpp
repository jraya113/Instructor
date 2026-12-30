#include "instructor/core/version.hpp"
#include "player.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickVTKItem.h>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

int main(int argc, char* argv[]) {
    QQuickVTKItem::setGraphicsApi(); // Qt Quick has to draw with OpenGL, like VTK.
    QGuiApplication app(argc, argv);
    const auto version = instructor::core::Version();
    QGuiApplication::setOrganizationName(QStringLiteral("Instructor"));
    QGuiApplication::setApplicationName(QStringLiteral("Instructor Operator"));
    QGuiApplication::setApplicationVersion(QString::fromUtf8(version.data(), static_cast<qsizetype>(version.size())));
    QQuickStyle::setStyle(QStringLiteral("Basic")); // Looks the same on every system

    // InstructorOperator [--self-test] [--picture=file.png] [project or model]
    QStringList arguments = QGuiApplication::arguments().mid(1);
    const bool selfTest = arguments.removeAll(QStringLiteral("--self-test")) > 0;
    QString picture; // Of the screen, once the file is open
    const auto wanted = arguments.filter(QStringLiteral("--picture="));
    if (!wanted.isEmpty()) {
        picture = wanted.first().section(QLatin1Char('='), 1);
        arguments.removeAll(wanted.first());
    }

    QQmlApplicationEngine engine;
    engine.loadFromModule("Instructor.Tablet", "Main");
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
    auto* player = window ? window->findChild<instructor::tablet::Player*>() : nullptr;
    if (!player) {
        return 1;
    }
    if (selfTest) { // The program ends once the screen is there, or once the file is.
        if (arguments.isEmpty()) {
            QTimer::singleShot(0, &app, &QCoreApplication::quit);
        }
        QObject::connect(player, &instructor::tablet::Player::busyChanged, &app, [player, window, picture] {
            if (!player->IsBusy()) {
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
