#pragma once

#include "instructor/share/server.hpp"

#include <QDialog>
#include <QImage>
#include <QList>
#include <QString>
#include <QTemporaryDir>

#include <functional>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;

namespace instructor::desktop {

struct Network {
    QString name;
    QString address; // Of this computer in it
};

/// The private networks that this computer is connected to
[[nodiscard]] QList<Network> PrivateNetworks();

/// Shares the instruction on the shop network while this window is open. Nothing is shared before someone presses the button.
class ShareDialog : public QDialog {
    Q_OBJECT

public:
    /// `publish` writes the instruction to a folder that does not exist yet, and gives what went wrong, or nothing.
    using Publish = std::function<QString(const QString& folder)>;

    /// Gives who keeps the notes that operators send from their browsers, about the instruction as it is now. Gives nothing
    /// when there is no shop folder. It is called right after `Publish`, and only when the author allows notes.
    using NotesFrom = std::function<share::NoteKeeper()>;

    ShareDialog(Publish publish, NotesFrom notesFrom, const QList<Network>& networks, QWidget* parent);

    /// The address that is shared, or empty.
    [[nodiscard]] const QString& Address() const { return address_; }

    void Start();
    void Stop();

signals:
    /// An operator has sent a note. Comes from a thread of the server.
    void noteArrived();

private:
    void Show(const QString& state);

    Publish publish_;
    NotesFrom notesFrom_;
    QTemporaryDir folder_; // Before the server, which stops first
    int times_ = 0;        // How often it was started. Each time has a folder of its own.
    share::Server server_;
    QString address_;
    QComboBox* networks_;
    QCheckBox* takesNotes_;
    QPushButton* button_;
    QPushButton* copy_;
    QLabel* state_;
    QLabel* code_;
};

/// The text as a QR code, with the white border that scanners need. Empty when the text is too long.
[[nodiscard]] QImage QrCode(const QString& text, int pixelsPerSquare);

} // namespace instructor::desktop
