#pragma once

#include "Common/Base/Singleton.hpp"
#include "Dao/RoleDao.h"
#include "Dao/RoleMenuDao.h"
#include "Dao/RoleUserDao.h"

#include <QList>
#include <QSet>
#include <memory>

/*
 * 角色服务层：给 RoleManagement 界面用。
 *  - 读操作按登录状态限制可见窗口（maxCount），不加超管闸门；
 *  - 增 / 改 / 删一律先静默校验 ContextHolder::isSuperAdmin()，
 *    与 UserService / MenuService 的只读策略保持一致：
 *    UI 的 requireSuperAdmin() 只负责弹窗提醒，业务层必须再兜一道防绕过；
 *  - 校验失败抛 std::runtime_error，由界面捕获后弹通知。
 */
class RoleService : public Singleton<RoleService>
{
	friend class Singleton<RoleService>;

public:
	RoleService();
	~RoleService();

	QList<std::shared_ptr<Role>> search_roles_page(int page, int pageSize,
		const QString& keyword = QString(),
		const QString& state = QString(),
		const QString& roleName = QString(),
		bool desc = false);

	qint64 search_roles_count(const QString& keyword = QString(),
		const QString& state = QString(),
		const QString& roleName = QString());

	// 新增：role_id 由库自增，creation_time / creator 由这里填
	bool insertRole(const std::shared_ptr<Role>& role);
	// 修改：内置超级管理员 / 教职员工角色不允许改 role_name / role_key
	bool updateRole(const std::shared_ptr<Role>& role);
	// 修改（带菜单授权）：同一事务更新 role 表并覆盖写 role_menu；menuIds 由 Service 按 perms 过滤
	bool updateRole(const std::shared_ptr<Role>& role, const QSet<quint32>& menuIds);
	// 删除：伪删除（user_state = 0）并在同一事务清空 role_menu，内置系统角色禁止删除
	bool deleteRoleById(qint32 id);

	// 角色的可读菜单（role_menu）：读取不设闸门，写入仅超管且按 role_key 过滤 perms
	QSet<quint32> menuIdsOfRole(qint32 roleId);
	bool setRoleMenus(qint32 roleId, const QSet<quint32>& menuIds);

	// 角色分配（role_user）：读取不设闸门，写入仅超管
	// toAdd = 本次新增勾选的用户，toRemove = 本次取消勾选的用户；两者都为空直接返回不写库。
	// 同一事务更新 role_user 与 user.remark，一个用户只能有一个角色。校验失败抛 std::runtime_error。
	QSet<qint32> userIdsOfRole(qint32 roleId);
	bool assignUsersToRole(const std::shared_ptr<Role>& role,
		const QSet<qint32>& toAdd, const QSet<qint32>& toRemove);

private:
	// 超级管理员不限（INT_MAX），普通用户 500
	int maxCount();
	QString currentActor() const;

	std::shared_ptr<RoleDao> m_dao{ RoleDao::instance() };
	std::shared_ptr<RoleMenuDao> m_menuDao{ RoleMenuDao::instance() };
	std::shared_ptr<RoleUserDao> m_userRoleDao{ RoleUserDao::instance() };
};
