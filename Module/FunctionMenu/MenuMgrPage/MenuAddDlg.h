#pragma once

#include <QWidget>
#include "ui_MenuAddDlg.h"

struct Menu;

QT_BEGIN_NAMESPACE
namespace Ui { class MenuAddDlgClass; };
QT_END_NAMESPACE

class MenuAddDlg : public QWidget
{
	Q_OBJECT

public:
	MenuAddDlg(QWidget *parent = nullptr);
	~MenuAddDlg();

	void setMenus(const QList<std::shared_ptr<Menu>>& menus);

	void slot_cut_page(const QString& type);
public slots:
	void on_remove_clicked();
	void on_define_clicked();
	void on_Previous_clicked();
private:
	Ui::MenuAddDlgClass *ui;

};

