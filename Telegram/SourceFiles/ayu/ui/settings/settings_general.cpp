// This is the source code of AyuGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
// Copyright @Radolyn, 2026
#include "ayu/ui/settings/settings_general.h"

#include "lang_auto.h"
#include "ayu/ayu_settings.h"
#include "ayu/ui/settings/ayu_builder.h"
#include "ayu/ui/settings/settings_ayu_utils.h"
#include "ayu/ui/settings/settings_main.h"
#include "base/platform/base_platform_info.h"
#include <memory>

#include "ayu/features/call_hotkey/call_hotkey.h"
#include "base/global_shortcuts.h"
#include "core/application.h"
#include "core/file_utilities.h"
#include "lang/lang_text_entity.h"
#include "platform/platform_translate_provider.h"
#include "settings/settings_builder.h"
#include "settings/settings_common.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"
#include "ui/boxes/single_choice_box.h"
#include "ui/layers/generic_box.h"
#include "ui/toast/toast.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

namespace Settings {

using namespace Builder;
using namespace AyuBuilder;

namespace {

void BuildTranslator(SectionBuilder &builder, AyuSectionBuilder &ayu) {
	builder.addSubsectionTitle(tr::lng_translate_settings_subtitle());

	auto *settings = &AyuSettings::getInstance();

	const auto options = std::vector{
		std::pair(TranslationProvider::Telegram, QString("Telegram")),
		std::pair(TranslationProvider::Google, QString("Google")),
		std::pair(TranslationProvider::Yandex, QString("Yandex")),
	};
	const auto nativeAvailable = Platform::IsTranslateProviderAvailable();
	auto availableOptions = options;
	if (nativeAvailable) {
		availableOptions.push_back(std::pair(
			TranslationProvider::Native,
			[] {
				if constexpr (Platform::IsMac()) {
					return QString("macOS");
				} else if constexpr (Platform::IsWindows()) {
					return QString("Windows");
				} else {
					return QString("Linux");
				}
			}()));
	}
	auto optionLabels = std::vector<QString>();
	optionLabels.reserve(availableOptions.size());
	for (const auto &option : availableOptions) {
		optionLabels.push_back(option.second);
	}

	const auto getIndex = [=](TranslationProvider val) {
		const auto i = ranges::find(
			availableOptions,
			val,
			&std::pair<TranslationProvider, QString>::first);
		return (i != end(availableOptions))
			? int(i - begin(availableOptions))
			: 0;
	};

	auto currentVal = AyuSettings::getInstance().translationProviderValue()
		| rpl::map(getIndex)
		| rpl::map([=](int val) { return availableOptions[val].second; });

	const auto button = builder.addButton({
		.id = u"ayu/translationProvider"_q,
		.title = tr::ayu_TranslationProvider(),
		.st = &st::settingsButtonNoIcon,
		.label = std::move(currentVal),
		.onClick = [=] {
			if (const auto controller = Core::App().activeWindow()->sessionController()) {
				controller->show(Box(
						[=](not_null<Ui::GenericBox*> box) {
							const auto save = [=](int index) {
								const auto option = availableOptions[index].first;
								AyuSettings::getInstance().setTranslationProvider(option);

								if constexpr (Platform::IsMac()) {
									if (option == TranslationProvider::Native) {
										controller->showToast(Ui::Toast::Config{
											.text = tr::lng_translate_settings_use_platform_mac_about(tr::now, tr::rich),
											.duration = 6 * crl::time(1000)
										});
									}
								}
							};
							SingleChoiceBox(box, {
								.title = tr::ayu_TranslationProvider(),
								.options = optionLabels,
								.initialSelection = getIndex(settings->translationProvider()),
								.callback = save,
							});
						}));
			}
		},
	});
	if (button) {
		ayu.addBetaBadge(button);
	}
}

void BuildShowPeerId(SectionBuilder &builder) {
	auto *settings = &AyuSettings::getInstance();

	const auto options = std::vector{
		QString(tr::ayu_SettingsShowID_Hide(tr::now)),
		QString("Telegram API"),
		QString("Bot API")
	};

	auto currentVal = AyuSettings::getInstance().showPeerIdValue()
		| rpl::map([=](PeerIdDisplay val) {
			return options[static_cast<int>(val)];
		});

	const auto controller = builder.controller();
	builder.addButton({
		.id = u"ayu/showPeerId"_q,
		.altIds = { u"ayu/showIdAndDc"_q },
		.title = tr::ayu_SettingsShowID(),
		.st = &st::settingsButtonNoIcon,
		.label = std::move(currentVal),
		.onClick = [=] {
			controller->show(Box(
				[=](not_null<Ui::GenericBox*> box) {
					const auto save = [=](int index) {
						AyuSettings::getInstance().setShowPeerId(
							static_cast<PeerIdDisplay>(index));
					};
					SingleChoiceBox(box, {
						.title = tr::ayu_SettingsShowID(),
						.options = options,
						.initialSelection = static_cast<int>(settings->showPeerId()),
						.callback = save,
					});
				}));
		},
	});
}

QString FormatQuietHoursTime(int minutes) {
	return u"%1:%2"_q
		.arg(minutes / 60, 2, 10, QChar(u'0'))
		.arg(minutes % 60, 2, 10, QChar(u'0'));
}

void ShowQuietHoursTimeBox(
		not_null<Window::SessionController*> controller,
		bool start) {
	const auto &settings = AyuSettings::getInstance();
	const auto current = start
		? settings.quietHoursStart()
		: settings.quietHoursEnd();
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(start
			? tr::ayu_QuietHoursStart()
			: tr::ayu_QuietHoursEnd());
		const auto field = box->addRow(
			object_ptr<Ui::InputField>(
				box->verticalLayout(),
				st::defaultInputField,
				tr::ayu_QuietHoursTimeHint(),
				FormatQuietHoursTime(current)),
			st::settingsCheckboxPadding);
		box->addButton(tr::lng_settings_save(), [=] {
			const auto parts = field->getLastText().trimmed().split(u":"_q);
			if (parts.size() != 2) {
				return;
			}
			auto okHours = false;
			auto okMinutes = false;
			const auto hours = parts[0].toInt(&okHours);
			const auto minutes = parts[1].toInt(&okMinutes);
			if (!okHours || !okMinutes
				|| hours < 0 || hours > 23
				|| minutes < 0 || minutes > 59) {
				return;
			}
			if (start) {
				AyuSettings::getInstance().setQuietHoursStart(
					hours * 60 + minutes);
			} else {
				AyuSettings::getInstance().setQuietHoursEnd(
					hours * 60 + minutes);
			}
			box->closeBox();
		});
		box->addButton(tr::lng_cancel(), [=] {
			box->closeBox();
		});
	}));
}

