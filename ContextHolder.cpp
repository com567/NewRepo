#include "ContextHolder.h"
#include "Domain/Entity/User.hpp"
#include "Common/Widgets/MsgBox/MsgBox.h"
#include "Common/Utils/Coating.h"

#include <QPointer>

ContextHolder::ContextHolder()
{}

ContextHolder::~ContextHolder()
{}

void ContextHolder::setSelf(std::shared_ptr<User> user)
{
	m_user = user;
}

std::shared_ptr<User> ContextHolder::getSelf() const
{
	return m_user;
}



QString ContextHolder::superAdminRole()
{
	return QStringLiteral("超级管理员");
}

bool ContextHolder::isSuperAdminRole(const QString& remark)
{
	return remark == superAdminRole();
}

QString ContextHolder::superAdminRoleKey()
{
	return QStringLiteral("admin");
}

bool ContextHolder::isSuperAdminRoleKey(const QString& roleKey)
{
	return roleKey == superAdminRoleKey();
}

QString ContextHolder::normalRoleKey()
{
	return QStringLiteral("common");
}

bool ContextHolder::isLoggedIn()
{
	auto* ctx = instance();
	return ctx && ctx->m_user != nullptr;
}

bool ContextHolder::isSuperAdmin()
{
	auto* ctx = instance();
	return ctx && ctx->m_user && isSuperAdminRole(ctx->m_user->remark);
}

bool ContextHolder::isSelf(qint32 userId)
{
	auto* ctx = instance();
	return ctx && ctx->m_user && ctx->m_user->id == userId;
}

qint32 ContextHolder::selfId()
{
	auto* ctx = instance();
	return ctx && ctx->m_user ? ctx->m_user->id : -1;
}

bool ContextHolder::requireSuperAdmin(const QString& action)
{
	if (isSuperAdmin()) {
		return true;
	}

	// 两个管理页共用同一个提示框，避免每次点击都 new 一个 MsgBox。
	// 不接 Ok_clicked：点确定/取消/关闭只收起弹窗，不会触发任何写操作
	static QPointer<MsgBox> box;
	if (!box) {
		box = new MsgBox(MsgBox::Error);
	}
	box->setText(QStringLiteral("权限不足：只有超级管理员可以%1").arg(action));
	Coating::instance()->popup(box);
	return false;
}
