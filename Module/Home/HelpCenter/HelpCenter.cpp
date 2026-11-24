#include "HelpCenter.h"

HelpCenter::HelpCenter(QWidget *parent)
	: QWidget(parent)
	, ui(new Ui::HelpCenterClass())
{
	ui->setupUi(this);
}

HelpCenter::~HelpCenter()
{
	delete ui;
}

