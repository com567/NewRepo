#pragma once

#include "Common/Base/Singleton.hpp"
#include "SqlConnection.hpp"

#include <QSet>
#include <QSqlDatabase>
#include <QString>

/*
 * role_user 关联表专用 DAO（表结构见 D:/Desktop/role_user.sql）：
 *   CREATE TABLE role_user (
 *     role_id INT NOT NULL,
 *     user_id INT NOT NULL,
 *     PRIMARY KEY (role_id, user_id)
 *   );
 *
 * 业务约定：一个用户只能有一个角色。线上表可能没有 UNIQUE(user_id)，
 * 这里在写入时先删该用户全部旧绑定再插新绑定，用代码保证单角色；
 * 建议库侧补 `CREATE UNIQUE INDEX uk_role_user_user ON role_user(user_id)`。
 *
 * 所有方法接受显式 con：分配时必须让 role_user 和 Taoist_temple_user
 * 共用同一条连接上的同一个事务，中途不能重新 getConnection()。
 */
class RoleUserDao : public Singleton<RoleUserDao>
{
	friend class Singleton<RoleUserDao>;

public:
	RoleUserDao();
	~RoleUserDao();

	// 绑定了指定角色的用户 id 集合
	QSet<qint32> userIdsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());

	// 用户当前绑定的角色 id；单角色约束下至多一个，没有绑定返回 -1
	qint32 roleIdOfUser(qint32 userId, const QSqlDatabase& con = getConnection());

	// 无事务原语，供事务入口复用（不要单独拿去写库）
	bool deletePairsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());
	bool deletePairsOfUser(qint32 userId, const QSqlDatabase& con = getConnection());
	bool insertPair(qint32 roleId, qint32 userId, const QSqlDatabase& con = getConnection());

	/*
	 * 一次分配完整流程（同一事务），只处理本次变化的用户：
	 *   1. toAdd：先删该用户所有旧绑定（保证单角色），插入目标角色绑定，
	 *      并把 Taoist_temple_user.remark 改成 roleRemark
	 *   2. toRemove：删掉 role_user 绑定并清空 remark（回落普通用户）
	 *   3. commit；任一步失败 rollback
	 * 两个集合都为空时直接返回 true：不开事务、不发一条 SQL。
	 *
	 * roleRemark 由 Service 按 role_key 映射（admin→超级管理员 / teacher→教职员工 / 其它→角色名）。
	 * 「写权限只看 remark」是现有口径，只改 role_user 不会给用户任何实际权限。
	 */
	bool assignUsersToRole(qint32 roleId, const QSet<qint32>& toAdd,
		const QSet<qint32>& toRemove, const QString& roleRemark,
		const QSqlDatabase& con = getConnection());
};
