// SPDX-FileCopyrightText: 2017 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include "common/ChatterinoSetting.hpp"
#include "common/enums/MessageOverflow.hpp"
#include "common/LastMessageLineStyle.hpp"
#include "common/SignalVector.hpp"
#include "common/StreamerModeSetting.hpp"
#include "common/ThumbnailPreviewMode.hpp"
#include "common/TimeoutStackStyle.hpp"
#include "controllers/filters/FilterRecord.hpp"
#include "controllers/highlights/HighlightBadge.hpp"
#include "controllers/highlights/HighlightBlacklistUser.hpp"
#include "controllers/highlights/HighlightPhrase.hpp"
#include "controllers/highlights/HighlightWordList.hpp"
#include "controllers/ignores/HiddenUser.hpp"
#include "controllers/ignores/IgnorePhrase.hpp"
#include "controllers/logging/ChannelLog.hpp"
#include "controllers/moderationactions/ModerationAction.hpp"
#include "controllers/nicknames/Nickname.hpp"
#include "controllers/sound/ISoundController.hpp"
#include "providers/emoji/EmojiStyle.hpp"
#include "singletons/NativeMessaging.hpp"
#include "singletons/Toasts.hpp"
#include "util/RapidJsonSerializeQString.hpp"  // IWYU pragma: keep
#include "util/serialize/List.hpp"             // IWYU pragma: keep
#include "widgets/NotebookEnums.hpp"

#include <pajlada/settings/setting.hpp>
#include <pajlada/settings/settinglistener.hpp>
#include <pajlada/settings/settingmanager.hpp>
#include <pajlada/signals/signalholder.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>
#include <unordered_set>

class QJsonObject;

using TimeoutButton = std::pair<QString, int>;

namespace chatterino {

class Args;
class Modes;

inline constexpr int MIN_SCROLLBACK_LIMIT = 100;
inline constexpr int MAX_SCROLLBACK_LIMIT = 100'000;

[[nodiscard]] inline size_t sanitizeScrollbackLimit(int value) noexcept
{
    return static_cast<size_t>(
        std::clamp(value, MIN_SCROLLBACK_LIMIT, MAX_SCROLLBACK_LIMIT));
}

#ifdef Q_OS_WIN32
#    define DEFAULT_FONT_FAMILY "Segoe UI"
#    define DEFAULT_FONT_SIZE 10
#else
#    ifdef Q_OS_MACOS
#        define DEFAULT_FONT_FAMILY "Helvetica Neue"
#        define DEFAULT_FONT_SIZE 16
#    else
#        define DEFAULT_FONT_FAMILY "Arial"
#        define DEFAULT_FONT_SIZE 11
#    endif
#endif

void _actuallyRegisterSetting(
    std::weak_ptr<pajlada::Settings::SettingData> setting,
    SettingResetter resetToDefault, SettingValidator validate);

enum UsernameDisplayMode : int {
    Username = 1,                  // Username
    LocalizedName = 2,             // Localized name
    UsernameAndLocalizedName = 3,  // Username (Localized name)
};

enum UsernameRightClickBehavior : int {
    Reply = 0,
    Mention = 1,
    Ignore = 2,
    ContextMenu = 3,
};

enum class TwitchReadConnectionMode : uint8_t {
    Authenticated,
    Anonymous,
    AnonymousParallel,
};

enum class ChatSendProtocol : int {
    Default = 0,
    IRC = 1,
    Helix = 2,
};

enum class ShowModerationState : int {
    // Always show this moderation-related item
    Always = 0,
    // Never show this moderation-related item
    Never = 1,
};

enum class StreamLinkPreferredQuality : std::uint8_t {
    Choose,
    Source,
    High,
    Medium,
    Low,
    AudioOnly,
};

enum class TabStyle : std::uint8_t {
    Normal,
    Compact,
};

enum class EmoteTooltipScale : std::uint8_t {
    Small,
    Medium,
    Large,
    Huge,
};

enum class BadgeAlignmentMode : int {
    Balanced = 0,
    Chatterino = 1,
};

constexpr std::optional<std::string_view> qmagicenumDisplayName(
    EmoteTooltipScale value) noexcept
{
    switch (value)
    {
        case EmoteTooltipScale::Medium:
            return "Medium (default)";

        case EmoteTooltipScale::Small:
        case EmoteTooltipScale::Large:
        case EmoteTooltipScale::Huge:
            return {};
    }
}

constexpr std::optional<std::string_view> qmagicenumDisplayName(
    TwitchReadConnectionMode value) noexcept
{
    switch (value)
    {
        case TwitchReadConnectionMode::Authenticated:
            return "Authenticated (default)";

        case TwitchReadConnectionMode::Anonymous:
            return {};

        case TwitchReadConnectionMode::AnonymousParallel:
            return "Anonymous (parallel)";
    }
}

struct SettingsArgs {
    bool isTest = false;
};

/// Settings which are available for reading and writing on the gui thread.
// These settings are still accessed concurrently in the code but it is bad practice.
class Settings
{
    static Settings *instance_;
    Settings *prevInstance_ = nullptr;

    bool disableSaving;

public:
    Settings(const Modes &modes, const Args &args,
             const QString &settingsDirectory,
             const SettingsArgs &settingsArgs = {});
    ~Settings();

    static Settings &instance();

    /// Request the settings to be saved to file
    ///
    /// Depending on the launch options, a save might end up not happening
    ///
    /// Returns the result from the save, or Skipped if disableSave has been called
    pajlada::Settings::SettingManager::SaveResult requestSave() const;

    void saveSnapshot();
    void restoreSnapshot();

    QJsonObject registeredSettingsSnapshot() const;

    bool isSettingRegistered(const QString &path) const;
    bool isValidSettingValue(const QString &path,
                             const QJsonValue &value) const;

    void disableSave();

    bool isSaveEnabled() const;

    /// Returns true if chat messages should be sent over Helix
    bool shouldSendHelixChat() const;

    FloatSetting uiScale = {"/appearance/uiScale2", 1};
    BoolSetting windowTopMost = {"/appearance/windowAlwaysOnTop", false};

    BoolSetting useQtSystemStyle = {"/appearance/useQtSystemStyle", false};

    float getClampedUiScale() const;
    void setClampedUiScale(float value);

    /// Appearance
    BoolSetting showTimestamps = {"/appearance/messages/showTimestamps", true};
    BoolSetting showHeaderTimestamps = {
        "/appearance/messages/header/showTimestamps",
        false,
    };
    BoolSetting showAnnouncementHeader = {
        "/appearance/messages/announcements/showHeader",
        true,
    };
    BoolSetting showSubscriptionHeader = {
        "/appearance/messages/subscriptions/showHeader",
        true,
    };
    BoolSetting showWatchStreakHeader = {
        "/appearance/messages/watchstreaks/showHeader",
        true,
    };
    BoolSetting showFirstMessageHeader = {
        "/appearance/messages/firstMessage/showHeader",
        true,
    };
    BoolSetting animationsWhenFocused = {
        "/appearance/enableAnimationsWhenFocused", false};
    BoolSetting hideMessageTimestampsWhenLive = {
        "/appearance/messages/hideMessageTimestampsWhenLive", false};
    QStringSetting timestampFormat = {"/appearance/messages/timestampFormat",
                                      "h:mm"};
    BoolSetting showLastMessageIndicator = {
        "/appearance/messages/showLastMessageIndicator", false};
    EnumSetting<LastMessageLineStyle> lastMessagePattern = {
        "/appearance/messages/lastMessagePattern",
        LastMessageLineStyle::Solid,
    };
    QStringSetting lastMessageColor = {"/appearance/messages/lastMessageColor",
                                       "#7f2026"};
    BoolSetting showEmptyInput = {"/appearance/showEmptyInputBox", true};
    BoolSetting showMessageLength = {"/appearance/messages/showMessageLength",
                                     false};
    BoolSetting showSendWaitTimer = {"/appearance/messages/showSendWaitTimer",
                                     false};
    EnumSetting<MessageOverflow> messageOverflow = {
        "/appearance/messages/messageOverflow", MessageOverflow::Highlight};
    BoolSetting wrapAsciiArt = {"/appearance/messages/wrapAsciiArt", true};
    BoolSetting separateMessages = {"/appearance/messages/separateMessages",
                                    false};
    BoolSetting fadeMessageHistory = {"/appearance/messages/fadeMessageHistory",
                                      true};
    BoolSetting hideModerated = {"/appearance/messages/hideModerated", false};
    BoolSetting extendedClientNonceParsing = {
        "/appearance/messages/extendedClientNonceParsing", false};
    BoolSetting hideModerationActions = {
        "/appearance/messages/hideModerationActions", false};
    BoolSetting hideDeletionActions = {
        "/appearance/messages/hideDeletionActions", false};
    BoolSetting colorizeNicknames = {"/appearance/messages/colorizeNicknames",
                                     true};
    EnumSetting<UsernameDisplayMode> usernameDisplayMode = {
        "/appearance/messages/usernameDisplayMode",
        UsernameDisplayMode::UsernameAndLocalizedName};

    EnumSetting<NotebookTabLocation> tabDirection = {"/appearance/tabDirection",
                                                     NotebookTabLocation::Top};
    EnumSetting<NotebookTabVisibility> tabVisibility = {
        "/appearance/tabVisibility",
        NotebookTabVisibility::AllTabs,
    };
    BoolSetting growWrappedNotebookLines = {
        "/appearance/growWrappedNotebookLines",
        false,
    };

