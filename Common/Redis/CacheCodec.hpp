#pragma once

#include "Domain/Entity/Menu.hpp"
#include "Domain/Entity/Role.hpp"
#include "Domain/Entity/User.hpp"
#include "Domain/Vo/RouterVo.hpp"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <memory>

/*
 * 缓存 key 与实体 JSON 编解码（header-only）。
 *
 * 只序列化数据库字段，绝不碰 User::_pixmap（QPixmap 不能进 JSON，
 * 头像文件本来就在磁盘上，反序列化后 avatarPixmap() 会自己重新 load）。
 */
namespace CacheCodec {

// 所有 key 统一前缀，便于 SCAN 失效和一眼识别
inline const char* kPrefix = "hdysm:v1:";

// 参数拼成一个短 hash，避免空格/中文/竖线等特殊字符进 Redis key
inline QString makeKey(const QString& space, const QString& params = QString())
{
	const QByteArray digest = QCryptographicHash::hash(params.toUtf8(), QCryptographicHash::Md5).toHex();
	return QString::fromLatin1(kPrefix) + space + QLatin1Char(':')
		+ (params.isEmpty() ? QStringLiteral("all") : QString::fromLatin1(digest));
}

inline QString keyUsersAll() { return makeKey(QStringLiteral("user"), QStringLiteral("all")); }
inline QString keyUserPage(const QString& params) { return makeKey(QStringLiteral("user"), params); }
inline QString keyRolesAll() { return makeKey(QStringLiteral("role"), QStringLiteral("all")); }
inline QString keyRolePage(const QString& params) { return makeKey(QStringLiteral("role"), params); }
inline QString keyMenuTree() { return makeKey(QStringLiteral("menu"), QStringLiteral("tree")); }
inline QString keyMenuAll() { return makeKey(QStringLiteral("menu"), QStringLiteral("all")); }
inline QString keyMenuList() { return makeKey(QStringLiteral("menu"), QStringLiteral("list")); }
inline QString keyRouters(qint32 userId) { return makeKey(QStringLiteral("router"), QString::number(userId)); }
inline QString keySession(qint32 userId) { return makeKey(QStringLiteral("session"), QString::number(userId)); }

inline QString joinParams(std::initializer_list<QString> parts)
{
	QStringList list;
	for (const auto& p : parts) {
		list.append(p);
	}
	return list.join(QLatin1Char('|'));
}

// ---------- User ----------
inline QJsonObject userToJson(const std::shared_ptr<User>& user)
{
	QJsonObject o;
	if (!user) {
		return o;
	}
	o[QStringLiteral("id")] = user->id;
	o[QStringLiteral("userName")] = user->userName;
	o[QStringLiteral("nickName")] = user->nickName;
	o[QStringLiteral("password")] = user->password;
	o[QStringLiteral("gender")] = user->gender;
	o[QStringLiteral("dateBirth")] = user->dateBirth;
	o[QStringLiteral("avatar")] = user->avatar;
	o[QStringLiteral("creationTime")] = user->creationTime;
	o[QStringLiteral("creator")] = user->creator;
	o[QStringLiteral("onlineTime")] = user->onlineTime;
	o[QStringLiteral("remark")] = user->remark;
	o[QStringLiteral("phoneNumber")] = user->phoneNumber;
	o[QStringLiteral("user_state")] = user->user_state;
	o[QStringLiteral("is_unsubscribe")] = user->is_unsubscribe;
	return o;
}

inline std::shared_ptr<User> userFromJson(const QJsonValue& value)
{
	const QJsonObject o = value.toObject();
	if (o.isEmpty()) {
		return {};
	}
	auto user = std::make_shared<User>();
	user->id = o.value(QStringLiteral("id")).toInt();
	user->userName = o.value(QStringLiteral("userName")).toString();
	user->nickName = o.value(QStringLiteral("nickName")).toString();
	user->password = o.value(QStringLiteral("password")).toString();
	user->gender = static_cast<qint8>(o.value(QStringLiteral("gender")).toInt());
	user->dateBirth = o.value(QStringLiteral("dateBirth")).toString();
	user->avatar = o.value(QStringLiteral("avatar")).toString();
	user->creationTime = o.value(QStringLiteral("creationTime")).toString();
	user->creator = o.value(QStringLiteral("creator")).toString();
	user->onlineTime = o.value(QStringLiteral("onlineTime")).toString();
	user->remark = o.value(QStringLiteral("remark")).toString();
	user->phoneNumber = o.value(QStringLiteral("phoneNumber")).toString();
	user->user_state = static_cast<qint8>(o.value(QStringLiteral("user_state")).toInt());
	user->is_unsubscribe = static_cast<qint8>(o.value(QStringLiteral("is_unsubscribe")).toInt());
	return user;
}

inline QJsonArray usersToJson(const QList<std::shared_ptr<User>>& users)
{
	QJsonArray arr;
	for (const auto& u : users) {
		arr.append(userToJson(u));
	}
	return arr;
}

inline QList<std::shared_ptr<User>> usersFromJson(const QJsonArray& arr)
{
	QList<std::shared_ptr<User>> users;
	for (const auto& v : arr) {
		if (auto u = userFromJson(v)) {
			users.append(u);
		}
	}
	return users;
}

// ---------- Role ----------
inline QJsonObject roleToJson(const std::shared_ptr<Role>& role)
{
	QJsonObject o;
	if (!role) {
		return o;
	}
	o[QStringLiteral("role_id")] = role->role_id;
	o[QStringLiteral("role_name")] = role->role_name;
	o[QStringLiteral("role_key")] = role->role_key;
	o[QStringLiteral("role_sort")] = role->role_sort;
	o[QStringLiteral("creation_time")] = role->creation_time;
	o[QStringLiteral("creator")] = role->creator;
	o[QStringLiteral("update_by")] = role->update_by;
	o[QStringLiteral("user_state")] = role->user_state;
	o[QStringLiteral("is_unsubscribe")] = role->is_unsubscribe;
	o[QStringLiteral("remark")] = role->remark;
	return o;
}

inline std::shared_ptr<Role> roleFromJson(const QJsonValue& value)
{
	const QJsonObject o = value.toObject();
	if (o.isEmpty()) {
		return {};
	}
	auto role = std::make_shared<Role>();
	role->role_id = o.value(QStringLiteral("role_id")).toInt();
	role->role_name = o.value(QStringLiteral("role_name")).toString();
	role->role_key = o.value(QStringLiteral("role_key")).toString();
	role->role_sort = static_cast<quint8>(o.value(QStringLiteral("role_sort")).toInt());
	role->creation_time = o.value(QStringLiteral("creation_time")).toString();
	role->creator = o.value(QStringLiteral("creator")).toString();
	role->update_by = o.value(QStringLiteral("update_by")).toString();
	role->user_state = static_cast<quint8>(o.value(QStringLiteral("user_state")).toInt());
	role->is_unsubscribe = static_cast<quint8>(o.value(QStringLiteral("is_unsubscribe")).toInt());
	role->remark = o.value(QStringLiteral("remark")).toString();
	return role;
}

inline QJsonArray rolesToJson(const QList<std::shared_ptr<Role>>& roles)
{
	QJsonArray arr;
	for (const auto& r : roles) {
		arr.append(roleToJson(r));
	}
	return arr;
}

inline QList<std::shared_ptr<Role>> rolesFromJson(const QJsonArray& arr)
{
	QList<std::shared_ptr<Role>> roles;
	for (const auto& v : arr) {
		if (auto r = roleFromJson(v)) {
			roles.append(r);
		}
	}
	return roles;
}

// ---------- Menu（递归 children） ----------
inline QJsonObject menuToJson(const std::shared_ptr<Menu>& menu)
{
	QJsonObject o;
	if (!menu) {
		return o;
	}
	o[QStringLiteral("function_id")] = static_cast<int>(menu->function_id);
	o[QStringLiteral("function_name")] = menu->function_name;
	o[QStringLiteral("parent_id")] = menu->parent_id;
	o[QStringLiteral("order_num")] = menu->order_num;
	o[QStringLiteral("path")] = menu->path;
	o[QStringLiteral("component")] = menu->component;
	o[QStringLiteral("is_frame")] = menu->is_frame;
	o[QStringLiteral("menu_type")] = menu->menu_type;
	o[QStringLiteral("is_visible")] = menu->is_visible;
	o[QStringLiteral("is_active")] = menu->is_active;
	o[QStringLiteral("perms")] = menu->perms;

	QJsonArray children;
	for (const auto& child : menu->children) {
		children.append(menuToJson(child));
	}
	o[QStringLiteral("children")] = children;
	return o;
}

inline std::shared_ptr<Menu> menuFromJson(const QJsonValue& value)
{
	const QJsonObject o = value.toObject();
	if (o.isEmpty()) {
		return {};
	}
	auto menu = std::make_shared<Menu>();
	menu->function_id = static_cast<quint32>(o.value(QStringLiteral("function_id")).toInt());
	menu->function_name = o.value(QStringLiteral("function_name")).toString();
	menu->parent_id = static_cast<quint16>(o.value(QStringLiteral("parent_id")).toInt());
	menu->order_num = static_cast<quint8>(o.value(QStringLiteral("order_num")).toInt());
	menu->path = o.value(QStringLiteral("path")).toString();
	menu->component = o.value(QStringLiteral("component")).toString();
	menu->is_frame = static_cast<quint8>(o.value(QStringLiteral("is_frame")).toInt());
	menu->menu_type = o.value(QStringLiteral("menu_type")).toString();
	menu->is_visible = static_cast<quint8>(o.value(QStringLiteral("is_visible")).toInt());
	menu->is_active = static_cast<quint8>(o.value(QStringLiteral("is_active")).toInt());
	menu->perms = o.value(QStringLiteral("perms")).toString();

	const QJsonArray children = o.value(QStringLiteral("children")).toArray();
	for (const auto& child : children) {
		if (auto c = menuFromJson(child)) {
			menu->children.append(c);
		}
	}
	return menu;
}

inline QJsonArray menusToJson(const QList<std::shared_ptr<Menu>>& menus)
{
	QJsonArray arr;
	for (const auto& m : menus) {
		arr.append(menuToJson(m));
	}
	return arr;
}

inline QList<std::shared_ptr<Menu>> menusFromJson(const QJsonArray& arr)
{
	QList<std::shared_ptr<Menu>> menus;
	for (const auto& v : arr) {
		if (auto m = menuFromJson(v)) {
			menus.append(m);
		}
	}
	return menus;
}

// ---------- RouterVo（递归 children + meta） ----------
inline QJsonObject routerToJson(const std::shared_ptr<RouterVo>& route)
{
	QJsonObject o;
	if (!route) {
		return o;
	}
	o[QStringLiteral("name")] = route->name;
	o[QStringLiteral("path")] = route->path;
	o[QStringLiteral("rdeirct")] = route->rdeirct;
	o[QStringLiteral("component")] = route->component;
	o[QStringLiteral("hidden")] = route->hidden;
	if (route->meta) {
		QJsonObject meta;
		meta[QStringLiteral("title")] = route->meta->title;
		meta[QStringLiteral("link")] = route->meta->link;
		o[QStringLiteral("meta")] = meta;
	}
	QJsonArray children;
	for (const auto& child : route->children) {
		children.append(routerToJson(child));
	}
	o[QStringLiteral("children")] = children;
	return o;
}

inline std::shared_ptr<RouterVo> routerFromJson(const QJsonValue& value)
{
	const QJsonObject o = value.toObject();
	if (o.isEmpty()) {
		return {};
	}
	auto route = std::make_shared<RouterVo>();
	route->name = o.value(QStringLiteral("name")).toString();
	route->path = o.value(QStringLiteral("path")).toString();
	route->rdeirct = o.value(QStringLiteral("rdeirct")).toString();
	route->component = o.value(QStringLiteral("component")).toString();
	route->hidden = o.value(QStringLiteral("hidden")).toBool();
	const QJsonObject meta = o.value(QStringLiteral("meta")).toObject();
	if (!meta.isEmpty()) {
		// 不能用 MetaVo(title, link) 构造：那个构造函数会把 link 再规范化一次
		// （非 http 开头自动补 '/'），缓存里的 link 已经规范化过，会变成 '//role'。
		route->meta = std::make_shared<MetaVo>();
		route->meta->title = meta.value(QStringLiteral("title")).toString();
		route->meta->link = meta.value(QStringLiteral("link")).toString();
	}
	const QJsonArray children = o.value(QStringLiteral("children")).toArray();
	for (const auto& child : children) {
		if (auto c = routerFromJson(child)) {
			route->children.append(c);
		}
	}
	return route;
}

inline QJsonArray routersToJson(const QList<std::shared_ptr<RouterVo>>& routes)
{
	QJsonArray arr;
	for (const auto& r : routes) {
		arr.append(routerToJson(r));
	}
	return arr;
}

inline QList<std::shared_ptr<RouterVo>> routersFromJson(const QJsonArray& arr)
{
	QList<std::shared_ptr<RouterVo>> routes;
	for (const auto& v : arr) {
		if (auto r = routerFromJson(v)) {
			routes.append(r);
		}
	}
	return routes;
}

}   // namespace CacheCodec
