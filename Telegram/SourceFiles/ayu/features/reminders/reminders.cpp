// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayu/features/reminders/reminders.h"

#include "ayu/ayu_settings.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_session.h"
#include "data/data_thread.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "ui/toast/toast.h"
#include "window/notifications_manager.h"

namespace AyuFeatures::Reminders {
namespace {

void Check();

base::Timer &CheckTimer() {
	static auto timer = base::Timer([] {
		Check();
	});
	return timer;
}

void FireReminder(const AyuSettings::MessageReminder &reminder) {
	HistoryItem *found = nullptr;
	auto anySession = false;
	for (const auto &[index, account] : Core::App().domain().accounts()) {
		if (!account) {
			continue;
		}
		const auto session = account->maybeSession();
		if (!session) {
			continue;
		}
		anySession = true;
		if (!found) {
			found = session->data().message(
				PeerId(uint64(reminder.peerId)),
				MsgId(reminder.msgId));
		}
	}
	if (found) {
		auto notification = Data::ItemNotification{
			.item = found,
		};
		found->notificationThread()->pushNotification(notification);
		Core::App().notifications().schedule(notification);
	} else if (anySession) {
		Ui::Toast::Show(tr::ayu_Reminder(tr::now)
			+ u": "_q
			+ reminder.text);
	}
}

void Check() {
	if (!Core::IsAppLaunched() || Core::Quitting()) {
		return;
	}
	const auto due = AyuSettings::getInstance().takeDueReminders(
		base::unixtime::now());
	for (const auto &reminder : due) {
		FireReminder(reminder);
	}
}

} // namespace

void init() {
	CheckTimer().callEach(20'000);
}

} // namespace AyuFeatures::Reminders
