#include "MenuDao.h"
#include "Dao/DatabaseMap.h"
#include "SqlBuilder.hpp"
#include <limits>
#include <stdexcept>

QList<std::shared_ptr<Menu>> MenuDao::GetMenuList(const QSqlDatabase& con)
{
	SqlSelectBuilder sb("Function_menu");
	if (!sb.exec(con)) {
		qDebug() << "MenuDao::GetMenuList error";
		return {};
	}

	QList<std::shared_ptr<Menu>> menuList;
	while (sb.query().next()) {
		menuList.append(orm::mysql::menu::from(sb.query()));
	}

	return menuList;
}

QList<std::shared_ptr<Menu>> MenuDao::GetMenuTree(const QSqlDatabase& con)
{
	SqlSelectBuilder sb("Function_menu");
	sb.whereEq("is_active", 1)
		.orderBy("parent_id")
		.orderBy("order_num");
	if (!sb.exec(con)) {
		qDebug() << "MenuDao::GetMenuTree error";
		return {};
	}

	QList<std::shared_ptr<Menu>> menuList;
	while (sb.query().next()) {
		menuList.append(orm::mysql::menu::from(sb.query()));
	}

	return menuList;
}

QList<std::shared_ptr<Menu>> MenuDao::GetMenuTree(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con)
{
	if(!menu)
        return GetMenuTree(con);

	//按传入的条件组合查询，值全部走占位符，防注入
	SqlSelectBuilder sb("Function_menu");
	if (!menu->function_name.isEmpty()) {
		sb.whereLike("function_name", menu->function_name);
	}
	if (menu->is_frame == 0 || menu->is_frame == 1) {
		sb.whereEq("is_frame", menu->is_frame);
	}

	if (!sb.exec(con)) {
		qDebug() << "MenuDao::GetMenuTree error";
		return {};
	}

	QList<std::shared_ptr<Menu>> menuList;
	while (sb.query().next()) {
		menuList.append(orm::mysql::menu::from(sb.query()));
	}

	return menuList;
}

QList<std::shared_ptr<Menu>> MenuDao::SearchMenu(const QString& name, int is_frame, const QSqlDatabase& con)
{
	//按传入的条件组合查询，值全部走占位符，防注入
	SqlSelectBuilder sb("Function_menu");
	if (!name.isEmpty()) {
		sb.whereLike("function_name", name);
	}
	if (is_frame == 0 || is_frame == 1) {
		sb.whereEq("is_frame", is_frame);
	}

	if (!sb.exec(con)) {
		qDebug() << "MenuDao::SearchMenu error";
		return {};
	}

	QList<std::shared_ptr<Menu>> menuList;
	while (sb.query().next()) {
		menuList.append(orm::mysql::menu::from(sb.query()));
	}

	return menuList;
}

std::shared_ptr<Menu> MenuDao::NameSearch(const QString& name, const QSqlDatabase& con)
{
	if (name.isEmpty())return nullptr;
	SqlSelectBuilder sb("Function_menu");
	sb.whereEq("function_name", name);
	if (!sb.exec(con)) {
		qDebug() << "MenuDao::NameSearch error";
		return nullptr;
	}
	if (!sb.query().next()) {
		return nullptr;
	}
	return orm::mysql::menu::from(sb.query());
}

std::shared_ptr<Menu> MenuDao::GetMenuById(quint32 id, const QSqlDatabase& con)
{
	SqlSelectBuilder sb("Function_menu");
	sb.whereEq("function_id", id);
	if (!sb.exec(con)) {
		qDebug() << "MenuDao::GetMenuById error";
		return {};
	}
	if (!sb.query().next()) {
		return {};
	}
	return orm::mysql::menu::from(sb.query());
}

quint32 MenuDao::NextFreeId(quint32 lo, quint32 hi, const QSqlDatabase& con)
{
	SqlSelectBuilder sb("Function_menu");
	sb.column("function_id")
		.whereBetween("function_id", lo, hi)
		.orderBy("function_id");
	if (!sb.exec(con)) {
		qDebug() << "MenuDao::NextFreeId error";
		throw std::runtime_error("菜单ID查询失败");
	}

	// 在段内找第一个空洞ID
	quint32 expected = lo;
	while (sb.query().next()) {
		quint32 id = sb.query().value(0).toUInt();
		if (id > expected) {
			return expected;
		}
		if (id == std::numeric_limits<quint32>::max()) {
			throw std::runtime_error("该等级菜单ID已满");
		}
		expected = id + 1;
	}
	if (expected > hi) {
		throw std::runtime_error("该等级菜单ID已满");
	}
	return expected;
}

bool MenuDao::insertMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con)
{
	if (!menu)
		return false;
	SqlInsertBuilder ins("Function_menu");
	ins.set("function_id", menu->function_id)
		.set("function_name", menu->function_name)
		.set("parent_id", menu->parent_id)
		.set("order_num", menu->order_num)
		.set("path", menu->path)
		.set("component", menu->component)
		.set("is_frame", menu->is_frame)
		.set("menu_type", menu->menu_type)
		.set("is_visible", menu->is_visible)
		.set("is_active", menu->is_active)
		.set("perms", menu->perms);
	if (!ins.exec(con)) {
		qDebug() << "MenuDao::insertMenu error";
		return false;
	}
	return true;
}

bool MenuDao::DeleteMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con)
{
	if (!menu) {
        return false;
	}
	SqlDeleteBuilder del("Function_menu");
	del.whereEq("function_id", menu->function_id);
	if (!del.exec(con)) {
		qDebug() << "MenuDao::DeleteMenu error";
		return false;
	}
	return true;
}

bool MenuDao::updateMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con)
{
	if (!menu)
		return false;
	SqlUpdateBuilder up("Function_menu");
	up.set("function_name", menu->function_name)
		.set("parent_id", menu->parent_id)
		.set("order_num", menu->order_num)
		.set("path", menu->path)
		.set("component", menu->component)
		.set("is_frame", menu->is_frame)
		.set("menu_type", menu->menu_type)
		.set("is_visible", menu->is_visible)
		.set("is_active", menu->is_active)
		.set("perms", menu->perms)
		.whereEq("function_id", menu->function_id);
	if (!up.exec(con)) {
		qDebug() << "MenuDao::updateMenu error";
		return false;
	}
	return true;
}
