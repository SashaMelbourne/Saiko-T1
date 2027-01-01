// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QtCore/QRegularExpression>
#include <QtCore/QUrl>
#include <QtNetwork/QHostAddress>

// Shared by the new-tab field and Ctrl+L. Pure classification, no resolver,
// completion service or traffic. Only an explicit submission calls navigate().
namespace Omni {
enum class Kind { Empty, Blocked, Address, Search };
struct Destination {
    Kind kind = Kind::Blocked;
    QUrl url;
};
inline Destination classify(const QString &raw) {
    const auto text=raw.trimmed();
    if (text.isEmpty()) return {Kind::Empty,{}};
    static const QRegularExpression unsafe(R"([\\\p{Cc}\p{Cf}\p{Zl}\p{Zp}])");
    static const QRegularExpression scheme(R"(\A[a-zA-Z][a-zA-Z0-9+.-]*\s*:)");
    static const QRegularExpression http(R"(\Ahttps?://)",QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression port(R"(\A(?:localhost|[^\s/:@]+\.[^\s/:@]+):[0-9]{1,5}(?:[/?#]|\z))",
                                         QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression whitespace(R"(\s)");
    static const QRegularExpression labels(R"(\A(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)+(?:[a-z]{2,63}|xn--[a-z0-9-]{1,59})\.?\z)");
    if (text.size()>2*1024*1024 || !text.isValidUtf16() || unsafe.match(text).hasMatch() ||
        text.startsWith('/') || text.startsWith("~/") || text.startsWith("./") ||
        text.startsWith("../")) return {};
    const bool explicitHttp=http.match(text).hasMatch();
    const bool spaces=whitespace.match(text).hasMatch();
    const bool hostPort=port.match(text).hasMatch();
    if (!explicitHttp && !hostPort && scheme.match(text).hasMatch()) return {};
    if (explicitHttp || hostPort || (!spaces && (text.contains('.') || text.startsWith('[') ||
        text.section('/',0,0).compare("localhost",Qt::CaseInsensitive)==0))) {
        if (spaces) return {};
        const QString address=explicitHttp ? text : QStringLiteral("https://")+text;
        const QString authority=address.mid(address.indexOf("://")+3).section(QRegularExpression("[/?#]"),0,0);
        if (authority.isEmpty() || authority.contains('@') || authority.contains('%') || authority.endsWith(':'))
            return {};
        const QUrl u(address,QUrl::StrictMode);
        if (!u.isValid() || (u.scheme()!="https" && u.scheme()!="http") || u.host().isEmpty() ||
            u.authority().contains('@') || !u.userInfo().isEmpty() || u.port()==0) return {};
        const auto host=u.host(QUrl::FullyEncoded);
        if (host.size()>253 || (host!="localhost" && !labels.match(host).hasMatch() &&
            !QHostAddress().setAddress(u.host()))) return {};
        return {Kind::Address,u};
    }
    // Never reinterpret suspicious or malformed addresses as a query.
    if (text.size()>2048 || text.contains("://") || text.contains('@') ||
        text.contains("%3a",Qt::CaseInsensitive) || text.contains("%40",Qt::CaseInsensitive) ||
        text.startsWith('>') || (!spaces && (text.contains('/') || text.contains(':')))) return {};
    const auto query=QUrl::toPercentEncoding(text);
    const auto url=QUrl::fromEncoded("https://www.google.com/search?q="+query,QUrl::StrictMode);
    return {Kind::Search,url};
}
} // namespace Omni
