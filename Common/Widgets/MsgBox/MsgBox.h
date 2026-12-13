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
	/*
	 * 三种收场方式（确定 / 取消 / 右上角关闭）都会发一次 Closed。
	 * 调用方如果需要在提示框关掉之后接着做事（例如把警告框下面那个
	 * 新增/修改弹窗重新挂回 Coating 遮罩，别让用户重填一遍），接这个信号最省事；
	 * Ok_clicked 只在「确定」时发。
	 */
	void Closed();


private:
	std::unique_ptr<Ui::MsgBoxClass> ui;
	IconType m_IconType;
};

