#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/Coating.h"
#include "ContextHolder.h"
#include "Domain/Entity/Role.hpp"
#include "Domain/Entity/User.hpp"
#include "Service/RoleService.h"
#include "Service/UserService.h"
#include "AssignRole.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QStandardItem>
#include <stdexcept>

namespace {

// 一次查询取回「所有用户」和「当前角色已分配的用户」，避免两次查询之间数据变化
struct RoleAssignData {
	QList<std::shared_ptr<User>> users;
	QSet<qint32> assigned;
};

// 分配状态筛选代理：文本过滤交给基类，已分配/未分配按「打开弹窗时」的快照判断。
// 用快照而不是当前勾选，是为了在「未分配」视图里勾人后该行不会当场消失，
// 差异提交也仍然基于源 model 的全量勾选，不受视图筛选影响。
class AssignFilterProxy : public QSortFilterProxyModel
{
public:
	enum AssignState { All, Assigned, Unassigned };

	explicit AssignFilterProxy(QObject* parent = nullptr) : QSortFilterProxyModel(parent) {}

	void setAssignState(AssignState state) { m_state = state; invalidateFilter(); }
	void setAssignedIds(const QSet<qint32>* ids) { m_assignedIds = ids; invalidateFilter(); }
	// 初始快照更新后由页面主动触发重算（基类 invalidateFilter 是 protected）
	void refresh() { invalidateFilter(); }

protected:
	bool filterAcceptsRow(int source_row, const QModelIndex& source_parent) const override
	{
		if (!QSortFilterProxyModel::filterAcceptsRow(source_row, source_parent)) {
			return false;
		}
		if (m_state == All || !m_assignedIds) {
			return true;
		}
		const QModelIndex index = sourceModel()->index(source_row, 1, source_parent);
		if (!index.isValid()) {
			return false;
		}
		const bool assigned = m_assignedIds->contains(index.data(Qt::UserRole).toInt());
		return m_state == Assigned ? assigned : !assigned;
	}

private:
	AssignState m_state{ All };
	const QSet<qint32>* m_assignedIds{ nullptr };
};

}   // namespace

AssignRole::AssignRole(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::AssignRoleClass>())
{
	ui->setupUi(this);

	// 顶层是自定义 QWidget 子类，样式表背景默认不生效；白底写在 .ui 的 plain QWidget「bg」上
	setAttribute(Qt::WA_StyledBackground);

	m_model = new QStandardItemModel(this);
	m_model->setHorizontalHeaderLabels({ QStringLiteral("分配"), QStringLiteral("用户") });

	// 搜索/筛选都走代理模型：文本只按「用户」列（昵称 + 账号）过滤，
	// 已分配/未分配按初始快照判断。源 model 全量保留，被视图过滤掉的行
	// 仍然带着原来的勾选状态，保存时不会被当成「取消勾选」。
	auto* assignProxy = new AssignFilterProxy(this);
	m_proxy = assignProxy;
	m_proxy->setSourceModel(m_model);
	m_proxy->setFilterKeyColumn(1);
	m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
	assignProxy->setAssignedIds(&m_initialChecked);
	ui->userView->setModel(m_proxy);
	// 打字即时过滤，回车/搜索按钮也会重新应用一次（按钮不是摆设，和输入框同一口径）
	connect(ui->searchEdit, &QLineEdit::textChanged, this, [this](const QString& text) {
		m_proxy->setFilterFixedString(text.trimmed());
	});
	connect(ui->searchEdit, &QLineEdit::returnPressed, this, &AssignRole::on_searchBtn_clicked);
	// 0=全部用户 1=已分配 2=未分配
	connect(ui->filterBox, &QComboBox::currentIndexChanged, this, [this](int index) {
		auto* proxy = static_cast<AssignFilterProxy*>(m_proxy);
		const AssignFilterProxy::AssignState state = index == 1 ? AssignFilterProxy::Assigned
			: index == 2 ? AssignFilterProxy::Unassigned
			: AssignFilterProxy::All;
		proxy->setAssignState(state);
	});

	ui->userView->setEditTriggers(QAbstractItemView::NoEditTriggers);
	ui->userView->verticalHeader()->hide();
	ui->userView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
	ui->userView->setColumnWidth(0, 70);
	ui->userView->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
}

AssignRole::~AssignRole()
{
}

void AssignRole::setRole(const std::shared_ptr<Role>& role)
{
	m_role = role;
	// 清空上次的搜索/筛选条件，避免复用弹窗时被旧条件挡住整个列表
	ui->filterBox->setCurrentIndex(0);
	ui->searchEdit->clear();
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
			// 筛选依赖这份快照，快照更新后让代理重算一次
			static_cast<AssignFilterProxy*>(m_proxy)->refresh();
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

void AssignRole::on_searchBtn_clicked()
{
	// 与输入框 textChanged 同一口径；按钮/回车给不想等即时过滤的人一个明确入口
	m_proxy->setFilterFixedString(ui->searchEdit->text().trimmed());
}
