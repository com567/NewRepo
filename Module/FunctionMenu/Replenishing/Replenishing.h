#pragma once

#include <QWidget>
#include "ui_Replenishing.h"

QT_BEGIN_NAMESPACE
namespace Ui { class ReplenishingClass; };
QT_END_NAMESPACE

class Replenishing : public QWidget
{
	Q_OBJECT

public:
	Replenishing(QWidget *parent = nullptr);
	~Replenishing();

private:
	Ui::ReplenishingClass *ui;
};