    //    BoolSetting collapseLongMessages =
    //    {"/appearance/messages/collapseLongMessages", false};
    QStringSetting chatFontFamily{
        "/appearance/currentFontFamily",
        DEFAULT_FONT_FAMILY,
    };
    IntSetting chatFontSize{
        "/appearance/currentFontSize",
        DEFAULT_FONT_SIZE,
    };
    IntSetting chatFontWeight = {
        "/appearance/currentFontWeight",
        QFont::Normal,
    };
    BoolSetting hideReplyContext = {"/appearance/hideReplyContext", false};
    BoolSetting showReplyButton = {"/appearance/showReplyButton", false};
    BoolSetting stripReplyMention = {"/appearance/stripReplyMention", true};
    IntSetting collpseMessagesMinLines = {
        "/appearance/messages/collapseMessagesMinLines", 0};
    BoolSetting alternateMessages = {
        "/appearance/messages/alternateMessageBackground", false};
    FloatSetting boldScale = {"/appearance/boldScale", 63};
    BoolSetting showTabCloseButton = {"/appearance/showTabCloseButton", true};
    BoolSetting hideTabCloseButtonWhenLocked = {
        "/appearance/tabs/hideCloseButtonWhenLocked", false};
    BoolSetting keepTabWidthWhenLocked = {
        "/appearance/tabs/keepWidthWhenLocked", true};
    BoolSetting showTabLive = {"/appearance/showTabLiveButton", true};
    BoolSetting colorTabHighlightsByMessage = {
        "/appearance/tabs/colorHighlightsByMessage",
        false,
    };
    BoolSetting showTabGroupButton = {
        "/appearance/tabs/showGroupButton",
        true,
    };
    BoolSetting showTabGroupChannelNames = {
        "/appearance/tabs/showGroupChannelNames",
        true,
    };
    QStringSetting newTabGroupClickAction = {
        "/appearance/tabs/newGroupClickAction",
        "expand",
    };
    EnumStringSetting<TabStyle> tabStyle = {
        "/appearance/tabStyle",
        TabStyle::Normal,
    };
    BoolSetting hidePreferencesButton = {"/appearance/hidePreferencesButton",
                                         false};
    BoolSetting hideUserButton = {"/appearance/hideUserButton", false};
    /// Chat never glides, whatever the two smooth scrolling settings say
    BoolSetting solrinoInstantMessages = {"/solrino/instantMessages", false};
    BoolSetting enableSmoothScrolling = {"/appearance/smoothScrolling", true};
    BoolSetting enableSmoothScrollingNewMessages = {
        "/appearance/smoothScrollingNewMessages", false};
    BoolSetting displaySevenTVPaints = {"/misc/displaySevenTVPaints", true};
    BoolSetting displaySevenTVPaintShadows = {
        "/misc/displaySevenTVPaintShadows", true};
    BoolSetting largeSevenTVPaintShadows = {"/misc/largeSevenTVPaintShadows",
                                            true};
    BoolSetting boldUsernames = {"/appearance/messages/boldUsernames", true};
    BoolSetting colorUsernames = {"/appearance/messages/colorUsernames", true};
    BoolSetting linkChannelNames = {"/appearance/messages/linkChannelNames",
                                    false};
    BoolSetting blockDomainHighlights = {
        "/client/blockDomainHighlights", false};
    QStringSetting yourDomain = {
        "/client/yourDomain", ""};
    BoolSetting findAllUsernames = {"/appearance/messages/findAllUsernames",
                                    false};
    // BoolSetting customizable splitheader
    BoolSetting headerViewerCount = {"/appearance/splitheader/showViewerCount",
                                     false};
    BoolSetting headerStreamTitle = {"/appearance/splitheader/showTitle",
                                     false};
    BoolSetting headerGame = {"/appearance/splitheader/showGame", false};
    BoolSetting headerUptime = {"/appearance/splitheader/showUptime", false};
    FloatSetting customThemeMultiplier = {"/appearance/customThemeMultiplier",
                                          -0.5f};
    // BoolSetting useCustomWindowFrame = {"/appearance/useCustomWindowFrame",
    // false};

    FloatSetting overlayScaleFactor = {"/appearance/overlay/scaleFactor", 1};
    IntSetting overlayBackgroundOpacity = {
        "/appearance/overlay/backgroundOpacity", 50};
    BoolSetting enableOverlayShadow = {"/appearance/overlay/shadow", true};
    IntSetting overlayShadowOpacity = {"/appearance/overlay/shadowOpacity",
                                       255};
    QStringSetting overlayShadowColor = {"/appearance/overlay/shadowColor",
                                         "#000"};
    // These should be floats, but there's no good input UI for them
    IntSetting overlayShadowOffsetX = {"/appearance/overlay/shadowOffsetX", 2};
    IntSetting overlayShadowOffsetY = {"/appearance/overlay/shadowOffsetY", 2};
    IntSetting overlayShadowRadius = {"/appearance/overlay/shadowRadius", 8};

    float getClampedOverlayScale() const;
    void setClampedOverlayScale(float value);

    // Badges
    FloatSetting badgeScale = {"/appearance/badges/scale", 1.f};
    IntSetting badgeAlignment = {
        "/appearance/badges/alignment",
        static_cast<int>(BadgeAlignmentMode::Balanced)};
    BoolSetting showBadgesGlobalAuthority = {
        "/appearance/badges/GlobalAuthority", true};
    BoolSetting showBadgesPredictions = {"/appearance/badges/predictions",
                                         true};
    BoolSetting showBadgesChannelAuthority = {
        "/appearance/badges/ChannelAuthority", true};
    BoolSetting showBadgesSubscription = {"/appearance/badges/subscription",
                                          true};
    BoolSetting showBadgesVanity = {"/appearance/badges/vanity", true};
    BoolSetting showVanityButton = {"/moltorino/vanity/showInputButton", true};
    BoolSetting showBadgesChatterino = {"/appearance/badges/chatterino", true};
    BoolSetting showBadgesFfz = {"/appearance/badges/ffz", true};
    BoolSetting showBadgesFfzAp = {"/appearance/badges/ffzap", true};
    BoolSetting showBadgesBluzyrino = {"/appearance/badges/bluzyrino", true};
    BoolSetting showBadgesJilChat = {"/appearance/badges/jilchat", true};
    // Was off under its old name, "wydios", when everyone in chat was looked up
    // one by one. Now there's one list, which says nothing about who's in chat.
    BoolSetting showBadgesWydios = {"/appearance/badges/wydiosList", true};
    BoolSetting showBadgesBadgeHQ = {"/appearance/badges/badgehq", true};
    BoolSetting showBadgesStreamNook = {"/appearance/badges/streamnook", true};
    BoolSetting showBadgesJilTV = {"/appearance/badges/jiltv", true};
    BoolSetting showBadgesChatlee = {"/appearance/badges/chatlee", true};
    BoolSetting showBadgesLimerino = {"/appearance/badges/limerino", true};
    BoolSetting showBadgesChatsen = {"/appearance/badges/chatsen", true};
    BoolSetting showBadgesDankChat = {"/appearance/badges/dankchat", true};
    BoolSetting showBadgesChatty = {"/appearance/badges/chatty", true};
    BoolSetting showBadgesSatorino = {"/appearance/badges/satorino", true};
    BoolSetting showBadgesModdex = {"/appearance/badges/moddex", true};
    BoolSetting showBadgesPolandBot = {"/appearance/badges/polandbot", true};
    BoolSetting showBadgesPears = {"/appearance/badges/pears", true};
    BoolSetting showBadgesUChat = {"/appearance/badges/uchat", true};
    BoolSetting showBadgesBChat = {"/appearance/badges/bchat", true};
    BoolSetting showBadgesEnhancer = {"/appearance/badges/enhancer", true};
    BoolSetting showBadgesSevenOverlay = {"/appearance/badges/7overlay",
                                           true};
    BoolSetting showBadgesFolhinha = {"/appearance/badges/folhinha", true};
    BoolSetting showBadgesTurteg = {"/appearance/badges/turteg", true};
    BoolSetting showBadgesBetterino = {"/appearance/badges/betterino", true};
    BoolSetting showBadgesTwir = {"/appearance/badges/twir", true};
    BoolSetting showBadgesCyex = {"/appearance/badges/cyex", true};
    /// Asked about the people chatting
    BoolSetting showBadgesCyexTv = {"/appearance/badges/cyexTv", true};
    BoolSetting showBadgesEloWard = {"/appearance/badges/eloward", true};
    /// JilTV paints, for people without a Solrino or 7TV paint
    BoolSetting showJilTVPaints = {"/appearance/jilTVPaints", true};
    BoolSetting useCustomFfzModeratorBadges = {
        "/appearance/badges/useCustomFfzModeratorBadges", true};
    BoolSetting useCustomFfzVipBadges = {
        "/appearance/badges/useCustomFfzVipBadges", true};
    BoolSetting showBadgesBttv = {"/appearance/badges/bttv", true};
    BoolSetting showBadgesSevenTV = {"/appearance/badges/seventv", true};
    BoolSetting showBadgesHomiesSupporter = {
        "/appearance/badges/homies/supporter", true};
    BoolSetting showBadgesHomiesCustom = {"/appearance/badges/homies/custom",
                                          true};
    BoolSetting showBadgesMoltorino = {"/appearance/badges/moltorino", true};
    BoolSetting useCustomBadgeLayouts = {"/appearance/badges/useCustomLayouts",
                                         true};
    QStringSetting sevenTVVanityToken = {"/moltorino/vanity/sevenTVToken", ""};
    /// The month ("yyyy-MM") whose Wrapped announcement was last shown
    QStringSetting solrinoWrappedAnnouncedMonth = {
        "/moltorino/wrapped/announcedMonth", ""};
    /// JSON object of Twitch login to the Solrino paint worn on this device
    QStringSetting solrinoOwnPaints = {"/moltorino/vanity/solrinoPaints", ""};
    /// The Solrino paint to go back to after showing a 7TV or JilTV one
    QStringSetting solrinoLastPaint = {"/solrino/vanity/lastPaint", ""};
    QStringSetting sevenTVVanityTwitchUserId = {
        "/moltorino/vanity/sevenTVTwitchUserId", ""};
    QStringSetting sevenTVVanityUserId = {"/moltorino/vanity/sevenTVUserId",
                                          ""};
    QStringSetting sevenTVVanityLogin = {"/moltorino/vanity/sevenTVLogin", ""};
    QStringSetting sevenTVVanityTokenExpiry = {
        "/moltorino/vanity/sevenTVTokenExpiry", ""};
    QStringSetting localVanityLayouts = {"/moltorino/vanity/localBadgeLayouts",
                                         ""};
    BoolSetting animateSevenTVBadges = {"/appearance/badges/animateSeventv",
                                        true};
    QSizeSetting lastPopupSize = {
        "/appearance/lastPopup/size",
        {300, 500},
    };
    QSizeSetting pollPopupSize = {"/appearance/popups/poll", {}};
    QSizeSetting gameSelectorPopupSize = {"/appearance/popups/gameSelector",
                                          {}};
    QSizeSetting predictionPopupSize = {"/appearance/popups/prediction", {}};
    QSizeSetting editorPopupSize = {"/appearance/popups/editor", {}};
    QSizeSetting rewardsPopupSize = {"/appearance/popups/rewards", {}};
    // New name so that sizes saved for earlier designs aren't reused
    QSizeSetting vanityPopupSize = {"/appearance/popups/vanityMedium", {}};
    QSizeSetting gifPopupSize = {"/appearance/popups/gifs", {}};
    QSizeSetting usercardPopupSize = {"/appearance/popups/usercard", {}};
    QSizeSetting threadPopupSize = {"/appearance/popups/thread", {}};

    // Scrollbar
    BoolSetting hideScrollbarThumb = {
        "/appearance/scrollbar/hideThumb",
        false,
    };
    BoolSetting hideScrollbarHighlights = {
        "/appearance/scrollbar/hideHighlights",
        false,
    };

    BoolSetting pulseTextInputOnSelfMessage = {
        "/appearance/pulseTextInputOnSelfMessage",
        false,
    };

    /// Behaviour
    BoolSetting allowDuplicateMessages = {"/behaviour/allowDuplicateMessages",
                                          true};
    BoolSetting mentionUsersWithAt = {"/behaviour/mentionUsersWithAt", false};
    BoolSetting showJoins = {"/behaviour/showJoins", false};
    BoolSetting showParts = {"/behaviour/showParts", false};
    FloatSetting mouseScrollMultiplier = {"/behaviour/mouseScrollMultiplier",
                                          1.0};
    BoolSetting autoCloseUserPopup = {"/behaviour/autoCloseUserPopup", true};
    BoolSetting autoCloseThreadPopup = {"/behaviour/autoCloseThreadPopup",
                                        false};

