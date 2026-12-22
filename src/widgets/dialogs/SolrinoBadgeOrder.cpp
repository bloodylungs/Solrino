#include "widgets/dialogs/SolrinoBadgeOrder.hpp"

#include <QString>
#include <QStringList>

#include <array>


#include <QStringList>

#include <array>

namespace chatterino::solrino {

namespace {

using BadgeChoice = SolrinoBadgeChoice;

/// Oldest first: new badges go on the end, which is what "Newest added" reads.
constexpr std::array<BadgeChoice, 40> BADGES{{
    {"supporter", "Supporter"},
    {"supporter_plus", "Supporter+"},
    {"supporter_plus_alt", "Supporter+ Alt"},
    {"supporter_plus_plus", "Supporter++"},
    {"supporter_plus_plus_alt", "Supporter++ Alt"},
    {"founder", "Founder"},
    {"top_donor", "Top Donor"},
    {"top_donor_alt", "Top Donor Alt"},
    {"developer", "Developer"},
    {"contributor", "Contributor"},
    {"obsidian", "Early Supporter"},
    {"special", "Special"},
    {"moderator", "Moderator"},
    {"bug_hunter", "Bug Hunter"},
    {"spooky", "Spooky 2026"},
    {"winter_2026", "Winter 2026"},
    {"valentines_2027", "Valentine's 2027"},
    {"friend_of_solrino", "Friend of Solrino"},
    {"black_hole", "Black Hole"},
    {"beta_tester", "Beta Tester"},
    {"number_one_donor", "#1 Donor"},
    {"supporter_plus_plus_plus", "Supporter+++"},
    {"staff", "Staff"},
    {"supporter_plus_plus_plus_alt", "Supporter+++ Alt"},
    {"donor_of_the_month", "Donor of the Month"},
    {"donor_of_the_year", "Donor of the Year"},
    {"first_donor", "First Donor"},
    {"one_year_on_solrino", "One Year on Solrino"},
    {"veteran", "Veteran"},
    {"alpha_tester", "Alpha Tester"},
    {"top_bug_hunter", "Top Bug Hunter"},
    {"katana", "Katana"},
    {"halo", "Halo"},
    {"matrix_rain", "Matrix Rain"},
    {"plasma_ball", "Plasma Ball"},
    {"clockwork", "Clockwork"},
    {"kaleidoscope", "Kaleidoscope"},
    {"lava_lamp", "Lava Lamp"},
    {"oil_slick", "Oil Slick"},
    {"nebula", "Nebula"},
}};

QString nameOf(const QString &badge)
{
    for (const auto &choice : BADGES)
    {
        if (badge == QString::fromLatin1(choice.id))
        {
            return QString::fromLatin1(choice.name);
        }
    }
    return badge;
}

}  // namespace

int mainBadgeRank(const QString &badge)
{
    static const QStringList order{
        QStringLiteral("developer"),
        QStringLiteral("founder"),
        QStringLiteral("founder_square"),
        QStringLiteral("contributor"),
        QStringLiteral("number_one_donor"),
        QStringLiteral("number_one_donor_square"),
        QStringLiteral("donor_of_the_year"),
        QStringLiteral("donor_of_the_month"),
        QStringLiteral("first_donor"),
        QStringLiteral("top_donor"),
        QStringLiteral("top_donor_alt"),
        QStringLiteral("supporter_plus_plus_plus_alt"),
        QStringLiteral("supporter_plus_plus_plus"),
        QStringLiteral("obsidian"),
        QStringLiteral("obsidian_classic"),
        QStringLiteral("supporter_plus_plus_alt"),
        QStringLiteral("supporter_plus_plus"),
        QStringLiteral("supporter_plus_alt"),
        QStringLiteral("supporter_plus"),
        QStringLiteral("supporter"),
    };
    return order.indexOf(badge);
}

int otherBadgeRank(const QString &badge)
{
    // These lead the Other Badges tab, in this order
    static const QStringList order{
        QStringLiteral("staff"),
        QStringLiteral("moderator"),
        QStringLiteral("top_bug_hunter"),
        QStringLiteral("alpha_tester"),
        QStringLiteral("beta_tester"),
        QStringLiteral("veteran"),
        QStringLiteral("one_year_on_solrino"),
    };
    return order.indexOf(badge);
}

int badgeAddedRank(const QString &badge)
{
    int rank = 0;
    for (const auto &choice : BADGES)
    {
        if (badge == QString::fromLatin1(choice.id))
        {
            return rank;
        }
        ++rank;
    }
    return rank;
}

const std::array<SolrinoBadgeChoice, 40> &solrinoBadges()
{
    return BADGES;
}

QString solrinoBadgeName(const QString &badge)
{
    return nameOf(badge);
}

}  // namespace chatterino::solrino
