#pragma once

#include <QWidget>

class FileTransfer;
class QLabel;
class QProgressBar;
class QToolButton;

/*
 * 上传队列里的一行：类型图标 + 文件名 + 进度条 + 状态文字 + 移除按钮。
 *
 * 没用 model/view：一次最多 100 行，而进度条本身是控件，
 * 塞进 delegate 要手绘反而更麻烦，QWidget 行是最直接的写法。
 * 子控件全部挂在本行上（有 parent），析构时由 Qt 接管，不要写 delete。
 */
class UploadFileItem : public QWidget
{
	Q_OBJECT
public:
	explicit UploadFileItem(const QString& sourcePath, QWidget* parent = nullptr);
	~UploadFileItem() override;

	QString sourcePath() const { return m_source; }
	QString targetPath() const { return m_target; }
	bool isRunning() const { return m_running; }
	bool isDone() const { return m_done; }

	// 起一个 FileTransfer；目标目录建不出来时直接标失败，不起任务
	void start();
	// 只是请求取消，任务真正结束要等 finished 信号
	void cancel();

signals:
	void finished(UploadFileItem* self);
	void removed(UploadFileItem* self);

private:
	void setStatusText(const QString& text, const QString& color);

	QString m_source;
	QString m_target;
	// 线程池接管的自删任务，只在本行存活期间用来 cancel()
	FileTransfer* m_transfer{};
	bool m_running{ false };
	bool m_done{ false };

	QLabel* m_icon{};
	QLabel* m_name{};
	QLabel* m_info{};
	QProgressBar* m_bar{};
	QToolButton* m_remove{};
};
