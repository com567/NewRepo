#include "Common/Notify/NotifyTipManager.h"
#include "ContextHolder.h"
#include "Domain/Entity/Role.hpp"
#include "RoleAddDlg.h"
#include "Service/MenuService.h"
#include "Service/RoleService.h"

#include <QAbstractItemView>
#include <QHash>
#include <QStandardItem>
#include <QStandardItemModel>
#include <stdexcept>

namespace {

// 与 MenuDao 口径一致：perms=admin 的菜单只有 role_key=admin 的角色能看
bool isAdminPerm(const QString& perms)
{
	return perms.trimmed().compare(ContextHolder::superAdminRoleKey(), Qt::CaseInsensitive) == 0;
}

// 递归收集整棵树的勾选项（改 TreeView 后勾选项可能在任意深度）
void collectCheckedIds(const QStandardItem* item, QSet<quint32>& ids)
{
	if (!item) {
		return;
	}
	if (item->checkState() == Qt::Checked) {
		ids.insert(static_cast<quint32>(item->data(Qt::UserRole).toUInt()));
	}
	for (int i = 0; i < item->rowCount(); ++i) {
		collectCheckedIds(item->child(i), ids);
	}
}

}   // namespace

RoleAddDlg::RoleAddDlg(QWidget* parent)
	: QWidget(parent)
	, ui(new Ui::RoleAddDlgClass())
{
	ui->setupUi(this);

	// 顶层是自定义 QWidget 子类，样式表背景默认不生效；
	// 白底写在 .ui 里的 plain QWidget「bg」上，这里只开属性开关。
	setAttribute(Qt::WA_StyledBackground);

	// 可读列表：QStandardItemModel 自带勾选框，按 parent_id 拼成菜单树
	m_menuModel = new QStandardItemModel(this);
	ui->menuTreeView->setModel(m_menuModel);
	ui->menuTreeView->setEditTriggers(QAbstractItemView::NoEditTriggers);

	setRole(nullptr);
	// setRole 会重填 keyEdit；等填完再接信号，避免初次构造时多刷一次列表
	connect(ui->keyEdit, &QLineEdit::textChanged, this, &RoleAddDlg::onKeyChanged);
}

RoleAddDlg::~RoleAddDlg()
{
	delete ui;
}

QString RoleAddDlg::titleHtml(const QString& text)
{
	return QStringLiteral("<html><head/><body><p><span style=\" font-size:18pt;\">%1</span></p></body></html>").arg(text);
}

QSet<quint32> RoleAddDlg::checkedMenuIds() const
{
	QSet<quint32> ids;
	if (!m_menuModel) {
		return ids;
	}
	for (int row = 0; row < m_menuModel->rowCount(); ++row) {
		collectCheckedIds(m_menuModel->item(row), ids);
	}
	return ids;
}

void RoleAddDlg::rebuildMenuList()
{
	if (!m_menuModel) {
		return;
	}
	// 复用同一个弹窗时模型必须全清，否则上次勾选会残留
	m_menuModel->clear();

	// 列出全部启用菜单（含 admin 菜单），勾选状态表示「该角色能否查看」：
	// admin 角色全勾，其它角色只勾 perms != admin 的菜单。
	const QString key = ui->keyEdit->text().trimmed();
	const bool isAdminRole = ContextHolder::isSuperAdminRoleKey(key);
	const auto menus = MenuService::instance()->GetAllMenus();
	QHash<quint32, QStandardItem*> items;
	for (const auto& menu : menus) {
		if (!menu) {
			continue;
		}
		const bool viewable = isAdminRole || !isAdminPerm(menu->perms);
		auto* item = new QStandardItem(menu->function_name);
		// 不可查看的菜单显示为未勾选且禁用，避免误点后界面与真实权限矛盾
		item->setFlags(viewable ? (Qt::ItemIsEnabled | Qt::ItemIsUserCheckable)
			: Qt::ItemIsUserCheckable);
		item->setCheckState(viewable ? Qt::Checked : Qt::Unchecked);
		item->setData(menu->function_id, Qt::UserRole);
		items.insert(menu->function_id, item);
	}

	// 按 parent_id 拼成完整菜单树（admin 菜单也显示，只是未勾选）
	for (const auto& menu : menus) {
		if (!menu) {
			continue;
		}
		QStandardItem* item = items.value(menu->function_id);
		QStandardItem* parent = menu->parent_id == 0 ? nullptr : items.value(menu->parent_id);
		if (parent && parent != item) {
			parent->appendRow(item);
		} else {
			m_menuModel->appendRow(item);
		}
	}
	ui->menuTreeView->expandAll();
}

