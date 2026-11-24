#pragma once

#include <QWidget>
#include "ui_RoleManagement.h"

QT_BEGIN_NAMESPACE
namespace Ui { class RoleManagementClass; };
QT_END_NAMESPACE

class RoleManagement : public QWidget
{
	Q_OBJECT

public:
	RoleManagement(QWidget *parent = nullptr);
	~RoleManagement();

private:
	Ui::RoleManagementClass *ui;
};

