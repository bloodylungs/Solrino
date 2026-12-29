#pragma once

#include <memory>

namespace chatterino {

/// When someone gets, loses or changes a badge, the messages already in open
/// chats get their badges looked up again, so the change shows straight away
/// instead of only on their next message.
void startSolrinoBadgeRefresh();

class Channel;

/// "Reload badges and paints": asks every badge and paint service again, and
/// 7TV what the people in all open chats wear now, then redoes the messages
/// already there. Says how it went in `chat`.
void reloadBadgesAndPaints(const std::shared_ptr<Channel> &chat);

}  // namespace chatterino
