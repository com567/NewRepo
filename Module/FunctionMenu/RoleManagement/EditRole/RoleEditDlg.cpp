#include "ContextHolder.h"
#include "Common/Notify/NotifyTipManager.h"
#include "Domain/Entity/Role.hpp"
#include "RoleEditDlg.h"
#include "Service/RoleService.h"

#include <stdexcept>

RoleEditDlg::RoleEditDlg(QWidget* parent)
	: QWidget(parent)
	, ui(new Ui::RoleEditDlgClass())
{
	ui->setupUi(this);
	// 顶层是自定义 QWidget 子类，样式表背景默认不生效；
	// 白底圆角写在 .ui 里的 plain QWidget「bg」上，这里只开属性开关。
	setAttribute(Qt::WA_StyledBackground);
	setRole({});
}

RoleEditDlg::~RoleEditDlg()
{
	delete ui;
}

void RoleEditDlg::setRole(const std::shared_ptr<Role>& role)
{
	m_isCreate = !role || role->role_id <= 0;
	m_role = m_isCreate ? std::make_shared<Role>() : std::make_shared<Role>(*role);

	// 内置超管角色：改了名称/标识就会和用户表 remark 里的「超级管理员」对不上
	m_builtin = !m_isCreate
		&& (m_role->role_name == ContextHolder::superAdminRole()
			|| m_role->role_key == QStringLiteral("admin"));

	ui->titleLab->setText(m_isCreate
		? QStringLiteral("新增角色")
		: QStringLiteral("修改角色"));
	ui->nameEdit->setText(m_role->role_name);
	ui->keyEdit->setText(m_role->role_key);
	ui->sortSpin->setValue(static_cast<int>(m_role->role_sort));
	ui->stateBox->setCurrentIndex(m_role->user_state == 1 ? 0 : 1);
	ui->remarkEdit->setText(m_role->remark);

	ui->nameEdit->setEnabled(!m_builtin);
	ui->keyEdit->setEnabled(!m_builtin);
	ui->stateBox->setEnabled(!m_builtin);   // 内置超管角色不允许停用
}

void RoleEditDlg::on_define_clicked()
{
	// UI 闸门：普通用户点了只弹提醒，不做任何写操作
	if (!ContextHolder::requireSuperAdmin(m_isCreate
		? QStringLiteral("新增角色")
		: QStringLiteral("修改角色"))) {
		return;
	}

	auto edited = std::make_shared<Role>(*m_role);
	edited->role_name = ui->nameEdit->text().trimmed();
	edited->role_key = ui->keyEdit->text().trimmed();
	edited->role_sort = static_cast<quint8>(ui->sortSpin->value());
	edited->user_state = ui->stateBox->currentIndex() == 0 ? 1 : 0;
	edited->remark = ui->remarkEdit->text().trimmed();

	try {
		auto* service = RoleService::instance();
		const bool ok = m_isCreate
			? service->insertRole(edited)
			: service->updateRole(edited);
		if (!ok) {
			NotifyTipManager::instance()->addNotifyTip(
				NotifyTipBox::IconType::Error, QStringLiteral("保存失败，请检查权限或数据库连接"));
			return;
		}
	}
	catch (const std::exception& e) {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Error, e.what());
		return;
	}

	NotifyTipManager::instance()->addNotifyTip(
		NotifyTipBox::IconType::Success,
		m_isCreate ? QStringLiteral("新增角色成功") : QStringLiteral("修改成功"));
	emit sig_updated();
	close();   // 不设 WA_DeleteOnClose：close() 只隐藏，对象由 RoleManagement 复用
}

void RoleEditDlg::on_remove_clicked()
{
	close();
}
