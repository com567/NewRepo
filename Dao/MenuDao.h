#pragma once

#include "Common/Base/Singleton.hpp"
#include "SqlConnection.hpp"
#include "Domain/Entity/Menu.hpp"
#include <QSqlDataBase>
#include <QList>

class MenuDao :public Singleton<MenuDao>
{
	friend class Singleton<MenuDao>;
public:
	QList<std::shared_ptr<Menu>> GetMenuList(const QSqlDatabase& con = getConnection());
	//获取指定用户的菜单列表
	QList<std::shared_ptr<Menu>> GetMenuListByUserId(const std::shared_ptr<Menu>& menu,const QString&userId,const QSqlDatabase& con = getConnection());
	//角色可读的菜单：admin / teacher 全部，其它角色仅 perms != admin（只取 is_active=1）
	QList<std::shared_ptr<Menu>> GetAssignableMenuList(const QString& roleKey, const QSqlDatabase& con = getConnection());

	QList<std::shared_ptr<Menu>> GetMenuTree(const QSqlDatabase&con=getConnection());
	QList<std::shared_ptr<Menu>> GetMenuTree(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con = getConnection());
	//组合查询：name 为空则不按名称过滤；is_frame 传 -1 表示不过滤，0=内链，1=外链
	QList<std::shared_ptr<Menu>> SearchMenu(const QString& name, int is_frame = -1, const QSqlDatabase& con = getConnection());

	std::shared_ptr<Menu> NameSearch(const QString& name, const QSqlDatabase& con = getConnection());

	std::shared_ptr<Menu> GetMenuById(quint32 id, const QSqlDatabase& con = getConnection());
	quint32 NextFreeId(quint32 lo, quint32 hi, const QSqlDatabase& con = getConnection());

	/*
	 * 是否存在直接子菜单（数据库口径，不依赖内存里的 children）。
	 * 删除前必须用它兜底：页面上的树是过滤后的浅拷贝，children 可能被裁掉，
	 * 只看内存会把「有子菜单的父节点」误判成叶子。
	 */
	bool hasChildren(quint32 id, const QSqlDatabase& con = getConnection());

	bool insertMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con = getConnection());
	bool updateMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con = getConnection());
	bool DeleteMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con = getConnection());

	/*
	 * 新增菜单完整流程（同一事务）：事务内先按段位算出下一个空闲 ID 再插入。
	 * 把 NextFreeId 和 insert 放进同一事务，避免两个并发新增拿到同一个 ID。
	 * 成功后 menu->function_id 被回填为实际写入的 ID。
	 */
	bool insertMenuWithId(const std::shared_ptr<Menu>& menu, quint32 lo, quint32 hi,
		const QSqlDatabase& con = getConnection());

	/*
	 * 删除菜单完整流程（同一事务）：
	 *   1. DELETE FROM role_menu WHERE menu_id = ?，清掉所有角色对该菜单的授权
	 *   2. DELETE FROM Function_menu WHERE function_id = ?
	 * 不清 role_menu 的话，菜单 ID 被 NextFreeId 回收复用后，旧角色会意外获得新菜单权限。
	 */
	bool deleteMenuWithPairs(const std::shared_ptr<Menu>& menu,
		const QSqlDatabase& con = getConnection());

};

