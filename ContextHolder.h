#pragma once
#include "Common/Base/Singleton.hpp"

#include <QString>
#include <QtGlobal>
#include <memory>

struct User;
class ContextHolder : public Singleton<ContextHolder>
{
	friend class Singleton<ContextHolder>;

public:
	ContextHolder();
	~ContextHolder();

	// 当前登录用户对象：需要读取/修改具体字段时才用它
	void setSelf(std::shared_ptr<User> user);
	std::shared_ptr<User> getSelf() const;

	// ===== 所有「判断当前登录用户信息」的函数统一放这里 =====
	// 别处不要再自己解 getSelf() 做身份判断，避免多套口径
	static QString superAdminRole();                    // "超级管理员" 字面量的唯一来源
	static bool isSuperAdminRole(const QString& remark); // 判断一个角色值是否为超管
	static QString superAdminRoleKey();                 // "admin" 字面量的唯一来源（role.role_key）
	static bool isSuperAdminRoleKey(const QString& roleKey); // 判断角色标识是否为超管
	static QString normalRoleKey();                     // "common" 字面量的唯一来源（未绑定角色的兜底）
	static bool isLoggedIn();                           // 是否已登录
	static bool isSuperAdmin();                         // 当前登录用户是否为超管
	static bool isSelf(qint32 userId);                  // 给定 id 是否为当前登录用户本人
	static qint32 selfId();                             // 当前用户 id，未登录返回 -1

	// 只读策略：普通用户在用户管理 / 菜单管理页只能看，不能做任何写操作，
	static bool requireSuperAdmin(const QString& action);

private:
	std::shared_ptr<User> m_user{};
	bool is_super_admin{false};
};
