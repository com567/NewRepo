#pragma once

#include <QWidget>

#include <memory>

QT_BEGIN_NAMESPACE
namespace Ui { class UploadFilesClass; };
QT_END_NAMESPACE

class UploadFileItem;

/*
 * 文件上传弹窗：拖拽 / 选文件 / 选文件夹 → 立即开始传 → 逐行进度。
 *
 * 使用方式与其它弹窗一致：new 出来交给 Coating::popup() 显示，
 * 页面析构前必须 Coating::dismiss() 再 delete（popup 会把 parent 改成 Coating）。
 *
 * 传输目标见 FileTransfer::uploadDir()：当前是 profilePath()/uploads 本地落盘。
 * 换真实服务端时只改 FileTransfer::run()，本类完全不感知。
 */
class UploadFiles : public QWidget
{
	Q_OBJECT
public:
	explicit UploadFiles(QWidget* parent = nullptr);
	~UploadFiles() override;

signals:
	// 这一批文件全部有结论（成功或失败）后发一次，参数是已落盘的目标路径
	void uploaded(const QStringList& targetPaths);

public slots:
	// 名字必须是 on_<objectName>_clicked，uic 的 connectSlotsByName 会自动接上
	void on_btnLocalFile_clicked();
	void on_btnLocalFolder_clicked();
	void on_btnAddMore_clicked();
	void on_btnMin_clicked();
	void on_btnClose_clicked();

protected:
	// 整个窗口都接受拖拽：只让虚线框接受的话，用户稍微拖偏一点就失败
	void dragEnterEvent(QDragEnterEvent* event) override;
	void dragMoveEvent(QDragMoveEvent* event) override;
	void dragLeaveEvent(QDragLeaveEvent* event) override;
	void dropEvent(QDropEvent* event) override;

private:
	void addPaths(const QStringList& paths);
	void collectFiles(const QString& dir, QStringList& out, int depth);
	void refreshPage();
	void setDragActive(bool active);
	void cancelAll();
	int runningCount() const;
	void onItemFinished(UploadFileItem* item);

	std::unique_ptr<Ui::UploadFilesClass> ui;
	// 每个 item 的 parent 都是 scrollContent（Qt 接管释放），这里只留观察指针
	QList<UploadFileItem*> m_items;
};
