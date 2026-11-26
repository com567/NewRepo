#include "RoleDao.h"
#include "DatabaseMap.h"

#include <QDate>
#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QVariantList>

namespace {

	const QString& table()
	{
		static const QString name = QString::fromUtf8(kRoleTableName);
		return name;
	}

	QString whereSql(const QStringList& parts)
	{
		if (parts.isEmpty()) {
			return QString();
		}
		return QStringLiteral(" WHERE ") + parts.join(QStringLiteral(" AND "));
	}

	// 三个查询入口共用的条件拼装：值全部走 ? 占位符，防注入
	void applyFilters(QStringList& parts, QVariantList& binds,
		const QString& keyword, const QString& state, const QString& roleName)
	{
		if (!keyword.isEmpty()) {
			parts.append(QStringLiteral("(role_name LIKE ? OR role_key LIKE ?)"));
			const QString like = QStringLiteral("%") + keyword + QStringLiteral("%");
			binds.append(like);
			binds.append(like);
		}
		if (!state.isEmpty()) {
			parts.append(QStringLiteral("user_state = ?"));
			binds.append(state.toInt());
		}
		if (!roleName.isEmpty()) {
			parts.append(QStringLiteral("role_name = ?"));
			binds.append(roleName);
		}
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

	// col 只由本文件内的字面量传入，不接收外部输入
	std::shared_ptr<Role> findBy(const QString& col, const QVariant& value, const QSqlDatabase& con)
	{
		QSqlQuery query(con);
		const QString sql = QStringLiteral("SELECT * FROM ") + table()
			+ QStringLiteral(" WHERE ") + col + QStringLiteral(" = ? LIMIT 1");
		if (!execQuery(query, sql, QVariantList{ value }, "RoleDao::findBy")) {
			return {};
		}
		if (!query.next()) {
			return {};
		}
		return orm::mysql::role::from(query);
	}

	QVariant nullIfEmpty(const QString& text)
	{
		if (text.isEmpty()) {
			return QVariant();   // 写 NULL，不写空串
		}
		return QVariant::fromValue(text);
	}

}   // namespace

RoleDao::RoleDao() {}
RoleDao::~RoleDao() {}

QList<std::shared_ptr<Role>> RoleDao::search_roles_page(int page, int pageSize, int max_size,
	const QString& keyword, const QString& state, const QString& roleName,
	bool desc, const QSqlDatabase& con)
{
	const int size = qMax(1, pageSize);
	const int offset = (qMax(1, page) - 1) * size;

	QStringList parts;
	QVariantList binds;
	applyFilters(parts, binds, keyword, state, roleName);

	const QString direction = desc ? QStringLiteral("DESC") : QStringLiteral("ASC");
	// 排序必须走 SQL：分页后每页只取一段，客户端排序会把页间顺序打乱
	const QString sql = QStringLiteral("SELECT * FROM ") + table() + whereSql(parts)
		+ QStringLiteral(" ORDER BY role_sort ") + direction
		+ QStringLiteral(", role_id ") + direction
		+ QStringLiteral(" LIMIT ") + QString::number(size)
		+ QStringLiteral(" OFFSET ") + QString::number(offset);

	QSqlQuery query(con);
	if (!execQuery(query, sql, binds, "RoleDao::search_roles_page")) {
		return {};
	}

	QList<std::shared_ptr<Role>> roles;
	const int remain = qMax(0, max_size - offset);
	while (query.next() && roles.size() < remain) {
		roles.append(orm::mysql::role::from(query));
	}
	return roles;
}

qint64 RoleDao::search_roles_count(int max_size,
	const QString& keyword, const QString& state, const QString& roleName,
	const QSqlDatabase& con)
{
	QStringList parts;
	QVariantList binds;
	applyFilters(parts, binds, keyword, state, roleName);

	QSqlQuery query(con);
	const QString sql = QStringLiteral("SELECT COUNT(*) FROM ") + table() + whereSql(parts);
	if (!execQuery(query, sql, binds, "RoleDao::search_roles_count") || !query.next()) {
		return 0;
	}
	return qMin(query.value(0).toLongLong(), static_cast<qint64>(max_size));
}

std::shared_ptr<Role> RoleDao::search_by_id(qint32 id, const QSqlDatabase& con)
{
	if (id <= 0) {
		return {};
	}
	return findBy(QStringLiteral("role_id"), id, con);
}

std::shared_ptr<Role> RoleDao::search_by_name(const QString& name, const QSqlDatabase& con)
{
	if (name.isEmpty()) {
		return {};
	}
	return findBy(QStringLiteral("role_name"), name, con);
}

std::shared_ptr<Role> RoleDao::search_by_key(const QString& key, const QSqlDatabase& con)
{
	if (key.isEmpty()) {
		return {};
	}
	return findBy(QStringLiteral("role_key"), key, con);
}

bool RoleDao::insert_role(const std::shared_ptr<Role>& role, const QSqlDatabase& con)
{
	if (!role || role->role_name.isEmpty()) {
		return false;
	}

	const QString sql = QStringLiteral("INSERT INTO ") + table()
		+ QStringLiteral(" (role_name, role_key, role_sort, creation_time, creator, "
			"update_by, user_state, is_unsubscribe, remark) "
			"VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");

	const QString creationTime = role->creation_time.isEmpty()
		? QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"))
		: role->creation_time;

	QVariantList binds;
	binds.append(role->role_name);
	binds.append(role->role_key);
	binds.append(static_cast<int>(role->role_sort));
	binds.append(creationTime);
	binds.append(role->creator.isEmpty() ? QVariant() : QVariant::fromValue(role->creator));
	binds.append(nullIfEmpty(role->update_by));
	binds.append(static_cast<int>(role->user_state));
	binds.append(static_cast<int>(role->is_unsubscribe));
	binds.append(nullIfEmpty(role->remark));

	QSqlQuery query(con);
	if (!execQuery(query, sql, binds, "RoleDao::insert_role")) {
		return false;
	}
	// 界面保存角色后要立刻写 role_menu，必须拿到自增 id
	const QVariant newId = query.lastInsertId();
	if (newId.isValid()) {
		role->role_id = newId.toInt();
	}
	return true;
}

QSet<quint32> RoleDao::menuIdsOfRole(qint32 roleId, const QSqlDatabase& con)
{
	QSet<quint32> ids;
	if (roleId <= 0) {
		return ids;
	}
	QSqlQuery query(con);
	if (!execQuery(query, QStringLiteral("SELECT menu_id FROM role_menu WHERE role_id = ?"),
		QVariantList{ roleId }, "RoleDao::menuIdsOfRole")) {
		return ids;
	}
	while (query.next()) {
		ids.insert(query.value(0).toUInt());
	}
	return ids;
}

bool RoleDao::setMenuIdsOfRole(qint32 roleId, const QSet<quint32>& menuIds, const QSqlDatabase& con)
{
	if (roleId <= 0) {
		return false;
	}

	// QSqlDatabase::transaction() 不是 const，拷一份共享同一个 driver 来开事务
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "RoleDao::setMenuIdsOfRole transaction failed:" << db.lastError().text();
		return false;
	}

