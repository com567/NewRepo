#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/SensitiveGuard.hpp"
#include "ContextHolder.h"
#include "Domain/Entity/User.hpp"
#include "Service/UserService.h"
#include "UserAddDlg.h"

#include <QDate>
#include <QRegularExpressionValidator>
#include <stdexcept>

UserAddDlg::UserAddDlg(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::UserAddDlgClass>())
{
	ui->setupUi(this);

	// 顶层是自定义 QWidget 子类，样式表背景默认不生效；
	// 白底写在 .ui 里的 plain QWidget「bg」上，这里只开属性开关。
	setAttribute(Qt::WA_StyledBackground);
	/*
	 * 角色下拉固定三项内置角色（顺序与 .ui 一致）：
	 * 普通用户 / 超级管理员 / 教职员工，对应 role 表的 common / admin / teacher。
	 * itemData 存的是 user.remark 的口径（角色名，普通用户为空串），
	 * 写库时直接读 itemData，不按下标硬编码 —— 以后加角色才不会错位。
	 */
	ui->roleBox->setItemData(0, QString());
	ui->roleBox->setItemData(1, ContextHolder::superAdminRole());
	ui->roleBox->setItemData(2, ContextHolder::teacherRole());
	ui->birthEdit->setMinimumDate(QDate(1900, 1, 1));
	ui->birthEdit->setSpecialValueText(QStringLiteral("未设置"));
	ui->birthEdit->setCalendarPopup(true);
	ui->phoneEdit->setValidator(
		new QRegularExpressionValidator(
			QRegularExpression(QStringLiteral("^1[3-9]\\d{9}$")), ui->phoneEdit));

	setUser(nullptr);
}

UserAddDlg::~UserAddDlg()
{
}

QString UserAddDlg::titleHtml(const QString& text)
{
	return QStringLiteral("<html><head/><body><p><span style=\" font-size:18pt;\">%1</span></p></body></html>").arg(text);
}

static QString fieldHtml(const QString& label, bool required)
{
	return QStringLiteral("<html><head/><body><p>%1%2</p></body></html>").arg(
		label,
		required ? QStringLiteral("<span style=\" color:rgb(255,0,0);\">*</span>") : QString());
}

void UserAddDlg::setUser(const std::shared_ptr<User>& user)
{
	m_user = user;   // 空指针 = 新增态，非空 = 修改态
	const bool create = isCreate();
	ui->titleLab->setText(titleHtml(create ? QStringLiteral("添加用户") : QStringLiteral("修改用户")));

	// 账号是登录标识，且由系统自动生成（12 位随机数字，Service 负责）：
	// 新增态整行不显示，免得有人以为要填；修改态只读展示，不让动。
	// 密码修改是账号自身流程，不在这个管理弹窗里，所以修改态也不是必填。
	ui->row_account->setVisible(!create);
	ui->label_account->setText(fieldHtml(QStringLiteral("账号"), false));
	ui->accountEdit->setEnabled(false);
	ui->accountEdit->clear();
	ui->label_password->setText(fieldHtml(QStringLiteral("密码"), create));
	ui->passwordEdit->setEnabled(create);
	ui->passwordEdit->clear();
	ui->passwordEdit->setPlaceholderText(
		create ? QString() : QStringLiteral("修改密码请使用个人中心"));

	ui->nickEdit->clear();
	ui->genderBox->setCurrentIndex(0);
	// 清掉上一次编辑时追加的自定义角色项，回到固定的三项内置角色
	while (ui->roleBox->count() > 3) {
		ui->roleBox->removeItem(3);
	}
	ui->roleBox->setCurrentIndex(0);
	ui->stateNormal->setChecked(true);
	ui->stateDisabled->setChecked(false);
	ui->phoneEdit->clear();
	ui->birthEdit->setDate(ui->birthEdit->minimumDate());

	// 角色是提权关键点：非超管连下拉框都不给动
	ui->roleBox->setEnabled(ContextHolder::isSuperAdmin());

	if (create) {
		return;
	}

	ui->accountEdit->setText(m_user->userName);
	ui->nickEdit->setText(m_user->nickName);
	ui->genderBox->setCurrentIndex(qBound(0, static_cast<int>(m_user->gender), 2));
	// remark 存角色名：空串 = 普通用户；内置三项按名称反查，
	// 自定义角色（角色管理里新建的）追加一项原样保留，保存时不会被静默降级
	const QString remark = m_user->remark.trimmed();
	if (remark.isEmpty()) {
		ui->roleBox->setCurrentIndex(0);
	} else {
		int roleIndex = ui->roleBox->findData(remark);
		if (roleIndex < 0) {
			ui->roleBox->addItem(remark, remark);
			roleIndex = ui->roleBox->count() - 1;
		}
		ui->roleBox->setCurrentIndex(roleIndex);
	}
	ui->stateNormal->setChecked(m_user->user_state == 1);
	ui->stateDisabled->setChecked(m_user->user_state != 1);
	ui->phoneEdit->setText(m_user->phoneNumber);

	const QDate birth = QDate::fromString(m_user->dateBirth, QStringLiteral("yyyy-MM-dd"));
	if (birth.isValid()) {
		ui->birthEdit->setDate(birth);
	}
}

