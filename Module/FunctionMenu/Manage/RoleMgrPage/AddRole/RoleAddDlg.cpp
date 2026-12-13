#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/SensitiveGuard.hpp"
#include "Common/Widgets/PermissionCombo.hpp"
#include "ContextHolder.h"
#include "Domain/Entity/Role.hpp"
#include "RoleAddDlg.h"
#include "Service/MenuService.h"
#include "Service/RoleService.h"

#include <QStandardItemModel>
#include <QAbstractItemView>
#include <QSignalBlocker>
#include <QStandardItem>
#include <stdexcept>
#include <QHash>

namespace {

// 菜单树展示用的两项数据：可读范围 + 全部菜单，一次查询取回避免中间状态
struct MenuTreeData {
	QList<std::shared_ptr<Menu>> allowed;
	QList<std::shared_ptr<Menu>> all;
};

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
	, ui(std::make_unique<Ui::RoleAddDlgClass>())
{
	ui->setupUi(this);

	// 顶层是自定义 QWidget 子类，样式表背景默认不生效；
	// 白底写在 .ui 里的 plain QWidget「bg」上，这里只开属性开关。
	setAttribute(Qt::WA_StyledBackground);

	// 可读列表：QStandardItemModel 自带勾选框，按 parent_id 拼成菜单树
	m_menuModel = new QStandardItemModel(this);
	ui->menuTreeView->setModel(m_menuModel);
	ui->menuTreeView->setEditTriggers(QAbstractItemView::NoEditTriggers);

	// 权限标识改成下拉选择，防止手输 admin/common/teacher 时打错字；
	// 菜单管理页不需要 teacher，这里三档全给
	PermissionCombo::fill(ui->keyBox, true);
	ui->keyHelp->setToolTip(ContextHolder::permissionHelpText());

	setRole(nullptr);
	// setRole 会重填 keyBox；等填完再接信号，避免初次构造时多刷一次列表
	connect(ui->keyBox, &QComboBox::currentTextChanged, this, &RoleAddDlg::onKeyChanged);
}

RoleAddDlg::~RoleAddDlg()
{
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

	// 列出全部启用菜单（含 admin 菜单），勾选状态表示「该角色能否查看」。
	// 可读范围统一由 MenuDao::GetAssignableMenuList 判定：admin / teacher 全勾，
	// common 只勾 perms != admin；下拉框一切换，这里立刻按新标识重算整棵树。
	const QString key = PermissionCombo::currentKey(ui->keyBox);
	const quint64 token = m_menuSerial.next();
	AsyncDb::query<MenuTreeData>(this,
		[key]() {
			auto* service = MenuService::instance();
			return MenuTreeData{ service->GetAssignableMenuList(key), service->GetAllMenus() };
		},
		[this, token](const AsyncQueryResult<MenuTreeData>& result) {
			if (!m_menuSerial.isCurrent(token) || !result.ok) {
				return;
			}
			QSet<quint32> readable;
			for (const auto& allowed : result.value.allowed) {
				if (allowed) {
					readable.insert(allowed->function_id);
				}
			}
			const auto& menus = result.value.all;
			QHash<quint32, QStandardItem*> items;
			for (const auto& menu : menus) {
				if (!menu) {
					continue;
				}
				const bool viewable = readable.contains(menu->function_id);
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
		});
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

	// 新增角色的显示排序默认 = 当前角色总数 + 1（例如现有 2 个角色就是 3）。
	// 这里从 Service 取全表 count，不受页面上搜索/状态筛选影响；用户仍可手动改。
	// role_sort 是 quint8、界面 spinBox 上限也是 255，超了就夹到 255。
	if (m_isCreate) {
		// 默认排序取全表角色数 +1，查询放后台；复用弹窗切态时旧结果直接丢弃
		const quint64 token = m_sortSerial.next();
		const auto expectedRole = m_role;
		AsyncDb::query<qint64>(this,
			[]() { return RoleService::instance()->search_roles_count(); },
			[this, token, expectedRole](const AsyncQueryResult<qint64>& result) {
				if (!m_sortSerial.isCurrent(token) || !result.ok
					|| !m_isCreate || m_role != expectedRole) {
					return;
				}
				qint64 nextSort = result.value + 1;
				if (nextSort < 1) {
					nextSort = 1;
				}
				if (nextSort > 255) {
					nextSort = 255;
				}
				expectedRole->role_sort = static_cast<quint8>(nextSort);
				ui->sortSpin->setValue(static_cast<int>(nextSort));
			});
	}

	// 系统角色（超管 / 教职员工）：改了名称或标识就会和用户表 remark、role_user 对不上
	m_builtin = !m_isCreate
		&& (m_role->role_name == ContextHolder::superAdminRole()
			|| ContextHolder::isSuperAdminRoleKey(m_role->role_key)
			|| m_role->role_name == ContextHolder::teacherRole()
			|| ContextHolder::isTeacherRoleKey(m_role->role_key));

	ui->titleLab->setText(titleHtml(m_isCreate ? QStringLiteral("添加角色") : QStringLiteral("修改角色")));
	ui->nameEdit->setText(m_role->role_name);
	// 选中过程中不要触发 currentTextChanged，末尾统一 rebuildMenuList 一次
	{
		const QSignalBlocker blocker(ui->keyBox);
		PermissionCombo::select(ui->keyBox, m_role->role_key, true);
	}
	ui->sortSpin->setValue(static_cast<int>(m_role->role_sort));
	ui->stateBox->setCurrentIndex(m_role->user_state == 1 ? 0 : 1);
	ui->remarkEdit->setText(m_role->remark);

	// 内置角色只读保护；Service 层还会再兜一道，UI 置灰只是提前告知
	ui->nameEdit->setEnabled(!m_builtin);
	ui->keyBox->setEnabled(!m_builtin);
	ui->stateBox->setEnabled(!m_builtin);

	// 勾选状态只由权限标识决定（可查看就勾选），菜单树始终展示全部菜单
	rebuildMenuList();
}

void RoleAddDlg::setExistingKeys(const QSet<QString>& names, const QSet<QString>& keys)
{
	// 只做内存比对，不查数据库；页面每次新增前都会重新传入当前缓存
	m_existingNames = names;
	m_existingKeys = keys;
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
	role->role_key = PermissionCombo::currentKey(ui->keyBox);
	role->role_sort = static_cast<quint8>(ui->sortSpin->value());
	role->user_state = ui->stateBox->currentIndex() == 0 ? 1 : 0;
	role->remark = ui->remarkEdit->text().trimmed();

	if (role->role_name.isEmpty() || role->role_key.isEmpty()) {
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Error, QStringLiteral("带 * 为必填项"));
		return;
	}

	// 内存查重：名称或权限标识已存在就不再往下走（修改态排除自己）
	if (m_isCreate && m_existingNames.contains(role->role_name)) {
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Error, QStringLiteral("角色名称已存在"));
		return;
	}
	if (m_isCreate && m_existingKeys.contains(role->role_key)) {
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Error, QStringLiteral("权限标识已存在"));
		return;
	}

	// 敏感词闸门：角色名称 / 备注过词库；权限标识是下拉里的英文 key，不参与展示
	if (SensitiveGuard::hit({ { QStringLiteral("角色名称"), role->role_name },
			{ QStringLiteral("备注"), role->remark } },
		this, true)) {
		return;
	}

	const bool wasCreate = m_isCreate;
	// 勾选集合必须在 UI 线程取（QStandardItemModel 不是线程安全的），
	// 后再交给后台任务；弹窗关掉后模型仍在，任务不碰它。
	const QSet<quint32> checkedIds = checkedMenuIds();

	// 超管写操作统一警告确认：新增/修改角色以及随之保存的菜单授权一起确认。
	// 点确定立即关弹窗，两表写入在后台线程完成，结果回主线程处理。
	ContextHolder::confirmSuperAdminWriteAsync(wasCreate? QStringLiteral("新增角色") : QStringLiteral("修改角色（含菜单权限）"),
		this,[this]() { close(); },   // 不设 WA_DeleteOnClose：close() 只隐藏，对象由 RoleMgrPage 复用
		[role, wasCreate, checkedIds]() -> AsyncWriteResult {
			auto* service = RoleService::instance();
			if (wasCreate) {
				// 新增角色：menu_ids 随 Role 对象一起交给 Service，
				// insertRole 会在一个事务里写 role + role_menu，不再事后补写。
				role->menu_ids.clear();
				for (quint32 id : checkedIds) {
					role->menu_ids.append(static_cast<qint32>(id));
				}
				if (!service->insertRole(role)) {
					return { false, QStringLiteral("保存失败，请检查权限或数据库连接") };
				}
			}
			else {
				// 修改态：role 表 + role_menu 覆盖写在同一事务里完成，
				// 任一步失败都会回滚，避免出现「角色改了但授权没改」的半成品
				if (!service->updateRole(role, checkedIds)) {
					return { false, QStringLiteral("保存失败，请检查权限或数据库连接") };
				}
			}
			return { true, wasCreate ? QStringLiteral("新增角色成功") : QStringLiteral("修改角色成功") };
		},
		[this, role, wasCreate](const AsyncWriteResult& result) {
			NotifyTipManager::instance()->addNotifyTip(
				result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
				result.message);
			if (!result.ok) {
				return;
			}
			// 角色已落库，切到修改态；下次保存就走 update 分支
			m_isCreate = false;
			m_role = role;
			emit sig_saved();
		});
}

void RoleAddDlg::on_remove_clicked()
{
	close();
}
