#include "UserAddDlg.h"

UserAddDlg::UserAddDlg(QWidget *parent)
	: QWidget(parent)
	, ui(new Ui::UserAddDlgClass())
{
	ui->setupUi(this);
}

UserAddDlg::~UserAddDlg()
{
	delete ui;
}

