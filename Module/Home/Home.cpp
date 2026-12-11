#include "Home.h"

Home::Home(QWidget *parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::HomeClass>())
{
	ui->setupUi(this);
}

Home::~Home()
{
}

