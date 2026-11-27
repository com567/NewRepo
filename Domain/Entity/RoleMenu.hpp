#pragma once

#include <QtGlobal>
#include <QList>

#include <algorithm>

/*
 * role_menu 关联表实体（表结构见 D:/Desktop/role_menu.sql）：
 *   role_id INT NOT NULL,
 *   menu_id INT NOT NULL,
 *   PRIMARY KEY (role_id, menu_id)
 *
 * 没有自增主键，role_id + menu_id 组合就是唯一键。
 * 角色可读哪些菜单由 role_key + Function_menu.perms 决定，
 * 这个实体只承载「角色 - 菜单」的授权对，不参与权限判定。
 *
 * RoleMenuDao 用它做批量插入/覆盖写的统一载体，
 * 避免各处直接传散装的 QList<qint32> 时把 role_id 和 menu_id 弄反。
 */
struct RoleMenu {
	qint32 role_id{ 0 };
	qint32 menu_id{ 0 };

	bool isValid() const
	{
		return role_id > 0 && menu_id > 0;
	}

	// 由角色 id + 菜单 id 列表生成授权对；去重、过滤非法 id、按 menu_id 排序，
	// 保证同一批数据每次生成的 SQL 顺序一致，便于自测和核对。
	static QList<RoleMenu> fromIds(qint32 roleId, const QList<qint32>& menuIds)
	{
		QList<RoleMenu> pairs;
		if (roleId <= 0) {
			return pairs;
		}
		pairs.reserve(menuIds.size());
		for (qint32 id : menuIds) {
			if (id > 0) {
				pairs.append(RoleMenu{ roleId, id });
			}
		}
		std::sort(pairs.begin(), pairs.end(), [](const RoleMenu& a, const RoleMenu& b) {
			return a.menu_id < b.menu_id;
		});
		pairs.erase(std::unique(pairs.begin(), pairs.end(),
			[](const RoleMenu& a, const RoleMenu& b) { return a.menu_id == b.menu_id; }),
			pairs.end());
		return pairs;
	}

	static QList<qint32> toMenuIds(const QList<RoleMenu>& pairs)
	{
		QList<qint32> ids;
		ids.reserve(pairs.size());
		for (const auto& pair : pairs) {
			if (pair.isValid()) {
				ids.append(pair.menu_id);
			}
		}
		return ids;
	}
};
