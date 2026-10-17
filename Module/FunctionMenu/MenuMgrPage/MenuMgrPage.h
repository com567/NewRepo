#pragma once

#include <QWidget>
#include <QPointer>
#include "ui_MenuMgrPage.h"
#include <QStandardItemModel>

class MenuAddDlg;
class MsgBox;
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
	MenuAddDlg* m_addDlg{};
	QPointer<MsgBox> m_msgBox{};
	QPointer<MsgBox> m_delMsgBox();

	int Default_line_Height{25};
};

