// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QVariant>

#include <memory>

class QNetworkAccessManager;
class QNetworkReply;

// Offline adapter for the existing UI. No token, network or account access.
class DeepSeekProvider final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString mode READ mode NOTIFY modeChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)

public:
    struct Options {
        QNetworkAccessManager *network = nullptr;
        int connectTimeoutMs = 0;
        int inactivityTimeoutMs = 0;
        int overallTimeoutMs = 0;
    };

    static constexpr int kDefaultConnectTimeoutMs = 10000;
    static constexpr int kDefaultInactivityTimeoutMs = 15000;
    static constexpr int kDefaultOverallTimeoutMs = 45000;
    static constexpr int kMaxPromptBytes = 8192;
    static constexpr int kMaxHistoryMessages = 32;
    static constexpr int kMaxMessageBytes = 16384;
    static constexpr int kMaxHistoryBytes = 65536;
    static constexpr int kMaxTokens = 1024;
    static constexpr int kMaxKeyFileBytes = 1024;
    static constexpr int kMaxKeyBytes = 512;

    explicit DeepSeekProvider(QObject *parent = nullptr);
    explicit DeepSeekProvider(const Options &options, QObject *parent = nullptr);
    ~DeepSeekProvider() override;

    QString mode() const;
    bool ready();

    Q_INVOKABLE QString newRequestId();
    Q_INVOKABLE bool submit(const QString &id, const QString &prompt,
                            const QVariantList &history);
    Q_INVOKABLE void cancel(const QString &id);

Q_SIGNALS:
    void modeChanged();
    void readyChanged();
    void chunk(const QString &id, const QString &text);
    void completed(const QString &id);
    void failed(const QString &id, const QString &code);
};
