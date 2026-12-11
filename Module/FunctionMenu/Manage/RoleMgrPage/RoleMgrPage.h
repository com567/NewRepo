#pragma once

#include "ui_RoleMgrPage.h"
#include "Common/Utils/AsyncDbTask.hpp"
#include "Common/Widgets/ListStateOverlay/ListStateOverlay.h"

#include <QStandardItemModel>
#include <QWidget>
#include <QPointer>
#include <QHash>
#include <QSet>
#include <QTimer>
#include <memory>

class RoleAddDlg;
class AssignRole;
class PagingDevice;
struct Role;

QT_BEGIN_NAMESPACE
namespace Ui { class RoleMgrPageClass; };
QT_END_NAMESPACE


class RoleMgrPage : public QWidget
{
	Q_OBJECT

public:
	RoleMgrPage(QWidget* parent = nullptr);
	~RoleMgrPage();

public slots:
	void on_searchBtn_clicked();
	void on_ResetBtn_clicked();
	void on_Renovate_clicked();
	void on_inverted_order_clicked();
	void on_delete_batch_clicked();
	void on_Confirm_clicked();
	void on_Add_clicked();
	void on_Hide_clicked();

protected:
	void showEvent(QShowEvent* event) override;

private:
	std::unique_ptr<Ui::RoleMgrPageClass> ui;
	QStandardItemModel* m_model{};
	PagingDevice* m_pager{};
	ListStateOverlay* m_stateOverlay{};
	// 新增 / 修改共用同一个弹窗实例，按 setRole(nullptr / 角色) 切态
	QPointer<RoleAddDlg> m_addDlg{};
	// 操作列「分配」弹窗（Coating 摘 parent 后手动释放）
	QPointer<AssignRole> m_assignDlg{};

	bool m_descending{ false };
	bool m_batchSelectMode{ false };

	//最近一次查询条件：翻页、排序翻转时按它重查数据
	QString m_keyword;
	QString m_state;       // "" 全部 / "1" 正常 / "0" 禁用
	QString m_roleName;   // 下拉选中「超级管理员」时按名称精确过滤

	//翻过的页数据留在内存里，跳转时直接命中、不查库
	QHash<int, QList<std::shared_ptr<Role>>> m_pageCache;

	// 搜索/翻页会连发多个异步查询，只接受最后一次的结果
	AsyncDb::Serial m_querySerial;
	// 输入防抖：连续打字只在停下 300ms 后触发一次查询
	QTimer m_searchTimer{};

	void reload();
	void loadPage(int page);
	// 缓存命中直接填模型；未命中后台查库，结果回来仍只填当前代次
	void requestPage(int page, quint64 token);
	// 从内存页缓存收集已有角色名/权限标识，供新增弹窗查重（不查数据库）
	void existingRoleKeys(QSet<QString>& names, QSet<QString>& keys) const;
	void setBatchSelectMode(bool enabled);
	// role 为空 = 新增，否则 = 修改；弹窗对象只创建一次，后续复用
	void openEditDlg(const std::shared_ptr<Role>& role);
	// 操作列「分配」：打开角色分配弹窗（顶部 Add 仍是新增角色）
	void openAssignDlg(const std::shared_ptr<Role>& role);
};
