// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLibrary>
#include <QProcess>
#include <QStandardPaths>

// No Dolphin or KIO dependencies for the style in other Qt applications.
namespace saikot1Preview {
inline bool enabled()
{
    const auto config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    // A long-running Dolphin may keep the old style loaded through a theme
    // change. The new global package takes precedence until it reloads.
    QFile package(config + QStringLiteral("/kdedefaults/package"));
    if (package.open(QFile::ReadOnly)) {
        const auto name = package.read(256).trimmed();
        if (!name.isEmpty() && name != "org.saiko.t1.dark" && name != "org.saiko.t1.light")
            return false;
    }
    QFile prefs(config + QStringLiteral("/saiko-t1/desktop.json"));
    if (!prefs.exists()) return true;
    if (!prefs.open(QFile::ReadOnly)) return false;
    const auto doc = QJsonDocument::fromJson(prefs.read(65536));
    return doc.isObject() && doc.object().value(QStringLiteral("quickLook")).toBool(true);
}

inline bool handle(QObject *watched, QKeyEvent *key)
{
    if (key->key() != Qt::Key_Space || key->modifiers() != Qt::NoModifier
        || QApplication::applicationName().compare(QStringLiteral("dolphin"), Qt::CaseInsensitive) != 0
        || !watched || watched != QApplication::focusWidget()) return false;
    auto *focus = QApplication::focusWidget();
    if (!focus->inherits("KItemListContainer") || !focus->window()->inherits("DolphinMainWindow") || QApplication::activeModalWidget()
        || QApplication::activePopupWidget()) return false;
    QWidget *view = focus;
    while (view && !view->inherits("DolphinView")) view = view->parentWidget();
    if (!view || QByteArrayView(view->metaObject()->className()) != "DolphinView" || !enabled()) return false;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                      + QStringLiteral("/saiko-t1/preview/");
    const QString runner = dir + QStringLiteral("saikot1-preview");
    if (!QFileInfo(runner).isExecutable() || !QFileInfo::exists(dir + QStringLiteral("Main.qml"))) return false;
    using Selection = bool (*)(const QWidget *, QString *);
    const auto selection = reinterpret_cast<Selection>(
        QLibrary::resolve(dir + QStringLiteral("saikot1-dolphin.so"), "saikot1SelectedFile"));
    QString path;
    if (!selection || !selection(view, &path)) return false;
    if (key->type() == QEvent::KeyPress && !key->isAutoRepeat()
        && !QProcess::startDetached(runner, {path})) return false;
    key->accept();
    return true;
}
}
