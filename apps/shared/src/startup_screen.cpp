#include "startup_screen.hpp"

#include <QEvent>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QPainter>
#include <QScreen>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace instructor::shared {

namespace {

constexpr QSize kSize(820, 480);                 // The pictures have twice as many pixels, for sharp screens.
constexpr QRectF kTextPlace(35, 302, 265, 30);   // Below the name, where the pictures are plain blue
constexpr qreal kLargestText = 17;
constexpr qreal kLargestShare = 0.9;             // Of a small or upright screen

QRect PlaceOn(const QScreen& screen) {
    const QRect free = screen.availableGeometry();
    QRect place(QPoint(), kSize.boundedTo(kSize.scaled((free.size().toSizeF() * kLargestShare).toSize(), Qt::KeepAspectRatio)));
    place.moveCenter(free.center());
    return place;
}

} // namespace

StartupScreen::StartupScreen(const QString& program, QString text, std::chrono::milliseconds shortest)
    : picture_(QStringLiteral(":/startup/%1.jpg").arg(program)), text_(std::move(text)), shortest_(shortest) {
    // Without the focus, so that the window of the program gets it.
    setFlags(Qt::SplashScreen | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
    setTitle(QStringLiteral("Spark Assembler"));
    if (const auto* first = QGuiApplication::primaryScreen()) {
        setGeometry(PlaceOn(*first));
    }
}

void StartupScreen::Appear() {
    if (picture_.isNull()) {
        return; // The program starts just as well without it.
    }
    qApp->installEventFilter(this); // From here on, a question during the start already makes it leave.
    show();
    shown_.start();
    // Some systems show a window only a moment later.
    constexpr qint64 kLongestWait = 200; // Milliseconds
    do {
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    } while (isVisible() && !isExposed() && shown_.elapsed() < kLongestWait);
}

void StartupScreen::LeaveAfter(QWindow& window) {
    if (!isVisible()) {
        return;
    }
    window_ = &window;
    raise(); // The window has just been put in front of it.
    const auto left = shortest_ - std::chrono::milliseconds(shown_.elapsed());
    QTimer::singleShot(std::max(left, std::chrono::milliseconds(0)), this, &StartupScreen::Leave);
}

void StartupScreen::Leave() {
    qApp->removeEventFilter(this);
    hide();
    picture_ = {}; // Not needed again
}

void StartupScreen::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    // Halving a picture needs real averages, which the painter does not make by itself.
    const qreal sharpness = devicePixelRatio();
    painter.drawImage(QRectF(QPointF(), size()), picture_.scaled(size() * sharpness, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));

    painter.scale(static_cast<qreal>(width()) / kSize.width(), static_cast<qreal>(height()) / kSize.height());
    QFont font = QGuiApplication::font();
    font.setWeight(QFont::DemiBold);
    font.setPixelSize(static_cast<int>(kLargestText));
    if (const qreal needed = QFontMetricsF(font).horizontalAdvance(text_); needed > kTextPlace.width()) {
        font.setPixelSize(std::max(1, static_cast<int>(kLargestText * kTextPlace.width() / needed)));
    }
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.setFont(font);
    painter.setPen(Qt::white);
    painter.drawText(kTextPlace, Qt::AlignLeft | Qt::AlignVCenter, text_);
}

bool StartupScreen::eventFilter(QObject* watched, QEvent* event) {
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::TouchBegin:
    case QEvent::TabletPress:
    case QEvent::KeyPress:
    case QEvent::Wheel:
        Leave();
        break;
    case QEvent::Show: // A question, such as the one about work that was not saved, must not lie behind the picture.
        if (const auto* shown = qobject_cast<QWindow*>(watched); shown && shown->type() == Qt::Dialog) {
            Leave();
        }
        break;
    case QEvent::Expose: // Some systems put a new window in front only now.
        if (watched == window_) {
            raise();
        }
        break;
    case QEvent::Close:
        if (watched == window_) {
            Leave();
        }
        break;
    default:
        break;
    }
    return false;
}

} // namespace instructor::shared
