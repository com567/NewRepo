#include "DeptDao.h"
#include "Dao/DatabaseMap.h"
#include "SqlBuilder.hpp"
#include <QDateTime>
#include <QSqlQuery>
#include <limits>
#include <stdexcept>

namespace {

	QString nowText()
	{
		return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
	}

}   // namespace

QList<std::shared_ptr<Dept>> DeptDao::GetAllDepts(const QSqlDatabase& con)
{
	SqlSelectBuilder sb(QStringLiteral("dept"));
	sb.whereEq(QStringLiteral("is_deleted"), 0)
		.orderBy(QStringLiteral("parent_id"))
		.orderBy(QStringLiteral("order_num"))
		.orderBy(QStringLiteral("dept_id"));
	if (!sb.exec(con)) {
		qDebug() << "DeptDao::GetAllDepts error";
		return {};
	}

	QList<std::shared_ptr<Dept>> list;
	while (sb.query().next()) {
		list.append(orm::mysql::dept::from(sb.query()));
	}
	return list;
}

std::shared_ptr<Dept> DeptDao::GetDeptById(quint32 id, const QSqlDatabase& con)
{
	SqlSelectBuilder sb(QStringLiteral("dept"));
	sb.whereEq(QStringLiteral("dept_id"), id)
		.whereEq(QStringLiteral("is_deleted"), 0);
	if (!sb.exec(con)) {
		qDebug() << "DeptDao::GetDeptById error";
		return nullptr;
	}
	if (!sb.query().next()) {
		return nullptr;
	}
	return orm::mysql::dept::from(sb.query());
}

std::shared_ptr<Dept> DeptDao::NameSearch(const QString& name, const QSqlDatabase& con)
{
	if (name.trimmed().isEmpty()) {
		return nullptr;
	}
	SqlSelectBuilder sb(QStringLiteral("dept"));
	sb.whereEq(QStringLiteral("dept_name"), name.trimmed())
		.whereEq(QStringLiteral("is_deleted"), 0);
	if (!sb.exec(con)) {
		qDebug() << "DeptDao::NameSearch error";
		return nullptr;
	}
	if (!sb.query().next()) {
		return nullptr;
	}
	return orm::mysql::dept::from(sb.query());
}

quint32 DeptDao::NextFreeId(quint32 lo, quint32 hi, const QSqlDatabase& con)
{
	SqlSelectBuilder sb(QStringLiteral("dept"));
	sb.column(QStringLiteral("dept_id"))
		.whereBetween(QStringLiteral("dept_id"), lo, hi)
		.orderBy(QStringLiteral("dept_id"));
	if (!sb.exec(con)) {
		qDebug() << "DeptDao::NextFreeId error";
		throw std::runtime_error("部门 ID 查询失败");
	}

	// 段内找第一个空洞；段满直接抛，调用方负责回滚
	quint32 expected = lo;
	while (sb.query().next()) {
		const quint32 id = sb.query().value(0).toUInt();
		if (id > expected) {
			return expected;
		}
		if (id == std::numeric_limits<quint32>::max()) {
			throw std::runtime_error("该等级部门 ID 已满");
		}
		expected = id + 1;
	}
	if (expected > hi) {
		throw std::runtime_error("该等级部门 ID 已满");
	}
	return expected;
}

quint16 DeptDao::MaxOrderNum(quint32 parentId, const QSqlDatabase& con)
{
	QSqlQuery query(con);
	// 刻意不加 is_deleted = 0：伪删除的行仍占着号，新增排到末尾
	query.prepare(QStringLiteral("SELECT COALESCE(MAX(order_num), 0) FROM dept WHERE parent_id = ?"));
	query.addBindValue(parentId);
	if (!query.exec() || !query.next()) {
		qDebug() << "DeptDao::MaxOrderNum error:" << query.lastError().text();
		return 0;
	}
	return static_cast<quint16>(query.value(0).toUInt());
}

QHash<quint32, quint16> DeptDao::GetMaxOrderNums(const QSqlDatabase& con)
{
	QHash<quint32, quint16> result;
	QSqlQuery query(con);
	if (!query.exec(QStringLiteral(
		"SELECT parent_id, MAX(order_num) FROM dept GROUP BY parent_id"))) {
		qDebug() << "DeptDao::GetMaxOrderNums error:" << query.lastError().text();
		return result;
	}
	while (query.next()) {
		result.insert(query.value(0).toUInt(),
			static_cast<quint16>(query.value(1).toUInt()));
	}
	return result;
}

