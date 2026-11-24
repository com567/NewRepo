#pragma once

#include "ui_RoleEditDlg.h"

#include <QWidget>
#include <memory>

struct Role;

QT_BEGIN_NAMESPACE
namespace Ui { class RoleEditDlgClass; };
QT_END_NAMESPACE

/*
 * 角色新增 / 修改共用一个弹窗：
 *   setRole(nullptr)                 → 新增态
 *   setRole(已有角色)                 → 修改态
 * 内置超级管理员角色（role.sql 里的 '超级管理员' / 'admin'）的名称、
 * 权限标识和状态置为只读，避免把权限体系改坏。
 */
class RoleEditDlg : public QWidget
{
	Q_OBJECT

public:
	explicit RoleEditDlg(QWidget* parent = nullptr);
	~RoleEditDlg();

	void setRole(const std::shared_ptr<Role>& role);

signals:
	// 保存成功后发出，RoleManagement 收到后刷新列表
	void sig_updated();

public slots:
	void on_define_clicked();
	void on_remove_clicked();

private:
	Ui::RoleEditDlgClass* ui;
	std::shared_ptr<Role> m_role{};
	bool m_isCreate{ true };
	bool m_builtin{ false };
};
