#pragma once
#include "ui_MsgBox.h"
#include <QDialogButtonBox>
#include <QCloseEvent>
#include <QWidget>
#include <memory>

QT_BEGIN_NAMESPACE
namespace Ui { class MsgBoxClass; };
QT_END_NAMESPACE

class MsgBox : public QWidget
{
	Q_OBJECT

public:
	enum IconType {
		Error,
        Warning,
	};

	MsgBox(QWidget *parent = nullptr);
    MsgBox(IconType Type, QWidget *parent = nullptr);
	~MsgBox();

	void setIconType(IconType Type);
	IconType getIconType()const;
	void setText(const QString& text);
	QString getText()const;
    void setIcon(const QPixmap&map);
    QPixmap getIcon()const;

protected:
signals:
	void Ok_clicked();


private:
	std::unique_ptr<Ui::MsgBoxClass> ui;
	IconType m_IconType;
};

