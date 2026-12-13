#include "UploadFiles.h"
#include "ui_UploadFiles.h"

#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/Coating.h"
#include "UploadFileItem.h"

#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QIcon>
#include <QMimeData>
#include <QSet>
#include <QStyle>
#include <QUrl>

namespace {
	// 一次最多收 100 个：再多列表就不像话，也免得「全或无」拖太久
	constexpr int kMaxFiles = 100;
	// 目录递归深度上限，防止把盘符根目录拖进来扫全盘
	constexpr int kMaxDepth = 8;
	// 单文件 500MB：本地拷贝本可以不限，这里留着是为将来接服务端时不改口径
	constexpr qint64 kMaxFileSize = 500LL * 1024 * 1024;
}

UploadFiles::UploadFiles(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::UploadFilesClass>())
{
	ui->setupUi(this);

	/* bg 承载白底圆角，本类自身保持不绘制：一旦给顶层也设背景，
	 * 圆角四角会被填成白方块，看起来像没裁干净。 */
	ui->bg->setAttribute(Qt::WA_StyledBackground, true);
	ui->titleBar->setAttribute(Qt::WA_StyledBackground, true);
	ui->noticeBar->setAttribute(Qt::WA_StyledBackground, true);

	ui->btnMin->setIcon(QIcon(QStringLiteral(":/Resources/reduce.svg")));
	ui->btnMin->setIconSize(QSize(14, 14));
	ui->btnClose->setIcon(QIcon(QStringLiteral(":/Resources/close.svg")));
	ui->btnClose->setIconSize(QSize(13, 13));
	ui->noticeIcon->setPixmap(QIcon(QStringLiteral(":/Resources/notice.svg")).pixmap(20, 20));

	setWindowTitle(QStringLiteral("上传文件"));
	setAcceptDrops(true);

	/* .ui 里上下两个 spacer 都是 Expanding，但 QBoxLayout 并不会把它们严格
	 * 1:1 分开（实测内容整体往下坠）。显式给两端同样的 stretch，
	 * 「将文件拖拽至此区域」才会真的落在虚线框正中。 */
	ui->emptyLayout->setStretch(0, 1);
	ui->emptyLayout->setStretch(ui->emptyLayout->count() - 1, 1);

	refreshPage();
}

UploadFiles::~UploadFiles()
{
	// 窗口没了还有线程在写盘就没意义了；每个 item 析构时也会各自取消，这里是兜一层
	cancelAll();
}

// ---------------------------------------------------------------- 拖拽

void UploadFiles::dragEnterEvent(QDragEnterEvent* event)
{
	if (!event->mimeData()->hasUrls()) {
		return;
	}
	setDragActive(true);
	event->acceptProposedAction();
}

void UploadFiles::dragMoveEvent(QDragMoveEvent* event)
{
	if (!event->mimeData()->hasUrls()) {
		return;
	}
	event->acceptProposedAction();
}

void UploadFiles::dragLeaveEvent(QDragLeaveEvent* event)
{
	setDragActive(false);
	QWidget::dragLeaveEvent(event);
}

void UploadFiles::dropEvent(QDropEvent* event)
{
	setDragActive(false);

	QStringList paths;
	for (const QUrl& url : event->mimeData()->urls()) {
		if (!url.isLocalFile()) {
			continue;
		}
		const QString local = url.toLocalFile();
		if (QFileInfo(local).isDir()) {
			collectFiles(local, paths, 0);
		}
		else {
			paths.append(local);
		}
	}
	if (!paths.isEmpty()) {
		addPaths(paths);
	}
	event->acceptProposedAction();
}

void UploadFiles::setDragActive(bool active)
{
	// 属性没变就别反复 unpolish/polish，那会触发整棵子树重算样式
	if (ui->dropArea->property("dragActive").toBool() == active) {
		return;
	}
	ui->dropArea->setProperty("dragActive", active);
	ui->dropArea->style()->unpolish(ui->dropArea);
	ui->dropArea->style()->polish(ui->dropArea);
	ui->dropArea->update();
}

// ---------------------------------------------------------------- 选文件

void UploadFiles::on_btnLocalFile_clicked()
{
	const QStringList files = QFileDialog::getOpenFileNames(this,
		QStringLiteral("选择要上传的文件"), QString(),
		QStringLiteral("所有文件 (*.*)"));
	if (!files.isEmpty()) {
		addPaths(files);
	}
}

void UploadFiles::on_btnLocalFolder_clicked()
{
	const QString dir = QFileDialog::getExistingDirectory(this,
		QStringLiteral("选择要上传的文件夹"));
	if (dir.isEmpty()) {
		return;
	}
	QStringList paths;
	collectFiles(dir, paths, 0);
	if (paths.isEmpty()) {
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Warning, QStringLiteral("该文件夹里没有可上传的文件"));
		return;
	}
	addPaths(paths);
}

void UploadFiles::on_btnAddMore_clicked()
{
	on_btnLocalFile_clicked();
}

