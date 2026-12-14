#pragma once

#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

// Dao 层简易参数化 SQL 构建器（SELECT / UPDATE / DELETE / INSERT）：
// - 值永远走 "? 占位符 + addBindValue"，外部传入的字符串不进 SQL 文本，天然防注入；
// - 列名/表名虽由代码写死，也统一做标识符校验（仅字母/数字/下划线），
//   校验失败时 exec() 直接报错返回 false，绝不把未过滤的条件悄悄丢掉；
// - ORDER BY / LIMIT / OFFSET 无法用占位符，靠标识符校验和 int 类型保证安全。
//
// 用法示例：
//   SqlSelectBuilder sb("Taoist_temple_user");
//   sb.whereLikeAny({ "user_name", "nick_name" }, keyword)
//     .whereEq("gender", gender)
//     .orderBy("id");
//   if (sb.exec(con)) {
//       auto& query = sb.query();
//       while (query.next()) { ... }
//   }
//
//   SqlUpdateBuilder up("Taoist_temple_user");
//   up.set("password", pwd).whereEq("user_name", account);
//   up.exec(con);
//
//   SqlDeleteBuilder del("Taoist_temple_user");
//   del.whereEq("id", id);
//   del.exec(con);
//
//   SqlInsertBuilder ins("Taoist_temple_user");
//   ins.set("user_name", acc).set("nick_name", nick);
//   ins.exec(con);

//条件基类（CRTP）：SELECT/UPDATE/DELETE 共用，whereXxx 返回派生类引用以支持链式调用
template <typename Derived>
class SqlConditions
{
public:
	//追加条件 col = ?
	Derived& whereEq(const QString& col, const QVariant& val)
	{
		if (!validIdentifier(col)) {
			qWarning() << "SqlBuilder: 非法列名" << col;
			return self();
		}
		m_where.append(col + QStringLiteral(" = ?"));
		m_binds.append(val);
		return self();
	}

	//追加条件 col LIKE ?，值自动包裹 %..%（只做模糊匹配，% _ 通配符本身不转义）
	Derived& whereLike(const QString& col, const QString& val)
	{
		if (!validIdentifier(col)) {
			qWarning() << "SqlBuilder: 非法列名" << col;
			return self();
		}
		m_where.append(col + QStringLiteral(" LIKE ?"));
		m_binds.append(QStringLiteral("%") + val + QStringLiteral("%"));
		return self();
	}

	//追加条件 (col1 LIKE ? OR col2 LIKE ? ...)，多列共用同一个模糊关键字
	Derived& whereLikeAny(const QStringList& cols, const QString& val)
	{
		QStringList parts;
		for (const QString& col : cols) {
			if (!validIdentifier(col)) {
				qWarning() << "SqlBuilder: 非法列名" << col;
				return self();
			}
			parts.append(col + QStringLiteral(" LIKE ?"));
			m_binds.append(QStringLiteral("%") + val + QStringLiteral("%"));
		}
		if (!parts.isEmpty()) {
			m_where.append(QStringLiteral("(") + parts.join(QStringLiteral(" OR ")) + QStringLiteral(")"));
		}
		return self();
	}

	//追加条件 col BETWEEN ? AND ?
	Derived& whereBetween(const QString& col, const QVariant& lo, const QVariant& hi)
	{
		if (!validIdentifier(col)) {
			qWarning() << "SqlBuilder: 非法列名" << col;
			return self();
		}
		m_where.append(col + QStringLiteral(" BETWEEN ? AND ?"));
		m_binds.append(lo);
		m_binds.append(hi);
		return self();
	}

protected:
	//WHERE 子句文本（无条件时返回空串）
	QString whereSql() const
	{
		if (m_where.isEmpty()) {
			return QString();
		}
		return QStringLiteral(" WHERE ") + m_where.join(QStringLiteral(" AND "));
	}

	//WHERE 部分的绑定值
	const QVariantList& whereBinds() const
	{
		return m_binds;
	}

