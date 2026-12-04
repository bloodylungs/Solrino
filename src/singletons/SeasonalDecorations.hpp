#pragma once

#include <QRect>
#include <QRectF>
#include <QString>

class QPainter;

namespace chatterino {

/// Paints the Seasonal theme's decorations (Halloween bats, pumpkins and
/// cobwebs, or Christmas lights, a tree, presents and snow) over a chat's background.
/// The art hugs the edges of `rect` so the middle stays clear for messages.
/// `season` is a value from currentSeasonThemeId(); anything else paints
/// nothing.
void paintSeasonalDecorations(QPainter &painter, const QRect &rect,
                              const QString &season, qreal scale);

/// True from December 1st to January 6th, like the website's winter look
bool isSnowSeason();

/// Snow resting along the top edge of `rect`, the same shape as the website's
/// cards have.
void paintSnowCap(QPainter &painter, const QRectF &rect, qreal scale);

}  // namespace chatterino
