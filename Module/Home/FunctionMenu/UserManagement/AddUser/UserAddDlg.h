#pragma once

#include <QWidget>
#include "ui_UserAddDlg.h"

QT_BEGIN_NAMESPACE
namespace Ui { class UserAddDlgClass; };
QT_END_NAMESPACE

class UserAddDlg : public QWidget
{
	Q_OBJECT

public:
	UserAddDlg(QWidget *parent = nullptr);
	~UserAddDlg();

private:
	Ui::UserAddDlgClass *ui;
};

