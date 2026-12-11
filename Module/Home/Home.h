#pragma once

#include "ui_Home.h"
#include <QWidget>
#include <memory>

QT_BEGIN_NAMESPACE
namespace Ui { class HomeClass; };
QT_END_NAMESPACE

class Home : public QWidget
{
	Q_OBJECT

public:
	Home(QWidget *parent = nullptr);
	~Home();

private:
	std::unique_ptr<Ui::HomeClass> ui;
};

