#include "providers/links/ImgurLinkResolver.hpp"

#include <QRegularExpression>
#include <QStringBuilder>
#include <QStringList>
#include <QTextDocumentFragment>

namespace {

using namespace Qt::Literals;

/// Imgur keeps smaller copies of every picture under a letter after its ID.
/// "l" is at most 640 pixels, and always a still picture.
QString thumbnailFor(const QString &id)
{
    return u"https://i.imgur.com/" % id % u"l.jpg";
}

QString metaContent(const QString &html, const QString &property)
{
    const QRegularExpression tag(
        u"<meta\\b[^>]*\\bproperty=\"" % QRegularExpression::escape(property) %
        u"\"[^>]*>");
    static const QRegularExpression content(u"\\bcontent=\"([^\"]*)\""_s);
    const auto found = tag.match(html);
    if (!found.hasMatch())
    {
        return {};
    }
    return QTextDocumentFragment::fromHtml(
               content.match(found.captured()).captured(1))
        .toPlainText()
        .trimmed();
}

}  // namespace

namespace chatterino::imgur {

std::optional<LinkTarget> parseLink(const QUrl &url)
{
    static const QRegularExpression validId(u"^[A-Za-z0-9]{5,10}$"_s);

    const auto host = url.host().toLower();
    if (host != u"imgur.com" && !host.endsWith(u".imgur.com"))
    {
        return std::nullopt;
    }
    const auto parts = url.path().split('/', Qt::SkipEmptyParts);
    if (parts.isEmpty())
    {
        return std::nullopt;
    }

    // Newer links put the title first: /a/some-title-AbCd123
    auto id = parts.last().section('.', 0, 0).section('-', -1);
    if (!validId.match(id).hasMatch())
    {
        return std::nullopt;
    }

    if (parts.size() == 1)
    {
        // Links to a smaller copy have its letter after the usual 7
        static const QRegularExpression sized(u"^[A-Za-z0-9]{7}[sbtmlhgr]$"_s);
        if (host == u"i.imgur.com" && sized.match(id).hasMatch())
        {
            id.chop(1);
        }
        return LinkTarget{
            .page = QUrl(u"https://imgur.com/" % id),
            .thumbnailUrl = thumbnailFor(id),
        };
    }
    if (parts.size() == 2 && parts[0] == u"a")
    {
        return LinkTarget{.page = QUrl(u"https://imgur.com/a/" % id),
                          .thumbnailUrl = {}};
    }
    if ((parts.size() == 2 && parts[0] == u"gallery") ||
        (parts.size() == 3 && parts[0] == u"t"))
    {
        return LinkTarget{.page = QUrl(u"https://imgur.com/gallery/" % id),
                          .thumbnailUrl = {}};
    }
    return std::nullopt;
}

std::optional<Preview> parsePage(const QByteArray &html)
{
    const auto text = QString::fromUtf8(html);
    const QUrl image(metaContent(text, u"og:image"_s));
    static const QRegularExpression picture(
        u"^/([A-Za-z0-9]{5,10})\\.[A-Za-z0-9]+$"_s);
    const auto match = picture.match(image.path());
    if (image.scheme() != u"https" || image.host() != u"i.imgur.com" ||
        !match.hasMatch())
    {
        return std::nullopt;
    }

    auto title = metaContent(text, u"og:title"_s);
    // What Imgur says for pictures without a title
    if (title.compare(u"imgur.com", Qt::CaseInsensitive) == 0 ||
        title.compare(u"imgur", Qt::CaseInsensitive) == 0)
    {
        title.clear();
    }
    title.truncate(200);
    return Preview{
        .title = title,
        .thumbnailUrl = thumbnailFor(match.captured(1)),
    };
}

QString makeTooltip(const QString &displayUrl, const QString &title)
{
    QStringList lines{displayUrl.toHtmlEscaped(), u"Imgur"_s};
    if (!title.isEmpty())
    {
        lines.append(title.toHtmlEscaped());
    }
    return lines.join(u"<br>");
}

}  // namespace chatterino::imgur
