#pragma once

#include <QWidget>
#include "ui_HelpCenter.h"
#include <memory>

QT_BEGIN_NAMESPACE
namespace Ui { class HelpCenterClass; };
QT_END_NAMESPACE

class HelpCenter : public QWidget
{
	Q_OBJECT

public:
	HelpCenter(QWidget *parent = nullptr);
	~HelpCenter();

private:
	std::unique_ptr<Ui::HelpCenterClass> ui;
};