    /// Specifies whether the search functionality should be enabled
    BoolSetting searchEnabled = {
        "/behaviour/search/enabled",
        false,
    };
    /// The URL of the search engine
    QStringSetting searchEngineUrl = {
        "/behaviour/search/engineUrl",
        "",
    };
    /// The name of the search engine
    QStringSetting searchEngineName = {
        "/behaviour/search/engineName",
        "",
    };
    BoolSetting searchIncognito = {
        "/behaviour/search/incognito",
        false,
    };

    EnumSetting<UsernameRightClickBehavior> usernameRightClickBehavior = {
        "/behaviour/usernameRightClickBehavior",
        UsernameRightClickBehavior::Mention,
    };
    EnumSetting<UsernameRightClickBehavior> usernameRightClickModifierBehavior =
        {
            "/behaviour/usernameRightClickBehaviorWithModifier",
            UsernameRightClickBehavior::Reply,
    };
    EnumSetting<Qt::KeyboardModifier> usernameRightClickModifier = {
        "/behaviour/usernameRightClickModifier",
        Qt::KeyboardModifier::ShiftModifier};

    BoolSetting autoSubToParticipatedThreads = {
        "/behaviour/autoSubToParticipatedThreads",
        true,
    };

    /// The maximum length the contents of a deleted message can be
    /// before we truncate it in the chat
    IntSetting deletedMessageLengthLimit = {
        "/behaviour/deletedMessageLengthLimit",
        50,
    };

    // Auto-completion
    BoolSetting prefixOnlyEmoteCompletion = {
        "/behaviour/autocompletion/prefixOnlyCompletion", true};
    BoolSetting userCompletionOnlyWithAt = {
        "/behaviour/autocompletion/userCompletionOnlyWithAt", false};
    BoolSetting emoteCompletionWithColon = {
        "/behaviour/autocompletion/emoteCompletionWithColon", true};
    BoolSetting showUsernameCompletionMenu = {
        "/behaviour/autocompletion/showUsernameCompletionMenu", true};
    BoolSetting alwaysIncludeBroadcasterInUserCompletions = {
        "/behaviour/autocompletion/alwaysIncludeBroadcasterInUserCompletions",
        true,
    };
    BoolSetting showChatterListInAllTwitchChannels = {
        "/behaviour/chatterList/showInAllTwitchChannels", true};
    QStringSetting chatterListDataMode = {"/behaviour/chatterList/dataMode",
                                          "best"};
    BoolSetting useSmartEmoteCompletion = {
        "/experiments/useSmartEmoteCompletion",
        false,
    };

    BoolSetting enableSpellChecking = {
        "/behaviour/spellChecking/enabled",
        false,
    };
    QStringSetting spellCheckingDefaultDictionary = {
        "/behaviour/spellChecking/defaultDictionary",
        "included:en_US",
    };
    IntSetting nSpellCheckingSuggestions = {
        "/behaviour/spellChecking/suggestions/count",
        -1,
    };

    FloatSetting pauseOnHoverDuration = {"/behaviour/pauseOnHoverDuration", 0};
    EnumSetting<Qt::KeyboardModifier> pauseChatModifier = {
        "/behaviour/pauseChatModifier", Qt::KeyboardModifier::NoModifier};
    BoolSetting autorun = {"/behaviour/autorun", false};
    BoolSetting mentionUsersWithComma = {"/behaviour/mentionUsersWithComma",
                                         true};

    BoolSetting disableTabRenamingOnClick = {
        "/behaviour/disableTabRenamingOnClick",
        false,
    };

    IntSetting sharedChatSessionRefreshInterval = {
        "/behaviour/sharedChatSessionRefreshInterval", 60};

    /// Emotes
    BoolSetting scaleEmotesByLineHeight = {"/emotes/scaleEmotesByLineHeight",
                                           false};
    BoolSetting enableEmoteImages = {"/emotes/enableEmoteImages", true};
    BoolSetting animateEmotes = {"/emotes/enableGifAnimations", true};
    BoolSetting enableZeroWidthEmotes = {"/emotes/enableZeroWidthEmotes", true};
    BoolSetting enableEmoteModifiers = {"/emotes/enableModifiers", true};
    FloatSetting emoteScale = {"/emotes/scale", 1.f};
    EnumStringSetting<EmoteTooltipScale> emoteTooltipScale = {
        "/emotes/tooltipScale",
        EmoteTooltipScale::Medium,
    };
    BoolSetting showUnlistedSevenTVEmotes = {
        "/emotes/showUnlistedSevenTVEmotes", true};
    /**
     * This setting is kept for backwards compatibility.
     */
    BoolSetting showUnlistedEmotesDontUse = {"/emotes/showUnlistedEmotes",
                                             false};

    EnumStringSetting<EmojiStyle> emojiSet = {
        "/emotes/emojiSet",
        EmojiStyle::Twitter,
    };

    BoolSetting stackBits = {"/emotes/stackBits", false};
    BoolSetting removeSpacesBetweenEmotes = {
        "/emotes/removeSpacesBetweenEmotes", false};

    BoolSetting enableBTTVGlobalEmotes = {"/emotes/bttv/global", true};
    BoolSetting enableBTTVChannelEmotes = {"/emotes/bttv/channel", true};
    /// Emotes BetterTTV Pro users can use everywhere
    BoolSetting enableBTTVPersonalEmotes = {"/emotes/bttv/personal", true};
    /// JilTV's channel and global emotes
    BoolSetting enableJilTVEmotes = {"/emotes/jiltv", true};
    BoolSetting enableJilTVPersonalEmotes = {"/emotes/jiltvPersonal", true};
    /// A big picture of the emote under the mouse, in the emote menu
    BoolSetting solrinoEmoteMenuPreview = {"/solrino/emoteMenuPreview", true};
    BoolSetting enableBTTVLiveUpdates = {"/emotes/bttv/liveupdates", true};
    BoolSetting sendBTTVActivity = {"/emotes/bttv/sendActivity", true};
    BoolSetting enableFFZGlobalEmotes = {"/emotes/ffz/global", true};
    BoolSetting enableFFZChannelEmotes = {"/emotes/ffz/channel", true};
    BoolSetting enableSevenTVGlobalEmotes = {"/emotes/seventv/global", true};
    BoolSetting enableSevenTVChannelEmotes = {"/emotes/seventv/channel", true};
    BoolSetting enableSevenTVPersonalEmotes = {"/emotes/seventv/personal",
                                               true};
    BoolSetting enableSevenTVEventAPI = {"/emotes/seventv/eventapi", true};
    BoolSetting sendSevenTVActivity = {"/emotes/seventv/sendActivity", true};

    BoolSetting allowAvifImages = {"/emotes/allowAvif", true};

    ChatterinoSetting<QStringList> favouriteEmotes = {
        "/emotes/favouriteEmotes",
        {},
    };
    ChatterinoSetting<QStringList> favouriteEmojis = {
        "/emotes/favouriteEmojis",
        {},
    };
    QStringSetting favoriteTwitchGifs{"/twitch/gifs/favorites", "[]"};

    /// Links
    BoolSetting linksDoubleClickOnly = {"/links/doubleClickToOpen", false};
    BoolSetting linkInfoTooltip = {"/links/linkInfoTooltip", false};
    IntSetting thumbnailSize = {"/appearance/thumbnailSize", 0};
    IntSetting thumbnailSizeStream = {"/appearance/thumbnailSizeStream", 2};
    BoolSetting unshortLinks = {"/links/unshortLinks", false};
    BoolSetting lowercaseDomains = {"/links/linkLowercase", true};

    /// Streamer Mode
    // TODO: Should these settings be converted to booleans that live outside of
    // streamer mode?
    // Something like:
    //  - "Hide when streamer mode is enabled"
    //  - "Always hide"
    //  - "Don't hide"
    EnumSetting<StreamerModeSetting> enableStreamerMode = {
        "/streamerMode/enabled",
        StreamerModeSetting::DetectStreamingSoftware,
    };
    BoolSetting streamerModeHideUsercardAvatars = {
        "/streamerMode/hideUsercardAvatars", true};
    BoolSetting streamerModeHideLinkThumbnails = {
        "/streamerMode/hideLinkThumbnails", true};
    BoolSetting streamerModeHideViewerCountAndDuration = {
        "/streamerMode/hideViewerCountAndDuration", false};
    BoolSetting streamerModeHideModActions = {"/streamerMode/hideModActions",
                                              true};
    BoolSetting streamerModeHideRestrictedUsers = {
        "/streamerMode/hideRestrictedUsers",
        true,
    };
    BoolSetting streamerModeMuteMentions = {"/streamerMode/muteMentions", true};
    BoolSetting streamerModeSuppressLiveNotifications = {
        "/streamerMode/supressLiveNotifications", false};
    BoolSetting streamerModeSuppressInlineWhispers = {
        "/streamerMode/suppressInlineWhispers", true};
    BoolSetting streamerModeHideBlockedTermText = {
        "/streamerMode/hideBlockedTermText",
        true,
    };
    BoolSetting streamerModeHideUserNotes = {
        "/streamerMode/hideUserNotes",
        true,
    };

    /// Blocked Users
    BoolSetting enableTwitchBlockedUsers = {"/ignore/enableTwitchBlockedUsers",
                                            true};
    IntSetting showBlockedUsersMessages = {"/ignore/showBlockedUsers", 0};

    /// Moderation
    IntSetting defaultCommercialDuration = {
        "/moltorino/moderation/defaultCommercialDuration", 30};
    QStringSetting timeoutAction = {"/moderation/timeoutAction", "Disable"};
    IntSetting timeoutStackStyle = {
        "/moderation/timeoutStackStyle",
        static_cast<int>(TimeoutStackStyle::Default)};
    EnumStringSetting<ShowModerationState> showBlockedTermAutomodMessages = {
        "/moderation/showBlockedTermAutomodMessages",
        ShowModerationState::Always,
    };

    /// Highlighting
    //    BoolSetting enableHighlights = {"/highlighting/enabled", true};

    BoolSetting highlightMatchedFragments = {
        "/highlighting/matchedFragments/enabled", false};

    BoolSetting enableSelfHighlight = {
        "/highlighting/selfHighlight/nameIsHighlightKeyword", true};
    BoolSetting showSelfHighlightInMentions = {
        "/highlighting/selfHighlight/showSelfHighlightInMentions", true};
    BoolSetting enableSelfHighlightSound = {
        "/highlighting/selfHighlight/enableSound", true};
    BoolSetting enableSelfHighlightTaskbar = {
        "/highlighting/selfHighlight/enableTaskbarFlashing", true};
    QStringSetting selfHighlightSoundUrl = {
        "/highlighting/selfHighlightSoundUrl", ""};
    QStringSetting selfHighlightColor = {"/highlighting/selfHighlightColor",
                                         ""};
    QStringSetting selfHighlightMatchColor{
        "/highlighting/selfHighlight/matchColor", "#ebffffff"};
    QStringSetting selfHighlightMatchStyle{
        "/highlighting/selfHighlight/matchStyle", "Outline"};
    QStringSetting selfHighlightMatchPaintID{
        "/highlighting/selfHighlight/matchPaintID", ""};

