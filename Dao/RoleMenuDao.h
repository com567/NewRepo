#pragma once

#include "Common/Base/Singleton.hpp"
#include "Domain/Entity/Role.hpp"
#include "Domain/Entity/RoleMenu.hpp"
#include "SqlConnection.hpp"

#include <QList>
#include <QSet>
#include <QSqlDatabase>
#include <memory>

/*
 * role_menu 关联表专用 DAO。
 *
 * 表结构（见 D:/Desktop/role_menu.sql）：
 *   CREATE TABLE role_menu (
 *     role_id INT NOT NULL,
 *     menu_id INT NOT NULL,
 *     PRIMARY KEY (role_id, menu_id)
 *   );
 *
 * 职责边界：
 *  - RoleDao 只管 `role` 表；
 *  - 本类只管 role_menu 的 ID 对；
 *  - 新增 / 修改 / 删除角色都要同时改两张表，分别由
 *    insertRoleWithMenus() / updateRoleWithMenus() / deleteRoleWithMenus()
 *    在同一事务里完成，要么全成要么全回滚。
 *
 * 所有方法都接受显式 con：事务必须由调用方拿同一个 QSqlDatabase 贯穿到底，
 * 不能让内部再默认调 getConnection()（那会换连接，事务就断了）。
 */
class RoleMenuDao : public Singleton<RoleMenuDao>
{
	friend class Singleton<RoleMenuDao>;

public:
	RoleMenuDao();
	~RoleMenuDao();

	// role_menu 的授权对实体（只反映 role_menu，权限 perms 由 Service 层再过滤）
	QList<RoleMenu> pairsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());

	// 角色可读的菜单 ID：由 pairsOfRole 转成 id 列表，保持旧调用方不变
	QList<qint32> menuIdsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());

	// 纯插入 (role_id, menu_id) 对，不自己开事务：调用方负责事务边界。
	bool insertPairs(qint32 roleId, const QList<qint32>& menuIds,
		const QSqlDatabase& con = getConnection());
	bool insertPairs(const QList<RoleMenu>& pairs, const QSqlDatabase& con = getConnection());

	// 删除某角色的全部授权对，不自己开事务：调用方负责事务边界。
	bool deletePairsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());

	// 覆盖式写入：事务内先 DELETE 旧授权，再插入新授权（单独改授权时用）。
	bool replacePairs(qint32 roleId, const QList<qint32>& menuIds,
		const QSqlDatabase& con = getConnection());

	/*
	 * 新增角色完整流程：
	 *   1. 事务开始
	 *   2. RoleDao::insert_role(role, con) 写 `role` 表并回填自增 role_id
	 *   3. insertPairs(role_id, role->menu_ids, con) 写 role_menu
	 *   4. commit；任一步失败 rollback
	 *
	 * role->menu_ids 由 RoleService 按 role_key + Function_menu.perms 过滤好，
	 * DAO 不自己判权限。
	 */
	bool insertRoleWithMenus(const std::shared_ptr<Role>& role,
		const QSqlDatabase& con = getConnection());

	/*
	 * 修改角色完整流程（同一事务）：
	 *   1. RoleDao::update_role(role, con) 更新 `role` 表
	 *   2. DELETE 该角色旧 role_menu + INSERT 新 role_menu（menuIds 由 Service 按 perms 过滤好）
	 *   3. commit；任一步失败 rollback
	 */
	bool updateRoleWithMenus(const std::shared_ptr<Role>& role, const QList<qint32>& menuIds,
		const QSqlDatabase& con = getConnection());

	/*
	 * 删除（停用）角色完整流程（同一事务）：
	 *   1. RoleDao::delete_role_by_id(roleId, con) 把 role.user_state 置 0（伪删除）
	 *   2. DELETE FROM role_menu WHERE role_id = ?，清掉该角色的全部授权
	 *   3. DELETE FROM role_user WHERE role_id = ?，清掉该角色的全部用户绑定
	 *      同时把这些用户的 remark 清空（回落普通用户），避免「角色没了但 remark 还在」
	 *   4. commit；任一步失败 rollback
	 */
	bool deleteRoleWithMenus(qint32 roleId, const QSqlDatabase& con = getConnection());

private:
	// 覆盖写授权对的无事务实现，供 replacePairs 与 updateRoleWithMenus 复用
	bool replacePairsInTx(qint32 roleId, const QList<qint32>& menuIds, const QSqlDatabase& con);
};