	QSqlQuery del(db);
	if (!execQuery(del, QStringLiteral("DELETE FROM role_menu WHERE role_id = ?"),
		QVariantList{ roleId }, "RoleDao::setMenuIdsOfRole delete")) {
		db.rollback();
		return false;
	}

	QSqlQuery ins(db);
	if (!ins.prepare(QStringLiteral("INSERT INTO role_menu (role_id, menu_id) VALUES (?, ?)"))) {
		qDebug() << "RoleDao::setMenuIdsOfRole prepare failed:" << ins.lastError().text();
		db.rollback();
		return false;
	}
	for (quint32 menuId : menuIds) {
		ins.addBindValue(roleId);
		ins.addBindValue(static_cast<int>(menuId));
		if (!ins.exec()) {
			qDebug() << "RoleDao::setMenuIdsOfRole insert failed:" << ins.lastError().text();
			db.rollback();
			return false;
		}
	}
	return db.commit();
}

bool RoleDao::update_role(const std::shared_ptr<Role>& role, const QSqlDatabase& con)
{
	if (!role || role->role_id <= 0) {
		return false;
	}

	const QString sql = QStringLiteral("UPDATE ") + table()
		+ QStringLiteral(" SET role_name = ?, role_key = ?, role_sort = ?, "
			"update_by = ?, user_state = ?, remark = ? WHERE role_id = ?");

	QVariantList binds;
	binds.append(role->role_name);
	binds.append(role->role_key);
	binds.append(static_cast<int>(role->role_sort));
	binds.append(nullIfEmpty(role->update_by));
	binds.append(static_cast<int>(role->user_state));
	binds.append(nullIfEmpty(role->remark));
	binds.append(role->role_id);

	QSqlQuery query(con);
	// 不用 numRowsAffected 判成败：值没变化时 MySQL 返回 0 行，但 UPDATE 本身是成功的
	return execQuery(query, sql, binds, "RoleDao::update_role");
}

bool RoleDao::delete_role_by_id(qint32 id, const QSqlDatabase& con)
{
	if (id <= 0) {
		return false;
	}

	const QString sql = QStringLiteral("UPDATE ") + table()
		+ QStringLiteral(" SET user_state = 0 WHERE role_id = ?");
	QSqlQuery query(con);
	return execQuery(query, sql, QVariantList{ id }, "RoleDao::delete_role_by_id");
}