    BoolSetting enableSelfMessageHighlight = {
        "/highlighting/selfMessageHighlight/enabled", false};
    BoolSetting showSelfMessageHighlightInMentions = {
        "/highlighting/selfMessageHighlight/showInMentions", false};
    QStringSetting selfMessageHighlightColor = {
        "/highlighting/selfMessageHighlight/color", ""};

    BoolSetting enableWhisperHighlight = {
        "/highlighting/whisperHighlight/whispersHighlighted", true};
    BoolSetting enableWhisperHighlightSound = {
        "/highlighting/whisperHighlight/enableSound", false};
    BoolSetting enableWhisperHighlightTaskbar = {
        "/highlighting/whisperHighlight/enableTaskbarFlashing", false};
    QStringSetting whisperHighlightSoundUrl = {
        "/highlighting/whisperHighlightSoundUrl", ""};
    QStringSetting whisperHighlightColor = {
        "/highlighting/whisperHighlightColor", ""};

    BoolSetting enableRedeemedHighlight = {
        "/highlighting/redeemedHighlight/highlighted", true};
    //    BoolSetting enableRedeemedHighlightSound = {
    //        "/highlighting/redeemedHighlight/enableSound", false};
    //    BoolSetting enableRedeemedHighlightTaskbar = {
    //        "/highlighting/redeemedHighlight/enableTaskbarFlashing", false};
    //    QStringSetting redeemedHighlightSoundUrl = {
    //        "/highlighting/redeemedHighlightSoundUrl", ""};
    QStringSetting redeemedHighlightColor = {
        "/highlighting/redeemedHighlightColor", ""};

    BoolSetting enableFirstMessageHighlight = {
        "/highlighting/firstMessageHighlight/highlighted", true};
    //    BoolSetting enableFirstMessageHighlightSound = {
    //        "/highlighting/firstMessageHighlight/enableSound", false};
    //    BoolSetting enableFirstMessageHighlightTaskbar = {
    //        "/highlighting/firstMessageHighlight/enableTaskbarFlashing", false};
    //    QStringSetting firstMessageHighlightSoundUrl = {
    //        "/highlighting/firstMessageHighlightSoundUrl", ""};
    QStringSetting firstMessageHighlightColor = {
        "/highlighting/firstMessageHighlightColor", ""};

    BoolSetting enableSubHighlight = {
        "/highlighting/subHighlight/subsHighlighted", true};
    BoolSetting enableSubHighlightSound = {
        "/highlighting/subHighlight/enableSound", false};
    BoolSetting enableSubHighlightTaskbar = {
        "/highlighting/subHighlight/enableTaskbarFlashing", false};
    QStringSetting subHighlightSoundUrl = {"/highlighting/subHighlightSoundUrl",
                                           ""};
    QStringSetting subHighlightColor = {"/highlighting/subHighlightColor", ""};

    BoolSetting enableWatchStreakHighlight = {
        "/highlighting/watchStreak/enabled", true};
    QStringSetting watchStreakHighlightColor = {
        "/highlighting/watchStreak/color", ""};

    BoolSetting enableAnnouncementHighlight = {
        "/highlighting/announcement/enabled",
        true,
    };
    QStringSetting announcementHighlightColor = {
        "/highlighting/announcement/color",
        "",
    };
    BoolSetting enableColoredAnnouncementHighlight = {
        "/highlighting/announcement/coloredAnnouncement/enabled",
        true,
    };

    BoolSetting enableAutomodHighlight = {
        "/highlighting/automod/enabled",
        true,
    };
    BoolSetting showAutomodInMentions = {
        "/highlighting/automod/showInMentions",
        false,
    };
    BoolSetting enableAutomodHighlightSound = {
        "/highlighting/automod/enableSound",
        false,
    };
    BoolSetting enableAutomodHighlightTaskbar = {
        "/highlighting/automod/enableTaskbarFlashing",
        false,
    };
    QStringSetting automodHighlightSoundUrl = {
        "/highlighting/automod/soundUrl",
        "",
    };
    QStringSetting automodHighlightColor = {"/highlighting/automod/color", ""};
    QStringSetting automodMatchHighlightColor = {
        "/highlighting/automod/matchedFragment/color",
        defaultAutoModMatchColor().name(QColor::HexArgb),
    };
    IntSetting automodMatchHighlightStyle = {
        "/highlighting/automod/matchedFragment/style",
        static_cast<int>(HighlightMatchStyle::Fill),
    };
    BoolSetting advancedAutoModInChat = {
        "/moltorino/moderation/advancedAutoModInChat", false};

    BoolSetting enableThreadHighlight = {
        "/highlighting/thread/nameIsHighlightKeyword", true};
    BoolSetting showThreadHighlightInMentions = {
        "/highlighting/thread/showSelfHighlightInMentions", true};
    BoolSetting enableThreadHighlightSound = {
        "/highlighting/thread/enableSound", true};
    BoolSetting enableThreadHighlightTaskbar = {
        "/highlighting/thread/enableTaskbarFlashing", true};
    QStringSetting threadHighlightSoundUrl = {
        "/highlighting/threadHighlightSoundUrl", ""};
    QStringSetting threadHighlightColor = {"/highlighting/threadHighlightColor",
                                           ""};

    QStringSetting highlightColor = {"/highlighting/color", ""};

    BoolSetting longAlerts = {"/highlighting/alerts", false};

    BoolSetting highlightMentions = {"/highlighting/mentions", true};

    /// Filtering
    BoolSetting excludeUserMessagesFromFilter = {
        "/filtering/excludeUserMessages", false};

    /// Logging
    BoolSetting enableLogging = {"/logging/enabled", false};
    BoolSetting onlyLogListedChannels = {"/logging/onlyLogListedChannels",
                                         false};
    BoolSetting separatelyStoreStreamLogs = {
        "/logging/separatelyStoreStreamLogs",
        false,
    };
    QStringSetting logTimestampFormat = {
        "/logging/logTimestampFormat",
        "hh:mm:ss",
    };
    BoolSetting tryUseTwitchTimestamps = {
        "/logging/tryUseTwitchTimestamps",
        false,
    };
    QStringSetting logPath = {"/logging/path", ""};

    QStringSetting pathHighlightSound = {"/highlighting/highlightSoundPath",
                                         ""};

    BoolSetting highlightAlwaysPlaySound = {"/highlighting/alwaysPlaySound",
                                            false};

    BoolSetting inlineWhispers = {"/whispers/enableInlineWhispers", true};
    BoolSetting highlightInlineWhispers = {"/whispers/highlightInlineWhispers",
                                           false};

    /// Notifications
    BoolSetting notificationFlashTaskbar = {"/notifications/enableFlashTaskbar",
                                            false};
    BoolSetting notificationPlaySound = {"/notifications/enablePlaySound",
                                         false};
    BoolSetting notificationCustomSound = {"/notifications/customPlaySound",
                                           false};
    QStringSetting notificationPathSound = {"/notifications/highlightSoundPath",
                                            "qrc:/sounds/ping3.wav"};
    BoolSetting notificationOnAnyChannel = {"/notifications/onAnyChannel",
                                            false};
    BoolSetting suppressInitialLiveNotification = {
        "/notifications/suppressInitialLive", false};

    BoolSetting notificationToast = {"/notifications/enableToast", false};
    BoolSetting createShortcutForToasts;
    IntSetting openFromToast = {"/notifications/openFromToast",
                                static_cast<int>(ToastReaction::OpenInBrowser)};

    /// External tools
    // Streamlink
    BoolSetting streamlinkUseCustomPath = {"/external/streamlink/useCustomPath",
                                           false};
    QStringSetting streamlinkPath = {"/external/streamlink/customPath", ""};
    EnumStringSetting<StreamLinkPreferredQuality> preferredQuality = {
        "/external/streamlink/quality",
        StreamLinkPreferredQuality::Choose,
    };
    QStringSetting streamlinkOpts = {"/external/streamlink/options", ""};

    // Custom URI Scheme
    QStringSetting customURIScheme = {"/external/urischeme"};

    // Image Uploader
    BoolSetting imageUploaderEnabled = {"/external/imageUploader/enabled",
                                        false};
    QStringSetting imageUploaderUrl = {"/external/imageUploader/url", ""};
    QStringSetting imageUploaderFormField = {
        "/external/imageUploader/formField", ""};
    QStringSetting imageUploaderHeaders = {"/external/imageUploader/headers",
                                           ""};
    QStringSetting imageUploaderLink = {"/external/imageUploader/link", ""};
    QStringSetting imageUploaderDeletionLink = {
        "/external/imageUploader/deletionLink", ""};

    // Short Uploder
    BoolSetting urlShortenerEnabled = {"/external/urlShortener/enabled", 
                                        false};
    QStringSetting urlShortenerUrl = {"/external/urlShortener/url", ""};
    QStringSetting urlShortenerHeaders = {
        "/external/urlShortener/headers", ""};
    QStringSetting urlShortenerLink = {"/external/urlShortener/link", ""};
    QStringSetting urlShortenerDeletionLink = {
        "/external/urlShortener/deletionLink", ""};

    /// Misc
    BoolSetting betaUpdates = {"/misc/beta", false};
#ifdef Q_OS_LINUX
    BoolSetting useKeyring = {"/misc/useKeyring", true};
#endif

    IntSetting startUpNotification = {"/misc/startUpNotification", 0};
    QStringSetting currentVersion = {"/misc/currentVersion", ""};
    IntSetting overlayKnowledgeLevel = {"/misc/overlayKnowledgeLevel", 0};

    BoolSetting loadTwitchMessageHistoryOnConnect = {
        "/misc/twitch/loadMessageHistoryOnConnect", true};
    IntSetting twitchMessageHistoryLimit = {
        "/misc/twitch/messageHistoryLimit",
        500,
    };
    IntSetting scrollbackSplitLimit = {
        "/misc/scrollback/splitLimit",
        1000,
    };
    IntSetting scrollbackUsercardLimit = {
        "/misc/scrollback/usercardLimit",
        1000,
    };
    BoolSetting displaySevenTVAnimatedProfile = {
        "/misc/displaySevenTVAnimatedProfile", true};

    BoolSetting connectAnonymouslyWhenBanned = {
        "/misc/connectAnonymouslyWhenBanned", true};
    EnumStringSetting<TwitchReadConnectionMode> twitchReadConnectionMode = {
        "/misc/x-7tv/twitchReadConnectionMode",
        TwitchReadConnectionMode::Authenticated};

    EnumStringSetting<ChatSendProtocol> chatSendProtocol = {
        "/misc/chatSendProtocol", ChatSendProtocol::Default};

    BoolSetting openLinksIncognito = {"/misc/openLinksIncognito", 0};

