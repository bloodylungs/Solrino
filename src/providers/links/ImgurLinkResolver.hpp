#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <optional>

namespace chatterino::imgur {

struct LinkTarget {
    /// The Imgur page that describes the link
    QUrl page;
    /// A preview of the picture. Empty for albums and galleries, whose
    /// pictures are only known once the page has been read
    QString thumbnailUrl;
};

struct Preview {
    QString title;
    QString thumbnailUrl;
};

std::optional<LinkTarget> parseLink(const QUrl &url);

/// Reads the title and picture an Imgur page gives for previews. Empty if the
/// post doesn't exist (anymore).
std::optional<Preview> parsePage(const QByteArray &html);

QString makeTooltip(const QString &displayUrl, const QString &title);

}  // namespace chatterino::imgur
