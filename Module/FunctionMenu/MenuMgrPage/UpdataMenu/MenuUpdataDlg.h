#pragma once

#include "ui_MenuUpdataDlg.h"
#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui { class MenuUpdataDlgClass; };
QT_END_NAMESPACE

class MenuUpdataDlg : public QWidget
{
	Q_OBJECT

public:
	MenuUpdataDlg(QWidget *parent = nullptr);
	~MenuUpdataDlg();

private:
	Ui::MenuUpdataDlgClass *ui;
};

