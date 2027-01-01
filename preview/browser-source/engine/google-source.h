// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "omnibox.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QPointer>
#include <QSslConfiguration>
#include <functional>
#include <utility>
#include <memory>

// This source is entirely separate from the WebEngine profile and the
// typed-sites index. No user agent impersonation, accounts or tracking IDs.
// OpenSearch JSON in UTF-8. Keep the system Qt user agent. The previous
// output-only request returned HTTP 400. Treat service errors as no results.
namespace Remote {
constexpr int delayMs=260, maximumBytes=16384, timeoutMs=1700;
inline bool query(const QString &raw) {
    // Only after opt-in and a physical edit. A plain word may still become
    // a hostname later. Reject it as soon as it has address syntax.
    if (raw.isEmpty() || raw.size()>68 || !raw.isValidUtf16()) return false;
    static const QRegularExpression vowel(QStringLiteral("[aeiouyаеёиоуыэюя]"));
    static const QRegularExpression phrase(QStringLiteral(
        R"(\A[A-Za-zА-Яа-яЁё]{1,18}(?: [A-Za-zА-Яа-яЁё]{1,18}){0,7}\z)"));
    static const QRegularExpression secret(QStringLiteral(
        R"(\A(?:auth|authorization|cookie|credentials?|access|api|otp|totp|jwt|login|secret|accounts?|pass(?:word|phrase|wd)?|user(?:name)?|key|token|bearer|session|reset|invite|signed|oauth|sso|ssid|sudo|ssh|pin|private|internal|intranet|localhost|local(?:domain)?|office|corp|arpa|lan|admin|home|vpn|router|www|https?|ftp|file|mailto|data|javascript|парол[ьяеию]|секрет|приватн\p{L}*|ключ\p{L}*|аккаунт|токен|логин|почт[аыеу]|адрес|код|пин|доступ\p{L}*|сервер)\z)"),
        QRegularExpression::CaseInsensitiveOption);
    if (!phrase.match(raw).hasMatch()) return false;
    const auto parts=raw.split(u' ');
    for (const auto &word:parts) {
        const auto lower=word.toLower();
        if (secret.match(lower).hasMatch() || lower.contains("token") ||
            lower.contains("password") || lower.contains("secret") || lower.contains("apikey") ||
            lower.contains("localhost") || lower.contains("парол") || lower.contains("токен")) return false;
        int caps=0,latin=0,cyrillic=0;
        for (auto c:word) {
            caps+=c.isUpper();
            if (c.unicode()<128) ++latin; else ++cyrillic;
        }
        if ((latin && cyrillic) || (caps>1 && (caps!=word.size() || caps>5))) return false;
        if (word.size()>=7 && !lower.contains(vowel)) return false;
    }
    return Omni::classify(raw).kind==Omni::Kind::Search;
}
inline QUrl endpoint(const QString &raw) {
    if (!query(raw)) return {};
    return QUrl::fromEncoded("https://suggestqueries.google.com/complete/search?client=firefox&oe=utf-8&q="+
                             QUrl::toPercentEncoding(raw),QUrl::StrictMode);
}
inline QNetworkRequest request(const QUrl &target) {
    QNetworkRequest req(target);
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute,QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute,QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::AuthenticationReuseAttribute,QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::UseCredentialsAttribute,false);
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute,QNetworkRequest::AlwaysNetwork);
    req.setAttribute(QNetworkRequest::CacheSaveControlAttribute,false);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    req.setRawHeader("Accept","application/json, application/x-suggestions+json, text/javascript");
    req.setRawHeader("Accept-Encoding","identity");
    req.setRawHeader("Cache-Control","no-store");
    req.setTransferTimeout(timeoutMs);
    QSslConfiguration tls=QSslConfiguration::defaultConfiguration();
    tls.setPeerVerifyMode(QSslSocket::VerifyPeer);
    tls.setProtocol(QSsl::TlsV1_2OrLater);
    req.setSslConfiguration(tls);
    return req;
}
inline bool mime(const QByteArray &v) {
    const auto t=v.split(';').value(0).trimmed().toLower();
    return t=="application/json" || t=="application/x-suggestions+json" || t=="text/javascript";
}
inline bool usable(const QString &raw,const QString &s) {
    static const QRegularExpression result(QStringLiteral(
        R"(\A[A-Za-zА-Яа-яЁё0-9]+(?:[ -][A-Za-zА-Яа-яЁё0-9]+)*\z)"));
    return !raw.isEmpty() && s.size()>raw.size() && s.size()<=88 && s.isValidUtf16() &&
        s.startsWith(raw,Qt::CaseInsensitive) && result.match(s).hasMatch() &&
        Omni::classify(s).kind==Omni::Kind::Search;
}
inline QStringList parse(const QString &raw,const QByteArray &body) {
    if (!query(raw) || body.isEmpty() || body.size()>maximumBytes || !body.isValidUtf8()) return {};
    const auto arr=QJsonDocument::fromJson(body).array();
    if (arr.size()<2 || arr.at(0).toString()!=raw || !arr.at(1).isArray()) return {};
    QStringList out;
    for (const auto &entry:arr.at(1).toArray()) {
        if (!entry.isString()) continue;
        const auto s=entry.toString();
        if (usable(raw,s) && !out.contains(s,Qt::CaseInsensitive)) out.append(s);
        if (out.size()==3) break;
    }
    return out;
}

