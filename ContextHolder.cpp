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

void ContextHolder::clearSelf()
{
	m_user.reset();
	is_super_admin = false;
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

QString ContextHolder::normalRole()
{
	return QStringLiteral("普通用户");
}

QString ContextHolder::normalRoleKey()
{
	return QStringLiteral("common");
}

QString ContextHolder::teacherRole()
{
	return QStringLiteral("教职员工");
}

QString ContextHolder::teacherRoleKey()
{
	return QStringLiteral("teacher");
}

bool ContextHolder::isTeacherRole(const QString& remark)
{
	return remark == teacherRole();
}

bool ContextHolder::isTeacherRoleKey(const QString& roleKey)
{
	return roleKey == teacherRoleKey();
}

QString ContextHolder::permissionHelpText()
{
	return QStringLiteral("common可以读取部分菜单，teacher可以读取所有菜单，admin拥有所有权限");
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

bool ContextHolder::confirmSuperAdminWrite(const QString& action,
	QObject* context, std::function<void()> onConfirm)
{
	// 普通用户不走警告框，仍按只读策略弹权限不足提醒
	if (!isSuperAdmin()) {
		requireSuperAdmin(action);
		return false;
	}

	// 复用同一个警告框：Hide 后 Coating 会摘掉 parent，QPointer 负责观察，
	// 进程内只保留这一个实例，避免每次写操作都 new 一个无人回收的弹窗。
	static QPointer<MsgBox> box;
	if (!box) {
		box = new MsgBox(MsgBox::Warning);
	}

	// 关键：复用前清掉上一轮 Ok_clicked 的回调。
	// 否则点第 N 次确定会连带执行前面 N 次捕获的写操作 lambda。
	QObject::disconnect(box, nullptr, nullptr, nullptr);
	box->setText(QStringLiteral("警告：超级管理员即将%1，此操作会直接修改系统数据，请确认继续。").arg(action));
	Coating::instance()->popup(box);

	// context 传调用方的 this：弹窗还开着但页面被销毁时，Qt 自动断开，
	// 回调不会落在已经析构的对象上。
	QObject::connect(box, &MsgBox::Ok_clicked, context, [onConfirm]() {
		if (onConfirm) {
			onConfirm();
		}
		});
	return true;
}

bool ContextHolder::confirmSuperAdminWriteAsync(const QString& action, QObject* context,
	std::function<void()> onAccepted,
	std::function<AsyncWriteResult()> job,
	std::function<void(const AsyncWriteResult&)> done)
{
	if (!isSuperAdmin()) {
		requireSuperAdmin(action);
		return false;
	}

	static QPointer<MsgBox> box;
	if (!box) {
		box = new MsgBox(MsgBox::Warning);
	}
	QObject::disconnect(box, nullptr, nullptr, nullptr);
	box->setText(QStringLiteral("警告：超级管理员即将%1，此操作会直接修改系统数据，请确认继续。").arg(action));
	Coating::instance()->popup(box);

	// MsgBox 内部 accepted 时会 emit Ok_clicked 再 hide，警告框本身会立即消失；
	// 这里再让调用方关掉「新增/修改」弹窗，然后才把写库任务丢进线程池。
	QObject::connect(box, &MsgBox::Ok_clicked, context,
		[context, onAccepted, job, done]() mutable {
			if (onAccepted) {
				onAccepted();
			}
			AsyncDb::run(context, std::move(job), std::move(done));
		});
	return true;
}
