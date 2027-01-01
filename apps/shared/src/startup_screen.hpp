#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QPointer>
#include <QRasterWindow>
#include <QString>

#include <chrono>

namespace instructor::shared {

/// The picture with the logo and the version that shows while a program starts. See docs/startup_screen.md.
class StartupScreen final : public QRasterWindow {
    Q_OBJECT

public:
    /// How long people have to see the picture when the program starts faster than that.
    static constexpr std::chrono::milliseconds kShortest{2000};

    /// `program` is "author" or "operator". `text` is the line below the name, such as the version.
    StartupScreen(const QString& program, QString text, std::chrono::milliseconds shortest = kShortest);

    /// Shows the picture, and returns once it is on the screen.
    void Appear();

    /// The window of the program is there, and can be used already. The picture stays in front of it until its time is
    /// over. It goes at once when the user clicks, touches or types, and when a dialog opens.
    void LeaveAfter(QWindow& window);
    void Leave();

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QImage picture_;
    QString text_;
    std::chrono::milliseconds shortest_;
    QElapsedTimer shown_;
    QPointer<QWindow> window_;
};

} // namespace instructor::shared
