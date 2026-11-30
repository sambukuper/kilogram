// This is the source code of KiloGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
#include "ayu/features/call_hotkey/call_hotkey.h"

#include "ayu/ayu_settings.h"
#include "base/global_shortcuts.h"
#include "calls/calls_call.h"
#include "calls/calls_instance.h"
#include "calls/group/calls_group_call.h"
#include "core/application.h"
#include "media/audio/media_audio_track.h"

namespace AyuFeatures::CallHotkey {
namespace {

rpl::lifetime WatcherLifetime;

std::shared_ptr<base::GlobalShortcutManager> &ManagerRef() {
	static std::shared_ptr<base::GlobalShortcutManager> manager;
	return manager;
}

base::GlobalShortcut &ShortcutRef() {
	static base::GlobalShortcut shortcut;
	return shortcut;
}

base::GlobalShortcut &DeafenShortcutRef() {
	static base::GlobalShortcut shortcut;
	return shortcut;
}

[[nodiscard]] QByteArray DeserializeSetting(const QString &value) {
	return QByteArray::fromBase64(value.toUtf8());
}

struct ToggleSoundTrack {
	std::unique_ptr<Media::Audio::Track> track;
	QString path;
};

void PlayToggleSound(bool off, const QString &customPath) {
	const auto &settings = AyuSettings::getInstance();
	if (!settings.callMuteSoundEnabled()) {
		return;
	}
	const auto volume = settings.callMuteSoundVolume();
	if (volume <= 0) {
		return;
	}
	static ToggleSoundTrack offTrack;
	static ToggleSoundTrack onTrack;
	auto &slot = off ? offTrack : onTrack;
	const auto path = !customPath.isEmpty()
		? customPath
		: (off
			? u":/sounds/mic_muted.mp3"_q
			: u":/sounds/mic_activated.mp3"_q);
	if (!slot.track || slot.path != path) {
		slot.track = Media::Audio::Current().createTrack();
		slot.track->fillFromFile(path);
		slot.path = path;
	}
	const auto gain = std::clamp(float64(volume) / 100.0, 0.001, 1.0);
	slot.track->playOnce(gain);
}

} // namespace

std::shared_ptr<base::GlobalShortcutManager> Manager() {
	auto &manager = ManagerRef();
	if (!manager) {
		manager = base::CreateGlobalShortcutManager();
	}
	return manager;
}

void PlayMuteSound(bool muted) {
	crl::on_main([=] {
		PlayToggleSound(
			muted,
			AyuSettings::getInstance().callCustomMuteSound());
	});
}

void PlayDeafenSound(bool deafened) {
	crl::on_main([=] {
		PlayToggleSound(
			deafened,
			AyuSettings::getInstance().callCustomDeafenSound());
	});
}

void ToggleMicrophoneMute() {
	auto &calls = Core::App().calls();
	if (const auto call = calls.currentCall()) {
		call->setMuted(!call->muted());
	} else if (const auto group = calls.currentGroupCall()) {
		group->setMutedAndUpdate(
			(group->muted() == Calls::MuteState::Muted)
				? Calls::MuteState::Active
				: Calls::MuteState::Muted);
	}
}

void ToggleDeafen() {
	if (const auto call = Core::App().calls().currentCall()) {
		call->setDeafened(!call->deafened());
	}
}

void ApplySetting() {
	auto &manager = ManagerRef();
	auto &muteShortcut = ShortcutRef();
	auto &deafenShortcut = DeafenShortcutRef();

	const auto hadManager = (manager != nullptr);
	const auto available = base::GlobalShortcutsAvailable()
		&& base::GlobalShortcutsAllowed();
	const auto parse = [&](const QString &setting)
		-> base::GlobalShortcut {
		const auto serialized = DeserializeSetting(setting);
		if (!available || serialized.isEmpty()) {
			return nullptr;
		}
		return Manager()->shortcutFromSerialized(serialized);
	};
	const auto muteParsed = parse(
		AyuSettings::getInstance().callMuteHotkey());
	const auto deafenParsed = parse(
		AyuSettings::getInstance().callDeafenHotkey());

	if (!hadManager) {
		// A fresh manager owns no watchers, so drop stale handles.
		muteShortcut = nullptr;
		deafenShortcut = nullptr;
	}
	if (!muteParsed && !deafenParsed) {
		if (manager) {
			if (muteShortcut) {
				manager->stopWatching(muteShortcut);
			}
			if (deafenShortcut) {
				manager->stopWatching(deafenShortcut);
			}
		}
		muteShortcut = nullptr;
		deafenShortcut = nullptr;
		manager = nullptr;
		return;
	}
	const auto watch = [&](
			base::GlobalShortcut &shortcut,
			const base::GlobalShortcut &parsed,
			Fn<void()> toggle) {
		if (shortcut
			&& (!parsed || parsed->serialize() != shortcut->serialize())) {
			manager->stopWatching(shortcut);
			shortcut = nullptr;
		}
		if (!shortcut && parsed) {
			shortcut = parsed;
			manager->startWatching(shortcut, [toggle = std::move(toggle)](
					bool pressed) {
				if (pressed) {
					toggle();
				}
			});
		}
	};
	watch(muteShortcut, muteParsed, ToggleMicrophoneMute);
	watch(deafenShortcut, deafenParsed, ToggleDeafen);
}

void Init() {
	const auto &settings = AyuSettings::getInstance();
	settings.callMuteHotkeyChanges(
	) | rpl::on_next([=] {
		ApplySetting();
	}, WatcherLifetime);
	settings.callDeafenHotkeyChanges(
	) | rpl::on_next([=] {
		ApplySetting();
	}, WatcherLifetime);
	ApplySetting();
}

} // namespace AyuFeatures::CallHotkey
