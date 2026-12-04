#include "ayu/features/updater/fork_updater.h"

#include "ayu/ui/toasts.h"
#include "base/timer.h"
#include "core/application.h"
#include "core/version.h"
#include "lang/lang_keys.h"
#include "settings.h"
#include "ui/toast/toast.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

namespace AyuFeatures::ForkUpdater {
namespace {

const auto kLatestReleaseUrl = "https://api.github.com/repos/sambukuper/kilogram/releases/latest";

#ifdef Q_OS_WIN
const auto kAssetName = "KiloGram.exe";
#else
const auto kAssetName = "KiloGram";
#endif

enum class State {
	Idle,
	Checking,
	Latest,
	Available,
	Downloading,
	Ready,
	Failed,
};

struct Data {
	rpl::variable<QString> status;
	rpl::lifetime lifetime;
	std::unique_ptr<QNetworkAccessManager> manager;
	QNetworkReply *reply = nullptr;
	QFile file;
	State state = State::Idle;
	QString availableVersion;
	QString downloadUrl;
	QString digest;
	bool fromAuto = false;
};

Data &data() {
	static auto value = Data();
	return value;
}

std::array<int, 4> parseVersion(QString version) {
	if (version.startsWith('v') || version.startsWith('V')) {
		version = version.mid(1);
	}
	auto result = std::array<int, 4>{ 0, 0, 0, 0 };
	const auto dash = version.indexOf('-');
	if (dash >= 0) {
		// Fork suffix like "-kg1": its number is the 4th component,
		// so a later kg build of the same base version counts as newer.
		const auto suffix = version.mid(dash + 1);
		if (suffix.startsWith("kg")) {
			result[3] = suffix.mid(2).toInt();
		}
		version = version.left(dash);
	}
	const auto parts = version.split('.');
	for (auto i = 0; i < int(parts.size()) && i < 3; ++i) {
		result[i] = parts[i].toInt();
	}
	return result;
}

QString currentVersion() {
	return QString::fromLatin1(AppForkVersionStr);
}

QString downloadDir() {
	return cWorkingDir() + "tdata/fork_update/";
}

QString downloadPath() {
	return downloadDir() + kAssetName + ".download";
}

void setStatus(QString text) {
	data().status = std::move(text);
}

void refreshStatus(int percent = -1) {
	const auto &d = data();
	switch (d.state) {
	case State::Idle:
		setStatus(tr::ayu_UpdateStatusCurrent(
			tr::now,
			lt_version,
			currentVersion()));
		break;
	case State::Checking:
		setStatus(tr::ayu_UpdateChecking(tr::now));
		break;
	case State::Latest:
		setStatus(tr::ayu_UpdateLatest(tr::now));
		break;
	case State::Available:
		setStatus(tr::ayu_UpdateAvailable(
			tr::now,
			lt_version,
			d.availableVersion));
		break;
	case State::Downloading:
		setStatus(tr::ayu_UpdateDownloading(
			tr::now,
			lt_percent,
			QString::number(std::max(percent, 0))));
		break;
	case State::Ready:
		setStatus(tr::ayu_UpdateReady(tr::now));
		break;
	case State::Failed:
		setStatus(tr::ayu_UpdateFailed(tr::now));
		break;
	}
}

void setState(State state) {
	data().state = state;
	refreshStatus();
}

QNetworkRequest makeRequest(const QString &url) {
	auto request = QNetworkRequest(QUrl(url));
	request.setHeader(
		QNetworkRequest::UserAgentHeader,
		QString("KiloGram/") + currentVersion());
	request.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
	return request;
}

void ensureManager() {
	auto &d = data();
	if (!d.manager) {
		d.manager = std::make_unique<QNetworkAccessManager>();
	}
}

void startDownload();
void installAndRestart();

void checkFinished(QNetworkReply *reply) {
	auto &d = data();
	d.reply = nullptr;
	const auto raw = reply->readAll();
	reply->deleteLater();
	if (reply->error() != QNetworkReply::NoError) {
		setState(State::Failed);
		return;
	}
	const auto doc = QJsonDocument::fromJson(raw);
	if (!doc.isObject()) {
		setState(State::Failed);
		return;
	}
	const auto root = doc.object();
	const auto tag = root.value("tag_name").toString();
	if (tag.isEmpty()
		|| parseVersion(tag) <= parseVersion(currentVersion())) {
		setState(State::Latest);
		return;
	}
#ifdef Q_OS_MAC
	setState(State::Latest);
	return;
#endif
	auto url = QString();
	auto digest = QString();
	for (const auto &asset : root.value("assets").toArray()) {
		const auto object = asset.toObject();
		if (object.value("name").toString() == kAssetName) {
			url = object.value("browser_download_url").toString();
			digest = object.value("digest").toString();
			break;
		}
	}
	if (url.isEmpty()) {
		setState(State::Failed);
		return;
	}
	d.availableVersion = tag.startsWith('v') ? tag.mid(1) : tag;
	d.downloadUrl = url;
	d.digest = digest;
	setState(State::Available);
	if (d.fromAuto) {
		Ayu::Ui::ShowToastWithAction(
			Ui::Toast::Config{
				.text = tr::ayu_UpdateToastAvailable(
					tr::now,
					lt_version,
					TextWithEntities{ d.availableVersion },
					tr::rich),
				.adaptive = true,
				.duration = 10 * crl::time(1000),
			},
			tr::ayu_UpdateDownload(tr::now),
			[] { startDownload(); });
	}
}

void startCheck(bool automatic) {
	auto &d = data();
	if (d.state == State::Checking || d.state == State::Downloading) {
		return;
	}
	d.fromAuto = automatic;
	ensureManager();
	setState(State::Checking);
	d.reply = d.manager->get(makeRequest(kLatestReleaseUrl));
	QObject::connect(d.reply, &QNetworkReply::finished, [&] {
		checkFinished(d.reply);
	});
}

void downloadFinished() {
	auto &d = data();
	d.reply = nullptr;
	d.file.close();
	if (d.file.error() != QFile::NoError) {
		QFile::remove(downloadPath());
		setState(State::Failed);
		return;
	}
	if (!d.digest.startsWith("sha256:")) {
		QFile::remove(downloadPath());
		setState(State::Failed);
		return;
	}
	auto file = QFile(downloadPath());
	if (!file.open(QIODevice::ReadOnly)) {
		setState(State::Failed);
		return;
	}
	auto hash = QCryptographicHash(QCryptographicHash::Sha256);
	hash.addData(&file);
	file.close();
	if (QString::fromLatin1(hash.result().toHex())
		!= d.digest.mid(7).toLower()) {
		QFile::remove(downloadPath());
		setState(State::Failed);
		return;
	}
	setState(State::Ready);
	if (d.fromAuto) {
		Ayu::Ui::ShowToastWithAction(
			Ui::Toast::Config{
				.text = tr::ayu_UpdateToastReady(
					tr::now,
					lt_version,
					TextWithEntities{ d.availableVersion },
					tr::rich),
				.adaptive = true,
				.duration = 10 * crl::time(1000),
			},
			tr::ayu_UpdateRestart(tr::now),
			[] { installAndRestart(); });
	}
}

void startDownload() {
	auto &d = data();
	if (d.state != State::Available || d.downloadUrl.isEmpty()) {
		return;
	}
	QDir().mkpath(downloadDir());
	d.file.setFileName(downloadPath());
	if (!d.file.open(QIODevice::WriteOnly)) {
		setState(State::Failed);
		return;
	}
	ensureManager();
	setState(State::Downloading);
	d.reply = d.manager->get(makeRequest(d.downloadUrl));
	QObject::connect(d.reply, &QNetworkReply::readyRead, [&] {
		if (d.reply) {
			d.file.write(d.reply->readAll());
		}
	});
	QObject::connect(
		d.reply,
		&QNetworkReply::downloadProgress,
		[&](qint64 received, qint64 total) {
			if (total > 0) {
				refreshStatus(int(received * 100 / total));
			}
		});
	QObject::connect(d.reply, &QNetworkReply::finished, [&] {
		if (d.reply && d.reply->error() != QNetworkReply::NoError) {
			d.reply->deleteLater();
			d.reply = nullptr;
			d.file.close();
			QFile::remove(downloadPath());
			setState(State::Failed);
			return;
		}
		if (d.reply) {
			d.file.write(d.reply->readAll());
			d.reply->deleteLater();
		}
		downloadFinished();
	});
}

void installAndRestart() {
	auto &d = data();
	if (d.state != State::Ready) {
		return;
	}
	const auto exePath = QCoreApplication::applicationFilePath();
	const auto oldPath = exePath + ".old";
	QFile::remove(oldPath);
	if (!QFile::rename(exePath, oldPath)) {
		setState(State::Failed);
		return;
	}
	if (!QFile::rename(downloadPath(), exePath)) {
		QFile::rename(oldPath, exePath);
		setState(State::Failed);
		return;
	}
#ifndef Q_OS_WIN
	auto file = QFile(exePath);
	file.setPermissions(
		file.permissions()
		| QFile::ExeOwner
		| QFile::ExeUser
		| QFile::ExeGroup
		| QFile::ExeOther);
#endif
	Core::Restart();
}

base::Timer &autoCheckTimer() {
	static auto timer = base::Timer([] {
		if (!Core::Quitting()) {
			startCheck(true);
		}
	});
	return timer;
}

} // namespace

void init() {
	const auto exePath = QCoreApplication::applicationFilePath();
	QFile::remove(exePath + ".old");
	QFile::remove(downloadPath());
	refreshStatus();
	autoCheckTimer().callOnce(20 * crl::time(1000));
}

rpl::producer<QString> statusText() {
	return data().status.value();
}

void buttonClicked() {
	const auto &d = data();
	switch (d.state) {
	case State::Idle:
	case State::Latest:
	case State::Failed:
		startCheck(false);
		break;
	case State::Available:
		startDownload();
		break;
	case State::Ready:
		installAndRestart();
		break;
	case State::Checking:
	case State::Downloading:
		break;
	}
}

} // namespace AyuFeatures::ForkUpdater
