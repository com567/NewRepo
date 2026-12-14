#pragma once
#include "Common/Utils/AsyncDbTask.hpp"

#include <QMetaObject>
#include <QPointer>
#include <QString>
#include <QWidget>
#include <functional>
#include <memory>

namespace Ui { class AuthenticationClass; }
class QKeyEvent;
class QShowEvent;

/*
 * 超级管理员写操作的身份验证。
 *
 * 规则：一次登录只验一次 —— 登录后第一次改库时弹框要密码，通过后本次登录
 * 内不再追问；退出登录（ContextHolder::clearSelf）或换账号登录时状态清零，
 * 不落盘、不进 Redis，重启程序也必须重新验证。
 *
 * 两个用法，按场景选：
 *   1) ContextHolder::confirmSuperAdminWrite(Async) —— 走「警告确认框」的写操作已在内部接好，
 *      页面不用管；
 *   2) Authentication::runVerifiedWrite(...) —— 页面自己弹了 MsgBox 确认框、
 *      在 Ok_clicked 里直接 AsyncDb::run 的写操作，把 AsyncDb::run 换成它即可。
 *
 * 密码校验口径与登录页一致（库里是明文比对），但**不查数据库**：先比内存里
 * ContextHolder 的 password，对不上再查 UserService::UserList() 的用户列表缓存
 * （Redis 命中直接返回，miss 才回源一次并回填），命中后顺手纠正内存。
 *
 * 明确不接这道闸门的两类：
 *   - 个人中心改自己的资料（头像 / 昵称 / 性别 / 生日 / 手机号）；
 *   - 注销账号（本来就要输密码）。
 * 它们属账号自身流程，把它们换成 runVerifiedWrite 会让改个昵称都要再输一遍密码，
 * 体验上是倒退。管理模块里动别人/动系统数据的写操作才归这里管。
 */
class Authentication : public QWidget
{
	Q_OBJECT

public:
	explicit Authentication(QWidget* parent = nullptr);
	~Authentication();

	// 本次要执行的动作，显示在提示语里（例如「删除用户「张三」」）
	void setAction(const QString& action);
	QString action() const;

	// ===== 会话级验证状态：一次登录验一次 =====
	static bool isSessionVerified();
	// 登录成功 / 退出登录时清零（由 ContextHolder 调，别在页面里直接调）
	static void resetSession();

	/* 写操作闸门。
	 * 已验证：同步执行 onPassed 并返回 true（调用方后续代码可以立即继续）；
	 * 未验证：弹出密码框并返回 false，验证通过后在弹窗回调里执行 onPassed。
	 * context 传发起操作的页面/弹窗 this，页面在等待期间被销毁则不再回调。 */
	static bool requireVerify(const QString& action, QObject* context,
		std::function<void()> onPassed);

	/* 把「确认框点确定之后要执行的写库任务」包起来：已验证直接跑，
	 * 未验证先验身再跑。签名与 AsyncDb::run 一致，替换成本最低。 */
	static void runVerifiedWrite(const QString& action, QObject* context,
		std::function<AsyncWriteResult()> job,
		std::function<void(const AsyncWriteResult&)> done);

	// 页面析构 / 切换视口前调用，把遮罩与弹窗的绑定解开
	static void dismissNow();

signals:
	void sig_verified();
	void sig_canceled();

protected:
	void keyPressEvent(QKeyEvent* event) override;
	void showEvent(QShowEvent* event) override;

private:
	void onDefineClicked();
	void onRemoveClicked();
	bool checkPassword(const QString& input);
	void showError(const QString& text);
	void finish(bool verified);

	std::unique_ptr<Ui::AuthenticationClass> ui;
	QString m_action;
	std::function<void()> m_pending;
	QPointer<QObject> m_context;
	bool m_hasContext{ false };
};
