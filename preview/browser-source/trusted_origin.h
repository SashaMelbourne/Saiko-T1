// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QtCore/QRegularExpression>
#include <QtCore/QString>
#include <QtCore/QUrl>
#include <QtGui/QFontMetricsF>

// Display only. The WebEngine navigation policy remains authoritative.
// 'valid' means a displayable origin, never a successful load or trusted TLS.
struct TrustedOrigin {
    QString label, fullUrl;
    bool valid = false, failed = false, http = false;

    // Measure the exact string to be painted. The caller must not elide again.
    // The width callback also lets the tests run without a display or fonts.
    template<class Measure>
    QString compactByWidth(qreal room, Measure width) const {
        if (!valid || !(room > 0))
            return {};
        if (width(label) <= room)
            return label;
        const QString dots = QStringLiteral("…");
        if (width(dots) > room)
            return {};
        const QString prefix = http ? QStringLiteral("http://") : QString();
        const QString authority = label.mid(prefix.size());
        const auto colon = authority.lastIndexOf(':');
        const bool hasPort = colon > authority.lastIndexOf(']');
        const QString port = hasPort ? authority.mid(colon) : QString();
        const QString host = hasPort ? authority.left(colon) : authority;
        const QString shortened = prefix + dots;
        if (width(shortened + port) > room)
            return dots;
        // Never shorten an IP literal into a different address.
        static const QRegularExpression numeric(QStringLiteral("^[0-9.]+$"));
        if (host.startsWith('[') || numeric.match(host).hasMatch())
            return shortened + port;

        // Prefer complete trailing labels. Do not infer a registrable domain
        // from the last two labels, or drop the ellipsis on a public suffix.
        const auto end = host.size() - int(host.endsWith('.'));
        const auto lastDot = host.left(end).lastIndexOf('.');
        qsizetype start = 0;
        for (;;) {
            const auto next = host.indexOf('.', start);
            if (next < 0 || next >= lastDot)
                break;
            start = next + 1;
            const QString candidate = shortened + host.mid(start) + port;
            if (width(candidate) <= room)
                return candidate;
        }
        // A very long ordinary label can lose leading bytes. An ACE label
        // must never lose its xn-- prefix and look like ordinary ASCII.
        if (host.mid(start, 4) == QStringLiteral("xn--"))
            return shortened + port;
        const auto limit = lastDot < 0 ? end : lastDot;
        qsizetype low = start + 1, high = limit;
        while (low < high) {
            const auto middle = (low + high) / 2;
            if (width(shortened + host.mid(middle) + port) <= room)
                high = middle;
            else
                low = middle + 1;
        }
        return low < limit ? shortened + host.mid(low) + port : shortened + port;
    }

    QString compact(const QFont &font, qreal room) const {
        const QFontMetricsF metrics(font);
        return compactByWidth(room, [&](const QString &text) { return metrics.horizontalAdvance(text); });
    }
};

// Pass Page::url, including the failed request URL selected by updateTab().
// Never pass page titles, user-entered search text or a previously loaded URL.
inline TrustedOrigin trustedOrigin(const QString &url, bool failed = false) {
    TrustedOrigin result;
    result.failed = failed;
    static const QRegularExpression control(QStringLiteral(R"([\p{Cc}\p{Cf}\p{Z}\\])"));
    if (url.isEmpty() || control.match(url).hasMatch())
        return result;
    const QUrl u(url, QUrl::StrictMode);
    const bool http = u.scheme() == QStringLiteral("http");
    if (!u.isValid() || (!http && u.scheme() != QStringLiteral("https")) ||
        u.host().isEmpty() || !u.userInfo().isEmpty())
        return result;
    // Check the original authority as well, including empty userinfo (@),
    // escaped separators and zone IDs. @ in a path or query is harmless.
    const auto offset = u.scheme().size() + 3;
    if (url.mid(offset - 3, 3) != QStringLiteral("://"))
        return result;
    static const QRegularExpression delimiter(QStringLiteral("[/?#]"));
    const auto stop = url.indexOf(delimiter, offset);
    const QString raw = url.mid(offset, stop < 0 ? -1 : stop - offset);
    if (raw.contains('@') || raw.contains('%') || raw.endsWith(':'))
        return result;

    // Qt preserves IPv6 brackets and emits IDN A-labels with FullyEncoded.
    const QString host = u.adjusted(QUrl::RemovePort).authority(QUrl::FullyEncoded);
    static const QRegularExpression ascii(QStringLiteral(R"(\A(?:[a-zA-Z0-9._-]+|\[[a-fA-F0-9:.]+\])\z)"));
    if (!ascii.match(host).hasMatch() || host.startsWith('.') || host.contains(QStringLiteral("..")))
        return result;
    result.http = http;
    result.label = http ? QStringLiteral("http://") + host : host;
    const int port = u.port();
    if (port >= 0 && port != (http ? 80 : 443))
        result.label += QStringLiteral(":") + QString::number(port);
    result.fullUrl = u.toString(QUrl::FullyEncoded);
    result.valid = true;
    return result;
}
