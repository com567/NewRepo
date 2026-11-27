#pragma once

#include "ContextHolder.h"

#include <QComboBox>
#include <QString>

/*
 * 权限标识下拉框的共用工具。
 *
 * 角色管理：common / admin / teacher 三档；
 * 菜单管理：只写 common / admin 两档（teacher 读全部菜单，不需要在菜单表里标识）。
 *
 * 下拉框的 data 才是真正写库的权限字符，显示文本只是给人看的，
 * 这样既防手输错字，也不会把中文说明写进 role_key / Function_menu.perms。
 * 万一库里已有约定外的值（老数据），select() 会临时追加一项保留原值，不静默改写。
 */
namespace PermissionCombo {

inline void fill(QComboBox* box, bool withTeacher)
{
	if (!box) {
		return;
	}
	box->clear();
	box->addItem(QStringLiteral("common - 普通用户"), ContextHolder::normalRoleKey());
	box->addItem(QStringLiteral("admin - 超级管理员"), ContextHolder::superAdminRoleKey());
	if (withTeacher) {
		box->addItem(QStringLiteral("teacher - 教职员工"), ContextHolder::teacherRoleKey());
	}
}

inline void select(QComboBox* box, const QString& key, bool withTeacher)
{
	if (!box) {
		return;
	}
	const int fixedCount = withTeacher ? 3 : 2;
	// 弹窗复用：先去掉上一次为兼容老数据追加的临时项
	while (box->count() > fixedCount) {
		box->removeItem(box->count() - 1);
	}
	int index = box->findData(key, Qt::UserRole);
	if (index < 0 && !key.isEmpty()) {
		box->addItem(key, key);
		index = box->findData(key, Qt::UserRole);
	}
	box->setCurrentIndex(index >= 0 ? index : 0);
}

inline QString currentKey(const QComboBox* box)
{
	return box ? box->currentData(Qt::UserRole).toString() : QString();
}

}   // namespace PermissionCombo
