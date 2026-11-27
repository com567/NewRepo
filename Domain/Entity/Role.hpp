#pragma once

#include <QtGlobal>
#include <QList>
#include <QString>

/*
 * 角色实体，字段与 MySQL 表 `role` 一一对应（初始数据见 D:/Desktop/role.sql）：
 *   role_id, role_name, role_key, role_sort, creation_time,
 *   creator, update_by, user_state, is_unsubscribe, remark
 *
 * 注意：表名 `role` 在 MySQL 8 里是关键字，RoleDao 里所有 SQL 都带反引号，
 * 所以那边没走 SqlBuilder（它的 validIdentifier 只允许 [A-Za-z0-9_]）。
 *
 * 初值都给上：Dao 从库里读到 NULL 列时不会留下未初始化的随机值。
 */
struct Role {
	qint32 role_id{ 0 };
	QString role_name;                 // VARCHAR(32) NOT NULL UNIQUE，角色名称
	QString role_key;                  // VARCHAR(64) NOT NULL，权限标识：common / admin
	quint8 role_sort{ 0 };             // TINYINT，显示排序
	QString creation_time;             // DATE，创建时间（yyyy-MM-dd）
	QString creator;                   // VARCHAR(36)，创建者
	QString update_by;                 // VARCHAR(36) NULL，最近更新者
	quint8 user_state{ 1 };            // 0-禁用/停用，1-正常
	quint8 is_unsubscribe{ 1 };       // 0-已注销，1-未注销
	QString remark;                    // VARCHAR(128)，备注

	// 非数据库字段：新增角色时随对象传入勾选的菜单 ID，
	// RoleMenuDao::insertRoleWithMenus() 在同一个事务里写 role + role_menu
	QList<qint32> menu_ids;
};
