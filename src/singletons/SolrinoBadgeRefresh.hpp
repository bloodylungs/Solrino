#pragma once

namespace chatterino {

/// When someone gets, loses or changes a badge, the messages already in open
/// chats get their badges looked up again, so the change shows straight away
/// instead of only on their next message.
void startSolrinoBadgeRefresh();

}  // namespace chatterino
