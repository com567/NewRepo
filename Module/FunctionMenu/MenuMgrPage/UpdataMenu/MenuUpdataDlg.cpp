#include "MenuUpdataDlg.h"

MenuUpdataDlg::MenuUpdataDlg(QWidget *parent)
	: QWidget(parent)
	, ui(new Ui::MenuUpdataDlgClass())
{
	ui->setupUi(this);
}

MenuUpdataDlg::~MenuUpdataDlg()
{
	delete ui;
}

