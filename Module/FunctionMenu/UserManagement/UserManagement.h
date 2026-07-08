#pragma once

#include <QWidget>
#include "ui_UserManagement.h"

QT_BEGIN_NAMESPACE
namespace Ui { class UserManagementClass; };
QT_END_NAMESPACE

class UserManagement : public QWidget
{
	Q_OBJECT

public:
	UserManagement(QWidget *parent = nullptr);
	~UserManagement();

private:
	Ui::UserManagementClass *ui;
};

