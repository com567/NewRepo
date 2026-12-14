#pragma once

#include "Common/Base/Singleton.hpp"
#include "SqlConnection.hpp"

#include <QSet>
#include <QSqlDatabase>
#include <QString>
#include <memory>

struct User;

// role_user 关联表 DAO（表结构见 D:/Desktop/role_user.sql）。
// 业务约定：一个用户只能有一个角色。写入时先删该用户全部旧绑定再插新绑定，用代码保证；
// 建议库侧补 CREATE UNIQUE INDEX uk_role_user_user ON role_user(user_id)。
// 所有方法收显式 con：分配时 role_user 与 user.remark 必须共用同一连接上的同一事务。
class RoleUserDao : public Singleton<RoleUserDao>
{
	friend class Singleton<RoleUserDao>;

public:
	RoleUserDao();
	~RoleUserDao();

	QSet<qint32> userIdsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());

	// 单角色约束下至多一个，没有绑定返回 -1
	qint32 roleIdOfUser(qint32 userId, const QSqlDatabase& con = getConnection());

	// 无事务原语，供事务入口复用，不要单独拿去写库
	bool deletePairsOfRole(qint32 roleId, const QSqlDatabase& con = getConnection());
	bool deletePairsOfUser(qint32 userId, const QSqlDatabase& con = getConnection());
	bool insertPair(qint32 roleId, qint32 userId, const QSqlDatabase& con = getConnection());

	// 同事务只提交变化：toAdd 先删旧绑定（保证单角色）再插新并写 remark；
	// toRemove 删绑定并清 remark。两集合都空时直接返回 true，不发 SQL。
	// roleRemark 由 Service 按 role_key 映射；写权限只认 remark，只改关联表不给权限。
	bool assignUsersToRole(qint32 roleId, const QSet<qint32>& toAdd,
		const QSet<qint32>& toRemove, const QString& roleRemark,
		const QSqlDatabase& con = getConnection());

	/*
	 * 用户表 + 角色绑定的组合写入口：user 表与 role_user 必须同事务，
	 * 否则会出现「user.remark 说他是管理员、role_user 里却没有他」这种半截权限数据。
	 * roleName 传角色名（user.remark 同口径），空串 = 普通用户。
	 * 角色名 -> role_id 一律查 role 表，业务层不要写死 1/2/3。
	 */
	bool insertUserWithRole(const std::shared_ptr<User>& user, const QString& roleName,
		const QSqlDatabase& con = getConnection());
	bool updateUserWithRole(const std::shared_ptr<User>& user, const QString& roleName,
		const QSqlDatabase& con = getConnection());

	// 自助注册 + 默认角色绑定：account 语义与 UserDao::register_user 一致（昵称）
	bool registerUserWithRole(const QString& account, const QString& password,
		const QSqlDatabase& con = getConnection());

	// 把用户绑到指定角色名的角色上（覆盖旧绑定，保持单角色）。不开事务，只供上面几个入口复用。
	bool bindRoleOfUserInTx(qint32 userId, const QString& roleName, const QSqlDatabase& con);
};
