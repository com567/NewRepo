#pragma once

#include "ui_PayDlg.h"
#include <QWidget>
#include <memory>

QT_BEGIN_NAMESPACE
namespace Ui { class PayDlgClass; };
QT_END_NAMESPACE

class PayDlg : public QWidget
{
	Q_OBJECT

public:
	explicit PayDlg(quint32 amount, QWidget *parent = nullptr);
	~PayDlg();

	QString orderNo() const;

signals:
	void finished();

protected:
	void closeEvent(QCloseEvent* event) override;
	void hideEvent(QHideEvent* event) override;

private:
	void enterPay(const QString& method);
	static QPixmap makeFakeQr();
	static QPixmap makeCheckIcon();

	std::unique_ptr<Ui::PayDlgClass> ui;
	quint32 m_amount{ 0 };
	QString m_orderNo;
	QString m_method;
};