void RoleAddDlg::onKeyChanged(const QString&)
{
	// 权限标识变了，可查看范围随之变化：整棵树按新标识重算勾选，菜单本身始终全部显示
	rebuildMenuList();
}

void RoleAddDlg::setRole(const std::shared_ptr<Role>& role)
{
	m_isCreate = !role || role->role_id <= 0;
	m_role = m_isCreate ? std::make_shared<Role>() : std::make_shared<Role>(*role);

	// 内置超管角色：改了名称/标识就会和用户表 remark 里的「超级管理员」对不上
	m_builtin = !m_isCreate
		&& (m_role->role_name == ContextHolder::superAdminRole()
			|| ContextHolder::isSuperAdminRoleKey(m_role->role_key));

	ui->titleLab->setText(titleHtml(m_isCreate ? QStringLiteral("添加角色") : QStringLiteral("修改角色")));
	ui->nameEdit->setText(m_role->role_name);
	ui->keyEdit->setText(m_role->role_key);
	ui->sortSpin->setValue(static_cast<int>(m_role->role_sort));
	ui->stateBox->setCurrentIndex(m_role->user_state == 1 ? 0 : 1);
	ui->remarkEdit->setText(m_role->remark);

	// 内置角色只读保护；Service 层还会再兜一道，UI 置灰只是提前告知
	ui->nameEdit->setEnabled(!m_builtin);
	ui->keyEdit->setEnabled(!m_builtin);
	ui->stateBox->setEnabled(!m_builtin);

	// 勾选状态只由权限标识决定（可查看就勾选），菜单树始终展示全部菜单
	rebuildMenuList();
}

void RoleAddDlg::on_define_clicked()
{
	// UI 闸门：普通用户点了只弹提醒，不做任何写操作
	if (!ContextHolder::requireSuperAdmin(m_isCreate
		? QStringLiteral("新增角色") : QStringLiteral("修改角色"))) {
		return;
	}

	auto role = std::make_shared<Role>(*m_role);
	role->role_name = ui->nameEdit->text().trimmed();
	role->role_key = ui->keyEdit->text().trimmed();
	role->role_sort = static_cast<quint8>(ui->sortSpin->value());
	role->user_state = ui->stateBox->currentIndex() == 0 ? 1 : 0;
	role->remark = ui->remarkEdit->text().trimmed();

	if (role->role_name.isEmpty() || role->role_key.isEmpty()) {
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Error, QStringLiteral("带 * 为必填项"));
		return;
	}

	const bool wasCreate = m_isCreate;
	try {
		auto* service = RoleService::instance();
		const bool ok = wasCreate ? service->insertRole(role) : service->updateRole(role);
		if (!ok) {
			NotifyTipManager::instance()->addNotifyTip(
				NotifyTipBox::IconType::Error,
				QStringLiteral("保存失败，请检查权限或数据库连接"));
			return;
		}
		// 角色已经落库，先切到修改态；下面菜单授权失败时重试不会重复 insert
		m_isCreate = false;
		m_role = role;
		// 角色保存成功拿到 role_id 后再写可读列表；Service 会按 role_key 再过滤一次
		if (!service->setRoleMenus(role->role_id, checkedMenuIds())) {
			NotifyTipManager::instance()->addNotifyTip(
				NotifyTipBox::IconType::Error, QStringLiteral("菜单授权保存失败"));
			return;
		}
	}
	catch (const std::exception& e) {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Error, e.what());
		return;
	}

	NotifyTipManager::instance()->addNotifyTip(
		NotifyTipBox::IconType::Success,
		wasCreate ? QStringLiteral("新增角色成功") : QStringLiteral("修改角色成功"));
	emit sig_saved();
	// 不设 WA_DeleteOnClose：close() 只隐藏，对象由 RoleManagement 复用
	close();
}

void RoleAddDlg::on_remove_clicked()
{
	close();
}
