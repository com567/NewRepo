#pragma once

#include "ui_MenuMgrPage.h"
#include "Common/Utils/AsyncDbTask.hpp"
#include "Common/Widgets/ListStateOverlay/ListStateOverlay.h"
#include <QWidget>
#include <QList>
#include <QPointer>
#include <QSet>
#include <QStandardItemModel>
#include <QTimer>
#include <memory>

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
	// 「批量删除」：进入/退出勾选模式（只允许超管进入）
	void on_delete_batch_clicked();

protected:
	void showEvent(QShowEvent* event) override;

private:
	std::unique_ptr<Ui::MenuMgrPageClass> ui;
	QStandardItemModel* m_model{};
	ListStateOverlay* m_stateOverlay{};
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
	// 批量删除的确认框和勾选模式开关
	QPointer<MsgBox> m_batchDeleteBox{};
	bool m_batchSelectMode{false};
	// 从内存里的全量菜单树收集已有名称，不查数据库
	QSet<QString> existingMenuNames() const;
	// 查库刷新全量树：只在首次加载 / 增删改成功后调用，搜索输入不走这里
	void reloadAllMenus();
	void add_item(std::shared_ptr<Menu>&menu);
	void openEditDlg(const std::shared_ptr<Menu>& menu);

	int Default_line_Height{25};

	// 批量删除：勾选能力挂到首列（树列）上，原生复选框会跟着缩进走，
	// 不会像独立固定列那样压到展开箭头。
	void setBatchSelectMode(bool enabled);
	void setRowCheckable(QStandardItem* item, bool enabled);
	// 收集当前树里被勾选的菜单 ID
	QList<quint32> checkedMenuIds() const;
	// 在全量树（m_allMenus，未过滤）里按 ID 找节点，用来判断「有没有子菜单」
	std::shared_ptr<Menu> findMenuInAll(quint32 id) const;
	// 确认勾选项 —— 先整批校验，有子菜单就拒绝
	void confirmBatchDelete();
};

