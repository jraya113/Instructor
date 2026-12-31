#pragma once

#include "instructor/share/phone_inbox.hpp"
#include "share_dialog.hpp"

#include <QDialog>
#include <QList>
#include <QString>
#include <QTemporaryDir>

#include <functional>
#include <mutex>
#include <vector>

class QComboBox;
class QLabel;
class QListWidget;

namespace instructor::desktop {

/// Takes pictures and videos from a phone, which opens a page with the QR code in this window. The phone needs no app.
/// Files can only arrive while the window is open.
class PhoneDialog final : public QDialog {
    Q_OBJECT

public:
    /// Adds a file to the step with this ID, and gives what went wrong, or nothing.
    using Add = std::function<QString(const QString& stepId, const QString& path)>;

    /// The HTML of `page` can be empty. Then it is the page that comes with Author.
    PhoneDialog(share::PhonePage page, Add add, const QList<Network>& networks, QWidget* parent);
    ~PhoneDialog() override;

    /// The address that the code stands for, or empty.
    [[nodiscard]] const QString& Address() const { return address_; }

private:
    void Start(); // On the chosen network
    void Stop();
    void TakeIn(); // The files that have arrived
    [[nodiscard]] QString NameOf(const std::string& stepId) const;

    share::PhonePage page_;
    Add add_;
    QTemporaryDir folder_; // Before the inbox, which stops first
    std::mutex guard_;     // For the next one, because files arrive on another thread
    std::vector<share::PhoneFile> arrived_;
    share::PhoneInbox inbox_;
    QString address_;
    QComboBox* networks_ = nullptr;
    QLabel* state_ = nullptr;
    QLabel* code_ = nullptr;
    QListWidget* files_ = nullptr;
};

} // namespace instructor::desktop