void ShowAutoReplyTextBox(
		not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(tr::ayu_AutoReplyText());
		const auto field = box->addRow(
			object_ptr<Ui::InputField>(
				box->verticalLayout(),
				st::defaultInputField,
				tr::ayu_AutoReplyText(),
				AyuSettings::getInstance().autoReplyText()),
			st::settingsCheckboxPadding);
		box->addButton(tr::lng_settings_save(), [=] {
			AyuSettings::getInstance().setAutoReplyText(
				field->getLastText().trimmed());
			box->closeBox();
		});
		box->addButton(tr::lng_cancel(), [=] {
			box->closeBox();
		});
	}));
}

void BuildCallHotkey(SectionBuilder &builder, AyuSectionBuilder &ayu);

void BuildQoLToggles(SectionBuilder &builder, AyuSectionBuilder &ayu) {
	auto *settings = &AyuSettings::getInstance();

	BuildTranslator(builder, ayu);
	ayu.addSectionDivider();

	builder.addSubsectionTitle(tr::ayu_CategoryGeneral());

	const auto controller = builder.controller();
	ayu.addToggle({
		.id = u"ayu/disableStories"_q,
		.altIds = { u"ayu/hideStories"_q },
		.title = tr::ayu_DisableStories(),
		.getter = [=] { return settings->disableStories(); },
		.setter = [=](bool enabled) {
			AyuSettings::getInstance().setDisableStories(enabled);
			ShowRestartPrompt(controller);
		},
	});

	ayu.addSettingToggle({
		.id = u"ayu/hideStoriesRow"_q,
		.title = tr::ayu_HideStoriesRow(),
		.getter = &AyuSettings::hideStoriesRow,
		.setter = &AyuSettings::setHideStoriesRow,
	});

	ayu.addSettingToggle({
		.id = u"ayu/disableOpenLinkWarning"_q,
		.title = tr::ayu_DisableOpenLinkWarning(),
		.getter = &AyuSettings::disableOpenLinkWarning,
		.setter = &AyuSettings::setDisableOpenLinkWarning,
	});

	ayu.addCollapsibleToggle({
		.id = u"ayu/similarChannels"_q,
		.title = tr::ayu_DisableSimilarChannels(),
		.checkboxes = {
			NestedEntry{
				tr::ayu_CollapseSimilarChannels(tr::now),
				[] { return AyuSettings::getInstance().collapseSimilarChannels(); },
				[](bool v) { AyuSettings::getInstance().setCollapseSimilarChannels(v); }
			},
			NestedEntry{
				tr::ayu_HideSimilarChannelsTab(tr::now),
				[] { return AyuSettings::getInstance().hideSimilarChannels(); },
				[](bool v) { AyuSettings::getInstance().setHideSimilarChannels(v); }
			}
		},
		.toggledWhenAll = true,
	});

	ayu.addSettingToggle({
		.id = u"ayu/disableNotificationsDelay"_q,
		.title = tr::ayu_DisableNotificationsDelay(),
		.getter = &AyuSettings::disableNotificationsDelay,
		.setter = &AyuSettings::setDisableNotificationsDelay,
	});

	ayu.addSettingToggle({
		.id = u"ayu/quietHours"_q,
		.title = tr::ayu_QuietHours(),
		.getter = &AyuSettings::quietHoursEnabled,
		.setter = &AyuSettings::setQuietHoursEnabled,
	});

	builder.addButton({
		.id = u"ayu/quietHoursStart"_q,
		.title = tr::ayu_QuietHoursStart(),
		.st = &st::settingsButtonNoIcon,
		.label = settings->quietHoursStartValue(
			) | rpl::map(FormatQuietHoursTime),
		.onClick = [=] {
			ShowQuietHoursTimeBox(controller, true);
		},
	});

	builder.addButton({
		.id = u"ayu/quietHoursEnd"_q,
		.title = tr::ayu_QuietHoursEnd(),
		.st = &st::settingsButtonNoIcon,
		.label = settings->quietHoursEndValue(
			) | rpl::map(FormatQuietHoursTime),
		.onClick = [=] {
			ShowQuietHoursTimeBox(controller, false);
		},
	});

	ayu.addSettingToggle({
		.id = u"ayu/autoReply"_q,
		.title = tr::ayu_AutoReply(),
		.getter = &AyuSettings::autoReplyEnabled,
		.setter = &AyuSettings::setAutoReplyEnabled,
	});

	builder.addButton({
		.id = u"ayu/autoReplyText"_q,
		.title = tr::ayu_AutoReplyText(),
		.st = &st::settingsButtonNoIcon,
		.label = settings->autoReplyTextValue(),
		.onClick = [=] {
			ShowAutoReplyTextBox(controller);
		},
	});

	ayu.addSettingToggle({
		.id = u"ayu/revealAllSpoilers"_q,
		.title = tr::ayu_RevealAllSpoilers(),
		.getter = &AyuSettings::revealAllSpoilers,
		.setter = &AyuSettings::setRevealAllSpoilers,
	});

	ayu.addSectionDivider();

	const auto zalgoButton = builder.addButton({
		.id = u"ayu/filterZalgo"_q,
		.title = tr::ayu_FilterZalgo(),
		.st = &st::settingsButtonNoIcon,
		.toggled = rpl::single(settings->filterZalgo()),
	});
	if (zalgoButton) {
		zalgoButton->toggledValue(
		) | rpl::filter(
			[=](bool enabled) {
				return (enabled != settings->filterZalgo());
			}
		) | on_next(
			[=](bool enabled) {
				AyuSettings::getInstance().setFilterZalgo(enabled);
				ShowRestartPrompt(controller);
			},
			zalgoButton->lifetime());
		ayu.addBetaBadge(zalgoButton);
	}

	ayu.addSettingToggle({
		.id = u"ayu/improveLinkPreviews"_q,
		.title = tr::ayu_ImproveLinkPreviews(),
		.getter = &AyuSettings::improveLinkPreviews,
		.setter = &AyuSettings::setImproveLinkPreviews,
	});
	ayu.addCollapsibleToggle({
		.id = u"ayu/confirmations"_q,
		.title = tr::ayu_ConfirmationsTitle(),
		.checkboxes = {
			NestedEntry{
				tr::ayu_StickerConfirmation(tr::now),
				[] { return AyuSettings::getInstance().stickerConfirmation(); },
				[](bool v) { AyuSettings::getInstance().setStickerConfirmation(v); }
			},
			NestedEntry{
				tr::ayu_GIFConfirmation(tr::now),
				[] { return AyuSettings::getInstance().gifConfirmation(); },
				[](bool v) { AyuSettings::getInstance().setGifConfirmation(v); }
			},
			NestedEntry{
				tr::ayu_VoiceConfirmation(tr::now),
				[] { return AyuSettings::getInstance().voiceConfirmation(); },
				[](bool v) { AyuSettings::getInstance().setVoiceConfirmation(v); }
			},
			NestedEntry{
				tr::ayu_RoundConfirmation(tr::now),
				[] { return AyuSettings::getInstance().roundConfirmation(); },
				[](bool v) { AyuSettings::getInstance().setRoundConfirmation(v); }
			}
		},
		.toggledWhenAll = false,
	});
	ayu.addSettingToggle({
		.id = u"ayu/showMessageSeconds"_q,
		.altIds = { u"ayu/formatTimeWithSeconds"_q },
		.title = tr::ayu_SettingsShowMessageSeconds(),
		.getter = &AyuSettings::showMessageSeconds,
		.setter = &AyuSettings::setShowMessageSeconds,
	});
	ayu.addSettingToggle({
		.id = u"ayu/forwardWithoutQuote"_q,
		.title = tr::ayu_ForwardWithoutQuote(),
		.getter = &AyuSettings::forwardWithoutQuote,
		.setter = &AyuSettings::setForwardWithoutQuote,
	});
	ayu.addSettingToggle({
		.id = u"ayu/localOnlyDrafts"_q,
		.title = tr::ayu_LocalOnlyDrafts(),
		.getter = &AyuSettings::localOnlyDrafts,
		.setter = &AyuSettings::setLocalOnlyDrafts,
	});
	ayu.addSettingToggle({
		.id = u"ayu/showMessageId"_q,
		.title = tr::ayu_ShowMessageId(),
		.getter = &AyuSettings::showMessageId,
		.setter = &AyuSettings::setShowMessageId,
	});

	BuildShowPeerId(builder);

	BuildCallHotkey(builder, ayu);

	ayu.addSectionDivider();

	builder.addSubsectionTitle(rpl::single(QString("Webview")));

	ayu.addSettingToggle({
		.id = u"ayu/spoofWebviewAsAndroid"_q,
		.title = tr::ayu_SettingsSpoofWebviewAsAndroid(),
		.getter = &AyuSettings::spoofWebviewAsAndroid,
		.setter = &AyuSettings::setSpoofWebviewAsAndroid,
	});

	ayu.addCollapsibleToggle({
		.id = u"ayu/biggerWindow"_q,
		.title = tr::ayu_SettingsBiggerWindow(),
		.checkboxes = {
			NestedEntry{
				tr::ayu_SettingsIncreaseWebviewHeight(tr::now),
				[] { return AyuSettings::getInstance().increaseWebviewHeight(); },
				[](bool v) { AyuSettings::getInstance().setIncreaseWebviewHeight(v); }
			},
			NestedEntry{
				tr::ayu_SettingsIncreaseWebviewWidth(tr::now),
				[] { return AyuSettings::getInstance().increaseWebviewWidth(); },
				[](bool v) { AyuSettings::getInstance().setIncreaseWebviewWidth(v); }
			}
		},
		.toggledWhenAll = false,
	});
}

