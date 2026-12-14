#include "Authentication.h"
#include "Common/Utils/Coating.h"
#include "ContextHolder.h"
#include "Domain/Entity/User.hpp"
#include "Service/UserService.h"
#include "ui_Authentication.h"

#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPushButton>
#include <QShowEvent>
#include <QToolButton>

namespace {
	/* 弹窗复用一份：Coating::popup 期间 parent 会被挂到遮罩上，
	 * 用 QPointer 观察，遮罩或主窗口析构时自动置空。 */
	QPointer<Authentication> g_dlg;

	// 会话级验证状态：只在内存里，不落盘、不进 Redis
	bool g_sessionVerified = false;

	Authentication* ensureDialog()
	{
		if (!g_dlg) {
			g_dlg = new Authentication();
		}
		return g_dlg;
	}
}

Authentication::Authentication(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::AuthenticationClass>())
{
	ui->setupUi(this);

	// 顶层是自定义 QWidget 子类，样式表背景默认不生效；白底写在 .ui 的 bg 上
	setAttribute(Qt::WA_StyledBackground);
	setWindowFlag(Qt::FramelessWindowHint);

	connect(ui->define, &QPushButton::clicked, this, &Authentication::onDefineClicked);
	connect(ui->remove, &QPushButton::clicked, this, &Authentication::onRemoveClicked);
	connect(ui->btnClose, &QToolButton::clicked, this, &Authentication::onRemoveClicked);
	connect(ui->passwordEdit, &QLineEdit::returnPressed, this, &Authentication::onDefineClicked);

	setAction(QString());
	showError(QString());
}

Authentication::~Authentication()
{}

void Authentication::setAction(const QString& action)
{
	m_action = action;
	ui->hintLab->setText(action.isEmpty()
		? QStringLiteral("超级管理员的任何改动都会直接写入系统数据。\n请输入当前账号的登录密码确认身份。")
		: QStringLiteral("超级管理员即将%1，此操作会直接写入系统数据。\n请输入当前账号的登录密码确认身份。")
			.arg(action));
}

QString Authentication::action() const
{
	return m_action;
}

bool Authentication::isSessionVerified()
{
	return g_sessionVerified;
}

void Authentication::resetSession()
{
	g_sessionVerified = false;

	// 还开着的验证框一起收掉：退出登录后遮罩挂在即将销毁的主窗口上会挡住宿主界面。
	// hide 走 Coating 的 Hide 分支，遮罩和 parent 绑定会一并解除。
	if (g_dlg) {
		g_dlg->m_pending = nullptr;
		g_dlg->m_context = nullptr;
		g_dlg->m_hasContext = false;
		g_dlg->hide();
	}
}

bool Authentication::requireVerify(const QString& action, QObject* context,
	std::function<void()> onPassed)
{
	// 本次登录已经验过：不重复打扰
	if (g_sessionVerified) {
		if (onPassed) {
			onPassed();
		}
		return true;
	}

	auto* dlg = ensureDialog();
	dlg->m_pending = std::move(onPassed);
	dlg->m_context = context;
	dlg->m_hasContext = (context != nullptr);
	dlg->setAction(action);
	dlg->ui->passwordEdit->clear();
	dlg->showError(QString());

	Coating* coat = Coating::instance();
	// 验证期间 Esc 不许直接收遮罩，否则一键就绕过去了
	coat->setEscapeCloses(false);
	coat->popup(dlg);
	dlg->ui->passwordEdit->setFocus();
	return false;
}

void Authentication::runVerifiedWrite(const QString& action, QObject* context,
	std::function<AsyncWriteResult()> job,
	std::function<void(const AsyncWriteResult&)> done)
{
	if (g_sessionVerified) {
		AsyncDb::run(context, std::move(job), std::move(done));
		return;
	}

	// 未验证：先把任务挂着，验过再跑。job / done 各自只搬一次，用 mutable lambda 承接。
	requireVerify(action, context,
		[context, job = std::move(job), done = std::move(done)]() mutable {
			AsyncDb::run(context, std::move(job), std::move(done));
		});
}

void Authentication::dismissNow()
{
	if (!g_dlg) {
		return;
	}
	Coating::instance()->dismiss(g_dlg.data());
}

void Authentication::onDefineClicked()
{
	const QString input = ui->passwordEdit->text();
	if (input.isEmpty()) {
		showError(QStringLiteral("请输入登录密码"));
		ui->passwordEdit->setFocus();
		return;
	}
	if (!checkPassword(input)) {
		showError(QStringLiteral("密码不正确，请重新输入"));
		ui->passwordEdit->clear();
		ui->passwordEdit->setFocus();
		return;
	}

	showError(QString());
	finish(true);
}

void Authentication::onRemoveClicked()
{
	showError(QString());
	finish(false);
}

bool Authentication::checkPassword(const QString& input)
{
	if (input.isEmpty()) {
		return false;
	}

	const auto self = ContextHolder::instance()->getSelf();
	if (!self) {
		return false;
	}
	// 主路径：内存里的密码。登录时由 UserDao 查出来的就是这份，改密码又只在
	// 登录页（未登录、无 self）发生，所以正常情况下这里永远是准的。
	if (self->password == input) {
		return true;
	}

	/* 内存对不上时不再直接查库，改查用户列表缓存。
	 * UserService::UserList() 的口径就是「Redis 命中直接反序列化，miss 才回源一次并回填」，
	 * 所以缓存有效时这条路径完全不碰 MySQL；缓存里存了 password 字段（见 CacheCodec），
	 * 足够用来比对。写操作后 invalidateUsers() 已清过命名空间，不会拿到脏密码。
	 * 不用 UserService::searchUser_name：它带「账号必须 12 位」的登录页约束，
	 * 拿来做校验会把历史账号判错。 */
	const auto users = UserService::instance()->UserList();
	for (const auto& user : users) {
		if (!user || user->userName != self->userName) {
			continue;
		}
		if (user->password == input) {
			self->password = user->password;	// 顺手纠正内存，后续验证只查内存
			return true;
		}
		break;
	}
	return false;
}

void Authentication::showError(const QString& text)
{
	ui->errorLab->setText(text);
}

void Authentication::finish(bool verified)
{
	auto callback = m_pending;
	m_pending = nullptr;

	const bool contextAlive = !m_hasContext || !m_context.isNull();
	m_context = nullptr;
	m_hasContext = false;

	Coating::instance()->setEscapeCloses(true);
	this->hide();	// Hide 会走到 Coating 的 releasePopup，遮罩一起收

	if (!verified) {
		emit sig_canceled();
		return;
	}

	g_sessionVerified = true;
	emit sig_verified();

	// 页面在等待期间可能已经被销毁，界面回调就别再碰它了
	if (callback && contextAlive) {
		callback();
	}
}

void Authentication::showEvent(QShowEvent* event)
{
	QWidget::showEvent(event);
	ui->passwordEdit->setFocus();
}

void Authentication::keyPressEvent(QKeyEvent* event)
{
	if (event->key() == Qt::Key_Escape) {
		// Esc 等同于点「取消」：不验证、不执行任何写操作
		onRemoveClicked();
		event->accept();
		return;
	}
	QWidget::keyPressEvent(event);
}
