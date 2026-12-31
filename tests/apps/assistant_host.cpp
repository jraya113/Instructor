// Author without a window on the screen, for trying the AI connection with a real model through instructor-connect.
//   instructor_assistant_host
// INSTRUCTOR_CONNECTION_FILE must name a file, so that an Author in use keeps its own connection. Runs until it is ended.

#include "main_window.hpp"

#include <QApplication>
#include <QSettings>
#include <QSurfaceFormat>
#include <QTemporaryDir>

#include <QVTKOpenGLNativeWidget.h>

#include <iostream>

int main(int argc, char* argv[]) {
    if (!qEnvironmentVariableIsSet("INSTRUCTOR_CONNECTION_FILE")) {
        std::cerr << "INSTRUCTOR_CONNECTION_FILE is missing\n";
        return 1;
    }
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());
    QApplication app(argc, argv);
    const QTemporaryDir settings; // Not those of the person who uses this computer
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    instructor::desktop::MainWindow window;
    if (const QString problem = window.StartAssistant(); !problem.isEmpty()) {
        std::cerr << problem.toStdString() << '\n';
        return 1;
    }
    return QApplication::exec();
}