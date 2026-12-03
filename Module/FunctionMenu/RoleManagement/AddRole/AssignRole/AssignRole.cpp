#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/Coating.h"
#include "ContextHolder.h"
#include "Domain/Entity/Role.hpp"
#include "Domain/Entity/User.hpp"
#include "Service/RoleService.h"
#include "Service/UserService.h"
#include "AssignRole.h"

#include <QAbstractItemView>
#include <QHeaderView>
#include <QSignalBlocker>
#include <QStandardItem>
#include <stdexcept>

namespace {

// 一次查询取回「所有用户」和「当前角色已分配的用户」，避免两次查询之间数据变化
struct RoleAssignData {
	QList<std::shared_ptr<User>> users;
	QSet<qint32> assigned;
};

}   // namespace

AssignRole::AssignRole(QWidget* parent)
	: QWidget(parent)
	, ui(new Ui::AssignRoleClass())
{
	ui->setupUi(this);

	// 顶层是自定义 QWidget 子类，样式表背景默认不生效；白底写在 .ui 的 plain QWidget「bg」上
	setAttribute(Qt::WA_StyledBackground);

	m_model = new QStandardItemModel(this);
	m_model->setHorizontalHeaderLabels({ QStringLiteral("分配"), QStringLiteral("用户") });
	ui->userView->setModel(m_model);
	ui->userView->setEditTriggers(QAbstractItemView::NoEditTriggers);
	ui->userView->verticalHeader()->hide();
	ui->userView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
	ui->userView->setColumnWidth(0, 70);
	ui->userView->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
}

AssignRole::~AssignRole()
{
	delete ui;
}

void AssignRole::setRole(const std::shared_ptr<Role>& role)
{
	m_role = role;
	m_model->removeRows(0, m_model->rowCount());
	m_initialChecked.clear();
	// 列表加载期间禁掉确定，防止空模型被当成「取消所有用户的角色」提交
	m_loaded = false;
	ui->define->setEnabled(false);
	if (!m_role) {
		return;
	}

	ui->titleLab->setText(
		QStringLiteral("<html><head/><body><p><span style=\" font-size:16pt;\">分配角色「%1」</span></p></body></html>")
			.arg(m_role->role_name));

	const qint32 roleId = m_role->role_id;
	const quint64 token = m_querySerial.next();
	AsyncDb::query<RoleAssignData>(this,
		[roleId]() {
			RoleAssignData data;
			data.users = UserService::instance()->UserList();
			data.assigned = RoleService::instance()->userIdsOfRole(roleId);
			return data;
		},
		[this, token](const AsyncQueryResult<RoleAssignData>& result) {
			if (!m_querySerial.isCurrent(token)) {
				return;
			}
			if (!result.ok) {
				NotifyTipManager::instance()->addNotifyTip(
					NotifyTipBox::IconType::Error, "加载用户列表失败");
				return;
			}
			for (const auto& user : result.value.users) {
				if (!user) {
					continue;
				}
				auto* checkItem = new QStandardItem;
				checkItem->setCheckable(true);
				checkItem->setCheckState(result.value.assigned.contains(user->id)
					? Qt::Checked : Qt::Unchecked);
				checkItem->setTextAlignment(Qt::AlignCenter);
				checkItem->setEditable(false);

				auto* infoItem = new QStandardItem(
					QStringLiteral("%1（%2）").arg(user->nickName, user->userName));
				infoItem->setData(user->id, Qt::UserRole);
				infoItem->setEditable(false);
				m_model->appendRow({ checkItem, infoItem });
			}
			// 记下打开时的勾选快照：保存时只提交差异，不做任何改动就不写库
			m_initialChecked = result.value.assigned;
			m_loaded = true;
			ui->define->setEnabled(true);
		});
}

void AssignRole::on_define_clicked()
{
	// UI 闸门：普通用户点了只弹提醒，不落库
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("分配角色"))) {
		return;
	}
	if (!m_role || !m_loaded) {
		return;
	}

	QSet<qint32> checkedIds;
	for (int row = 0; row < m_model->rowCount(); ++row) {
		const auto* checkItem = m_model->item(row, 0);
		const auto* infoItem = m_model->item(row, 1);
		if (checkItem && infoItem && checkItem->checkState() == Qt::Checked) {
			checkedIds.insert(infoItem->data(Qt::UserRole).toInt());
		}
	}

	// 只提交与打开时快照的差异：新增勾选 = 当前 - 初始，取消勾选 = 初始 - 当前。
	// 两者都为空说明用户什么都没改，直接返回——不弹警告框、不开事务、不发通知。
	const QSet<qint32> toAdd = checkedIds - m_initialChecked;
	const QSet<qint32> toRemove = m_initialChecked - checkedIds;
	if (toAdd.isEmpty() && toRemove.isEmpty()) {
		return;
	}

	const auto role = m_role;
	ContextHolder::confirmSuperAdminWriteAsync(
		QStringLiteral("分配角色「%1」").arg(role->role_name),
		this,
		[this]() { close(); },   // 不设 WA_DeleteOnClose：close() 只隐藏，对象由角色页复用
		[role, toAdd, toRemove]() -> AsyncWriteResult {
			try {
				return RoleService::instance()->assignUsersToRole(role, toAdd, toRemove)
					? AsyncWriteResult{ true, QStringLiteral("分配成功") }
					: AsyncWriteResult{ false, QStringLiteral("分配失败") };
			}
			catch (const std::exception& e) {
				return { false, QString::fromUtf8(e.what()) };
			}
		},
		[this](const AsyncWriteResult& result) {
			NotifyTipManager::instance()->addNotifyTip(
				result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
				result.message);
			if (result.ok) {
				emit sig_saved();
			}
		});
}

void AssignRole::on_remove_clicked()
{
	close();
}
