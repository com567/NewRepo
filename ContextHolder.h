#pragma once
#include "Common/Base/Singleton.hpp"
#include "Common/Utils/AsyncDbTask.hpp"

#include <QString>
#include <QtGlobal>
#include <functional>
#include <memory>

struct User;
class QObject;
class ContextHolder : public Singleton<ContextHolder>
{
	friend class Singleton<ContextHolder>;

public:
	ContextHolder();
	~ContextHolder();

	// 当前登录用户对象：需要读取/修改具体字段时才用它
	void setSelf(std::shared_ptr<User> user);
	std::shared_ptr<User> getSelf() const;
	// 退出登录：清空内存中的当前用户（原来遗留的"退出后仍算已登录"问题）
	void clearSelf();

	// ===== 所有「判断当前登录用户信息」的函数统一放这里 =====
	// 别处不要再自己解 getSelf() 做身份判断，避免多套口径
	static QString superAdminRole();                    // "超级管理员" 字面量的唯一来源
	static bool isSuperAdminRole(const QString& remark); // 判断一个角色值是否为超管
	static QString superAdminRoleKey();                 // "admin" 字面量的唯一来源（role.role_key）
	static bool isSuperAdminRoleKey(const QString& roleKey); // 判断角色标识是否为超管
	static QString normalRole();                        // "普通用户" 字面量的唯一来源（role.role_name）
	static QString normalRoleKey();                     // "common" 字面量的唯一来源（未绑定角色的兜底）
	static QString teacherRole();                       // "教职员工" 字面量的唯一来源
	static QString teacherRoleKey();                    // "teacher" 字面量的唯一来源（role.role_key）
	static bool isTeacherRole(const QString& remark);   // 判断一个角色值是否为教职员工
	static bool isTeacherRoleKey(const QString& roleKey); // 判断角色标识是否为教职员工
	static QString permissionHelpText();                // 权限标识下拉框问号图标的悬停提示
	static bool isLoggedIn();                           // 是否已登录
	static bool isSuperAdmin();                         // 当前登录用户是否为超管
	static bool isSelf(qint32 userId);                  // 给定 id 是否为当前登录用户本人
	static qint32 selfId();                             // 当前用户 id，未登录返回 -1

	// 只读策略：普通用户在用户管理 / 菜单管理页只能看，不能做任何写操作，
	static bool requireSuperAdmin(const QString& action);

	// 超管写操作统一警告确认：超管弹 MsgBox::Warning，点确定才执行 onConfirm；
	// 普通用户仍走 requireSuperAdmin 的权限不足提示，不会执行写操作。
	// context 传调用方页面/弹窗的 this，对象析构时 Qt 会自动断开回调。
	static bool confirmSuperAdminWrite(const QString& action,
		QObject* context, std::function<void()> onConfirm);

	// 异步版：超管点确定后立即 onAccepted（调用方关掉原弹窗），
	// job 在线程池执行写库，完成后 done 回 context 所在线程（GUI）弹结果。
	// 适合新增/修改这类会卡界面的慢操作；期间界面保持可交互。
	static bool confirmSuperAdminWriteAsync(const QString& action, QObject* context,
		std::function<void()> onAccepted,
		std::function<AsyncWriteResult()> job,
		std::function<void(const AsyncWriteResult&)> done);

private:
	std::shared_ptr<User> m_user{};
	bool is_super_admin{false};
};
