#include "RoleManagement.h"

RoleManagement::RoleManagement(QWidget *parent)
	: QWidget(parent)
	, ui(new Ui::RoleManagementClass())
{
	ui->setupUi(this);
}

RoleManagement::~RoleManagement()
{
	delete ui;
}

