#pragma once

#include <QAtomicInt>
#include <QObject>
#include <QRunnable>
#include <QString>

/*
 * 文件「上传」任务：把源文件分块写进目标目录，边写边报进度。
 *
 * 现在落地成「本地存储」是刻意的：项目只挂了 Qt Core/Gui/Sql/Widgets，
 * 没有 Qt Network，也没有服务端上传接口。真接 HTTP 时只改 run() 里那段
 * 读写循环（把 QFile 换成 QNetworkReply），信号、取消标志、生命周期
 * 全部不用动，界面层无感。
 *
 * 生命周期：交给 QThreadPool::start() + 构造里 setAutoDelete(true)，跑完自删。
 * 因此：1) 不能有 parent（有 parent 会被线程池和 Qt 各删一次）；
 *       2) 调用方手里那份指针只用来 cancel()，finished 信号回来之后不能再碰。
 */
class FileTransfer : public QObject, public QRunnable
{
	Q_OBJECT
public:
	FileTransfer(QString sourcePath, QString targetDir);
	~FileTransfer() override;

	// 线程安全：run() 每写一块轮询一次，置位后把写了一半的目标文件删掉
	void cancel();
	bool isCanceled() const;

	QString sourcePath() const { return m_source; }

	/* 目标文件完整路径。只有 finished(ok=true) 之后才有意义 ——
	 * 它是在 run() 里算出来的，之前是空串。 */
	QString targetPath() const { return m_target; }

	/* 上传根目录：profilePath()/uploads，不存在会创建。
	 * 返回空串表示建不出来，调用方应当直接判失败，别再起任务。 */
	static QString uploadDir();

signals:
	void progressed(qint64 written, qint64 total);
	void finished(bool ok, const QString& targetPath, const QString& error);

protected:
	void run() override;

private:
	QString m_source;
	QString m_targetDir;
	QString m_target;
	QAtomicInt m_cancel{ 0 };
};
