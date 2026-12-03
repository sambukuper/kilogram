// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayu/features/auto_reply/auto_reply.h"

#include "api/api_common.h"
#include "apiwrap.h"
#include "ayu/ayu_settings.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_changes.h"
#include "data/data_peer.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"

#include <algorithm>

namespace AyuFeatures::AutoReply {
namespace {

constexpr auto kFreshnessSeconds = 60;
constexpr auto kCooldownSeconds = 3600;

std::vector<Main::Session*> &WatchedSessions() {
	static auto result = std::vector<Main::Session*>();
	return result;
}

rpl::lifetime &InitLifetime() {
	static auto result = rpl::lifetime();
	return result;
}

void HandleItem(not_null<Main::Session*> session, HistoryItem *item) {
	if (!item) {
		return;
	}
	auto &settings = AyuSettings::getInstance();
	const auto text = settings.autoReplyText();
	if (!settings.autoReplyEnabled() || text.isEmpty()) {
		return;
	}
	if (AyuSettings::ghost(session).isGhostModeActive()) {
		return;
	}
	if (item->out() || item->isService() || item->isLocal()) {
		return;
	}
	const auto history = item->history();
	const auto peer = history->peer;
	const auto author = item->author();
	if (peer->isSelf() || !author || author->isBot()) {
		return;
	}
	if (peer->isChannel() && !peer->isMegagroup()) {
		return;
	}
	const auto peerId = int64(peer->id.value);
	if (!settings.autoReplyEffective(peerId, peer->isUser())) {
		return;
	}
	const auto now = int64(base::unixtime::now());
	if (now - int64(item->date()) > kFreshnessSeconds) {
		return;
	}
	if (now - settings.autoReplyLastSent(peerId) < kCooldownSeconds) {
		return;
	}
	auto action = Api::SendAction(history, Api::SendOptions());
	action.clearDraft = false;
	auto message = Api::MessageToSend(action);
	message.textWithTags.text = text;
	session->api().sendMessage(std::move(message));
	settings.setAutoReplyLastSent(peerId, now);
}

void WatchSession(not_null<Main::Session*> session) {
	session->changes().messageUpdates(
		Data::MessageUpdate::Flag::NewAdded
	) | rpl::on_next([=](const Data::MessageUpdate &update) {
		HandleItem(session, update.item);
	}, session->lifetime());
}

void WatchAllSessions() {
	auto current = std::vector<Main::Session*>();
	for (const auto &[index, account] : Core::App().domain().accounts()) {
		if (account) {
			if (const auto session = account->maybeSession()) {
				current.push_back(session);
			}
		}
	}
	auto &watched = WatchedSessions();
	std::erase_if(watched, [&](Main::Session *session) {
		return std::find(current.begin(), current.end(), session)
			== current.end();
	});
	for (const auto session : current) {
		if (std::find(watched.begin(), watched.end(), session)
				== watched.end()) {
			watched.push_back(session);
			WatchSession(session);
		}
	}
}

} // namespace

void init() {
	WatchAllSessions();
	Core::App().domain().accountsChanges(
	) | rpl::on_next([] {
		WatchAllSessions();
	}, InitLifetime());
}

} // namespace AyuFeatures::AutoReply
