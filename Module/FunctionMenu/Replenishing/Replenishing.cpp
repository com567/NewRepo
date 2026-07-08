#include "Replenishing.h"

Replenishing::Replenishing(QWidget *parent)
	: QWidget(parent)
	, ui(new Ui::ReplenishingClass())
{
	ui->setupUi(this);
}

Replenishing::~Replenishing()
{
	delete ui;
}

