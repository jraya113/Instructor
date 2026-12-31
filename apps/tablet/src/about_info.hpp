#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace instructor::tablet {

/// Gives AboutView.qml the version, the open source software and the license texts.
class AboutInfo : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString version READ Version CONSTANT)
    Q_PROPERTY(QString text READ Text CONSTANT)
    Q_PROPERTY(QVariantList software READ Software CONSTANT) // Each with name, details and use
    Q_PROPERTY(QString folder MEMBER folder_ NOTIFY folderChanged)
    Q_PROPERTY(QStringList licenses READ Licenses NOTIFY folderChanged)

public:
    using QObject::QObject;

    [[nodiscard]] static QString Version();
    [[nodiscard]] static QString Text();
    [[nodiscard]] static QVariantList Software();
    [[nodiscard]] QStringList Licenses() const;

    /// The license text in lines, because some are too long for one text on the screen
    Q_INVOKABLE [[nodiscard]] QStringList linesOf(const QString& license) const;

signals:
    void folderChanged();

private:
    QString folder_ = DefaultFolder();
    [[nodiscard]] static QString DefaultFolder();
};

} // namespace instructor::tablet
