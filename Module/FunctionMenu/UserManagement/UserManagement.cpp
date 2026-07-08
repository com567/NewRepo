#include "UserManagement.h"

UserManagement::UserManagement(QWidget *parent)
	: QWidget(parent)
	, ui(new Ui::UserManagementClass())
{
	ui->setupUi(this);
}

UserManagement::~UserManagement()
{
	delete ui;
}