void BuildCallHotkey(SectionBuilder &builder, AyuSectionBuilder &ayu) {
	builder.addSubsectionTitle(tr::ayu_CallHotkeySection());

	using HotkeyGetter = const QString &(AyuSettings::*)() const;
	using HotkeySetter = void (AyuSettings::*)(const QString &);

	const auto addHotkeyRecorder = [&](
			const QString &id,
			rpl::producer<QString> baseText,
			rpl::producer<QString> recordingText,
			HotkeyGetter getter,
			HotkeySetter setter) {
		if (!base::GlobalShortcutsAvailable()) {
			return;
		}
		struct State {
			rpl::producer<QString> baseText;
			rpl::producer<QString> recordingText;
			rpl::variable<QString> recordText;
			rpl::variable<QString> shortcutText;
			std::shared_ptr<base::GlobalShortcutManager> manager;
			base::GlobalShortcut shortcut;
			bool recording = false;
		};
		const auto state = std::make_shared<State>();
		state->baseText = std::move(baseText);
		state->recordingText = std::move(recordingText);
		state->recordText = rpl::duplicate(state->baseText);

		const auto fillFromManager = [=] {
			const auto serialized = QByteArray::fromBase64(
				(AyuSettings::getInstance().*getter)().toUtf8());
			if (serialized.isEmpty()) {
				state->shortcut = nullptr;
				state->shortcutText = QString();
				return;
			}
			state->manager = AyuFeatures::CallHotkey::Manager();
			state->shortcut
				= state->manager->shortcutFromSerialized(serialized);
			state->shortcutText = state->shortcut
				? state->shortcut->toDisplayString()
				: QString();
		};
		fillFromManager();

		const auto applyAndSave = [=](base::GlobalShortcut shortcut) {
			(AyuSettings::getInstance().*setter)(
				shortcut
					? QString::fromLatin1(shortcut->serialize().toBase64())
					: QString());
		};

		const auto button = builder.addButton({
			.id = id,
			.title = state->recordText.value(),
			.st = &st::settingsButtonNoIcon,
			.label = state->shortcutText.value(),
		});
		button->lifetime().add([state] {});

		const auto stopRecording = [=] {
			state->recording = false;
			state->recordText = rpl::duplicate(state->baseText);
			state->shortcutText = state->shortcut
				? state->shortcut->toDisplayString()
				: QString();
			if (state->manager) {
				state->manager->stopRecording();
			}
		};
		const auto startRecording = [=] {
			if (!base::GlobalShortcutsAllowed()) {
				return;
			}
			state->manager = AyuFeatures::CallHotkey::Manager();
			state->recording = true;
			state->recordText = rpl::duplicate(state->recordingText);
			auto progress = crl::guard(
				button,
				[=](base::GlobalShortcut shortcut) {
					state->shortcutText = shortcut->toDisplayString();
				});
			auto done = crl::guard(
				button,
				[=](base::GlobalShortcut shortcut) {
					state->shortcut = shortcut;
					applyAndSave(shortcut);
					stopRecording();
				});
			state->manager->startRecording(
				std::move(progress),
				std::move(done));
		};

		button->setAcceptBoth(true);
		button->clicks(
		) | rpl::on_next([=](Qt::MouseButton which) {
			if (which == Qt::RightButton) {
				if (!state->recording) {
					state->shortcut = nullptr;
					applyAndSave(nullptr);
					state->shortcutText = QString();
				}
			} else if (state->recording) {
				stopRecording();
			} else {
				startRecording();
			}
		}, button->lifetime());
	};

	if (base::GlobalShortcutsAvailable()) {
		addHotkeyRecorder(
			u"ayu/callMuteHotkey"_q,
			tr::ayu_CallMuteHotkey(),
			tr::ayu_CallMuteHotkeyRecord(),
			&AyuSettings::callMuteHotkey,
			&AyuSettings::setCallMuteHotkey);
		addHotkeyRecorder(
			u"ayu/callDeafenHotkey"_q,
			tr::ayu_CallDeafenHotkey(),
			tr::ayu_CallDeafenHotkeyRecord(),
			&AyuSettings::callDeafenHotkey,
			&AyuSettings::setCallDeafenHotkey);
		builder.addDividerText(tr::ayu_CallMuteHotkeyHint());
		builder.addDividerText(tr::ayu_CallDeafenHotkeyHint());
	}

	ayu.addSettingToggle({
		.id = u"ayu/callNoiseSuppression"_q,
		.title = tr::lng_group_call_noise_suppression(),
		.getter = &AyuSettings::callNoiseSuppression,
		.setter = &AyuSettings::setCallNoiseSuppression,
	});

	ayu.addSettingToggle({
		.id = u"ayu/callMuteSoundEnabled"_q,
		.title = tr::ayu_CallMuteSoundEnabled(),
		.getter = &AyuSettings::callMuteSoundEnabled,
		.setter = &AyuSettings::setCallMuteSoundEnabled,
	});

	ayu.addSlider({
		.id = u"ayu/callMuteSoundVolume"_q,
		.title = tr::ayu_CallMuteSoundVolume(),
		.steps = 101,
		.current = AyuSettings::getInstance().callMuteSoundVolume(),
		.indexToValue = [](int index) { return index; },
		.onChanged = [=](int val) {
			AyuSettings::getInstance().setCallMuteSoundVolume(val);
		},
		.onFinalChanged = [=](int val) {
			AyuSettings::getInstance().setCallMuteSoundVolume(val);
			AyuFeatures::CallHotkey::PlayMuteSound(false);
		},
		.formatLabel = [](int val) {
			return QString::number(val) + u"%"_q;
		},
	});

	auto addSoundPicker = [&](
			const QString &id,
			rpl::producer<QString> title,
			const QString &caption,
			rpl::producer<QString> pathValue,
			void (AyuSettings::*setter)(const QString &)) {
		builder.addButton({
			.id = id,
			.title = std::move(title),
			.st = &st::settingsButtonNoIcon,
			.label = std::move(pathValue)
				| rpl::map([](const QString &path) {
					return path.isEmpty()
						? tr::ayu_CallSoundDefault(tr::now)
						: QFileInfo(path).fileName();
				}),
			.onClick = [=] {
				const auto window = Core::App().activeWindow();
				if (!window) {
					return;
				}
				FileDialog::GetOpenPath(
					window->widget().get(),
					caption,
					u"Audio files (*.mp3 *.wav *.ogg *.m4a *.flac)"_q,
					[=](FileDialog::OpenResult &&result) {
						if (!result.paths.isEmpty()) {
							(AyuSettings::getInstance().*setter)(
								result.paths.front());
						}
					});
			},
		});
	};

	addSoundPicker(
		u"ayu/callCustomMuteSound"_q,
		tr::ayu_CallCustomMuteSound(),
		tr::ayu_CallCustomMuteSound(tr::now),
		AyuSettings::getInstance().callCustomMuteSoundValue(),
		&AyuSettings::setCallCustomMuteSound);
	if (!AyuSettings::getInstance().callCustomMuteSound().isEmpty()) {
		builder.addButton({
			.id = u"ayu/callCustomMuteSoundReset"_q,
			.title = tr::ayu_CallResetCustomSound(),
			.st = &st::settingsButtonNoIcon,
			.onClick = [] {
				AyuSettings::getInstance().setCallCustomMuteSound(
					QString());
			},
		});
	}
	addSoundPicker(
		u"ayu/callCustomDeafenSound"_q,
		tr::ayu_CallCustomDeafenSound(),
		tr::ayu_CallCustomDeafenSound(tr::now),
		AyuSettings::getInstance().callCustomDeafenSoundValue(),
		&AyuSettings::setCallCustomDeafenSound);
	if (!AyuSettings::getInstance().callCustomDeafenSound().isEmpty()) {
		builder.addButton({
			.id = u"ayu/callCustomDeafenSoundReset"_q,
			.title = tr::ayu_CallResetCustomSound(),
			.st = &st::settingsButtonNoIcon,
			.onClick = [] {
				AyuSettings::getInstance().setCallCustomDeafenSound(
					QString());
			},
		});
	}
}

const auto kMeta = BuildHelper({
	.id = AyuGeneral::Id(),
	.parentId = AyuMain::Id(),
	.title = &tr::ayu_CategoryGeneral,
	.icon = &st::menuIconShowAll,
}, [](SectionBuilder &builder) {
	auto ayu = AyuSectionBuilder(builder);

	builder.addSkip();
	BuildQoLToggles(builder, ayu);
	builder.addSkip();
});

} // namespace

rpl::producer<QString> AyuGeneral::title() {
	return tr::ayu_CategoryGeneral();
}

AyuGeneral::AyuGeneral(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

void AyuGeneral::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kMeta.build);
	Ui::ResizeFitChild(this, content);
}

Type AyuGeneralId() {
	return AyuGeneral::Id();
}

} // namespace Settings
