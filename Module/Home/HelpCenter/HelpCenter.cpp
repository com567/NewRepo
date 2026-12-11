#include "HelpCenter.h"

HelpCenter::HelpCenter(QWidget *parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::HelpCenterClass>())
{
	ui->setupUi(this);
}

HelpCenter::~HelpCenter()
{
}

