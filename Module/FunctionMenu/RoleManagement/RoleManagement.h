#pragma once

#include "ui_RoleManagement.h"

#include <QStandardItemModel>
#include <QWidget>
#include <QPointer>
#include <QHash>
#include <QSet>
#include <memory>

class RoleAddDlg;
class MsgBox;
class PagingDevice;
struct Role;

QT_BEGIN_NAMESPACE
namespace Ui { class RoleManagementClass; };
QT_END_NAMESPACE


class RoleManagement : public QWidget
{
	Q_OBJECT

public:
	RoleManagement(QWidget* parent = nullptr);
	~RoleManagement();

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
	Ui::RoleManagementClass* ui;
	QStandardItemModel* m_model{};
	PagingDevice* m_pager{};
	QPointer<MsgBox> m_msgBox{};
	QPointer<MsgBox> m_batchDeleteMsgBox{};
	// 新增 / 修改共用同一个弹窗实例，按 setRole(nullptr / 角色) 切态
	QPointer<RoleAddDlg> m_addDlg{};

	bool m_descending{ false };
	bool m_batchSelectMode{ false };

	//最近一次查询条件：翻页、排序翻转时按它重查数据
	QString m_keyword;
	QString m_state;       // "" 全部 / "1" 正常 / "0" 禁用
	QString m_roleName;   // 下拉选中「超级管理员」时按名称精确过滤

	//翻过的页数据留在内存里，跳转时直接命中、不查库
	QHash<int, QList<std::shared_ptr<Role>>> m_pageCache;

	void reload();
	void loadPage(int page);
	// 从内存页缓存收集已有角色名/权限标识，供新增弹窗查重（不查数据库）
	void existingRoleKeys(QSet<QString>& names, QSet<QString>& keys) const;
	void setBatchSelectMode(bool enabled);
	QPointer<MsgBox> m_delMsgBox();
	// role 为空 = 新增，否则 = 修改；弹窗对象只创建一次，后续复用
	void openEditDlg(const std::shared_ptr<Role>& role);
};
