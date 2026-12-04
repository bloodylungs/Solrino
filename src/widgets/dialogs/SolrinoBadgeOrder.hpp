#pragma once

#include <QString>

#include <array>

namespace chatterino::solrino {

struct SolrinoBadgeChoice {
    const char *id;
    const char *name;
};

/// Every Solrino badge, oldest first
const std::array<SolrinoBadgeChoice, 40> &solrinoBadges();

/// A badge's name for people, like "Supporter+" for supporter_plus
QString solrinoBadgeName(const QString &badge);

/// When a badge was added compared to the others: higher is newer. A badge this
/// version of the app doesn't know yet counts as the newest.
int badgeAddedRank(const QString &badge);

/// A badge's place on the Solrino Badges tab, most important first. -1 means it
/// belongs on the Other Badges tab instead, as anything added later does.
int mainBadgeRank(const QString &badge);

/// A badge's place at the top of the Other Badges tab, in the order Solrino
/// shows them. -1 for the other badges there, which follow A to Z.
int otherBadgeRank(const QString &badge);

}  // namespace chatterino::solrino
