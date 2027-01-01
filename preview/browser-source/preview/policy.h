// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QtCore/QByteArray>
#include <QtCore/QMultiMap>
#include <QtCore/QRegularExpression>
#include <QtCore/QUrl>

namespace Resume {
// Storage is deliberately narrower than navigation. Persist only an exact
// conventional HTTPS site root. Never trim a path or a token and then replay
// the result as a different URL. This is a syntactic filter, not a DNS verdict.
inline bool eligible(const QUrl &u) {
    if (!u.isValid() || u.scheme() != QStringLiteral("https") || u.hasQuery() ||
        u.hasFragment() || u.port() != -1 || u.authority().contains(u'@') ||
        u.path(QUrl::FullyEncoded) != QStringLiteral("/")) return false;
    const auto host = u.authority(QUrl::FullyEncoded);
    if (host.size() > 253 || host != u.host(QUrl::FullyEncoded)) return false;
    static const QRegularExpression dns(QStringLiteral(
        R"(\A(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z]{2,63}\z)"));
    static const QRegularExpression local(QStringLiteral(
        R"(\.(?:localhost|local|localdomain|internal|lan|home|corp|private|intranet|arpa|onion|invalid|test|example|alt)\z)"));
    return dns.match(host).hasMatch() && !local.match(host).hasMatch();
}
inline bool replayableResponse(int code, bool failed, bool download,
                               const QMultiMap<QByteArray,QByteArray> &headers) {
    if (failed || download || code != 200) return false;
    for (auto it = headers.cbegin(); it != headers.cend(); ++it) {
        if (it.key().compare("cache-control",Qt::CaseInsensitive) == 0 &&
            it.value().toLower().contains("no-store")) return false;
        if (it.key().compare("content-disposition",Qt::CaseInsensitive) == 0 &&
            it.value().trimmed().toLower().startsWith("attachment")) return false;
    }
    return true;
}
} // namespace Resume
