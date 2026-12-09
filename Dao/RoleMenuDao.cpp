#include "RoleMenuDao.h"
#include "Dao/RoleDao.h"
#include "Dao/RoleUserDao.h"
#include "Dao/UserDao.h"

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariantList>

namespace {

	const QString& roleMenuTable()
	{
		static const QString name = QStringLiteral("role_menu");
		return name;
	}

	bool execQuery(QSqlQuery& query, const QString& sql, const QVariantList& binds, const char* tag)
	{
		if (!query.prepare(sql)) {
			qDebug() << tag << "prepare failed:" << query.lastError().text();
			return false;
		}
		for (const QVariant& value : binds) {
			query.addBindValue(value);
		}
		if (!query.exec()) {
			qDebug() << tag << "exec failed:" << query.lastQuery() << query.lastError().text();
			return false;
		}
		return true;
	}

}   // namespace

RoleMenuDao::RoleMenuDao() {}
RoleMenuDao::~RoleMenuDao() {}

QList<RoleMenu> RoleMenuDao::pairsOfRole(qint32 roleId, const QSqlDatabase& con)
{
	QList<RoleMenu> pairs;
	if (roleId <= 0) {
		return pairs;
	}

	QSqlQuery query(con);
	const QString sql = QStringLiteral("SELECT role_id, menu_id FROM ") + roleMenuTable()
		+ QStringLiteral(" WHERE role_id = ? ORDER BY menu_id");
	if (!execQuery(query, sql, QVariantList{ roleId }, "RoleMenuDao::pairsOfRole")) {
		return pairs;
	}
	while (query.next()) {
		pairs.append(RoleMenu{ query.value(0).toInt(), query.value(1).toInt() });
	}
	return pairs;
}

QList<qint32> RoleMenuDao::menuIdsOfRole(qint32 roleId, const QSqlDatabase& con)
{
	return RoleMenu::toMenuIds(pairsOfRole(roleId, con));
}

bool RoleMenuDao::insertPairs(qint32 roleId, const QList<qint32>& menuIds, const QSqlDatabase& con)
{
	if (roleId <= 0) {
		return false;
	}
	return insertPairs(RoleMenu::fromIds(roleId, menuIds), con);
}

bool RoleMenuDao::insertPairs(const QList<RoleMenu>& pairs, const QSqlDatabase& con)
{
	if (pairs.isEmpty()) {
		return true;   // 没有勾选任何菜单也是合法的，只是不写关联行
	}

	QSqlQuery query(con);
	if (!query.prepare(QStringLiteral("INSERT INTO ") + roleMenuTable()
		+ QStringLiteral(" (role_id, menu_id) VALUES (?, ?)"))) {
		qDebug() << "RoleMenuDao::insertPairs prepare failed:" << query.lastError().text();
		return false;
	}
	for (const auto& pair : pairs) {
		if (!pair.isValid()) {
			continue;
		}
		query.addBindValue(pair.role_id);
		query.addBindValue(pair.menu_id);
		if (!query.exec()) {
			qDebug() << "RoleMenuDao::insertPairs exec failed:" << query.lastError().text();
			return false;
		}
	}
	return true;
}

bool RoleMenuDao::deletePairsOfRole(qint32 roleId, const QSqlDatabase& con)
{
	if (roleId <= 0) {
		return false;
	}

	QSqlQuery query(con);
	return execQuery(query, QStringLiteral("DELETE FROM ") + roleMenuTable()
		+ QStringLiteral(" WHERE role_id = ?"), QVariantList{ roleId },
		"RoleMenuDao::deletePairsOfRole");
}

bool RoleMenuDao::replacePairsInTx(qint32 roleId, const QList<qint32>& menuIds, const QSqlDatabase& con)
{
	// 调用方必须已开事务，本函数自己不 commit / rollback
	QSqlQuery del(con);
	if (!execQuery(del, QStringLiteral("DELETE FROM ") + roleMenuTable()
		+ QStringLiteral(" WHERE role_id = ?"), QVariantList{ roleId },
		"RoleMenuDao::replacePairsInTx delete")) {
		return false;
	}
	return insertPairs(roleId, menuIds, con);
}

