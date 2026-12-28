// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>
#include <QString>

// Narrow allow list. Never hand off URLs, playlists, SVG/HTML documents,
// arbitrary decoders or external applications based solely on a file suffix.
inline QString kindForMime(const QMimeType &mime)
{
    const auto name = mime.name();
    if (name == "image/jpeg" || name == "image/png" || name == "image/webp" || name == "image/avif"
        || name == "image/gif" || name == "image/bmp" || name == "image/tiff") return QStringLiteral("image");
    if (name == "video/mp4" || name == "video/webm" || name == "video/x-matroska"
        || name == "video/quicktime" || name == "video/x-msvideo") return QStringLiteral("video");
    if (name == "application/pdf") return QStringLiteral("pdf");
    if (mime.inherits(QStringLiteral("text/plain")) || name == "application/json"
        || name == "application/xml") return QStringLiteral("text");
    return {};
}

inline QString previewKind(const QString &path)
{
    const QFileInfo file(path);
    if (!file.isAbsolute() || path.startsWith(QStringLiteral("//")) || file.isSymLink()
        || !file.isFile() || !file.isReadable()) return {};
    return kindForMime(QMimeDatabase().mimeTypeForFile(file, QMimeDatabase::MatchExtension));
}
