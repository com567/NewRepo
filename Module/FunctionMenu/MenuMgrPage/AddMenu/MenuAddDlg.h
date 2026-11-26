#pragma once

#include "ui_MenuAddDlg.h"
#include <QWidget>
#include <memory>

struct Menu;

QT_BEGIN_NAMESPACE
namespace Ui { class MenuAddDlgClass; };
QT_END_NAMESPACE

/*
 * 菜单新增 / 修改共用一个弹窗。
 *   setMenus(菜单树)       → 新增一级菜单
 *   setMenus(某个菜单)     → 新增该菜单的子菜单
 *   setEditMenu(某个菜单)  → 修改态，读取原值；ID 与上级菜单不可改
 * 保存按态走 MenuService::insertMenu / updateMenu，成功发 sig_saved() 刷新列表。
 */
class MenuAddDlg : public QWidget
{
	Q_OBJECT

public:
	MenuAddDlg(QWidget* parent = nullptr);
	~MenuAddDlg();

	void setMenus(const QList<std::shared_ptr<Menu>>& menus);
	void setMenus(const std::shared_ptr<Menu>& menu);
	// 传入要修改的菜单；nullptr 等同新增态
	void setEditMenu(const std::shared_ptr<Menu>& menu);
	bool isCreate() const { return !m_editMenu; }

	void slot_cut_page(const QString& type);

signals:
	// 新增 / 修改成功后发出，MenuMgrPage 收到后刷新列表
	void sig_saved();

public slots:
	void on_remove_clicked();
	void on_define_clicked();
	void on_Previous_clicked();

private:
	Ui::MenuAddDlgClass* ui;
	std::shared_ptr<Menu> m_editMenu{};

	void createMenu(const std::shared_ptr<Menu>& parent);
	void clearFields();
	static QString titleHtml(const QString& text);
};
