#pragma once

#include "ui_Replenishing.h"
#include <QWidget>
#include <QPointer>

QT_BEGIN_NAMESPACE
namespace Ui { class ReplenishingClass; };
QT_END_NAMESPACE

class QAbstractButton;
class QButtonGroup;
class PayDlg;

class Replenishing : public QWidget
{
	Q_OBJECT

public:
	Replenishing(QWidget *parent = nullptr);
	~Replenishing();

private slots:
	void onAmountClicked(QAbstractButton* button);

protected:
	void showEvent(QShowEvent* event) override;

private:
	void clearSelection();
	Ui::ReplenishingClass *ui;
	QButtonGroup* m_group{};
	quint32 m_selectedAmount{ 0 };
	QPointer<PayDlg> m_payDlg;
};
