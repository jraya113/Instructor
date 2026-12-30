#include "instructor/core/version.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QTimer>

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    const auto version = instructor::core::Version();
    QGuiApplication::setApplicationName(QStringLiteral("Instructor"));
    QGuiApplication::setApplicationVersion(QString::fromUtf8(version.data(), static_cast<qsizetype>(version.size())));
    QQuickStyle::setStyle(QStringLiteral("Basic")); // Looks the same on every system

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Instructor.Tablet", "Main");
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    // Used by the tests: the screen is made, and the program ends.
    if (QGuiApplication::arguments().contains(QStringLiteral("--self-test"))) {
        QTimer::singleShot(0, &app, &QCoreApplication::quit);
    }
    return QGuiApplication::exec();
}
