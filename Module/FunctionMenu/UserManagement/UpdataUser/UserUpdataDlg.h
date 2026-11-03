#pragma once

#include "ui_UserUpdataDlg.h"
#include <QWidget>

struct User;

QT_BEGIN_NAMESPACE
namespace Ui { class UserUpdataDlgClass; };
QT_END_NAMESPACE

class UserUpdataDlg : public QWidget
{
	Q_OBJECT

public:
	explicit UserUpdataDlg(QWidget *parent = nullptr);
	~UserUpdataDlg();

	//填入要编辑的用户，各控件按当前值初始化
	void setUser(const std::shared_ptr<User>& user);

signals:
	//保存成功后发出，页面收到后刷新列表
	void sig_updated();

public slots:
	void on_define_clicked();
	void on_remove_clicked();

private:
	Ui::UserUpdataDlgClass *ui;
	std::shared_ptr<User> m_user{};
};
