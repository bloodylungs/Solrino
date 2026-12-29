#pragma once

#include <QStringList>

namespace chatterino {

/// Copies settings and tabs from an older profile into a brand new one.
///
/// Only runs when newSettingsDir has no settings.json yet, and never changes
/// the old profile. Everything comes across, including logins, so features that
/// need an account keep working. So do themes people made or added. If they used
/// one of those it stays on, otherwise Solrino's own default applies.
///
/// Returns true if anything was imported.
bool importOldProfileOnce(const QString &oldSettingsDir,
                          const QString &newSettingsDir);

/// Copies the themes someone made or added in another app, with their
/// backgrounds. Never replaces a theme that's there already.
///
/// Returns the file names of the copied themes.
QStringList importThemes(const QString &oldThemesDir,
                         const QString &newThemesDir);

/// The theme folders of other chat apps on this PC that have themes in them
QStringList otherThemeFolders(const QString &ownRootDir);

/// Setup asks whether to import from another fork, and leaves the answer in
/// this file beside the profile: the fork's folder, or nothing for a fresh start.
///
/// Reads and removes the answer, and imports if one was given. A brand new
/// profile with no answer starts fresh too, so nothing comes over unasked.
void applyFirstRunImportAnswer(const QString &rootDir,
                               const QString &newSettingsDir,
                               bool newProfileMeansFresh);

/// For profiles made before logins were imported: brings over accounts if this
/// profile has none. Runs once, so removing an account later keeps it removed.
///
/// Returns true if anything was imported.
bool importOldAccountsOnce(const QString &oldSettingsDir,
                           const QString &newSettingsDir);

}  // namespace chatterino
