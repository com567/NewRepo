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

	bool insertMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con = getConnection());
	bool updateMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con = getConnection());
	bool DeleteMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con = getConnection());

};