class Source final : public QObject {
    QTimer debounce,deadline;
    bool optIn=false;
    quint64 generation=0;
    QPointer<QNetworkReply> active;
    std::unique_ptr<QNetworkAccessManager> network;
    std::function<void()> launch;
public:
    Source() {
        debounce.setSingleShot(true);
        deadline.setSingleShot(true);
        debounce.setTimerType(Qt::PreciseTimer);
        connect(&debounce,&QTimer::timeout,this,[this]{
            auto begin=std::exchange(launch,{});
            if (begin) begin();
        });
        connect(&deadline,&QTimer::timeout,this,[this]{cancel();});
    }
    ~Source() override { cancel(); }
    bool enabled() const { return optIn; }
    void enable(bool choice) {
        cancel();
        optIn=choice;
        if (!choice) network.reset();
    }
    void cancel() {
        ++generation;
        launch={};
        debounce.stop();
        deadline.stop();
        auto *reply=active.data();
        active=nullptr;
        if (!reply) return;
        disconnect(reply,nullptr,this,nullptr);
        if (!reply->isFinished()) reply->abort();
        reply->deleteLater();
    }
    using Gate=std::function<bool()>;
    using Ready=std::function<void(const QStringList &)>;
    void schedule(const QString &raw,Gate current,Ready ready) {
        cancel();
        if (!optIn || !query(raw) || !current()) return;
        launch=[this,stamp=generation,raw,current=std::move(current),ready=std::move(ready)]{
            if (!optIn || generation!=stamp || !current()) return;
            const QUrl target=endpoint(raw);
            if (!target.isValid()) return;
            if (!network) network=std::make_unique<QNetworkAccessManager>();
            QNetworkReply *reply=network->get(request(target));
            active=reply;
            reply->setReadBufferSize(maximumBytes+1);
            deadline.start(timeoutMs);
            connect(reply,&QNetworkReply::metaDataChanged,this,[this,reply,stamp]{
                if (generation!=stamp || active!=reply) return;
                const auto encoding=reply->rawHeader("Content-Encoding").toLower();
                if (reply->header(QNetworkRequest::ContentLengthHeader).toLongLong()>maximumBytes ||
                    (!encoding.isEmpty() && encoding!="identity"))
                    cancel();
            });
            connect(reply,&QIODevice::readyRead,this,[this,reply,stamp]{
                if (generation==stamp && active==reply && reply->bytesAvailable()>maximumBytes) cancel();
            });
            connect(reply,&QNetworkReply::finished,this,[this,reply,current,ready,stamp,target,raw]{
                reply->deleteLater();
                if (generation!=stamp || active!=reply) return;
                active=nullptr;
                deadline.stop();
                if (!optIn || !current() || reply->error()!=QNetworkReply::NoError ||
                    reply->url()!=target || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200 ||
                    reply->attribute(QNetworkRequest::RedirectionTargetAttribute).isValid() ||
                    !reply->attribute(QNetworkRequest::ConnectionEncryptedAttribute).toBool() ||
                    !mime(reply->rawHeader("Content-Type")) || reply->bytesAvailable()>maximumBytes) return;
                const auto choices=parse(raw,reply->read(maximumBytes+1));
                if (!choices.isEmpty()) ready(choices);
            });
        };
        debounce.start(delayMs);
    }
};
} // namespace Remote