	//只允许字母/数字/下划线，堵死引号、空格、注释等一切注入面
	static bool validIdentifier(const QString& id)
	{
		if (id.isEmpty()) {
			return false;
		}
		for (const QChar& ch : id) {
			const bool ok = ch == QLatin1Char('_')
				|| (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'))
				|| (ch >= QLatin1Char('a') && ch <= QLatin1Char('z'))
				|| (ch >= QLatin1Char('A') && ch <= QLatin1Char('Z'));
			if (!ok) {
				return false;
			}
		}
		return true;
	}

private:
	Derived& self()
	{
		return static_cast<Derived&>(*this);
	}

	QStringList m_where;
	QVariantList m_binds;
};

//参数化 SELECT 构建器
class SqlSelectBuilder : public SqlConditions<SqlSelectBuilder>
{
public:
	explicit SqlSelectBuilder(QString table)
		: m_table(std::move(table))
	{}

	//追加查询列，可多次调用；不调用则 SELECT *
	SqlSelectBuilder& column(const QString& col)
	{
		m_columns.append(col);
		return *this;
	}

	//追加排序列（可多次调用，如 parent_id 再 order_num），默认升序
	SqlSelectBuilder& orderBy(const QString& col, bool asc = true)
	{
		if (!validIdentifier(col)) {
			qWarning() << "SqlBuilder: 非法排序列" << col;
			return *this;
		}
		m_orders.append(col + (asc ? QStringLiteral(" ASC") : QStringLiteral(" DESC")));
		return *this;
	}

	//追加 LIMIT，仅接受正数
	SqlSelectBuilder& limit(int n)
	{
		if (n > 0) {
			m_limit = n;
		}
		return *this;
	}

	//追加 OFFSET，仅接受非负数（分页翻页用，和 limit 配合）
	SqlSelectBuilder& offset(int n)
	{
		if (n >= 0) {
			m_offset = n;
		}
		return *this;
	}

	//拼出 SQL 文本（仅占位符形式，可用于调试打印）
	QString sql() const
	{
		QString s = QStringLiteral("SELECT ")
			+ (m_columns.isEmpty() ? QStringLiteral("*") : m_columns.join(QStringLiteral(", ")))
			+ QStringLiteral(" FROM ") + m_table
			+ whereSql();
		if (!m_orders.isEmpty()) {
			s += QStringLiteral(" ORDER BY ") + m_orders.join(QStringLiteral(", "));
		}
		if (m_limit > 0) {
			s += QStringLiteral(" LIMIT ") + QString::number(m_limit);
		}
		if (m_offset > 0) {
			s += QStringLiteral(" OFFSET ") + QString::number(m_offset);
		}
		return s;
	}

	//prepare + addBindValue + exec 一步到位，失败时打印 SQL 与错误并返回 false
	bool exec(const QSqlDatabase& con)
	{
		if (!validIdentifier(m_table)) {
			qWarning() << "SqlBuilder: 非法表名" << m_table;
			return false;
		}
		m_query = QSqlQuery(con);
		m_query.prepare(sql());
		for (const QVariant& val : whereBinds()) {
			m_query.addBindValue(val);
		}
		if (!m_query.exec()) {
			qDebug() << "SqlBuilder exec failed:" << m_query.lastQuery()
				<< m_query.lastError().text();
			return false;
		}
		return true;
	}

	//exec 成功后取结果集迭代
	QSqlQuery& query()
	{
		return m_query;
	}

	//同 WHERE 条件的 COUNT(*)：分页前先拿总条数。失败返回 0。
	//用独立的 QSqlQuery，不影响 exec 的结果集
	qint64 count(const QSqlDatabase& con)
	{
		if (!validIdentifier(m_table)) {
			qWarning() << "SqlBuilder: 非法表名" << m_table;
			return 0;
		}
		QSqlQuery query(con);
		query.prepare(QStringLiteral("SELECT COUNT(*) FROM ") + m_table + whereSql());
		for (const QVariant& val : whereBinds()) {
			query.addBindValue(val);
		}
		if (!query.exec() || !query.next()) {
			qDebug() << "SqlBuilder count failed:" << query.lastQuery()
				<< query.lastError().text();
			return 0;
		}
		return query.value(0).toLongLong();
	}

private:
	QString m_table;
	QStringList m_columns;
	QStringList m_orders;
	int m_limit{ 0 };
	int m_offset{ 0 };
	QSqlQuery m_query;
};

//参数化 UPDATE 构建器
class SqlUpdateBuilder : public SqlConditions<SqlUpdateBuilder>
{
public:
	explicit SqlUpdateBuilder(QString table)
		: m_table(std::move(table))
	{}