void UserAddDlg::on_define_clicked()
{
	const bool create = isCreate();
	// UI 闸门：普通用户点了只弹提醒，不写数据
	if (!ContextHolder::requireSuperAdmin(create
		? QStringLiteral("新增用户") : QStringLiteral("修改用户"))) {
		return;
	}
	// 纵深防御：普通用户若绕过 UI 复用本弹窗，静默拒绝，不叠第二层提示
	if (!ContextHolder::isSuperAdmin()) {
		return;
	}

	// 修改态在副本上改，校验失败不会把内存里的原用户改花
	auto user = create ? std::make_shared<User>() : std::make_shared<User>(*m_user);
	if (create) {
		// 账号不在这里填：UserName 留空，由 UserService::insertUser 生成 12 位随机号
		user->password = ui->passwordEdit->text();
	}
	user->nickName = ui->nickEdit->text().trimmed();
	user->gender = static_cast<qint8>(ui->genderBox->currentIndex());  // 0保密/1男/2女，与实体对齐
	user->dateBirth = ui->birthEdit->date() == ui->birthEdit->minimumDate()
		? QString()
		: ui->birthEdit->date().toString(QStringLiteral("yyyy-MM-dd"));
	user->phoneNumber = ui->phoneEdit->text().trimmed();
	// 角色取下拉项的 itemData（= user.remark 口径的角色名，普通用户为空串），
	// 不按下标硬编码；Service 会再回 role 表核对一次「存在且启用」
	user->remark = ui->roleBox->currentData().toString();
	user->user_state = ui->stateNormal->isChecked() ? 1 : 0;

	if (user->nickName.isEmpty() || (create && user->password.isEmpty())) {
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Error, QStringLiteral("带 * 为必填项"));
		return;
	}

	/*
	 * 敏感词闸门：昵称过词库，命中就弹警告框拦下，不进入写库流程。
	 * 账号不查：它是系统生成的 12 位数字，不可能带词，查了也没用。
	 * 修改态账号只读、改不了，本来也只查昵称。
	 * 密码不查：它是密文输入、不参与任何展示，且限制密码用词只会让用户没法
	 * 设置自己想要的强密码。
	 */
	if (SensitiveGuard::hit({ { QStringLiteral("昵称"), user->nickName } }, this, true)) {
		return;
	}

	// 超管写操作统一警告确认：校验通过后才提示，取消则什么都不做。
	// 点确定后立刻关掉本弹窗，写库交给线程池，结果回主线程再弹通知。
	ContextHolder::confirmSuperAdminWriteAsync(create
		? QStringLiteral("新增用户") : QStringLiteral("修改用户"),
		this,
		[this]() { close(); },   // 不设 WA_DeleteOnClose：close() 只隐藏，对象由页面复用
		[user, create]() -> AsyncWriteResult {
			auto* service = UserService::instance();
			const bool ok = create ? service->insertUser(user) : service->updateUser(user);
			if (!ok) {
				return { false, QStringLiteral("保存失败，请检查权限或数据库连接") };
			}
			if (create) {
				// 账号是系统生成的，管理员得知道它才能把账号告诉对方
				return { true, QStringLiteral("新增用户成功，登录账号：%1").arg(user->userName) };
			}
			return { true, QStringLiteral("修改用户成功") };
		},
		[this](const AsyncWriteResult& result) {
			NotifyTipManager::instance()->addNotifyTip(
				result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
				result.message);
			if (result.ok) {
				emit sig_saved();   // 页面刷新也只在成功时做
			}
		});
}

void UserAddDlg::on_remove_clicked()
{
	close();
}