    EnumSetting<ThumbnailPreviewMode> emotesTooltipPreview = {
        "/misc/emotesTooltipPreview",
        ThumbnailPreviewMode::AlwaysShow,
    };
    QStringSetting cachePath = {"/cache/path", ""};
    BoolSetting attachExtensionToAnyProcess = {
        "/misc/attachExtensionToAnyProcess", false};
    BoolSetting askOnImageUpload = {"/misc/askOnImageUpload", true};
    BoolSetting askOnUrlShorten = {"/misc/askOnUrlShorten", true};
    BoolSetting informOnTabVisibilityToggle = {"/misc/askOnTabVisibilityToggle",
                                               true};
    BoolSetting lockNotebookLayout = {"/misc/lockNotebookLayout", false};
    BoolSetting showPronouns = {"/misc/showPronouns", true};
    BoolSetting showPronounsInChat = {"/misc/showPronounsInChat", false};
    BoolSetting showUsercardBadges = {"/usercard/showBadges", true};
    BoolSetting showUsercardSevenTVPaint = {"/usercard/showSevenTVPaint", true};
    BoolSetting showUsercardFollowerCount = {
        "/usercard/showFollowerCount", true};
    BoolSetting showUsercardCreatedDate = {"/usercard/showCreatedDate", true};
    BoolSetting showUsercardFollowage = {"/usercard/showFollowage", true};
    BoolSetting showUsercardFollowageRelativeTime = {
        "/usercard/showFollowageRelativeTime", true};
    BoolSetting showUsercardSubage = {"/usercard/showSubage", true};
    BoolSetting showUsercardSubageRelativeTime = {
        "/usercard/showSubageRelativeTime", true};
    BoolSetting showUsercardSubGiftSource = {"/usercard/showSubGiftSource",
                                             true};
    BoolSetting showUsercardChatterCount = {
        "/usercard/showChatterCount", true};
    BoolSetting showUsercardLastLive = {"/usercard/showLastLive", true};
    BoolSetting showUsercardColor = {"/usercard/showColor", true};
    BoolSetting showUsercardStatus = {"/usercard/showStatus", true};
    BoolSetting showSevenTVUsercardButton = {
        "/usercard/showSevenTVButton", true};
    BoolSetting showUsercardNameHistoryButton = {
        "/usercard/showNameHistoryButton", true};
    BoolSetting showUsercardLoadMoreMessagesButton = {
        "/usercard/showLoadMoreMessagesButton", true};
    BoolSetting alwaysLoadMoreUsercardMessages = {
        "/usercard/alwaysLoadMoreMessages", false};
    QStringSetting usercardUsercardActionPlacement = {
        "/usercard/actions/usercard", "menu"};
    QStringSetting usercardCommentsActionPlacement = {
        "/usercard/actions/comments", "bar"};
    QStringSetting usercardLogsActionPlacement = {"/usercard/actions/logs",
                                                  "bar"};
    QStringSetting usercardRolesActionPlacement = {"/usercard/actions/roles",
                                                   "bar"};
    QStringSetting usercardBadgesActionPlacement = {"/usercard/actions/badges",
                                                    "bar"};
    QStringSetting usercardSevenTVActionPlacement = {
        "/usercard/actions/seventv", "bar"};
    QStringSetting usercardNotesActionPlacement = {"/usercard/actions/notes",
                                                   "bar"};
    QStringSetting usercardBlockActionPlacement = {"/usercard/actions/block",
                                                   "menu"};
    QStringSetting usercardHideActionPlacement = {"/usercard/actions/hide",
                                                  "menu"};
    QStringSetting usercardIgnoreHighlightsActionPlacement = {
        "/usercard/actions/ignoreHighlights", "menu"};
    QStringSetting usercardCrossBanActionPlacement = {
        "/usercard/actions/crossBan", "menu"};
    QStringSetting usercardCrossUnbanActionPlacement = {
        "/usercard/actions/crossUnban", "menu"};
    BoolSetting showCrossActionsInUnmoderatedChannels = {
        "/usercard/showCrossActionsInUnmoderatedChannels", true};
    BoolSetting showUserLogsDate = {"/usercard/logs/showDate", true};
    BoolSetting userLogsNewestAtBottom = {"/usercard/logs/newestAtBottom",
                                          true};
    QStringSetting userLogsDateStyle = {"/usercard/logs/dateStyle", "compact"};
    QStringSetting userLogsTimeStyle = {"/usercard/logs/timeStyle",
                                        "24h-minute"};
    BoolSetting showModeratorCommentsButton = {
        "/usercard/showModeratorCommentsButton", true};
    BoolSetting showUsercardCrossBanAction = {"/usercard/showCrossBanAction",
                                              true};
    BoolSetting showUsercardCrossUnbanAction = {
        "/usercard/showCrossUnbanAction", true};
    BoolSetting showLeadModRoleButtons = {
        "/usercard/showLeadModRoleButtons", true};
    BoolSetting showUsercardRoleManagementMenu = {
        "/usercard/showRoleManagementMenu", false};
    BoolSetting hideModActionsOnModUsercards = {
        "/misc/hideModActionsOnModUsercards", true};
    BoolSetting showModActionsOnModUsercardsAsLeadMod = {
        "/usercard/showModActionsOnModUsercardsAsLeadMod", false};
    BoolSetting hideEmojiButton = {"/misc/hideEmojiButton", false};
    BoolSetting showTitleInLiveMessage = {
        "/extraChannels/live/showTitle",
        false,
    };

    /// UI

    BoolSetting showSendButton = {"/ui/showSendButton", false};

    struct {
        // this isn't shown in the UI
        BoolSetting enabled = {"/plugins/repl/enabled", false};
        // An empty string implies the default monospace font
        QStringSetting fontFamily = {"/plugins/repl/fontFamily", {}};
        QStringSetting fontStyle = {"/plugins/repl/fontStyle", "Regular"};
        IntSetting fontSize = {"/plugins/repl/fontSize", 10};
    } pluginRepl;

    // Similarity
    BoolSetting similarityEnabled = {"/similarity/similarityEnabled", false};
    BoolSetting colorSimilarDisabled = {"/similarity/colorSimilarDisabled",
                                        true};
    BoolSetting hideSimilar = {"/similarity/hideSimilar", false};
    BoolSetting hideSimilarBySameUser = {"/similarity/hideSimilarBySameUser",
                                         true};
    BoolSetting hideSimilarMyself = {"/similarity/hideSimilarMyself", false};
    BoolSetting shownSimilarTriggerHighlights = {
        "/similarity/shownSimilarTriggerHighlights", false};
    FloatSetting similarityPercentage = {"/similarity/similarityPercentage",
                                         0.9f};
    IntSetting hideSimilarMaxDelay = {"/similarity/hideSimilarMaxDelay", 5};
    IntSetting hideSimilarMaxMessagesToCheck = {
        "/similarity/hideSimilarMaxMessagesToCheck", 3};

    /// Timeout buttons

    ChatterinoSetting<std::vector<TimeoutButton>> timeoutButtons = {
        "/timeouts/timeoutButtons",
        {{"s", 1},
         {"s", 30},
         {"m", 1},
         {"m", 5},
         {"m", 30},
         {"h", 1},
         {"d", 1},
         {"w", 1}}};
    ChatterinoSetting<std::vector<QString>> timeoutButtonReasons = {
        "/timeouts/timeoutButtonReasons", {}};
    QStringSetting timeoutBanReason = {"/timeouts/banReason", {}};
    BoolSetting timeoutReasonPromptOnRightClick = {
        "/timeouts/reasonPromptOnRightClick", true};
    BoolSetting timeoutReasonPromptOnModifier = {
        "/timeouts/reasonPromptOnModifier", true};
    QStringSetting timeoutReasonPromptModifier = {
        "/timeouts/reasonPromptModifier", "Shift"};
    BoolSetting timeoutReasonPromptShowSendButton = {
        "/timeouts/reasonPromptShowSendButton", false};
    BoolSetting timeoutReasonPromptPrefillSavedReason = {
        "/timeouts/reasonPromptPrefillSavedReason", true};

    BoolSetting pluginsEnabled = {"/plugins/supportEnabled", false};
    ChatterinoSetting<QStringList> enabledPlugins = {
        "/plugins/enabledPlugins", {}};

    // Sound
    EnumStringSetting<SoundBackend> soundBackend = {
        "/sound/backend",
        SoundBackend::Miniaudio,
    };

    BoolSetting soundMiniaudioKeepEngineAlive = {
        "/sound/miniaudio/keepEngineAlive",
        false,
    };

    // Advanced
    QStringSetting additionalExtensionIDs{"/misc/additionalExtensionIDs", ""};

    BoolSetting xChatterino7NoHttp2{"/x-chatterino7/no-http2", false};

    /// Moltorino Settings
    BoolSetting enablePinnedMessages{"/moltorino/pinnedMessages/enabled", true};
    BoolSetting alwaysExpandPinnedMessages{"/moltorino/pinnedMessages/alwaysExpand", false};
    /// Content text scale for the embedded pinned chat message.
    FloatSetting pinnedMessageScale{"/moltorino/pinnedMessages/scale", 1.f};
    /// Header controls and banner chrome scale, separate from message text.
    FloatSetting pinnedContentScale{"/moltorino/pinnedMessages/contentScale",
                                    1.1f};
    BoolSetting showUnpinNotifications{"/moltorino/pinnedMessages/showUnpinNotifications", true};
    IntSetting defaultPinDuration{"/moltorino/pinnedMessages/defaultDuration", -1};
    /// 0 = Dismiss (hide banner), 1 = Unpin message
    IntSetting pinCloseButtonAction{"/moltorino/pinnedMessages/closeButtonAction", 1};
    BoolSetting enablePinCommandMessages{"/moltorino/pinnedMessages/enablePinCommandMessages", true};
    BoolSetting enablePinUserCommand{"/moltorino/pinnedMessages/enablePinUserCommand", true};
    BoolSetting requireAtForPinUserCommand{"/moltorino/pinnedMessages/requireAtForPinUserCommand", false};
    /// 0 = Time + Countdown, 1 = Time only, 2 = Countdown only, 3 = Hover only, 4 = Hidden
    IntSetting pinTimerDisplay{"/moltorino/pinnedMessages/timerDisplay", 0};
    /// "Relative" = "12m ago", or a QDateTime format like "h:mm a"
    QStringSetting pinTimestampFormat{"/moltorino/pinnedMessages/timestampFormat", "Relative"};
    /// Custom banner background color (HexArgb). Empty = use theme default.
    QStringSetting pinBannerBackgroundColor{"/moltorino/pinnedMessages/customBackgroundColor", ""};
    // Compatibility-only legacy master toggle. Pin/mod GQL actions now use
    // their own feature settings and Moltorino auth directly.
    BoolSetting enablePinUnpinning{"/moltorino/pinnedMessages/enablePinUnpinning", true};
    BoolSetting movePinToModerateMenu{"/moltorino/pinnedMessages/movePinToModerateMenu", false};
    /// 0 = Never, 1 = Only in moderation mode, 2 = Always
    IntSetting showPinButtonOnModeratorsMode{
        "/moltorino/pinnedMessages/showPinButtonOnModeratorsMode", 1};
    QStringSetting customPinAuthToken{"/moltorino/pinnedMessages/customAuthToken", ""};
    QStringSetting moltorinoAuthAccounts{"/moltorino/auth/accounts", ""};

    /// Bot badge / Helix chat message sender configuration
    QStringSetting botBadgeClientID{"/moltorino/botBadge/clientId", ""};
    QStringSetting botBadgeClientSecret{"/moltorino/botBadge/clientSecret", ""};
    QStringSetting botBadgeAppAccessToken{"/moltorino/botBadge/appAccessToken", ""};
    QStringSetting botBadgeAppTokenExpiry{"/moltorino/botBadge/appTokenExpiry", ""};
    QStringSetting botBadgeUserID{"/moltorino/botBadge/userId", ""};
    QStringSetting botBadgeUserLogin{"/moltorino/botBadge/userLogin", ""};
    QStringSetting botBadgeUserName{"/moltorino/botBadge/userName", ""};

