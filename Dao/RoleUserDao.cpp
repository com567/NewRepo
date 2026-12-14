#include "RoleUserDao.h"
#include "ContextHolder.h"
#include "Dao/RoleDao.h"
#include "Dao/UserDao.h"

#include <QDebug>
#include <QSqlQuery>

RoleUserDao::RoleUserDao()
{
}

RoleUserDao::~RoleUserDao()
{
}

QSet<qint32> RoleUserDao::userIdsOfRole(qint32 roleId, const QSqlDatabase& con)
{
	QSet<qint32> ids;
	if (roleId <= 0) {
		return ids;
	}
	QSqlQuery query(con);
	query.prepare(QStringLiteral("SELECT user_id FROM role_user WHERE role_id = ?"));
	query.addBindValue(roleId);
	if (!query.exec()) {
		qDebug() << "RoleUserDao::userIdsOfRole error:" << query.lastError().text();
		return ids;
	}
	while (query.next()) {
		ids.insert(query.value(0).toInt());
	}
	return ids;
}

qint32 RoleUserDao::roleIdOfUser(qint32 userId, const QSqlDatabase& con)
{
	if (userId <= 0) {
		return -1;
	}
	QSqlQuery query(con);
	query.prepare(QStringLiteral(
		"SELECT role_id FROM role_user WHERE user_id = ? ORDER BY role_id LIMIT 1"));
	query.addBindValue(userId);
	if (!query.exec()) {
		qDebug() << "RoleUserDao::roleIdOfUser error:" << query.lastError().text();
		return -1;
	}
	return query.next() ? query.value(0).toInt() : -1;
}

bool RoleUserDao::deletePairsOfRole(qint32 roleId, const QSqlDatabase& con)
{
	if (roleId <= 0) {
		return false;
	}
	QSqlQuery query(con);
	query.prepare(QStringLiteral("DELETE FROM role_user WHERE role_id = ?"));
	query.addBindValue(roleId);
	if (!query.exec()) {
		qDebug() << "RoleUserDao::deletePairsOfRole error:" << query.lastError().text();
		return false;
	}
	return true;
}

bool RoleUserDao::deletePairsOfUser(qint32 userId, const QSqlDatabase& con)
{
	if (userId <= 0) {
		return false;
	}
	QSqlQuery query(con);
	query.prepare(QStringLiteral("DELETE FROM role_user WHERE user_id = ?"));
	query.addBindValue(userId);
	if (!query.exec()) {
		qDebug() << "RoleUserDao::deletePairsOfUser error:" << query.lastError().text();
		return false;
	}
	return true;
}

bool RoleUserDao::insertPair(qint32 roleId, qint32 userId, const QSqlDatabase& con)
{
	if (roleId <= 0 || userId <= 0) {
		return false;
	}
	QSqlQuery query(con);
	query.prepare(QStringLiteral("INSERT INTO role_user (role_id, user_id) VALUES (?, ?)"));
	query.addBindValue(roleId);
	query.addBindValue(userId);
	if (!query.exec()) {
		qDebug() << "RoleUserDao::insertPair error:" << query.lastError().text();
		return false;
	}
	return true;
}

bool RoleUserDao::assignUsersToRole(qint32 roleId, const QSet<qint32>& toAdd,
	const QSet<qint32>& toRemove, const QString& roleRemark, const QSqlDatabase& con)
{
	if (roleId <= 0) {
		return false;
	}
	// 没有任何变化：连事务都不开，一条 SQL 都不发
	if (toAdd.isEmpty() && toRemove.isEmpty()) {
		return true;
	}

	// 复制一份非常量连接：transaction()/commit() 不是 const 成员
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "RoleUserDao::assignUsersToRole transaction failed:" << db.lastError().text();
		return false;
	}

	auto* userDao = UserDao::instance();
	// 只处理新增勾选的人：先删其所有旧绑定（保证单角色），再插新绑定并同步 remark
	for (const qint32 userId : toAdd) {
		if (userId <= 0) {
			continue;
		}
		if (!deletePairsOfUser(userId, db) || !insertPair(roleId, userId, db)) {
			db.rollback();
			return false;
		}
		// 写权限只认 remark，必须和 role_user 在同一事务里同步
		if (!userDao || !userDao->modify_remark(userId, roleRemark, db)) {
			db.rollback();
			return false;
		}
	}

	// 只处理取消勾选的人：删绑定并清 remark，回落普通用户
	for (const qint32 userId : toRemove) {
		if (userId <= 0) {
			continue;
		}
		if (!deletePairsOfUser(userId, db)) {
			db.rollback();
			return false;
		}
		if (!userDao || !userDao->modify_remark(userId, QString(), db)) {
			db.rollback();
			return false;
		}
	}

	if (!db.commit()) {
		qDebug() << "RoleUserDao::assignUsersToRole commit failed:" << db.lastError().text();
		db.rollback();
		return false;
	}
	return true;
}