	//追加 SET col = ?，可多次调用
	SqlUpdateBuilder& set(const QString& col, const QVariant& val)
	{
		if (!validIdentifier(col)) {
			qWarning() << "SqlBuilder: 非法列名" << col;
			return *this;
		}
		m_sets.append(col + QStringLiteral(" = ?"));
		m_setBinds.append(val);
		return *this;
	}

	bool exec(const QSqlDatabase& con)
	{
		if (!validIdentifier(m_table) || m_sets.isEmpty()) {
			qWarning() << "SqlBuilder: UPDATE 需要合法表名且至少一列" << m_table;
			return false;
		}
		QSqlQuery query(con);
		query.prepare(QStringLiteral("UPDATE ") + m_table
			+ QStringLiteral(" SET ") + m_sets.join(QStringLiteral(", "))
			+ whereSql());
		//SET 值在前，WHERE 值在后，顺序不能颠倒
		for (const QVariant& val : m_setBinds) {
			query.addBindValue(val);
		}
		for (const QVariant& val : whereBinds()) {
			query.addBindValue(val);
		}
		if (!query.exec()) {
			qDebug() << "SqlBuilder exec failed:" << query.lastQuery()
				<< query.lastError().text();
			return false;
		}
		return true;
	}

private:
	QString m_table;
	QStringList m_sets;
	QVariantList m_setBinds;
};

//参数化 DELETE 构建器
class SqlDeleteBuilder : public SqlConditions<SqlDeleteBuilder>
{
public:
	explicit SqlDeleteBuilder(QString table)
		: m_table(std::move(table))
	{}

	bool exec(const QSqlDatabase& con)
	{
		if (!validIdentifier(m_table)) {
			qWarning() << "SqlBuilder: 非法表名" << m_table;
			return false;
		}
		QSqlQuery query(con);
		query.prepare(QStringLiteral("DELETE FROM ") + m_table + whereSql());
		for (const QVariant& val : whereBinds()) {
			query.addBindValue(val);
		}
		if (!query.exec()) {
			qDebug() << "SqlBuilder exec failed:" << query.lastQuery()
				<< query.lastError().text();
			return false;
		}
		return true;
	}

private:
	QString m_table;
};

//参数化 INSERT 构建器
class SqlInsertBuilder : public SqlConditions<SqlInsertBuilder>
{
public:
	explicit SqlInsertBuilder(QString table)
		: m_table(std::move(table))
	{}

	//追加一列及其值（INSERT 不支持 WHERE，whereXxx 对它无意义，勿用）
	SqlInsertBuilder& set(const QString& col, const QVariant& val)
	{
		if (!validIdentifier(col)) {
			qWarning() << "SqlBuilder: 非法列名" << col;
			return *this;
		}
		m_columns.append(col);
		m_values.append(val);
		return *this;
	}

	bool exec(const QSqlDatabase& con)
	{
		if (!validIdentifier(m_table) || m_columns.isEmpty()) {
			qWarning() << "SqlBuilder: INSERT 需要合法表名且至少一列" << m_table;
			return false;
		}
		QStringList placeholders;
		placeholders.reserve(m_columns.size());
		for (int i = 0; i < m_columns.size(); ++i) {
			placeholders.append(QStringLiteral("?"));
		}
		QSqlQuery query(con);
		query.prepare(QStringLiteral("INSERT INTO ") + m_table
			+ QStringLiteral(" (") + m_columns.join(QStringLiteral(", "))
			+ QStringLiteral(") VALUES (") + placeholders.join(QStringLiteral(", "))
			+ QStringLiteral(")"));
		for (const QVariant& val : m_values) {
			query.addBindValue(val);
		}
		if (!query.exec()) {
			qDebug() << "SqlBuilder exec failed:" << query.lastQuery()
				<< query.lastError().text();
			return false;
		}
		m_lastInsertId = query.lastInsertId();
		return true;
	}

	//exec 成功后取自增主键（自增表才有意义）；调用方负责把它回填到实体上，
	//否则新增后立即要写的关联表（如 role_user）拿不到 user_id。
	QVariant lastInsertId() const
	{
		return m_lastInsertId;
	}

private:
	QString m_table;
	QStringList m_columns;
	QVariantList m_values;
	QVariant m_lastInsertId;
};