    BoolSetting botBadgeAlwaysUse{"/moltorino/botBadge/alwaysUse", false};
    BoolSetting botBadgeOverrideAllAccounts{
        "/moltorino/botBadge/overrideAllAccounts", false};

    /// Predictions and Polls
    BoolSetting enablePredictions{"/moltorino/predictions/enabled", true};
    BoolSetting enablePolls{"/moltorino/polls/enabled", true};
    BoolSetting showPredictionButton{"/moltorino/predictions/showButton", true};
    BoolSetting showPollButton{"/moltorino/polls/showButton", true};
    BoolSetting showGameButton{"/moltorino/game/showButton", true};
    /// Extra buttons under the chat box, added from its right-click menu
    BoolSetting solrinoUnbanRequestsButton{"/solrino/buttons/unbanRequests",
                                           false};
    BoolSetting solrinoRewardRequestsButton{"/solrino/buttons/rewardRequests",
                                            false};
    BoolSetting solrinoGifButton{"/solrino/buttons/gif", false};
    BoolSetting showChatModeButtons{"/moltorino/chatModes/showButtons", true};
    BoolSetting solrinoIntroShown{"/solrino/introShown", false};
    /// Where things go. See LayoutPage. The defaults are the basic layout.
    QStringSetting solrinoLayoutChatBox{"/solrino/layout/chatBox", "below"};
    QStringSetting solrinoLayoutLogo{"/solrino/layout/logo", "left"};
    QStringSetting solrinoLayoutGear{"/solrino/layout/gear", "right"};
    QStringSetting solrinoLayoutAccount{"/solrino/layout/account", "right"};
    BoolSetting solrinoSmoothAnimations{"/solrino/smoothAnimations", true};
    BoolSetting solrinoAutoUpdate{"/solrino/autoUpdate", true};
    /// Off: updates download quietly and install when you quit, with no popup
    BoolSetting solrinoUpdatePopups{"/solrino/updatePopups", true};
    /// A version chosen with Skip, which isn't offered again
    QStringSetting solrinoSkippedVersion{"/solrino/skippedVersion", ""};
    BoolSetting solrinoDiscordPresence{"/solrino/discord/enabled", true};
    BoolSetting solrinoDiscordShowChat{"/solrino/discord/showChat", true};
    /// Let others see a small Solrino icon next to your name
    BoolSetting solrinoShareUsingSolrino{"/solrino/usersIcon/share", true};
    /// Show that icon next to other people who use Solrino
    BoolSetting solrinoShowSolrinoUsers{"/solrino/usersIcon/show", true};
    /// Snow along the top of windows in winter
    BoolSetting solrinoTitleBarSnow{"/solrino/titleBarSnow", true};
    BoolSetting solrinoGameBar{"/solrino/gameBar/enabled", true};
    QStringSetting solrinoGameBarPosition{"/solrino/gameBar/position", "above"};
    QStringSetting solrinoGameBarAlign{"/solrino/gameBar/align", "left"};
    QStringSetting solrinoGameBarSize{"/solrino/gameBar/size", "small"};
    QStringSetting solrinoGameBarCount{"/solrino/gameBar/count", "5"};
    /// Badges whose "you got a new badge" popup has already appeared
    ChatterinoSetting<QStringList> solrinoBadgeGiftsSeen = {
        "/solrino/badgeGiftsSeen", {}};
    /// Badges given to each account that it already knows about, as
    /// "userId:badgeId". "userId:*" means that account has been checked once.
    ChatterinoSetting<QStringList> solrinoGivenBadgesSeen = {
        "/solrino/givenBadgesSeen", {}};
    /// The owner's last announcement that has been shown here
    QStringSetting solrinoAnnouncementSeen{"/solrino/announcementSeen", ""};
    /// Sends a shoutout command when someone raids a channel you moderate
    BoolSetting solrinoAutoShoutoutRaids{"/solrino/raids/autoShoutout", false};
    /// The command sent for it. {user} becomes the raider's name.
    QStringSetting solrinoRaidShoutoutCommand{"/solrino/raids/shoutoutCommand",
                                              "!so @{user}"};
    /// Raids with fewer viewers than this get no shoutout. 0 shouts out all.
    IntSetting solrinoRaidShoutoutMinViewers{
        "/solrino/raids/shoutoutMinViewers", 0};
    /// What happens when the browser opens another stream: nothing (empty),
    /// "window" shows its chat in a window of its own, and "tab" goes to the
    /// tab with the /watching split
    QStringSetting solrinoWatching{"/solrino/watching", ""};
    /// Where that window was last: x,y,width,height
    QStringSetting solrinoWatchingWindowPlace{"/solrino/watchingWindowPlace",
                                              ""};
    /// New unban requests appear in chat for streamers and mods
    BoolSetting solrinoUnbanRequestAlerts{"/solrino/unbanRequestAlerts", true};
    /// How the Other Badges tab in /vanity is sorted
    /// How Vanity's paint and badge lists are sorted: default, newest,
    /// oldest, az or za
    QStringSetting solrinoCosmeticSort{"/solrino/vanity/cosmeticSort",
                                       "default"};
    QStringSetting solrinoOtherBadgeSort{"/solrino/vanity/otherBadgeSort",
                                         "solrino"};
    /// Predictions started from this PC, with how often, for each channel
    ChatterinoSetting<QStringList> solrinoPredictionUsage = {
        "/solrino/predictions/used", {}};
    /// Where ping popups go on screen: "screen;x;y", with x and y from 0 to 1
    /// across the free space. Empty means the bottom right corner.
    QStringSetting solrinoPingPlace{"/solrino/ping/place", ""};
    ChatterinoSetting<QStringList> solrinoGameUsage = {"/solrino/gameBar/usage",
                                                       {}};
    /// Each channel's own saved games, as "channel<tab>game". A lone
    /// "channel<tab>" means the channel has its own list, even if it's empty.
    ChatterinoSetting<QStringList> solrinoChannelGames = {
        "/solrino/gameBar/channelGames", {}};
    /// Each channel's own game command, for those that don't use !game
    ChatterinoSetting<QStringList> solrinoGameCommands = {
        "/solrino/gameBar/commands", {}};
    /// Which highlights show the ping popup, for the ones changed from how
    /// they start. "1" or "0", then the phrase, or "@" and the name of a
    /// built-in one. See pingPopupOn.
    ChatterinoSetting<QStringList> solrinoPingChoices = {
        "/solrino/ping/choices", {}};
    BoolSetting solrinoPingInChat{"/solrino/ping/inChat", true};
    BoolSetting solrinoPingOnScreen{"/solrino/ping/onScreen", true};
    BoolSetting solrinoDockOverTwitchChat{"/solrino/dockOverTwitchChat", true};
    BoolSetting solrinoPingHideWhileStreaming{
        "/solrino/ping/hideWhileStreaming", false};
    QStringSetting solrinoPingSize{"/solrino/ping/size", "normal"};
    /// Ping card colour: ember, ocean, violet, lime, gold or rose
    QStringSetting solrinoPingColor{"/solrino/ping/color", "ember"};
    /// Reactions that Solrino users put on chat messages
    BoolSetting solrinoReactions{"/solrino/reactions", true};
    /// Most badges shown next to a name; the rest become "+N". 0 shows all.
    QStringSetting solrinoBadgeLimit{"/solrino/badgeLimit", "0"};
    /// A slimmer chat input box
    BoolSetting solrinoCompactInput{"/solrino/compactInput", false};
    /// Your own colour behind the tabs
    BoolSetting solrinoTabAreaCustom{"/solrino/tabArea/custom", false};
    QStringSetting solrinoTabAreaColor{"/solrino/tabArea/color", "#ff1a1214"};
    /// Gap between mod buttons, 0 to 5. Empty keeps the normal space.
    QStringSetting solrinoModButtonGap{"/solrino/modButtonGap", ""};
    // Timeout mod buttons show a stopwatch with the length; off is the plain
    // "5" over "m" look
    BoolSetting solrinoTimeoutStopwatch{"/solrino/timeoutStopwatch", true};
    // Mod buttons next to messages: 1 normal, then bigger
    QStringSetting solrinoModButtonScale{"/solrino/modButtonScale", ""};
    // Switching to a tab inside a collapsed group leaves the group collapsed
    BoolSetting solrinoKeepGroupsCollapsed{"/solrino/keepGroupsCollapsed",
                                           false};
    // The banner picture at the top of user cards
    BoolSetting solrinoUsercardBanner{"/solrino/usercardBanner", true};
    // How tall it is: "small", "medium" or "large" (the whole picture)
    QStringSetting solrinoUsercardBannerSize{"/solrino/usercardBannerSize",
                                             "small"};
    /// "", "rainbow" or "random": new Twitch name color on every message
    QStringSetting solrinoNameColorEveryMessage{
        "/solrino/nameColorEveryMessage", ""};
    BoolSetting solrinoRandomBadgeEveryMessage{
        "/solrino/randomBadgeEveryMessage", false};
    /// Which badges that picks from, as JSON (see BadgeRotation)
    QStringSetting solrinoBadgeRotation{"/solrino/badgeRotation", ""};
    /// Channels with the chat stats drawn in the chat itself
    ChatterinoSetting<QStringList> solrinoChatStatsInChat = {
        "/solrino/chatStatsInChat", {}};
    /// Stream titles you've saved, newest first, as "channel<TAB>title"
    ChatterinoSetting<QStringList> solrinoRecentTitles = {"/solrino/recentTitles", {}};
    /// Experimental: send chat messages the way the Twitch website does
    BoolSetting solrinoSendLikeWebsite{"/solrino/sendLikeWebsite", false};
    /// The now playing overlay on your screen
    BoolSetting solrinoNowPlaying{"/solrino/nowPlaying/enabled", false};
    /// Keys that switch your stream's game, as JSON. See SolrinoGameKeys.
    QStringSetting solrinoGameKeys{"/solrino/gameKeys/games", ""};
    BoolSetting solrinoGameKeysOn{"/solrino/gameKeys/on", true};
    BoolSetting solrinoGameKeysEverywhere{"/solrino/gameKeys/everywhere",
                                          false};
    BoolSetting solrinoGameKeysNote{"/solrino/gameKeys/note", true};
    /// "art" for the album art only, "song" for art, song and artist
    QStringSetting solrinoNowPlayingLayout{"/solrino/nowPlaying/layout", "song"};
    /// "glass", "solid" or "transparent"
    QStringSetting solrinoNowPlayingStyle{"/solrino/nowPlaying/style", "glass"};
    /// small, normal, large or xlarge
    QStringSetting solrinoNowPlayingSize{"/solrino/nowPlaying/size", "normal"};
    /// How solid it is, from 20 to 100
    QStringSetting solrinoNowPlayingOpacity{"/solrino/nowPlaying/opacity", "100"};
    BoolSetting solrinoNowPlayingPrevious{"/solrino/nowPlaying/previous", true};
    BoolSetting solrinoNowPlayingPlayPause{"/solrino/nowPlaying/playPause", true};
    BoolSetting solrinoNowPlayingNext{"/solrino/nowPlaying/next", true};
    BoolSetting solrinoNowPlayingProgress{"/solrino/nowPlaying/progress", true};
    BoolSetting solrinoNowPlayingHideWhenPaused{"/solrino/nowPlaying/hideWhenPaused", false};
    /// Follow any player Windows knows about, not only Spotify
    BoolSetting solrinoNowPlayingAnyPlayer{"/solrino/nowPlaying/anyPlayer", false};
    /// Spotify playing in a browser (open.spotify.com) counts too
    BoolSetting solrinoNowPlayingBrowser{"/solrino/nowPlaying/browser", true};
    BoolSetting solrinoNowPlayingLocked{"/solrino/nowPlaying/locked", false};
    /// Where it is: "screen;x;y", with x and y from 0 to 1
    QStringSetting solrinoNowPlayingPlace{"/solrino/nowPlaying/place", ""};
    /// "always", or "change" to pop up for a few seconds when the song changes
    QStringSetting solrinoNowPlayingShow{"/solrino/nowPlaying/show", "always"};
    /// Progress bar colour: "spotify", "cover" (from the album art) or "white"
    QStringSetting solrinoNowPlayingAccent{"/solrino/nowPlaying/accent", "spotify"};
    /// Time played and song length next to the progress bar
    BoolSetting solrinoNowPlayingTimes{"/solrino/nowPlaying/times", false};
    /// Slide long song names along instead of cutting them off
    BoolSetting solrinoNowPlayingScroll{"/solrino/nowPlaying/scroll", true};
    /// The album art: "none", "spin" like a record, or "glow"
    QStringSetting solrinoNowPlayingCoverAnim{"/solrino/nowPlaying/coverAnim", "none"};
    /// Little bars that bounce with the music
    BoolSetting solrinoNowPlayingVisualiser{"/solrino/nowPlaying/visualiser", false};
    /// Slides in when the song changes
    BoolSetting solrinoNowPlayingSlideIn{"/solrino/nowPlaying/slideIn", true};
    /// "round" or "square"
    QStringSetting solrinoNowPlayingCorners{"/solrino/nowPlaying/corners", "round"};
    /// "default", "none", "accent" (the bar colour) or "white"
    QStringSetting solrinoNowPlayingBorder{"/solrino/nowPlaying/border", "default"};
    BoolSetting solrinoNowPlayingShuffle{"/solrino/nowPlaying/shuffle", false};
    BoolSetting solrinoNowPlayingRepeat{"/solrino/nowPlaying/repeat", false};
    /// Scroll the mouse wheel over it to change the player's volume
    /// Twitch channels to open a tab for when they go live
    ChatterinoSetting<QStringList> solrinoAutoOpenChannels = {"/solrino/autoOpen/channels", {}};
    BoolSetting solrinoAutoOpenSwitch{"/solrino/autoOpen/switch", false};
    /// Also open the stream in the default browser (Chrome, Brave, ...)
    BoolSetting solrinoAutoOpenBrowser{"/solrino/autoOpen/browser", true};
    BoolSetting solrinoNowPlayingVolumeScroll{"/solrino/nowPlaying/volumeScroll", true};
    /// How many seconds a ping card stays before fading
    QStringSetting solrinoPingSeconds{"/solrino/ping/seconds", "6"};
    /// "slide" in from the side, or a plain "fade"
    QStringSetting solrinoPingAnimation{"/solrino/ping/animation", "slide"};
    QSizeSetting solrinoToolPopupSize = {"/appearance/popups/solrinoTool", {}};
    ChatterinoSetting<QStringList> solrinoQuickPhrases = {
        "/solrino/quickPhrases",
        {},
    };
    ChatterinoSetting<QStringList> solrinoModPresets = {
        "/solrino/modPresets",
        {
            "Timeout 10 minutes = /timeout {user} 600",
            "Timeout 1 hour = /timeout {user} 3600",
            "Ban = /ban {user}",
            "Warn = /warn {user} Please follow the rules",
        },
    };
    ChatterinoSetting<QStringList> solrinoChannelSounds = {
        "/solrino/channelSounds",
        {},
    };
    ChatterinoSetting<QStringList> solrinoRecentEmotes = {
        "/solrino/recentEmotes",
        {},
    };
    BoolSetting gameSelectorPinned{"/moltorino/game/popupPinned", false};
    ChatterinoSetting<QStringList> gameSelectorGames = {
        "/moltorino/game/savedGames",
        {},
    };