bool RoleMenuDao::replacePairs(qint32 roleId, const QList<qint32>& menuIds, const QSqlDatabase& con)
{
	if (roleId <= 0) {
		return false;
	}

	// QSqlDatabase::transaction() 不是 const，拷一份共享同一个 driver 来开事务
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "RoleMenuDao::replacePairs transaction failed:" << db.lastError().text();
		return false;
	}

	if (!replacePairsInTx(roleId, menuIds, db)) {
		db.rollback();
		return false;
	}

	if (!db.commit()) {
		qDebug() << "RoleMenuDao::replacePairs commit failed:" << db.lastError().text();
		db.rollback();
		return false;
	}
	return true;
}

bool RoleMenuDao::insertRoleWithMenus(const std::shared_ptr<Role>& role, const QSqlDatabase& con)
{
	if (!role) {
		return false;
	}

	// 两表要么一起成功，要么一起回滚；整条链路用同一个 db，不能中途 getConnection()
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "RoleMenuDao::insertRoleWithMenus transaction failed:" << db.lastError().text();
		return false;
	}

	// 1) 写 role 表；insert_role 内部用 query.lastInsertId() 回填 role->role_id
	if (!RoleDao::instance()->insert_role(role, db)) {
		db.rollback();
		return false;
	}
	if (role->role_id <= 0) {
		qDebug() << "RoleMenuDao::insertRoleWithMenus: role_id not filled, rollback";
		db.rollback();
		return false;
	}

	// 2) 写 role_menu；menu_ids 已经由 Service 按 perms 过滤过
	if (!insertPairs(role->role_id, role->menu_ids, db)) {
		db.rollback();
		return false;
	}

	if (!db.commit()) {
		qDebug() << "RoleMenuDao::insertRoleWithMenus commit failed:" << db.lastError().text();
		db.rollback();
		return false;
	}
	return true;
}

bool RoleMenuDao::updateRoleWithMenus(const std::shared_ptr<Role>& role,
	const QList<qint32>& menuIds, const QSqlDatabase& con)
{
	if (!role || role->role_id <= 0) {
		return false;
	}

	// role 表与 role_menu 必须共用一条连接上的同一个事务
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "RoleMenuDao::updateRoleWithMenus transaction failed:" << db.lastError().text();
		return false;
	}

	// 1) 更新 role 表
	if (!RoleDao::instance()->update_role(role, db)) {
		db.rollback();
		return false;
	}

	// 2) 覆盖写 role_menu； delete + insert 在同一事务内，不另开事务
	if (!replacePairsInTx(role->role_id, menuIds, db)) {
		db.rollback();
		return false;
	}

	if (!db.commit()) {
		qDebug() << "RoleMenuDao::updateRoleWithMenus commit failed:" << db.lastError().text();
		db.rollback();
		return false;
	}
	return true;
}

bool RoleMenuDao::deleteRoleWithMenus(qint32 roleId, const QSqlDatabase& con)
{
	if (roleId <= 0) {
		return false;
	}

	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "RoleMenuDao::deleteRoleWithMenus transaction failed:" << db.lastError().text();
		return false;
	}

	// 1) 伪删除 role（user_state = 0）
	if (!RoleDao::instance()->delete_role_by_id(roleId, db)) {
		db.rollback();
		return false;
	}

	// 2) 清掉该角色的全部授权对，避免停用后 role_menu 残留脏数据
	if (!deletePairsOfRole(roleId, db)) {
		db.rollback();
		return false;
	}

	// 3) 三表联动：先记下受影响用户，删 role_user 绑定后把 remark 清空。
	// remark 决定实际写权限，角色都删了还留着旧 remark 会导致权限悬空。
	auto* userRoleDao = RoleUserDao::instance();
	auto* userDao = UserDao::instance();
	const QSet<qint32> affectedUsers = userRoleDao->userIdsOfRole(roleId, db);
	if (!userRoleDao->deletePairsOfRole(roleId, db)) {
		db.rollback();
		return false;
	}
	for (qint32 userId : affectedUsers) {
		if (!userDao || !userDao->modify_remark(userId, QString(), db)) {
			db.rollback();
			return false;
		}
	}

	if (!db.commit()) {
		qDebug() << "RoleMenuDao::deleteRoleWithMenus commit failed:" << db.lastError().text();
		db.rollback();
		return false;
	}
	return true;
}
