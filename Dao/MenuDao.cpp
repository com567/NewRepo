#include "MenuDao.h"
#include "ContextHolder.h"
#include "Dao/DatabaseMap.h"
#include "SqlBuilder.hpp"
#include <QHash>
#include <QSet>
#include <QSqlQuery>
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

namespace {

	// Function_menu.perms == admin 的菜单只有 role_key=admin 的角色能看。
	// 目前对应：角色管理(52)、系统管理(53)、日志管理(54)。
	bool isAdminMenu(const QString& perms)
	{
		return perms.trimmed().compare(ContextHolder::superAdminRoleKey(), Qt::CaseInsensitive) == 0;
	}

	QHash<quint32, std::shared_ptr<Menu>> menuIndex(const QList<std::shared_ptr<Menu>>& menus)
	{
		QHash<quint32, std::shared_ptr<Menu>> index;
		for (const auto& m : menus) {
			if (m) {
				index.insert(m->function_id, m);
			}
		}
		return index;
	}

}   // namespace

/*
 * userId 支持两种写法：数字 id（ContextHolder::selfId）或 12 位账号（user_name）。
 * menu 传 nullptr 表示取该用户可见的完整平铺列表；非 nullptr 时只取它的直接子菜单。
 *
 * 权限口径：
 * - 可读全部菜单（remark=超级管理员/教职员工，或绑定 role_key=admin/teacher）：看全部启用菜单；
 *   教职员工只是可读，写操作仍由 ContextHolder::isSuperAdmin() 单独拦截；
 * - 其他用户：按 Function_menu.perms 判定，perms != admin 的菜单全部可见；
 *   perms = admin 的菜单整棵子树不可见（角色管理 52、系统管理 53、日志管理 54
 *   及其子节点登录日志 251 / 操作日志 252）。
 *   这里不再要求 role_menu 逐项命中：库里只给普通角色配了少数菜单时会漏掉
 *   大量 common 菜单（充值/帮助/设置/社区等），可见性应由权限标识直接决定。
 *   role_menu 里即便误配了 admin 菜单，也一律被 perms 拦住。
 * 通用兜底：万一以后出现「挂在 admin 父节点下的 common 子节点」，会复制一份并
 * 提升为一级菜单，否则父节点被摘后 setChild 找不到根会整段丢失。
 */
QList<std::shared_ptr<Menu>> MenuDao::GetMenuListByUserId(const std::shared_ptr<Menu>& menu, const QString& userId, const QSqlDatabase& con)
{
	const QString idText = userId.trimmed();
	if (idText.isEmpty()) {
		return {};
	}

	bool isNumber = false;
	const qlonglong numericId = idText.toLongLong(&isNumber);
	if (isNumber && numericId <= 0) {
		return {};
	}

	QSqlQuery userQuery(con);
	if (isNumber) {
		userQuery.prepare(QStringLiteral("SELECT id, remark FROM Taoist_temple_user WHERE id = ?"));
	} else {
		userQuery.prepare(QStringLiteral("SELECT id, remark FROM Taoist_temple_user WHERE user_name = ?"));
	}
	userQuery.addBindValue(isNumber ? QVariant(numericId) : QVariant(idText));
	if (!userQuery.exec() || !userQuery.next()) {
		qDebug() << "MenuDao::GetMenuListByUserId user lookup error:" << userQuery.lastError().text();
		return {};
	}
	const qlonglong realUserId = userQuery.value(QStringLiteral("id")).toLongLong();
	const QString remark = userQuery.value(QStringLiteral("remark")).toString();
	// teacher 与 admin 一样能读全部菜单；是否能写由 ContextHolder::isSuperAdmin() 决定
	bool canViewAllMenus = ContextHolder::isSuperAdminRole(remark)
		|| ContextHolder::isTeacherRole(remark);

	QList<std::shared_ptr<Menu>> all = GetMenuTree(con);   // 已过滤 is_active=1 并排好序
	if (all.isEmpty()) {
		return all;
	}

	if (!canViewAllMenus) {
		// 绑定 admin / teacher 角色的用户都能读全部菜单；这一步只用来认角色，
		// 不查 role_menu 白名单（可见性由 role_key / perms 决定）
		QSqlQuery roleQuery(con);
		roleQuery.prepare(QStringLiteral(
			"SELECT r.role_key FROM role_user ru "
			"JOIN role r ON r.role_id = ru.role_id "
			"WHERE ru.user_id = ? AND r.user_state <> 0"));
		roleQuery.addBindValue(realUserId);
		if (!roleQuery.exec()) {
			qDebug() << "MenuDao::GetMenuListByUserId role query error:" << roleQuery.lastError().text();
		} else {
			while (roleQuery.next()) {
				const QString roleKey = roleQuery.value(QStringLiteral("role_key")).toString();
				if (ContextHolder::isSuperAdminRoleKey(roleKey)
					|| ContextHolder::isTeacherRoleKey(roleKey)) {
					canViewAllMenus = true;
					break;
				}
			}
		}
	}

	if (!canViewAllMenus) {
		// 可见性由 perms 决定：所有非 admin 菜单都可读，role_menu 里配没配都不影响。
		const auto index = menuIndex(all);
		QList<std::shared_ptr<Menu>> visible;
		for (const auto& m : all) {
			// 摘掉 admin 菜单本身；其下若还有 common 子节点由下面的提升逻辑兜底
			if (!m || isAdminMenu(m->perms)) {
				continue;
			}
			const auto parentIt = index.constFind(m->parent_id);
			const bool parentVisible = m->parent_id == 0
				|| (parentIt != index.constEnd() && parentIt.value()
					&& !isAdminMenu(parentIt.value()->perms));
			if (!parentVisible) {
				// 父节点是 admin 菜单或不在结果集里：不提升的话 setChild(menus, 0)
				// 找不到根，common 子节点会整段丢失。当前 251/252 已改成 admin，
				// 走不到这里；保留是为了以后再出现这种数据时仍能显示。
				auto detached = std::make_shared<Menu>(*m);
				detached->parent_id = 0;
				detached->children.clear();
				visible.append(detached);
			} else {
				visible.append(m);
			}
		}
		all = visible;
	}

	if (!menu) {
		return all;
	}

	QList<std::shared_ptr<Menu>> children;
	for (const auto& m : all) {
		if (m && m->parent_id == menu->function_id) {
			children.append(m);
		}
	}
	return children;
}