    /// Channel Points and Rewards
    BoolSetting enableChannelPointsDisplay{
        "/moltorino/predictions/showChannelPoints", true};
    BoolSetting autoClaimPointsBonus{
        "/moltorino/channelPoints/autoClaimBonus", true};
    BoolSetting openRewardsWithChannelPointsClick{
        "/moltorino/channelPoints/openRewardsWithBalanceClick", true};
    BoolSetting rewardsCloseOnFocusLoss{
        "/moltorino/channelPoints/closeOnFocusLoss", true};
    BoolSetting rewardsCloseAfterRedeem{
        "/moltorino/channelPoints/closeAfterRedeem", true};
    BoolSetting rewardsReturnToListAfterRedeem{
        "/moltorino/channelPoints/returnToListAfterRedeem", false};
    BoolSetting enableGigantifyEmotes{
        "/moltorino/channelPoints/enableGigantifyEmotes", true};
    BoolSetting enableTwitchGifs{"/moltorino/chat/enableTwitchGifs", true};
    BoolSetting twitchGifsAsEmotes{"/moltorino/chat/twitchGifsAsEmotes", false};
    BoolSetting highQualityTwitchGifs{"/moltorino/chat/highQualityTwitchGifs",
                                      false};
    FloatSetting twitchGifScale{"/moltorino/chat/twitchGifScaleV2", 0.75f};

    /// Banner content text scales. These intentionally do not scale banner
    /// chrome, icons, timers, or progress bars.
    FloatSetting predictionBannerContentScale{
        "/moltorino/predictions/bannerContentScale", 1.f};
    FloatSetting pollBannerContentScale{"/moltorino/polls/bannerContentScale",
                                        1.f};
    /// 0 = Open betting view (default), 1 = Open manage view
    IntSetting predictionModAction{"/moltorino/predictions/modAction", 0};
    /// Pay out and Refund buttons on the banner, for mods and the streamer
    BoolSetting solrinoPredictionPayoutButtons{
        "/solrino/predictions/payoutButtons", true};
    /// End poll button on the banner, for mods and the streamer
    BoolSetting solrinoPollEndButton{"/solrino/polls/endButton", true};
    BoolSetting showPredictionSystemMessages{
        "/moltorino/predictions/showSystemMessages", true};
    BoolSetting predictionAutoCloseDialog{
        "/moltorino/predictions/autoCloseDialog", true};
    BoolSetting pollAutoCloseDialog{"/moltorino/polls/autoCloseDialog",
                                    false};
    /// 0 = Never, 10/30/60 = seconds after resolution to auto-dismiss banner
    IntSetting predictionAutoDismissSeconds{
        "/moltorino/predictions/autoDismissSeconds", 300};
    BoolSetting limitPredictionDialogs{"/moltorino/predictions/limitPopups",
                                       true};
    BoolSetting predictionDialogsPerChannel{
        "/moltorino/predictions/limitPerChannel", true};
    BoolSetting predictionCloseOnFocusLoss{
        "/moltorino/predictions/closeOnFocusLoss", false};
    /// 0 = Stack all, 1 = Prefer pinned, 2 = Prefer prediction,
    /// 3 = Intelligent, 4 = Prefer poll
    ///
    /// v2 intentionally resets older saved preferences so users land on the
    /// scoring-based Intelligent mode by default.
    IntSetting bannerStackMode{"/moltorino/banners/stackModeV2", 3};

    /// Moderation
    BoolSetting enableRepeatedMessageDetector{
        "/moltorino/moderation/repeatedMessages/enabled", true};
    BoolSetting repeatedMessagesShowOnlyModerationMode{
        "/moltorino/moderation/repeatedMessages/showOnlyModerationMode", true};
    BoolSetting repeatedMessagesShowInUsercards{
        "/moltorino/moderation/repeatedMessages/showInUsercards", true};
    BoolSetting repeatedMessagesOnlyModChannels{
        "/moltorino/moderation/repeatedMessages/onlyModChannels", true};
    BoolSetting repeatedMessagesIgnoreVips{
        "/moltorino/moderation/repeatedMessages/ignoreVips", false};
    BoolSetting autoModReviewShowReason{
        "/moltorino/moderation/autoModReview/showReason", true};
    BoolSetting autoModReviewShowContext{
        "/moltorino/moderation/autoModReview/showContext", true};
    BoolSetting autoModReviewShowShortcutHints{
        "/moltorino/moderation/autoModReview/showShortcutHints", false};

    IntSetting autoModReviewQueueOrder{
        "/moltorino/moderation/autoModReview/queueOrder", 1};

    IntSetting autoModReviewScrollPosition{
        "/moltorino/moderation/autoModReview/scrollPosition", 0};

    IntSetting autoModReviewContextOrder{
        "/moltorino/moderation/autoModReview/contextOrder", 0};

    /// 0 = Loose (60%), 1 = Soft (70%), 2 = Default (80%),
    /// 3 = Strict (90%), 4 = Exact only (100%)
    IntSetting repeatedMessagesSensitivity{
        "/moltorino/moderation/repeatedMessages/sensitivity", 2};
    IntSetting repeatedMessagesRepetitionThreshold{
        "/moltorino/moderation/repeatedMessages/repetitionThreshold", 2};
    QStringSetting repeatedMessagesCounterColor{
        "/moltorino/moderation/repeatedMessages/counterColor", "#ff3b3b"};
    /// 0 = Never, 1 = Only in moderation mode, 2 = Always
    IntSetting showSelfDeleteButton{
        "/moltorino/moderation/showSelfDeleteButton", 1};
    BoolSetting showModerationButtonsWithoutPermission{
        "/moltorino/moderation/showButtonsWithoutPermission", false};
    BoolSetting nukePreviewEnabled{
        "/moltorino/moderation/nuke/previewEnabled", true};
    BoolSetting nukeShowSummary{
        "/moltorino/moderation/nuke/showSummary", true};
    BoolSetting nukeSkipVips{"/moltorino/moderation/nuke/skipVips", false};
    QStringSetting nukeModerationMessage{
        "/moltorino/moderation/nuke/moderationMessage", ""};
    BoolSetting showRaidStatusAboveInput{
        "/moltorino/moderation/raid/showStatusAboveInput", true};

    /// Client
    BoolSetting spoofIrcMessagesAsWeb{
        "/moltorino/client/spoofIrcMessagesAsWeb", true};
    BoolSetting showClientDetectionHighlights{
        "/moltorino/client/showDetectionHighlights", false};

