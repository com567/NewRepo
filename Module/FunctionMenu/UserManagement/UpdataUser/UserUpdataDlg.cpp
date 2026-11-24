#include "Common/Notify/NotifyTipManager.h"
#include "Domain/Entity/User.hpp"
#include "Service/UserService.h"
#include "ContextHolder.h"
#include "UserUpdataDlg.h"

#include <QDate>
#include <QRegularExpression>
#include <QRegularExpressionValidator>

UserUpdataDlg::UserUpdataDlg(QWidget *parent)
	: QWidget(parent)
	, ui(new Ui::UserUpdataDlgClass())
{
	ui->setupUi(this);

	//手机号留空=未绑定(写 NULL)，填了必须是合法 11 位手机号
	ui->phoneEdit->setValidator(
		new QRegularExpressionValidator(QRegularExpression(QStringLiteral("^1[3-9]\\d{9}$")), ui->phoneEdit));
	//日期允许"未设置"：最小日期作为空值占位
	ui->birthEdit->setMinimumDate(QDate(1900, 1, 1));
	ui->birthEdit->setSpecialValueText(QStringLiteral("未设置"));
	ui->birthEdit->setCalendarPopup(true);
}

UserUpdataDlg::~UserUpdataDlg()
{
	delete ui;
}

void UserUpdataDlg::setUser(const std::shared_ptr<User>& user)
{
	if (!user)return;
	m_user = user;

	ui->accountLbl->setText(user->userName);
	ui->nickEdit->setText(user->nickName);
	ui->genderBox->setCurrentIndex(user->gender);   //0保密/1男/2女 与实体枚举正好对齐
	ui->roleBox->setCurrentIndex(ContextHolder::isSuperAdminRole(user->remark) ? 1 : 0);
	ui->stateNormal->setChecked(user->user_state == 1);
	ui->stateDisabled->setChecked(user->user_state != 1);
	ui->phoneEdit->setText(user->phoneNumber);

	const QDate birth = QDate::fromString(user->dateBirth, QStringLiteral("yyyy-MM-dd"));
	if (birth.isValid())
		ui->birthEdit->setDate(birth);
	else
		ui->birthEdit->setDate(ui->birthEdit->minimumDate());  //未设置

	// 角色是提权关键点：非超管连下拉框都不给动（正常流程下编辑框也不会被打开）
	ui->roleBox->setEnabled(ContextHolder::isSuperAdmin());
}

void UserUpdataDlg::on_define_clicked()
{
	if (!m_user)return;
	// 纵深防御：对话框若被别处复用，普通用户也不能提交任何修改。
	// 用静默拒绝而非弹窗，避免和入口的 requireSuperAdmin 叠出两层提示
	if (!ContextHolder::isSuperAdmin()) return;
	if (ui->nickEdit->text().trimmed().isEmpty()) {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Error, "带*为必填项");
		return;
	}

	//在副本上改，校验通过才落库，避免半途失败把内存里的用户改花
	auto user = std::make_shared<User>(*m_user);
	user->nickName = ui->nickEdit->text().trimmed();
	user->gender = qint8(ui->genderBox->currentIndex());
	user->dateBirth = ui->birthEdit->date() == ui->birthEdit->minimumDate()
		? QString()
		: ui->birthEdit->date().toString(QStringLiteral("yyyy-MM-dd"));
	user->phoneNumber = ui->phoneEdit->text().trimmed();
	user->remark = ui->roleBox->currentIndex() == 1 ? ContextHolder::superAdminRole() : QString();
	user->user_state = ui->stateNormal->isChecked() ? 1 : 0;

	try {
		if (!UserService::instance()->updateUser(user)) {
			NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Error, "修改失败");
			return;
		}
	}
	catch (const std::exception& e) {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Error, e.what());
		return;
	}

	NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Success, "修改成功");
	emit sig_updated();
	this->close();
}

void UserUpdataDlg::on_remove_clicked()
{
	this->close();
}
