#pragma once

#include "Common/Base/Singleton.hpp"
#include "Dao/RoleDao.h"
#include "Dao/RoleMenuDao.h"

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
	// 修改：内置超级管理员角色不允许改 role_name / role_key
	bool updateRole(const std::shared_ptr<Role>& role);
	// 删除：伪删除（user_state = 0），内置超级管理员角色禁止删除
	bool deleteRoleById(qint32 id);

	// 角色的可读菜单（role_menu）：读取不设闸门，写入仅超管且按 role_key 过滤 perms
	QSet<quint32> menuIdsOfRole(qint32 roleId);
	bool setRoleMenus(qint32 roleId, const QSet<quint32>& menuIds);

private:
	int maxCount();
	QString currentActor() const;

	std::shared_ptr<RoleDao> m_dao{ RoleDao::instance() };
	std::shared_ptr<RoleMenuDao> m_menuDao{ RoleMenuDao::instance() };
};