bool DeptDao::insertDept(const std::shared_ptr<Dept>& dept, const QSqlDatabase& con)
{
	if (!dept) {
		return false;
	}
	SqlInsertBuilder ins(QStringLiteral("dept"));
	ins.set(QStringLiteral("dept_id"), dept->dept_id)
		.set(QStringLiteral("dept_name"), dept->dept_name)
		.set(QStringLiteral("parent_id"), dept->parent_id)
		.set(QStringLiteral("order_num"), dept->order_num)
		.set(QStringLiteral("ancestors"), dept->ancestors)
		.set(QStringLiteral("leader"), dept->leader)
		.set(QStringLiteral("phone"), dept->phone)
		.set(QStringLiteral("email"), dept->email)
		.set(QStringLiteral("is_deleted"), 0)
		.set(QStringLiteral("is_active"), dept->is_active)
		.set(QStringLiteral("create_time"), dept->create_time.isEmpty() ? nowText() : dept->create_time)
		.set(QStringLiteral("create_by"), dept->create_by)
		.set(QStringLiteral("remark"), dept->remark);
	if (!ins.exec(con)) {
		qDebug() << "DeptDao::insertDept error";
		return false;
	}
	return true;
}

bool DeptDao::insertDeptWithId(const std::shared_ptr<Dept>& dept, quint32 lo, quint32 hi,
	const QSqlDatabase& con)
{
	if (!dept) {
		return false;
	}
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "DeptDao::insertDeptWithId transaction failed:" << db.lastError().text();
		return false;
	}

	quint32 id = 0;
	try {
		id = NextFreeId(lo, hi, db);
	}
	catch (...) {
		db.rollback();
		throw;
	}
	dept->dept_id = id;
	if (!insertDept(dept, db)) {
		db.rollback();
		return false;
	}
	if (!db.commit()) {
		db.rollback();
		return false;
	}
	return true;
}

bool DeptDao::updateDept(const std::shared_ptr<Dept>& dept, const QSqlDatabase& con)
{
	if (!dept) {
		return false;
	}
	SqlUpdateBuilder up(QStringLiteral("dept"));
	up.set(QStringLiteral("dept_name"), dept->dept_name)
		.set(QStringLiteral("order_num"), dept->order_num)
		.set(QStringLiteral("ancestors"), dept->ancestors)
		.set(QStringLiteral("leader"), dept->leader)
		.set(QStringLiteral("phone"), dept->phone)
		.set(QStringLiteral("email"), dept->email)
		.set(QStringLiteral("is_active"), dept->is_active)
		.set(QStringLiteral("remark"), dept->remark)
		.set(QStringLiteral("update_time"), nowText())
		.set(QStringLiteral("update_by"), dept->update_by)
		.whereEq(QStringLiteral("dept_id"), dept->dept_id)
		.whereEq(QStringLiteral("is_deleted"), 0);
	if (!up.exec(con)) {
		qDebug() << "DeptDao::updateDept error";
		return false;
	}
	return true;
}

bool DeptDao::softDeleteDepts(const QList<quint32>& ids, const QString& updateBy,
	const QSqlDatabase& con)
{
	if (ids.isEmpty()) {
		return false;
	}
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "DeptDao::softDeleteDepts transaction failed:" << db.lastError().text();
		return false;
	}

	QStringList marks;
	for (int i = 0; i < ids.size(); ++i) {
		marks.append(QStringLiteral("?"));
	}
	QSqlQuery query(db);
	query.prepare(QStringLiteral("UPDATE dept SET is_deleted = 1, update_time = ?, update_by = ? "
		"WHERE dept_id IN (") + marks.join(QStringLiteral(", ")) + QStringLiteral(")"));
	query.addBindValue(nowText());
	query.addBindValue(updateBy);
	for (quint32 id : ids) {
		query.addBindValue(id);
	}
	if (!query.exec()) {
		qDebug() << "DeptDao::softDeleteDepts error:" << query.lastError().text();
		db.rollback();
		return false;
	}
	if (!db.commit()) {
		db.rollback();
		return false;
	}
	return true;
}
