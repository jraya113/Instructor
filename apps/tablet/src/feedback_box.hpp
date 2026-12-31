#pragma once

#include "instructor/feedback/feedback.hpp"
#include "marked_picture.hpp"
#include "player.hpp"

#include <QFutureWatcher>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace instructor::tablet {

/// Sends notes about the step to the author of the instruction, and shows what became of them. See docs/feedback.md.
class FeedbackBox : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(instructor::tablet::Player* player READ GetPlayer WRITE SetPlayer NOTIFY playerChanged)
    Q_PROPERTY(bool open READ IsOpen NOTIFY openChanged)
    Q_PROPERTY(QImage screen READ Screen NOTIFY openChanged)
    Q_PROPERTY(QStringList things READ Things NOTIFY thingsChanged)
    Q_PROPERTY(QString operatorName READ OperatorName NOTIFY openChanged)
    Q_PROPERTY(bool hasShop READ HasShop NOTIFY shopChanged)
    Q_PROPERTY(QVariantList notes READ Notes NOTIFY notesChanged)
    Q_PROPERTY(QString problem READ Problem NOTIFY problemChanged)
    Q_PROPERTY(QString result READ Result NOTIFY resultChanged)

public:
    explicit FeedbackBox(QObject* parent = nullptr);
    ~FeedbackBox() override;

    /// Begins a note with a picture of the window that `item` is in.
    Q_INVOKABLE void begin(QQuickItem* item);
    /// Adds the part to the things that the note can be about.
    Q_INVOKABLE void addThing(const QString& name);
    /// Keeps the note and sends it. `kind` is the name of a feedback::Kind in small letters. Tells if it did, and else
    /// `problem` says why not.
    Q_INVOKABLE bool send(const QString& kind, const QString& text, const QStringList& about, const QString& name, instructor::tablet::MarkedPicture* picture);
    Q_INVOKABLE void cancel();
    /// Reads the notes of the shop and sends those that wait here. Also after someone chose another shop folder.
    Q_INVOKABLE void refresh();

    [[nodiscard]] Player* GetPlayer() const { return player_; }
    void SetPlayer(Player* player);
    [[nodiscard]] bool IsOpen() const { return isOpen_; }
    [[nodiscard]] QImage Screen() const { return screen_; }
    [[nodiscard]] QStringList Things() const { return things_; } // Tools, fasteners and parts of the step
    [[nodiscard]] QString OperatorName() const { return name_; }
    [[nodiscard]] bool HasShop() const;
    /// Those on this step, the latest first: each with kind, text, about, name, day, state, answer, and waits, which
    /// means that it is only on this device. Notes that were answered go away after some days.
    [[nodiscard]] QVariantList Notes() const;
    [[nodiscard]] QString Problem() const { return problem_; } // Why the note cannot be sent
    [[nodiscard]] QString Result() const { return result_; }   // What became of the last note. Empty after some time

    void WaitUntilRead();

signals:
    void playerChanged();
    void openChanged();
    void thingsChanged();
    void shopChanged();
    void notesChanged();
    void problemChanged();
    void resultChanged();

private:
    /// What a second thread finds, because the network can be slow
    struct Exchange {
        bool isReached = false; // The shop folder
        std::string problem;    // With sending
        feedback::Found shop;
        feedback::Found device; // Only what could not be sent
    };
    [[nodiscard]] static Exchange ExchangeWith(const std::filesystem::path& shop, const std::filesystem::path& device);

    void Close();
    void Finish(const Exchange& exchange);
    void SetProblem(const QString& problem);
    void SetResult(const QString& result);
    void AddNotes(const std::vector<feedback::Message>& messages, bool waits, QVariantList& all) const;

    QPointer<Player> player_;
    bool isOpen_ = false;
    QImage screen_;
    QStringList things_;
    QString name_; // Of the operator, as typed last
    QString problem_;
    QString result_;
    bool tellsResult_ = false; // A note was written since the last exchange began.
    bool again_ = false;       // Something changed while the exchange was running.
    Exchange last_;
    QFutureWatcher<Exchange> exchanging_;
    QTimer timer_;
    QTimer forget_; // The result
};

} // namespace instructor::tablet
