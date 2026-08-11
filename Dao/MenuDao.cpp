#include "MenuDao.h"
#include "Dao/DatabaseMap.h"

QList<std::shared_ptr<Menu>> MenuDao::GetMenuList(const QSqlDatabase& con)
{
	QSqlQuery query(con);
	query.prepare("SELECT * FROM Function_menu");
	if (!query.exec()) {
		qDebug() << "MenuDao::GetMenuList error:" << query.lastError().text();
		return {};
	}

	QList<std::shared_ptr<Menu>> menuList;
	while (query.next()) {
		menuList.append(orm::mysql::menu::from(query));
	}

	return menuList;
}

QList<std::shared_ptr<Menu>> MenuDao::GetMenuTree(const QSqlDatabase& con)
{
	QSqlQuery query(con);
	query.prepare("SELECT * FROM Function_menu WHERE is_active = 1 order by parent_id,order_num");
	if (!query.exec()) {
		qDebug() << "MenuDao::GetMenuList error:" << query.lastError().text();
		return {};
	}

	QList<std::shared_ptr<Menu>> menuList;
	while (query.next()) {
		menuList.append(orm::mysql::menu::from(query));
	}

	return menuList;
}

QList<std::shared_ptr<Menu>> MenuDao::GetMenuTree(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con)
{
	if(!menu)
        return GetMenuTree(con);
	QSqlQuery query(con);
	QString sql = QString("SELECT * FROM Function_menu WHERE 1=1");

	if (!menu->function_name.isEmpty()) {
		// 使用 LIKE 做模糊匹配，注意 %% 用于在 arg 替换前保留百分号
		sql.append(QString(" AND function_name LIKE '%%1%'").arg(menu->function_name));
	}
	
	if (menu->is_frame == 0|| menu->is_frame == 1) {
		sql.append(QString(" AND is_frame = %1").arg(menu->is_frame));
	}

	// 使用 exec(sql) 或 prepare+exec 都可以，这里直接 exec 字符串
	if (!query.exec(sql)) {
		qDebug() << "MenuDao::GetMenuTree error:" << query.lastError().text();
		return {};
	}

	QList<std::shared_ptr<Menu>> menuList;
	while (query.next()) {
		menuList.append(orm::mysql::menu::from(query));
	}

	return menuList;
}

QList<std::shared_ptr<Menu>> MenuDao::SearchMenu(const QString& name, const QSqlDatabase& con)
{
	
	QSqlQuery query(con);
	QString sql = QString("SELECT * FROM Function_menu WHERE 1=1");

	if (name.isEmpty())
		sql.append(QString(" AND 1=1"));
	else {
		sql.append(QString(" AND function_name LIKE '%%1%'").arg(name));
	}

	if (!query.exec(sql)) {
		qDebug() << "MenuDao::GetMenuTree error:" << query.lastError().text();
		return {};
	}

	QList<std::shared_ptr<Menu>> menuList;
	while (query.next()) {
		menuList.append(orm::mysql::menu::from(query));
	}

	return menuList;
}

QList<std::shared_ptr<Menu>> MenuDao::SearchMenu(const QString& name, quint8 is_frame, const QSqlDatabase& con)
{
	
	QSqlQuery query(con);
	QString sql = QString("SELECT * FROM Function_menu WHERE 1=1");
	if (name.isEmpty())
		sql.append(QString(" AND 1=1"));
	else
		sql.append(QString(" AND function_name LIKE '%%1%'").arg(name));
	
		sql.append(QString(" AND is_frame = %1").arg(is_frame));

	if (!query.exec(sql)) {
		qDebug() << "MenuDao::GetMenuTree error:" << query.lastError().text();
		return {};
	}

	QList<std::shared_ptr<Menu>> menuList;
	while (query.next()) {
		menuList.append(orm::mysql::menu::from(query));
	}

	return menuList;
}

std::shared_ptr<Menu> MenuDao::NameSearch(const QString& name, const QSqlDatabase& con)
{
	if (name.isEmpty())return nullptr;
	QSqlQuery query(con);
    query.prepare("SELECT * FROM Function_menu WHERE function_name = ?");
    query.bindValue(0, name);
	if (!query.exec()) {
        qDebug() << "MenuDao::GetMenuTree error:" << query.lastError().text();
		return {};
	}
	if (!query.next()) {
		return {};
	}
	auto menu = orm::mysql::menu::from(query);
	return menu;
}

bool MenuDao::insertMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con)
{
	if (!menu)
		return false;
    QSqlQuery query(con);
	query.prepare("INSERT INTO Function_menu (function_name, parent_id, order_num, path, component ,is_frame, menu_type,is_visible,is_active,perms) VALUES (?,?,?,?,?,?,?,?,?,?)");
    query.bindValue(0, menu->function_name);
    query.bindValue(1, menu->parent_id);
    query.bindValue(2, menu->order_num);
    query.bindValue(3, menu->path);
    query.bindValue(4, menu->component);
    query.bindValue(5, menu->is_frame);
    query.bindValue(6, menu->menu_type);
    query.bindValue(7, menu->is_visible);
    query.bindValue(8, menu->is_active);
    query.bindValue(9, menu->perms);
	if (!query.exec()) {
		qDebug() << query.lastError();
    	return false;
	}
	return true;
}
