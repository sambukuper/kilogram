// This is the source code of KiloGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
#include "ayu/features/ws_proxy/ws_proxy.h"

#include "base/timer.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "lang_auto.h"
#include "mtproto/mtproto_proxy_data.h"
#include "settings.h"
#include "storage/localstorage.h"
#include "ui/toast/toast.h"

#include <QCoreApplication>
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QTimeZone>

namespace AyuFeatures::WsProxy {
namespace {

constexpr auto kProxyPort = 1443;
constexpr auto kEnabledPref = "ws_proxy_enabled";
constexpr auto kSecretPref = "ws_proxy_secret";
constexpr auto kPreviousPref = "ws_proxy_previous";
constexpr auto kAutoCheckedPref = "ws_proxy_auto_checked";
constexpr auto kProbeInterval = crl::time(200);
constexpr auto kMaxProbeAttempts = 30;

[[nodiscard]] bool IsInRussia() {
	if (QLocale::system().territory() == QLocale::Russia) {
		return true;
	}
	const auto zone = QTimeZone::systemTimeZoneId();
	for (const auto &russian : {
		"Europe/Kaliningrad",
		"Europe/Moscow",
		"Europe/Samara",
		"Europe/Volgograd",
		"Europe/Saratov",
		"Europe/Ulyanovsk",
		"Europe/Astrakhan",
		"Europe/Kirov",
		"Asia/Yekaterinburg",
		"Asia/Omsk",
		"Asia/Novosibirsk",
		"Asia/Barnaul",
		"Asia/Tomsk",
		"Asia/Krasnoyarsk",
		"Asia/Irkutsk",
		"Asia/Chita",
		"Asia/Yakutsk",
		"Asia/Khandyga",
		"Asia/Vladivostok",
		"Asia/Ust-Nera",
		"Asia/Magadan",
		"Asia/Sakhalin",
		"Asia/Srednekolymsk",
		"Asia/Kamchatka",
		"Asia/Anadyr",
	}) {
		if (zone == russian) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] QString BinaryResourcePath() {
#ifdef Q_OS_WIN
	return u":/gui/tg-ws-proxy/tg-ws-proxy.exe"_q;
#else
	return u":/gui/tg-ws-proxy/tg-ws-proxy"_q;
#endif
}

[[nodiscard]] QString BinaryFileName() {
#ifdef Q_OS_WIN
	return u"tg-ws-proxy.exe"_q;
#else
	return u"tg-ws-proxy"_q;
#endif
}

struct PreviousProxy {
	MTP::ProxyData::Settings settings = MTP::ProxyData::Settings::System;
	MTP::ProxyData selected;
};

class Manager final {
public:
	Manager() {
		_enabled = Core::App().settings().readPref<bool>(
			kEnabledPref,
			false);
	}

	[[nodiscard]] bool enabled() const {
		return _enabled.current();
	}

	[[nodiscard]] rpl::producer<bool> enabledValue() const {
		return _enabled.value();
	}

	void setEnabled(bool enabled) {
		if (_enabled.current() == enabled) {
			return;
		}
		_enabled = enabled;
		Core::App().settings().writePref<bool>(kEnabledPref, enabled);
		if (enabled) {
			savePrevious();
			start();
		} else {
			revert(false);
		}
	}

	void init() {
		QObject::connect(
			QCoreApplication::instance(),
			&QCoreApplication::aboutToQuit,
			[this] { shutdown(); });
		if (!Core::App().settings().readPref<bool>(
			kAutoCheckedPref,
			false)) {
			Core::App().settings().writePref<bool>(
				kAutoCheckedPref,
				true);
			Local::writeSettings();
			if (!_enabled.current() && IsInRussia()) {
				setEnabled(true);
				return;
			}
		}
		if (_enabled.current()) {
			start();
		}
	}

	void shutdown() {
		_probeTimer.cancel();
		if (_probeSocket) {
			auto socket = std::move(_probeSocket);
			socket->deleteLater();
		}
		stopProcess();
	}

private:
	[[nodiscard]] QString storedSecret() const {
		const auto stored = Core::App().settings().readPref<QByteArray>(
			kSecretPref,
			QByteArray());
		return (stored.size() == 32)
			? QString::fromLatin1(stored)
			: QString();
	}

	[[nodiscard]] QString secret() {
		if (const auto stored = storedSecret(); !stored.isEmpty()) {
			return stored;
		}
		const auto generator = QRandomGenerator::system();
		auto result = QByteArray();
		for (auto i = 0; i != 4; ++i) {
			result += QByteArray::number(
				generator->generate(),
				16).rightJustified(8, '0');
		}
		Core::App().settings().writePref<QByteArray>(kSecretPref, result);
		return QString::fromLatin1(result);
	}

	[[nodiscard]] MTP::ProxyData wsProxyData() {
		auto data = MTP::ProxyData();
		data.type = MTP::ProxyData::Type::Mtproto;
		data.host = u"127.0.0.1"_q;
		data.port = kProxyPort;
		data.password = secret();
		return data;
	}

	[[nodiscard]] bool isWsProxySelected() const {
		const auto secret = storedSecret();
		if (secret.isEmpty()) {
			return false;
		}
		const auto &selected = Core::App().settings().proxy().selected();
		return (selected.type == MTP::ProxyData::Type::Mtproto)
			&& (selected.host == u"127.0.0.1"_q)
			&& (selected.port == kProxyPort)
			&& (selected.password == secret);
	}

	void savePrevious() {
		const auto &proxy = Core::App().settings().proxy();
		auto data = QByteArray();
		auto stream = QDataStream(&data, QIODevice::WriteOnly);
		const auto &selected = proxy.selected();
		stream << int(proxy.settings())
			<< int(selected.type)
			<< selected.host
			<< quint32(selected.port)
			<< selected.user
			<< selected.password;
		Core::App().settings().writePref<QByteArray>(kPreviousPref, data);
	}

	[[nodiscard]] std::optional<PreviousProxy> readPrevious() const {
		const auto data = Core::App().settings().readPref<QByteArray>(
			kPreviousPref,
			QByteArray());
		if (data.isEmpty()) {
			return std::nullopt;
		}
		auto stream = QDataStream(data);
		auto settings = 0;
		auto type = 0;
		auto host = QString();
		auto port = quint32(0);
		auto user = QString();
		auto password = QString();
		stream >> settings >> type >> host >> port >> user >> password;
		if (stream.status() != QDataStream::Ok) {
			return std::nullopt;
		}
		auto result = PreviousProxy();
		result.settings = static_cast<MTP::ProxyData::Settings>(settings);
		result.selected.type = static_cast<MTP::ProxyData::Type>(type);
		result.selected.host = host;
		result.selected.port = port;
		result.selected.user = user;
		result.selected.password = password;
		return result;
	}

	void clearPrevious() {
		Core::App().settings().clearPref(kPreviousPref);
	}

	void applyProxy() {
		Core::App().setCurrentProxy(
			wsProxyData(),
			MTP::ProxyData::Settings::Enabled);
		Local::writeSettings();
	}

	void restoreProxy() {
		if (!isWsProxySelected()) {
			clearPrevious();
			return;
		}
		if (const auto previous = readPrevious()) {
			Core::App().setCurrentProxy(
				previous->selected,
				previous->settings);
		} else {
			Core::App().setCurrentProxy(
				MTP::ProxyData(),
				MTP::ProxyData::Settings::Disabled);
		}
		Local::writeSettings();
		clearPrevious();
	}

	[[nodiscard]] QString ensureBinary() {
		const auto path = cWorkingDir()
			+ u"tdata/"_q
			+ BinaryFileName();
		const auto resource = BinaryResourcePath();
		auto source = QFile(resource);
		if (!source.open(QIODevice::ReadOnly)) {
			return QString();
		}
		const auto expected = source.size();
		source.close();
		if (QFile::exists(path) && (QFileInfo(path).size() == expected)) {
			return path;
		}
		QFile::remove(path);
		if (!QFile::copy(resource, path)) {
			return QString();
		}
		QFile::setPermissions(
			path,
			QFileDevice::ReadOwner
				| QFileDevice::WriteOwner
				| QFileDevice::ExeOwner
				| QFileDevice::ReadGroup
				| QFileDevice::ExeGroup
				| QFileDevice::ReadOther
				| QFileDevice::ExeOther);
		return path;
	}

	[[nodiscard]] bool probePort() {
		auto socket = QTcpSocket();
		socket.connectToHost(u"127.0.0.1"_q, kProxyPort);
		return socket.waitForConnected(300);
	}

	void start() {
		if (_process) {
			return;
		}
		if (!storedSecret().isEmpty() && probePort()) {
			applyProxy();
			return;
		}
		const auto binary = ensureBinary();
		if (binary.isEmpty()) {
			revert(true);
			return;
		}
		_process = std::make_unique<QProcess>();
		QObject::connect(
			_process.get(),
			&QProcess::errorOccurred,
			[this](QProcess::ProcessError) { onProcessDied(); });
		QObject::connect(
			_process.get(),
			&QProcess::finished,
			[this](int, QProcess::ExitStatus) { onProcessDied(); });
		_process->setProgram(binary);
		_process->setArguments({
			u"--host"_q,
			u"127.0.0.1"_q,
			u"--port"_q,
			QString::number(kProxyPort),
			u"--secret"_q,
			secret(),
			u"--no-outbound-proxy"_q,
		});
		_process->start();
		_probeAttempts = 0;
		_probeTimer.setCallback([this] { probeOnce(); });
		_probeTimer.callEach(kProbeInterval);
	}

	void probeOnce() {
		if (_probeSocket) {
			return;
		}
		if (++_probeAttempts > kMaxProbeAttempts) {
			revert(true);
			return;
		}
		_probeSocket = std::make_unique<QTcpSocket>();
		QObject::connect(
			_probeSocket.get(),
			&QTcpSocket::connected,
			[this] { onProbeConnected(); });
		QObject::connect(
			_probeSocket.get(),
			&QTcpSocket::errorOccurred,
			[this](QAbstractSocket::SocketError) { onProbeFailed(); });
		_probeSocket->connectToHost(u"127.0.0.1"_q, kProxyPort);
	}

	void onProbeConnected() {
		_probeTimer.cancel();
		if (_probeSocket) {
			auto socket = std::move(_probeSocket);
			socket->deleteLater();
		}
		applyProxy();
	}

	void onProbeFailed() {
		if (_probeSocket) {
			auto socket = std::move(_probeSocket);
			socket->deleteLater();
		}
	}

	void onProcessDied() {
		if (_stopping || !_enabled.current()) {
			return;
		}
		revert(true);
	}

	void revert(bool notify) {
		_probeTimer.cancel();
		if (_probeSocket) {
			auto socket = std::move(_probeSocket);
			socket->deleteLater();
		}
		stopProcess();
		restoreProxy();
		if (_enabled.current()) {
			_enabled = false;
			Core::App().settings().writePref<bool>(kEnabledPref, false);
		}
		if (notify) {
			Ui::Toast::Show(tr::lng_ws_proxy_failed(tr::now));
		}
	}

	void stopProcess() {
		if (!_process) {
			return;
		}
		if (_process->state() == QProcess::NotRunning) {
			_process.reset();
			return;
		}
		_stopping = true;
		_process->terminate();
		if (!_process->waitForFinished(1000)) {
			_process->kill();
			_process->waitForFinished(1000);
		}
		_process.reset();
		_stopping = false;
	}

	rpl::variable<bool> _enabled = false;
	std::unique_ptr<QProcess> _process;
	std::unique_ptr<QTcpSocket> _probeSocket;
	base::Timer _probeTimer;
	int _probeAttempts = 0;
	bool _stopping = false;

};

Manager &Instance() {
	static auto instance = Manager();
	return instance;
}

} // namespace

bool Available() {
#ifdef Q_OS_MAC
	return false;
#else
	return true;
#endif
}

void Init() {
	if (!Available()) {
		return;
	}
	Instance().init();
}

bool Enabled() {
	return Instance().enabled();
}

rpl::producer<bool> EnabledValue() {
	return Instance().enabledValue();
}

void SetEnabled(bool enabled) {
	if (!Available()) {
		return;
	}
	Instance().setEnabled(enabled);
}

} // namespace AyuFeatures::WsProxy
