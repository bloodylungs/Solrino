#pragma once

class QWidget;

namespace chatterino {

/// Settings rows to change your 7TV profile picture, and to open your Twitch
/// profile settings. Twitch has no way for apps to change your picture or
/// bio, so that part opens Twitch's own page.
QWidget *makeSolrinoProfileSettings(QWidget *parent);

}  // namespace chatterino
