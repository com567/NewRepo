#pragma once

#include "ui_MenuMgrPage.h"
#include <QWidget>
#include <QPointer>
#include <QStandardItemModel>

class MenuAddDlg;
class MsgBox;
struct Menu;
QT_BEGIN_NAMESPACE
namespace Ui { class MenuMgrPageClass; };
QT_END_NAMESPACE

class MenuMgrPage : public QWidget
{
	Q_OBJECT

public:
	MenuMgrPage(QWidget *parent = nullptr);
	~MenuMgrPage();


public slots:
	void on_ResetBtn_clicked();
	void on_searchBtn_clicked();
	void on_Exploded_clicked(bool checked);
	void on_Add_clicked();
	void on_Renovate_clicked();

protected:
	void showEvent(QShowEvent* event) override;

private:
	Ui::MenuMgrPageClass *ui;
	QStandardItemModel* m_model{};
	// 新增 / 修改共用同一个弹窗实例（Coating 摘 parent 后手动释放）
	QPointer<MenuAddDlg> m_addDlg{};
	QPointer<MsgBox> m_msgBox{};
	QPointer<MsgBox> m_delMsgBox();
	void add_item(std::shared_ptr<Menu>&menu);
	void openEditDlg(const std::shared_ptr<Menu>& menu);

	int Default_line_Height{25};
};

