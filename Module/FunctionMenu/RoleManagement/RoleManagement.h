#pragma once

#include "ui_RoleManagement.h"

#include <QStandardItemModel>
#include <QWidget>
#include <QPointer>
#include <QHash>
#include <memory>

class RoleEditDlg;
class MsgBox;
class PagingDevice;
struct Role;

QT_BEGIN_NAMESPACE
namespace Ui { class RoleManagementClass; };
QT_END_NAMESPACE

/*
 * 角色管理主界面。布局、表格委托、分页缓存、批量选择列都复用 UserManagement 的做法：
 *  - 选择框独占第 0 列（75px），由 cpp 内的 CheckBoxDelegate 居中绘制；
 *  - 状态列 MappingDelegate 映射成胶囊，操作列 ButtonDelegate 画三个按钮；
 *  - 翻页数据按条件缓存在内存里，条件/排序一变就整体失效。
 *
 * 只读策略：普通用户只能看，新增 / 修改 / 删除 / 批量删除全部走
 * ContextHolder::requireSuperAdmin()，RoleService 里再兜一道 isSuperAdmin()。
 */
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
	QPointer<RoleEditDlg> m_editDlg{};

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
	void setBatchSelectMode(bool enabled);
	QPointer<MsgBox> m_delMsgBox();
	// role 为空 = 新增，否则 = 修改；弹窗对象只创建一次，后续复用
	void openEditDlg(const std::shared_ptr<Role>& role);
};
