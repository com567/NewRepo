#include "FileTransfer.h"

#include "Common/Config/Config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>

namespace {
	// 64KB 一块：再小信号太密，再大取消响应变迟钝
	constexpr qint64 kChunk = 64 * 1024;
	// 进度节流：每 256KB 报一次 + 收尾必报，避免把事件队列刷爆
	constexpr qint64 kEmitStep = 256 * 1024;

	// 多个任务同时传同名文件时，重名判定必须串行，否则会算出同一个目标名
	QMutex g_nameMutex;

	QString uniqueTarget(const QString& dir, const QString& fileName)
	{
		QMutexLocker lock(&g_nameMutex);
		const QFileInfo info(fileName);
		const QString stem = info.completeBaseName();
		const QString suffix = info.suffix().isEmpty()
			? QString()
			: QLatin1Char('.') + info.suffix();
		QString candidate = dir + QLatin1Char('/') + fileName;
		int index = 1;
		while (QFile::exists(candidate)) {
			candidate = QStringLiteral("%1/%2 (%3)%4")
				.arg(dir, stem)
				.arg(index++)
				.arg(suffix);
		}
		return candidate;
	}
}

FileTransfer::FileTransfer(QString sourcePath, QString targetDir)
	: m_source(std::move(sourcePath))
	, m_targetDir(std::move(targetDir))
{
	// 跑完由线程池 delete，不需要调用方管
	setAutoDelete(true);
}

FileTransfer::~FileTransfer() = default;

void FileTransfer::cancel()
{
	m_cancel.storeRelease(1);
}

bool FileTransfer::isCanceled() const
{
	return m_cancel.loadAcquire() != 0;
}

QString FileTransfer::uploadDir()
{
	QString base = Config::instance()->profilePath();
	if (base.isEmpty()) {
		// profile 没配（首次运行、配置丢失）时退到系统数据目录，别让上传功能整块失效
		base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	}
	if (base.isEmpty()) {
		return QString();
	}
	const QString dir = base + QStringLiteral("/uploads");
	if (!QDir().mkpath(dir)) {
		return QString();
	}
	return dir;
}

void FileTransfer::run()
{
	const QFileInfo sourceInfo(m_source);
	if (!sourceInfo.isFile()) {
		emit finished(false, QString(), QStringLiteral("源文件不存在"));
		return;
	}
	if (m_targetDir.isEmpty() || !QDir().mkpath(m_targetDir)) {
		emit finished(false, QString(), QStringLiteral("无法创建上传目录"));
		return;
	}

	m_target = uniqueTarget(m_targetDir, sourceInfo.fileName());

	QFile source(m_source);
	if (!source.open(QIODevice::ReadOnly)) {
		emit finished(false, QString(), QStringLiteral("无法读取：%1").arg(source.errorString()));
		return;
	}

	QFile target(m_target);
	if (!target.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		emit finished(false, QString(), QStringLiteral("无法写入：%1").arg(target.errorString()));
		return;
	}

	const qint64 total = source.size();
	qint64 written = 0;
	qint64 lastEmit = 0;
	QByteArray buffer(static_cast<int>(kChunk), Qt::Uninitialized);

	auto abort = [&](const QString& reason) {
		target.close();
		// 半截文件绝不能留在上传目录里，否则用户会以为传成功了
		target.remove();
		emit finished(false, QString(), reason);
	};

	while (!source.atEnd()) {
		if (isCanceled()) {
			abort(QStringLiteral("已取消"));
			return;
		}
		const qint64 read = source.read(buffer.data(), kChunk);
		if (read < 0) {
			abort(QStringLiteral("读取失败：%1").arg(source.errorString()));
			return;
		}
		if (read == 0) {
			break;
		}
		if (target.write(buffer.constData(), read) != read) {
			abort(QStringLiteral("写入失败：%1").arg(target.errorString()));
			return;
		}
		written += read;
		if (written - lastEmit >= kEmitStep || written >= total) {
			lastEmit = written;
			emit progressed(written, total);
		}
	}
	target.close();
	source.close();

	// 大小核对：磁盘满时 QFile::write 可能已经返回成功，最终大小是唯一可靠的判据
	if (total > 0 && target.size() != total) {
		target.remove();
		emit finished(false, QString(), QStringLiteral("写入不完整，请检查磁盘空间"));
		return;
	}

	emit progressed(total, total);
	emit finished(true, m_target, QString());
}