    QStringSetting clientDetectionDisplayMode{
        "/moltorino/client/clientDetectionDisplayMode", ""};
    /// How platform badges look: "badge" is a colored square before the name,
    /// "side" is a small gray icon on the right
    QStringSetting solrinoPlatformIconStyle{"/solrino/platformIconStyle",
                                            "badge"};
    BoolSetting showAbnormalClientDetectionHighlights{
        "/moltorino/client/showAbnormalNonceHighlights", false};
    QStringSetting clientDetectionWebColor{
        "/moltorino/client/webHighlightColor", "#33ff9f1a"};
    QStringSetting clientDetectionAndroidColor{
        "/moltorino/client/androidHighlightColor", "#3325d366"};
    QStringSetting clientDetectionIosColor{
        "/moltorino/client/iosHighlightColor", "#33ff69b4"};
    QStringSetting clientDetectionAbnormalColor{
        "/moltorino/client/abnormalNonceHighlightColor", "#44ff4d4d"};
    BoolSetting showTranslateMessageContextAction{
        "/moltorino/client/showTranslateMessageContextAction", true};
    QStringSetting messageTranslationTargetLanguage{
        "/moltorino/client/messageTranslationTargetLanguage", "en"};
    QStringSetting translationProvider{"/moltorino/client/translationProvider",
                                       "google"};
    QStringSetting translationLibreEndpoint{
        "/moltorino/client/translationLibreEndpoint",
        "https://libretranslate.com"};
    QStringSetting translationAzureRegion{
        "/moltorino/client/translationAzureRegion", ""};
    QStringSetting translationAzureEndpoint{
        "/moltorino/client/translationAzureEndpoint", ""};
    BoolSetting showTranslatedMessageIndicator{
        "/moltorino/client/showTranslatedMessageIndicator", true};
    BoolSetting showOutgoingTranslationButton{
        "/moltorino/client/showOutgoingTranslationButton", true};
    QStringSetting outgoingTranslationMode{
        "/moltorino/client/outgoingTranslationMode", "off"};
    QStringSetting outgoingTranslationTargetLanguage{
        "/moltorino/client/outgoingTranslationTargetLanguage", "it"};
    QStringSetting recentMessagesProvider{
        "/moltorino/client/recentMessagesProvider", "robotty"};

    BoolSetting chatAutomationsRunInBackground{
        "/moltorino/chatAutomations/runInBackground", true};
    IntSetting chatAutomationsMaxRunsPer30Seconds{
        "/moltorino/chatAutomations/maxRunsPer30Seconds", 6};

    /// Fun
    IntSetting spamCommandIntervalMs{"/moltorino/fun/spam/intervalMs", 30};
    BoolSetting spamCommandUseIrc{"/moltorino/fun/spam/useIrc", false};
    BoolSetting showSpamPyramidStatusMessages{
        "/moltorino/fun/spam/showStatusMessages", true};
    BoolSetting sendMessageAsWarnings{
        "/moltorino/fun/sendMessageAsWarnings", false};

    /// Others
    BoolSetting showInputPlaceholder{"/moltorino/showInputPlaceholder", true};
    BoolSetting showMultiChannelDestinationSelector{
        "/moltorino/showMultiChannelDestinationSelector", true};
    BoolSetting showCommandSuggestions{
        "/moltorino/showCommandSuggestions", true};
    BoolSetting showCommandArgumentHints{"/moltorino/showCommandArgumentHints",
                                         true};
    BoolSetting showEmoteTabCarousel{"/moltorino/showEmoteTabCarousel", true};
    QStringSetting emoteTabCarouselSize{"/moltorino/emoteTabCarouselSize",
                                        "standard"};
    BoolSetting showEmoteTabCarouselNames{
        "/moltorino/showEmoteTabCarouselNames", true};
    BoolSetting includePotatCommands{"/moltorino/includePotatCommands", true};
    BoolSetting showPotatCommandAliases{"/moltorino/showPotatCommandAliases",
                                        true};
    BoolSetting hideUnavailableModCommands{
        "/moltorino/hideUnavailableModCommands", true};
    BoolSetting showFollowButtonInSplitHeader{
        "/moltorino/showFollowButtonInSplitHeader", true};
    BoolSetting showSharedChatChannelSelector{
        "/moltorino/showSharedChatChannelSelector", true};
    BoolSetting showFollowButtonInUsercard{
        "/moltorino/showFollowButtonInUsercard", true};
    BoolSetting showDailyPositiveMessage{"/moltorino/dailyMessage/enabled",
                                         true};
    QStringSetting dailyPositiveMessageLastDate{
        "/moltorino/dailyMessage/lastShownDate", {}};
    BoolSetting showEditStreamInfoButtonInSplitHeader{
        "/moltorino/showEditStreamInfoButtonInSplitHeader", true};
    BoolSetting confirmUnfollowFromSplitHeader{
        "/moltorino/confirmUnfollowFromSplitHeader", true};
    BoolSetting transmitPresence{"/moltorino/client/runtime", true};
    BoolSetting sendActivityHeartbeats{
        "/moltorino/client/sendActivityHeartbeats", true};
    BoolSetting hideAccountInHeartbeats{
        "/moltorino/client/hideAccountInHeartbeats", false};
    BoolSetting macosKeepRunningAfterClose{
        "/moltorino/macos/keepRunningAfterClose", true};
    BoolSetting trayHideOnClose{"/moltorino/tray/hideOnClose",
#ifdef Q_OS_MACOS
                                false
#else
                                true
#endif
    };
    BoolSetting trayNotifyOnSoundHighlights{
        "/moltorino/tray/notifyOnSoundHighlights",
#ifdef Q_OS_MACOS
        false
#else
        true
#endif
    };

#ifndef Q_OS_WIN
    QStringSetting customNativeMessagingManifestPath{
        "/misc/extension/customManifestPath",
        "",
    };
    EnumStringSetting<BrowserManifestFormat>
        customNativeMessagingManifestFormat = {
            "/misc/extension/customManifestFormat",
            BrowserManifestFormat::Chrome,
    };
#endif

private:
    ChatterinoSetting<std::vector<HighlightPhrase>> highlightedMessagesSetting =
        {"/highlighting/highlights"};
    ChatterinoSetting<std::vector<HighlightPhrase>> highlightedUsersSetting = {
        "/highlighting/users"};
    ChatterinoSetting<std::vector<HighlightWordList>>
        highlightWordListsSetting = {"/highlighting/wordLists"};
    ChatterinoSetting<std::vector<HighlightBadge>> highlightedBadgesSetting = {
        "/highlighting/badges"};
    ChatterinoSetting<std::vector<HighlightBlacklistUser>>
        blacklistedUsersSetting = {"/highlighting/blacklist"};
    ChatterinoSetting<std::vector<IgnorePhrase>> ignoredMessagesSetting = {
        "/ignore/phrases"};
    ChatterinoSetting<std::vector<HiddenUser>> hiddenUsersSetting = {
        "/moltorino/hiddenUsers"};
    ChatterinoSetting<std::vector<QString>> mutedChannelsSetting = {
        "/pings/muted"};
    ChatterinoSetting<std::vector<QString>> autoTranslateChannelsSetting = {
        "/moltorino/translation/autoTranslateChannels"};
    ChatterinoSetting<std::vector<QString>>
        outgoingTranslationChannelSettingsSetting = {
            "/moltorino/translation/outgoingChannelSettings"};
    ChatterinoSetting<std::vector<FilterRecordPtr>> filterRecordsSetting = {
        "/filtering/filters"};
    ChatterinoSetting<std::vector<Nickname>> nicknamesSetting = {"/nicknames"};
    ChatterinoSetting<std::vector<ModerationAction>> moderationActionsSetting =
        {"/moderation/actions"};
    ChatterinoSetting<std::vector<ChannelLog>> loggedChannelsSetting = {
        "/logging/channels"};
    SignalVector<QString> mutedChannels;
    SignalVector<QString> autoTranslateChannels;

public:
    SignalVector<HighlightPhrase> highlightedMessages;
    SignalVector<HighlightPhrase> highlightedUsers;
    SignalVector<HighlightWordList> highlightWordLists;
    SignalVector<HighlightBadge> highlightedBadges;
    SignalVector<HighlightBlacklistUser> blacklistedUsers;
    SignalVector<IgnorePhrase> ignoredMessages;
    SignalVector<HiddenUser> hiddenUsers;
    SignalVector<FilterRecordPtr> filterRecords;
    SignalVector<Nickname> nicknames;
    SignalVector<ModerationAction> moderationActions;
    SignalVector<ChannelLog> loggedChannels;

    bool isHighlightedUser(const QString &username);
    bool isBlacklistedUser(const QString &username);
    bool isMutedChannel(const QString &channelName);
    bool toggleMutedChannel(const QString &channelName);
    bool isAutoTranslateChannel(const QString &channelName);
    bool toggleAutoTranslateChannel(const QString &channelName);
    QString outgoingTranslationModeForChannel(const QString &channelName);
    QString outgoingTranslationTargetLanguageForChannel(
        const QString &channelName);
    void setOutgoingTranslationModeForChannel(const QString &channelName,
                                              const QString &mode);
    void setOutgoingTranslationTargetLanguageForChannel(
        const QString &channelName, const QString &targetLanguage);
    std::optional<QString> matchNickname(const QString &username);
    void mute(const QString &channelName);
    void unmute(const QString &channelName);
    void enableAutoTranslateChannel(const QString &channelName);
    void disableAutoTranslateChannel(const QString &channelName);

    BoolSetting allowPopupResize = {"/moltorino/appearance/allowPopupResize",
                                    false};
    BoolSetting continuousSplitBackground = {
        "/moltorino/appearance/continuousSplitBackground", false};

    ChatterinoSetting<QStringList> disabledEmoteModifiers = {
        "/emotes/disabledModifiers", {}};
    bool isEmoteModifierEnabled(const QString &name) const;

private:
    void updateModerationActions();

    std::unique_ptr<rapidjson::Document> snapshot_;
    std::unordered_set<std::string> snapshotUnsetPaths_;

    pajlada::Signals::SignalHolder signalHolder;
};

Settings *getSettings();

/// How many messages a split keeps: the scrollback setting, raised so the
/// whole loaded message history fits with room for new messages
[[nodiscard]] inline size_t splitScrollbackLimit()
{
    const auto *s = getSettings();
    int limit = s->scrollbackSplitLimit.getValue();
    if (s->loadTwitchMessageHistoryOnConnect)
    {
        limit = std::max(limit, s->twitchMessageHistoryLimit.getValue() + 1000);
    }
    return sanitizeScrollbackLimit(limit);
}

}  // namespace chatterino

template <>
constexpr magic_enum::customize::customize_t
    magic_enum::customize::enum_name<chatterino::StreamLinkPreferredQuality>(
        chatterino::StreamLinkPreferredQuality value) noexcept
{
    using chatterino::StreamLinkPreferredQuality;
    switch (value)
    {
        case chatterino::StreamLinkPreferredQuality::Choose:
        case chatterino::StreamLinkPreferredQuality::Source:
        case chatterino::StreamLinkPreferredQuality::High:
        case chatterino::StreamLinkPreferredQuality::Medium:
        case chatterino::StreamLinkPreferredQuality::Low:
            return default_tag;

        case chatterino::StreamLinkPreferredQuality::AudioOnly:
            return "Audio only";

        default:
            return default_tag;
    }
}
