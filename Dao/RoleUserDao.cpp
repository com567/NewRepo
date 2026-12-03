#include "RoleUserDao.h"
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
