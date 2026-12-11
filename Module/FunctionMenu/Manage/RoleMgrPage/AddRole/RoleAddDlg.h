#pragma once

#include "ui_RoleAddDlg.h"
#include "Common/Utils/AsyncDbTask.hpp"

#include <QSet>
#include <QWidget>
#include <memory>

struct Role;
class QStandardItemModel;

QT_BEGIN_NAMESPACE
namespace Ui { class RoleAddDlgClass; };
QT_END_NAMESPACE

/*
 * 角色新增 / 修改共用一个弹窗，格式对齐 MenuAddDlg：
 *   setRole(nullptr)  → 新增态：角色名称、权限标识必填
 *   setRole(已有角色) → 修改态：读取原值，内置超管角色的名称/标识/状态置只读
 * 保存按态走 RoleService::insertRole / updateRole；role_id / creation_time /
 * creator / is_unsubscribe 这些系统字段由 Service 统一填，界面不碰。
 */
class RoleAddDlg : public QWidget
{
	Q_OBJECT

public:
	explicit RoleAddDlg(QWidget* parent = nullptr);
	~RoleAddDlg();

	void setRole(const std::shared_ptr<Role>& role);
	bool isCreate() const { return m_isCreate; }
	// 查重用：页面把内存里已有的角色名/权限标识传进来，新增保存前直接比对，不再查数据库
	void setExistingKeys(const QSet<QString>& names, const QSet<QString>& keys);

signals:
	// 保存成功后发出，RoleMgrPage 收到后刷新列表（新增/修改共用）
	void sig_saved();

public slots:
	void on_define_clicked();
	void on_remove_clicked();

private:
	static QString titleHtml(const QString& text);
	// 可读列表：TreeView 菜单树，列出全部菜单；勾选表示当前角色可查看该菜单
	void rebuildMenuList();
	QSet<quint32> checkedMenuIds() const;
	void onKeyChanged(const QString& text);

	std::unique_ptr<Ui::RoleAddDlgClass> ui;
	QStandardItemModel* m_menuModel{};
	std::shared_ptr<Role> m_role{};
	bool m_isCreate{ true };
	bool m_builtin{ false };   // 系统角色（admin / teacher），禁止改名/改标识/停用
	QSet<QString> m_existingNames;
	QSet<QString> m_existingKeys;
	// 下拉切换菜单标识、复用弹窗切态都会重发查询，只接受最后一次结果
	AsyncDb::Serial m_menuSerial;
	AsyncDb::Serial m_sortSerial;
};