bool RoleUserDao::bindRoleOfUserInTx(qint32 userId, const QString& roleName, const QSqlDatabase& con)
{
	if (userId <= 0) {
		return false;
	}
	/*
	 * remark 存的是角色名，role_user 存的是 role_id：两者由同一份 role 表决定，
	 * 所以角色名一律回表查 id，业务层不许写死 1/2/3（role_id 是自增的，早晚错位）。
	 * 空角色名 = 普通用户，与 user.remark 写 NULL 的口径一致。
	 */
	const QString name = roleName.trimmed().isEmpty()
		? ContextHolder::normalRole()
		: roleName.trimmed();
	auto role = RoleDao::instance()->search_by_name(name, con);
	if (!role || role->role_id <= 0) {
		// 兜底角色缺失时不阻断主流程（remark 为空本身就等于普通用户），
		// 但特权角色查不到必须失败，否则「说是管理员、其实没有任何菜单」更糟。
		if (name == ContextHolder::normalRole()) {
			qDebug() << "RoleUserDao::bindRoleOfUserInTx 默认角色缺失，跳过绑定：" << name;
			return true;
		}
		qDebug() << "RoleUserDao::bindRoleOfUserInTx role not found:" << name;
		return false;
	}
	// 停用角色不再分配：MenuDao 只认 user_state <> 0 的角色，绑了也进不了任何菜单
	if (role->user_state == 0) {
		qDebug() << "RoleUserDao::bindRoleOfUserInTx role disabled:" << name;
		return false;
	}

	// 单角色：先删该用户全部旧绑定再插新绑定，与 assignUsersToRole 同一口径
	if (!deletePairsOfUser(userId, con)) {
		return false;
	}
	return insertPair(role->role_id, userId, con);
}

bool RoleUserDao::insertUserWithRole(const std::shared_ptr<User>& user, const QString& roleName,
	const QSqlDatabase& con)
{
	if (!user) {
		return false;
	}

	// 两表要么一起成功要么一起回滚，整条链路共用同一条连接上的同一个事务
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "RoleUserDao::insertUserWithRole transaction failed:" << db.lastError().text();
		return false;
	}

	// 1) 写 user 表；insert_user 内部回填自增 id
	auto* userDao = UserDao::instance();
	if (!userDao || !userDao->insert_user(user, db)) {
		db.rollback();
		return false;
	}
	if (user->id <= 0) {
		qDebug() << "RoleUserDao::insertUserWithRole: user id not filled, rollback";
		db.rollback();
		return false;
	}

	// 2) 按 remark 查 role 表拿 role_id，写 role_user
	if (!bindRoleOfUserInTx(user->id, roleName, db)) {
		db.rollback();
		return false;
	}

	if (!db.commit()) {
		qDebug() << "RoleUserDao::insertUserWithRole commit failed:" << db.lastError().text();
		db.rollback();
		return false;
	}
	return true;
}

bool RoleUserDao::updateUserWithRole(const std::shared_ptr<User>& user, const QString& roleName,
	const QSqlDatabase& con)
{
	if (!user || user->id <= 0) {
		return false;
	}

	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "RoleUserDao::updateUserWithRole transaction failed:" << db.lastError().text();
		return false;
	}

	// 1) 更新 user 表（remark 也在这一条里改）
	auto* userDao = UserDao::instance();
	if (!userDao || !userDao->update_user(user, db)) {
		db.rollback();
		return false;
	}

	// 2) 角色可能被改过：role_user 必须跟着换，否则 remark 与绑定表说不一致
	if (!bindRoleOfUserInTx(user->id, roleName, db)) {
		db.rollback();
		return false;
	}

	if (!db.commit()) {
		qDebug() << "RoleUserDao::updateUserWithRole commit failed:" << db.lastError().text();
		db.rollback();
		return false;
	}
	return true;
}

bool RoleUserDao::registerUserWithRole(const QString& account, const QString& password,
	const QSqlDatabase& con)
{
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "RoleUserDao::registerUserWithRole transaction failed:" << db.lastError().text();
		return false;
	}

	// 1) 写 user 表（账号随机生成，id 回填到 newId）
	qint32 newId = 0;
	auto* userDao = UserDao::instance();
	if (!userDao || !userDao->register_user(account, password, db, &newId)) {
		db.rollback();
		return false;
	}
	if (newId <= 0) {
		qDebug() << "RoleUserDao::registerUserWithRole: user id not filled, rollback";
		db.rollback();
		return false;
	}

	// 2) 自注册一律落到普通用户，role_user 与 user.remark(NULL) 保持一致
	if (!bindRoleOfUserInTx(newId, QString(), db)) {
		db.rollback();
		return false;
	}

	if (!db.commit()) {
		qDebug() << "RoleUserDao::registerUserWithRole commit failed:" << db.lastError().text();
		db.rollback();
		return false;
	}
	return true;
}
