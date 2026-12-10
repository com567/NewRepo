#pragma once

#include "Common/Base/Singleton.hpp"
#include "Domain/Entity/Role.hpp"
#include "Domain/Entity/RoleMenu.hpp"
#include "SqlConnection.hpp"

#include <QList>
#include <QSet>
#include <QSqlDatabase>
#include <memory>

// role_menu 关联表 DAO（联合主键 role_id + menu_id，表结构见 D:/Desktop/role_menu.sql）。
// 职责：RoleDao 管 role 表，本类只管授权 ID 对；角色增删改的两表/三表一致性由
// insertRoleWithMenus / updateRoleWithMenus / deleteRoleWithMenus 在同一事务内完成。
// 所有方法都收显式 con：调用方必须用同一个 QSqlDatabase 贯穿事务，否则连接被换掉事务就断了。
class RoleMenuDao : public Singleton<RoleMenuDao>
{
	friend class Singleton<RoleMenuDao>;

public:
	RoleMenuDao();
	~RoleMenuDao();

	// 授权对实体；权限 perms 由 Service 层再过滤
	QList<RoleMenu> pairsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());

	// 由 pairsOfRole 转成菜单 ID 列表
	QList<qint32> menuIdsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());

	// 纯插入/删除授权对，不自己开事务：调用方负责事务边界
	bool insertPairs(qint32 roleId, const QList<qint32>& menuIds,
		const QSqlDatabase& con = getConnection());
	bool insertPairs(const QList<RoleMenu>& pairs, const QSqlDatabase& con = getConnection());
	bool deletePairsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());

	// 覆盖式写入（事务内先删旧再插新），单独改授权时用
	bool replacePairs(qint32 roleId, const QList<qint32>& menuIds,
		const QSqlDatabase& con = getConnection());

	// 新增角色：同事务写 role + role_menu，并回填自增 role_id。
	// role->menu_ids 由 RoleService 按 role_key + perms 过滤好，DAO 不判权限。
	bool insertRoleWithMenus(const std::shared_ptr<Role>& role,
		const QSqlDatabase& con = getConnection());

	// 修改角色：同事务更新 role + 覆盖 role_menu
	bool updateRoleWithMenus(const std::shared_ptr<Role>& role, const QList<qint32>& menuIds,
		const QSqlDatabase& con = getConnection());

	// 删除（停用）角色：同事务伪删 role、清 role_menu、清 role_user 及相关用户 remark。
	// 任一步失败回滚。
	bool deleteRoleWithMenus(qint32 roleId, const QSqlDatabase& con = getConnection());

private:
	// 无事务的覆盖写实现，供 replacePairs / updateRoleWithMenus 复用
	bool replacePairsInTx(qint32 roleId, const QList<qint32>& menuIds, const QSqlDatabase& con);
};
