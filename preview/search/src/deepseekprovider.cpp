// SPDX-License-Identifier: GPL-2.0-or-later
#include "deepseekprovider.h"
#include <QUuid>

DeepSeekProvider::DeepSeekProvider(QObject *parent): QObject(parent) {}
DeepSeekProvider::DeepSeekProvider(const Options &, QObject *parent): QObject(parent) {}
DeepSeekProvider::~DeepSeekProvider() = default;
QString DeepSeekProvider::mode() const { return QStringLiteral("offline"); }
bool DeepSeekProvider::ready() { return false; }
QString DeepSeekProvider::newRequestId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
bool DeepSeekProvider::submit(const QString &, const QString &, const QVariantList &) { return false; }
void DeepSeekProvider::cancel(const QString &) {}
