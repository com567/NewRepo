#include "UploadFileItem.h"

#include "Common/Utils/FileTransfer.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QProgressBar>
#include <QSet>
#include <QThreadPool>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
	// 状态色的唯一来源：成功绿、失败红、进行中灰，和项目里红字提示同一体系
	const QString kColorNormal = QStringLiteral("#8A9099");
	const QString kColorDone = QStringLiteral("#2E9E5B");
	const QString kColorFailed = QStringLiteral("#E34D59");

	/* 文件类型图标按后缀分三档，全部是 Resources 里 iconfont 导出的 svg。
	 * 不用 QFileIconProvider 的系统图标：它在 Windows 上是彩色拟物风，
	 * 和项目其它线条图标放一起很突兀。 */
	QString fileIconFor(const QString& suffix)
	{
		static const QSet<QString> images = {
			QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
			QStringLiteral("gif"), QStringLiteral("bmp"), QStringLiteral("webp"),
			QStringLiteral("svg"), QStringLiteral("ico"), QStringLiteral("tif"),
			QStringLiteral("tiff")
		};
		static const QSet<QString> archives = {
			QStringLiteral("zip"), QStringLiteral("rar"), QStringLiteral("7z"),
			QStringLiteral("tar"), QStringLiteral("gz"), QStringLiteral("bz2"),
			QStringLiteral("xz"), QStringLiteral("iso")
		};
		const QString ext = suffix.toLower();
		if (images.contains(ext)) {
			return QStringLiteral(":/Resources/file_image.svg");
		}
		if (archives.contains(ext)) {
			return QStringLiteral(":/Resources/file_zip.svg");
		}
		return QStringLiteral(":/Resources/file_doc.svg");
	}

	QString humanSize(qint64 bytes)
	{
		if (bytes < 1024) {
			return QStringLiteral("%1 B").arg(bytes);
		}
		if (bytes < 1024 * 1024) {
			return QStringLiteral("%1 KB").arg(bytes / 1024.0, 0, 'f', 1);
		}
		if (bytes < qint64(1024) * 1024 * 1024) {
			return QStringLiteral("%1 MB").arg(bytes / (1024.0 * 1024.0), 0, 'f', 1);
		}
		return QStringLiteral("%1 GB").arg(bytes / (1024.0 * 1024.0 * 1024.0), 0, 'f', 2);
	}
}

UploadFileItem::UploadFileItem(const QString& sourcePath, QWidget* parent)
	: QWidget(parent)
	, m_source(sourcePath)
{
	setObjectName(QStringLiteral("uploadRow"));
	// 顶层 QWidget 的 QSS 背景默认不生效，必须显式打开
	setAttribute(Qt::WA_StyledBackground, true);
	setFixedHeight(58);

	const QFileInfo info(sourcePath);

	auto* root = new QHBoxLayout(this);
	root->setContentsMargins(12, 8, 10, 8);
	root->setSpacing(12);

	m_icon = new QLabel(this);
	m_icon->setFixedSize(36, 36);
	m_icon->setAlignment(Qt::AlignCenter);
	m_icon->setPixmap(QIcon(fileIconFor(info.suffix())).pixmap(26, 26));
	root->addWidget(m_icon);

	auto* center = new QVBoxLayout;
	center->setContentsMargins(0, 0, 0, 0);
	center->setSpacing(6);

	m_name = new QLabel(info.fileName(), this);
	m_name->setObjectName(QStringLiteral("uploadName"));
	m_name->setToolTip(info.absoluteFilePath());
	// 文件名可能很长，用省略号而不是撑破布局
	m_name->setTextInteractionFlags(Qt::NoTextInteraction);
	center->addWidget(m_name);

	m_bar = new QProgressBar(this);
	m_bar->setObjectName(QStringLiteral("uploadBar"));
	m_bar->setRange(0, 100);
	m_bar->setValue(0);
	m_bar->setTextVisible(false);
	m_bar->setFixedHeight(4);
	center->addWidget(m_bar);
	root->addLayout(center, 1);

	m_info = new QLabel(this);
	m_info->setObjectName(QStringLiteral("uploadInfo"));
	m_info->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	m_info->setFixedWidth(110);
	root->addWidget(m_info);

	m_remove = new QToolButton(this);
	m_remove->setObjectName(QStringLiteral("uploadRemove"));
	m_remove->setFixedSize(24, 24);
	m_remove->setCursor(Qt::PointingHandCursor);
	m_remove->setToolTip(QStringLiteral("取消上传"));
	m_remove->setText(QStringLiteral("\u2715"));
	root->addWidget(m_remove);

	setStatusText(humanSize(info.size()), kColorNormal);

	// 运行中点一次 = 取消并移除整行；已完成点一次 = 从列表移除（已落盘的文件不动）
	connect(m_remove, &QToolButton::clicked, this, [this]() {
		if (m_running) {
			cancel();
		}
		emit removed(this);
	});
}

UploadFileItem::~UploadFileItem()
{
	// 行先没了：任务还在跑就让它自己退出（它会删掉半截文件），
	// 之后 finished 信号没有接收者，Qt 的连接已随本对象析构断开，不会打到野指针
	if (m_transfer) {
		m_transfer->cancel();
		m_transfer = nullptr;
	}
}

void UploadFileItem::setStatusText(const QString& text, const QString& color)
{
	m_info->setText(text);
	m_info->setStyleSheet(QStringLiteral("color:%1;").arg(color));
}

void UploadFileItem::start()
{
	if (m_running || m_done) {
		return;
	}

	const QString dir = FileTransfer::uploadDir();
	if (dir.isEmpty()) {
		// 目录都建不出来，起任务只会立刻失败，不如当场给结论
		setStatusText(QStringLiteral("无法创建目录"), kColorFailed);
		m_bar->setValue(0);
		m_running = false;
		emit finished(this);
		return;
	}

	m_running = true;
	setStatusText(QStringLiteral("0%"), kColorNormal);

	// 无 parent + 线程池自删：这是项目里允许裸 new 的两种例外之一
	m_transfer = new FileTransfer(m_source, dir);

	connect(m_transfer, &FileTransfer::progressed, this,
		[this](qint64 written, qint64 total) {
			if (total <= 0) {
				return;
			}
			const int percent = static_cast<int>(written * 100 / total);
			m_bar->setValue(percent);
			setStatusText(QStringLiteral("%1%").arg(percent), kColorNormal);
		});

	// 跨线程的信号自动走 QueuedConnection，回到本对象所在的 GUI 线程
	connect(m_transfer, &FileTransfer::finished, this,
		[this](bool ok, const QString& target, const QString& error) {
			// 任务已经自删，指针必须立刻置空，否则 cancel() 会打到已释放的内存
			m_transfer = nullptr;
			m_running = false;
			if (ok) {
				m_done = true;
				m_target = target;
				m_bar->setValue(100);
				m_remove->setToolTip(QStringLiteral("移除"));
				setStatusText(QStringLiteral("已完成"), kColorDone);
			}
			else {
				m_bar->setValue(0);
				m_info->setToolTip(error);
				setStatusText(error, kColorFailed);
			}
			emit finished(this);
		});

	QThreadPool::globalInstance()->start(m_transfer);
}

void UploadFileItem::cancel()
{
	if (!m_transfer) {
		return;
	}
	m_transfer->cancel();
	setStatusText(QStringLiteral("正在取消"), kColorNormal);
}
