#pragma once

#include "ui_MenuMgrPage.h"
#include "Common/Utils/AsyncDbTask.hpp"
#include <QWidget>
#include <QList>
#include <QPointer>
#include <QSet>
#include <QStandardItemModel>
#include <QTimer>

class MenuAddDlg;
class MsgBox;
struct Menu;
QT_BEGIN_NAMESPACE
namespace Ui { class MenuMgrPageClass; };
QT_END_NAMESPACE

class MenuMgrPage : public QWidget
{
	Q_OBJECT

public:
	MenuMgrPage(QWidget *parent = nullptr);
	~MenuMgrPage();


public slots:
	void on_ResetBtn_clicked();
	void on_searchBtn_clicked();
	void on_Exploded_clicked(bool checked);
	void on_Add_clicked();
	void on_Renovate_clicked();

protected:
	void showEvent(QShowEvent* event) override;

private:
	Ui::MenuMgrPageClass *ui;
	QStandardItemModel* m_model{};
	// 菜单是树形展示、没有分页器：全量菜单树常驻内存，搜索/下拉直接在这里过滤，
	// 同时供上级菜单下拉和新增查重用（都不查库）
	QList<std::shared_ptr<Menu>> m_allMenus;
	// 仅 reloadAllMenus（首次加载 / 增删改后刷新）用，丢弃过期的全量树回包
	AsyncDb::Serial m_querySerial;
	// 输入防抖：连续打字只在停下 300ms 后过滤一次
	QTimer m_searchTimer{};
	// 新增 / 修改共用同一个弹窗实例（Coating 摘 parent 后手动释放）
	QPointer<MenuAddDlg> m_addDlg{};
	QPointer<MsgBox> m_msgBox{};
	QPointer<MsgBox> m_delMsgBox();
	// 从内存里的全量菜单树收集已有名称，不查数据库
	QSet<QString> existingMenuNames() const;
	// 查库刷新全量树：只在首次加载 / 增删改成功后调用，搜索输入不走这里
	void reloadAllMenus();
	void add_item(std::shared_ptr<Menu>&menu);
	void openEditDlg(const std::shared_ptr<Menu>& menu);

	int Default_line_Height{25};
};

