#pragma once

#include "ui_UserManagement.h"
#include <QWidget>
#include <QPointer>
#include <QStandardItemModel>

class MsgBox;
struct User;
QT_BEGIN_NAMESPACE
namespace Ui { class UserManagementClass; };
QT_END_NAMESPACE

class UserManagement : public QWidget
{
	Q_OBJECT

public:
	UserManagement(QWidget *parent = nullptr);
	~UserManagement();


public slots:
	void on_ResetBtn_clicked();
	void on_searchBtn_clicked();
	void on_Exploded_clicked(bool checked);
	void on_Add_clicked();
	void on_Renovate_clicked();

protected:
	void showEvent(QShowEvent* event) override;

private:
	Ui::UserManagementClass*ui;
	QStandardItemModel* m_model{};
	QPointer<MsgBox> m_msgBox{};
	QPointer<MsgBox> m_delMsgBox();

	void screen();
	int Default_line_Height{25};
};

