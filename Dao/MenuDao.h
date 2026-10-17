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
	QList<std::shared_ptr<Menu>> GetMenuTree(const QSqlDatabase&con=getConnection());
	QList<std::shared_ptr<Menu>> GetMenuTree(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con = getConnection());
	QList<std::shared_ptr<Menu>> SearchMenu(const QString& name, const QSqlDatabase& con = getConnection());
	QList<std::shared_ptr<Menu>> SearchMenu(const QString& name, quint8 is_frame, const QSqlDatabase& con = getConnection());

	std::shared_ptr<Menu> NameSearch(const QString& name, const QSqlDatabase& con = getConnection());

	std::shared_ptr<Menu> GetMenuById(quint32 id, const QSqlDatabase& con = getConnection());
	quint32 NextFreeId(quint32 lo, quint32 hi, const QSqlDatabase& con = getConnection());

	bool insertMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con = getConnection());
	bool DeleteMenu(const std::shared_ptr<Menu>& menu, const QSqlDatabase& con = getConnection());

};

