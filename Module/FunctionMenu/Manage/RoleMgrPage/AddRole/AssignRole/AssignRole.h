#pragma once

#include "ui_AssignRole.h"
#include "Common/Utils/AsyncDbTask.hpp"

#include <QSet>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QWidget>
#include <memory>

struct Role;

/*
 * 角色分配弹窗：列出所有用户，勾选 = 已拥有该角色。
 * 保存走 confirmSuperAdminWriteAsync：超管确认后关窗，后台在
 * role_user 与 Taoist_temple_user 两张表上同一事务覆盖写入。
 */
class AssignRole : public QWidget
{
	Q_OBJECT

public:
	explicit AssignRole(QWidget* parent = nullptr);
	~AssignRole();

	// 传入要分配的角色；每次打开都重新后台加载用户与当前勾选状态
	void setRole(const std::shared_ptr<Role>& role);

signals:
	// 分配成功后通知角色页刷新
	void sig_saved();

public slots:
	void on_define_clicked();
	void on_remove_clicked();
	// 搜索按钮 / 回车：把输入框文本应用到内存代理模型
	void on_searchBtn_clicked();

private:
	std::unique_ptr<Ui::AssignRoleClass> ui;
	QStandardItemModel* m_model{};
	// 搜索代理：只影响视图显示，源 model 保持全量；保存时遍历源 model，隐藏行的勾选不丢
	QSortFilterProxyModel* m_proxy{};
	std::shared_ptr<Role> m_role{};
	// 打开弹窗时的初始勾选快照：保存时只提交与它的差异，无变化不写库
	QSet<qint32> m_initialChecked;
	// 用户列表没加载完时不允许保存，否则空列表会被当成「取消所有人的角色」
	bool m_loaded{ false };
	// 复用弹窗切态会重发查询，只接受最后一次结果
	AsyncDb::Serial m_querySerial;
};