void UploadFiles::collectFiles(const QString& dir, QStringList& out, int depth)
{
	if (depth > kMaxDepth || out.size() >= kMaxFiles) {
		return;
	}
	// 不用 QDirIterator::Subdirectories：它没有深度上限，拖进根目录会扫整块磁盘
	const QFileInfoList entries = QDir(dir).entryInfoList(
		QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
	for (const QFileInfo& info : entries) {
		if (out.size() >= kMaxFiles) {
			return;
		}
		if (info.isDir()) {
			collectFiles(info.absoluteFilePath(), out, depth + 1);
		}
		else {
			out.append(info.absoluteFilePath());
		}
	}
}

void UploadFiles::addPaths(const QStringList& paths)
{
	if (paths.isEmpty()) {
		return;
	}

	// 已在本列表里的不重复加：拖两次同一批文件不该出现两行
	QSet<QString> existing;
	existing.reserve(m_items.size());
	for (auto* item : m_items) {
		existing.insert(item->sourcePath());
	}

	int added = 0;
	int skippedDup = 0;
	int skippedSize = 0;
	int skippedLimit = 0;

	for (const QString& path : paths) {
		if (m_items.size() >= kMaxFiles) {
			++skippedLimit;
			continue;
		}
		const QFileInfo info(path);
		if (!info.isFile()) {
			continue;
		}
		const QString absolute = info.absoluteFilePath();
		if (existing.contains(absolute)) {
			++skippedDup;
			continue;
		}
		if (info.size() > kMaxFileSize) {
			++skippedSize;
			continue;
		}
		existing.insert(absolute);

		auto* item = new UploadFileItem(absolute, ui->scrollContent);
		connect(item, &UploadFileItem::removed, this, [this](UploadFileItem* self) {
			m_items.removeOne(self);
			// 不能直接 delete：很可能正处在它自己 clicked() 的调用栈里
			self->hide();
			self->deleteLater();
			refreshPage();
		});
		connect(item, &UploadFileItem::finished, this, [this](UploadFileItem* self) {
			onItemFinished(self);
		});
		// 插在末尾那个撑高用的 spacer 之前，列表才是从上往下排
		ui->listLayout->insertWidget(ui->listLayout->count() - 1, item);
		m_items.append(item);
		++added;
	}

	if (added == 0 && skippedDup == 0 && skippedSize == 0 && skippedLimit == 0) {
		return;
	}

	refreshPage();

	// 跳过的东西必须说清楚，否则用户会以为「选了 10 个只进来 3 个」是 bug
	QStringList notes;
	if (skippedDup > 0) {
		notes.append(QStringLiteral("%1 个已在列表中").arg(skippedDup));
	}
	if (skippedSize > 0) {
		notes.append(QStringLiteral("%1 个超过 500MB").arg(skippedSize));
	}
	if (skippedLimit > 0) {
		notes.append(QStringLiteral("%1 个超过单次 100 个上限").arg(skippedLimit));
	}
	if (!notes.isEmpty()) {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning,
			QStringLiteral("已跳过：%1").arg(notes.join(QStringLiteral("，"))));
	}

	// 选中即开始，没有单独的「开始上传」按钮（与截图一致）
	for (auto* item : m_items) {
		if (!item->isRunning() && !item->isDone()) {
			item->start();
		}
	}
}

// ---------------------------------------------------------------- 状态

void UploadFiles::refreshPage()
{
	ui->stack->setCurrentIndex(m_items.isEmpty() ? 0 : 1);
	ui->listTitle->setText(QStringLiteral("上传列表（%1）").arg(m_items.size()));
}

int UploadFiles::runningCount() const
{
	int count = 0;
	for (auto* item : m_items) {
		if (item->isRunning()) {
			++count;
		}
	}
	return count;
}

void UploadFiles::cancelAll()
{
	for (auto* item : m_items) {
		if (item->isRunning()) {
			item->cancel();
		}
	}
}

void UploadFiles::onItemFinished(UploadFileItem* item)
{
	Q_UNUSED(item);
	// 只要还有在跑的就等：失败的行不算阻塞（它已经不在 running）
	for (auto* each : m_items) {
		if (each->isRunning()) {
			return;
		}
	}

	QStringList targets;
	for (auto* each : m_items) {
		if (each->isDone() && !each->targetPath().isEmpty()) {
			targets.append(each->targetPath());
		}
	}
	if (targets.isEmpty()) {
		return;
	}
	emit uploaded(targets);
}

// ---------------------------------------------------------------- 标题栏

void UploadFiles::on_btnMin_clicked()
{
	/* 这个弹窗挂在遮罩里，做不了真正的「最小化到任务栏」。
	 * 收起自己并解除遮罩绑定：上传继续跑，回到入口再点开会原样回来（列表还在）。 */
	Coating::instance()->dismiss(this);
	hide();
}

void UploadFiles::on_btnClose_clicked()
{
	// 关闭即放弃：把还在跑的任务取消掉，半截文件由 FileTransfer 自己删
	const int running = runningCount();
	cancelAll();
	Coating::instance()->dismiss(this);
	hide();
	if (running > 0) {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning,
			QStringLiteral("已取消 %1 个未完成的上传").arg(running));
	}
}