QList<std::shared_ptr<Menu>> MenuDao::GetAssignableMenuList(const QString& roleKey, const QSqlDatabase& con)
{
	auto all = GetMenuTree(con);
	// 这里的「可分配」等价于「该角色可读哪些菜单」，角色弹窗的菜单树直接拿它算勾选：
	// admin / teacher 可读全部菜单；其它角色只能读 perms != admin 的菜单。
	if (ContextHolder::isSuperAdminRoleKey(roleKey.trimmed())
		|| ContextHolder::isTeacherRoleKey(roleKey.trimmed())) {
		return all;
	}
	QList<std::shared_ptr<Menu>> assignable;
	for (const auto& m : all) {
		if (m && !isAdminMenu(m->perms)) {
			assignable.append(m);
		}
	}
	return assignable;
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
	if (!menu)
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

bool MenuDao::hasChildren(quint32 id, const QSqlDatabase& con)
{
	QSqlQuery query(con);
	if (!query.prepare(QStringLiteral("SELECT COUNT(*) FROM Function_menu WHERE parent_id = ?"))) {
		return false;
	}
	query.addBindValue(id);
	if (!query.exec() || !query.next()) {
		qDebug() << "MenuDao::hasChildren failed:" << query.lastError().text();
		return false;
	}
	return query.value(0).toInt() > 0;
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

bool MenuDao::insertMenuWithId(const std::shared_ptr<Menu>& menu, quint32 lo, quint32 hi,
	const QSqlDatabase& con)
{
	if (!menu) {
		return false;
	}
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "MenuDao::insertMenuWithId transaction failed:" << db.lastError().text();
		return false;
	}

	// 段内找第一个空洞 ID，和 insert 共用同一事务，杜绝并发重号。
	// NextFreeId 在段位满时会抛异常，这里接住并回滚，不能让事务悬挂。
	quint32 id = 0;
	try {
		id = NextFreeId(lo, hi, db);
	}
	catch (const std::exception&) {
		db.rollback();
		throw;
	}
	menu->function_id = id;
	if (!insertMenu(menu, db)) {
		db.rollback();
		return false;
	}

	if (!db.commit()) {
		db.rollback();
		return false;
	}
	return true;
}

bool MenuDao::deleteMenuWithPairs(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con)
{
	if (!menu) {
		return false;
	}
	QSqlDatabase db = con;
	if (!db.transaction()) {
		qDebug() << "MenuDao::deleteMenuWithPairs transaction failed:" << db.lastError().text();
		return false;
	}

	// 1) 先清所有角色对该菜单的授权对
	QSqlQuery del(db);
	if (!del.prepare(QStringLiteral("DELETE FROM role_menu WHERE menu_id = ?"))) {
		db.rollback();
		return false;
	}
	del.addBindValue(menu->function_id);
	if (!del.exec()) {
		qDebug() << "MenuDao::deleteMenuWithPairs del role_menu failed:" << del.lastError().text();
		db.rollback();
		return false;
	}

	// 2) 再删菜单本身
	if (!DeleteMenu(menu, db)) {
		db.rollback();
		return false;
	}

	if (!db.commit()) {
		db.rollback();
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
