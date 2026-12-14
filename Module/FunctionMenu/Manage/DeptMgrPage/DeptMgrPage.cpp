#include "Common/Delegate/TreeCheckDelegate.h"
#include "Common/Delegate/MappingDelegate.h"
#include "Common/Delegate/ButtonDelegate.h"
#include "Common/Notify/NotifyTipManager.h"
#include "Common/Widgets/MsgBox/MsgBox.h"
#include "Common/Widgets/Authentication/Authentication.h"
#include "Common/Utils/Coating.h"
#include "Domain/Entity/Dept.hpp"
#include "Service/DeptService.h"
#include "AddDept/DeptAddDlg.h"
#include "ContextHolder.h"
#include "DeptMgrPage.h"
#include <QStandardItem>
#include <QHeaderView>
#include <QKeySequence>
#include <QSettings>
#include <QShowEvent>
#include <QShortcut>
#include <QIcon>
namespace {

	// 行上 id 的自定义 role：勾选状态用 Qt 原生 CheckStateRole，
	// 「勾的是哪一行」还得靠它，不能从显示文本反推
	constexpr int kRowIdRole = Qt::UserRole + 10;

	// 多选筛选：同组 OR、跨组 AND；value 形如 "active:1" / "level:2"
	struct DeptFilter {
		QString name;
		QSet<QString> values;
	};

	bool inFilter(const DeptFilter& filter, const QString& prefix, const QString& actual)
	{
		QSet<QString> wanted;
		for (const QString& v : filter.values) {
			if (v.startsWith(prefix + QStringLiteral(":"))) {
				wanted.insert(v.mid(prefix.size() + 1));
			}
		}
		return wanted.isEmpty() || wanted.contains(actual);
	}

	bool matchDept(const std::shared_ptr<Dept>& dept, const DeptFilter& filter)
	{
		if (!dept) {
			return false;
		}
		if (!filter.name.isEmpty()
			&& !dept->dept_name.contains(filter.name, Qt::CaseInsensitive)) {
			return false;
		}
		if (!inFilter(filter, QStringLiteral("active"), QString::number(dept->is_active))) {
			return false;
		}
		if (!inFilter(filter, QStringLiteral("level"),
			QString::number(DeptService::levelOf(dept->dept_id)))) {
			return false;
		}
		return true;
	}

	// 命中节点连同祖先一起保留；用浅拷贝承载过滤结果，绝不改动内存里的真实树
	bool filterSubtree(const std::shared_ptr<Dept>& dept, const DeptFilter& filter,
		QList<std::shared_ptr<Dept>>& out)
	{
		if (!dept) {
			return false;
		}
		QList<std::shared_ptr<Dept>> keptChildren;
		bool childHit = false;
		for (const auto& child : dept->children) {
			childHit = filterSubtree(child, filter, keptChildren) || childHit;
		}
		if (!matchDept(dept, filter) && !childHit) {
			return false;
		}
		auto copy = std::make_shared<Dept>(*dept);
		copy->children = keptChildren;
		out.append(copy);
		return true;
	}

	void collectNames(const QList<std::shared_ptr<Dept>>& depts, QSet<QString>& names)
	{
		for (const auto& dept : depts) {
			if (!dept) {
				continue;
			}
			names.insert(dept->dept_name);
			collectNames(dept->children, names);
		}
	}

	QList<QStandardItem*> deptRow(const std::shared_ptr<Dept>& dept)
	{
		if (!dept) {
			return {};
		}
		const bool hasChild = DeptService::levelOf(dept->dept_id) < 3;
		QList<QStandardItem*> row;
		auto idItem = new QStandardItem(QString::number(dept->dept_id));
		// 首列同时承载勾选和 id：批量删除按 id 收集，不能从显示文本反推
		idItem->setData(dept->dept_id, kRowIdRole);
		row.append(idItem);
		auto nameItem = new QStandardItem(dept->dept_name);
		nameItem->setToolTip(dept->dept_name);
		row.append(nameItem);
		row.append(new QStandardItem(DeptService::levelName(dept->dept_id)));
		row.append(new QStandardItem(dept->parent_id == 0
			? QStringLiteral("-") : QString::number(dept->parent_id)));
		row.append(new QStandardItem(dept->leader));
		auto phoneItem = new QStandardItem(dept->phone);
		phoneItem->setToolTip(dept->phone);
		row.append(phoneItem);
		auto emailItem = new QStandardItem(dept->email);
		emailItem->setToolTip(dept->email);
		row.append(emailItem);
		row.append(new QStandardItem(QString::number(dept->is_active)));
		auto remarkItem = new QStandardItem(dept->remark);
		remarkItem->setToolTip(dept->remark);
		row.append(remarkItem);
		// 操作列固定索引 9；首列挂上原始 shared_ptr，供按钮委托取用
		auto opItem = new QStandardItem();
		opItem->setTextAlignment(Qt::AlignCenter);
		opItem->setData(QVariant::fromValue(dept), Qt::UserRole);
		opItem->setData(hasChild, Qt::UserRole + 1);
		row.append(opItem);
		return row;
	}

	void appendTree(const QList<std::shared_ptr<Dept>>& depts, QStandardItem* parent)
	{
		for (const auto& dept : depts) {
			auto row = deptRow(dept);
			if (row.isEmpty()) {
				continue;
			}
			appendTree(dept->children, row.first());
			parent->appendRow(row);
		}
	}

	// 在全量树里按 id 找节点（递归），没找到返回空
	std::shared_ptr<Dept> findDeptById(const QList<std::shared_ptr<Dept>>& depts, quint32 id)
	{
		for (const auto& dept : depts) {
			if (!dept) {
				continue;
			}
			if (dept->dept_id == id) {
				return dept;
			}
			if (auto hit = findDeptById(dept->children, id)) {
				return hit;
			}
		}
		return {};
	}

	// 递归收集被勾选的行 id（勾选状态在首列的原生复选框上）
	void collectCheckedIds(QStandardItem* item, QList<quint32>& ids)
	{
		if (!item) {
			return;
		}
		if (item->checkState() == Qt::Checked) {
			ids.append(item->data(kRowIdRole).toUInt());
		}
		for (int row = 0; row < item->rowCount(); ++row) {
			collectCheckedIds(item->child(row, 0), ids);
		}
	}

}   // namespace

DeptMgrPage::DeptMgrPage(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::DeptMgrPageClass>())
	, m_model(new QStandardItemModel(this))
{
	ui->setupUi(this);
	ui->Confirm->hide();
	ui->Cancel->hide();
	ui->DeptView->setModel(m_model);
	ui->DeptView->setUniformRowHeights(true);
	ui->DeptView->setAnimated(true);
	ui->DeptView->setEditTriggers(QTreeView::NoEditTriggers);
	ui->DeptView->setSelectionMode(QTreeView::NoSelection);
	ui->DeptView->header()->setSectionResizeMode(QHeaderView::ResizeMode::Stretch);

	auto mapping = new MappingDelegate(ui->DeptView);
	mapping->addMapping({ QStringLiteral("0"), QStringLiteral("停用"),
		QColor(255, 237, 237), QColor(255, 73, 73), QColor(255, 219, 219) });
	mapping->addMapping({ QStringLiteral("1"), QStringLiteral("启用"),
		QColor(232, 244, 255), QColor(91, 162, 232), QColor(24, 144, 255) });

	auto buttons = new ButtonDelegate(ui->DeptView);
	buttons->addDefaultData(QIcon(QStringLiteral(":/Resources/add.svg")), QStringLiteral("新增下级"));
	buttons->addDefaultData(QIcon(QStringLiteral(":/Resources/update.svg")), QStringLiteral("修改"));
	buttons->addDangerData(QIcon(QStringLiteral(":/Resources/delete.svg")), QStringLiteral("删除"));

	connect(buttons, &ButtonDelegate::clicked, this,
		[this](const QModelIndex& index, int buttonIndex) {
			if (!index.isValid()) {
				return;
			}
			// 勾选模式下只让用户勾选，不让误点行内按钮改数据
			if (m_batchSelectMode) {
				return;
			}
			const auto dept = index.data(Qt::UserRole).value<std::shared_ptr<Dept>>();
			if (!dept) {
				return;
			}
			const QString action = buttonIndex == 0 ? QStringLiteral("新增部门")
				: buttonIndex == 1 ? QStringLiteral("修改部门") : QStringLiteral("删除部门");
			if (!ContextHolder::requireSuperAdmin(action)) {
				return;
			}

			if (buttonIndex == 0) {
				if (DeptService::levelOf(dept->dept_id) >= 3) {
					NotifyTipManager::instance()->addNotifyTip(
						NotifyTipBox::IconType::Warning,
						QStringLiteral("三级部门下不再入库小型部门，由分公司自行管理"));
					return;
				}
				openAddDlg(dept);
			}
			else if (buttonIndex == 1) {
				openEditDlg(dept);
			}
			else if (buttonIndex == 2) {
				if (dept->dept_id == 1) {
					NotifyTipManager::instance()->addNotifyTip(
						NotifyTipBox::IconType::Warning, QStringLiteral("总公司不可删除"));
					return;
				}
				// 严格限制：有下级的部门不能删（连超管也不行）。用未过滤的全量树判断，
				// 页面上的节点是过滤后的浅拷贝，children 可能被裁空。
				const auto node = findDeptInAll(dept->dept_id);
				if (node && !node->children.isEmpty()) {
					NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning,
						QStringLiteral("「%1」下还有 %2 个下级部门，请先删除下级部门")
						.arg(node->dept_name).arg(node->children.size()));
					return;
				}
				if (!m_msgBox) {
					m_msgBox = new MsgBox(MsgBox::Warning);
				}
				// 复用确认框前先断开旧连接，避免 Ok_clicked 槽累积
				QObject::disconnect(m_msgBox.data(), nullptr, this, nullptr);
				m_msgBox->setText(QStringLiteral("确定要删除部门「%1」吗？").arg(dept->dept_name));
				Coating::instance()->popup(m_msgBox.data());
				connect(m_msgBox, &MsgBox::Ok_clicked, this, [this, dept] {
					if (!ContextHolder::isSuperAdmin()) {
						return;
					}
					// 超管写库前先验身；本次登录已验证过就直接执行
					Authentication::runVerifiedWrite(
						QStringLiteral("删除部门「%1」").arg(dept->dept_name), this,
						[dept]() -> AsyncWriteResult {
							QString message;
							const bool ok = DeptService::instance()->deleteDepts({ dept->dept_id }, &message);
							return { ok, message.isEmpty() ? QStringLiteral("删除失败") : message };
						},
						[this](const AsyncWriteResult& result) {
							NotifyTipManager::instance()->addNotifyTip(
								result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
								result.message);
							if (result.ok) {
								reloadAllDepts();
							}
						});
					});
			}
		});

	ui->DeptView->setItemDelegateForColumn(7, mapping);
	ui->DeptView->setItemDelegateForColumn(9, buttons);
	// 首列（树列）的勾选委托：批量模式下整格可点，复选框跟着缩进走
	ui->DeptView->setItemDelegateForColumn(0, new TreeCheckDelegate(ui->DeptView));

	Coating::instance()->setViewPort(this);

	// 批量删除：delete_batch 走自动连接的 on_delete_batch_clicked，
	// 确定/取消在这里显式连（与用户管理页一致）
	connect(ui->Cancel, &QPushButton::clicked, this, [this] { setBatchSelectMode(false); });
	connect(ui->Confirm, &QPushButton::clicked, this, &DeptMgrPage::confirmBatchDelete);

	// 批量模式下点到「有下级的父节点」不会有复选框，给一句解释
	connect(ui->DeptView, &QTreeView::clicked, this, [this](const QModelIndex& index) {
		if (!m_batchSelectMode || !index.isValid() || index.column() != 0) {
			return;
		}
		if (index.flags() & Qt::ItemIsUserCheckable) {
			return;
		}
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning,
			QStringLiteral("该部门下还有下级部门，请先删除下级；批量删除只支持叶子节点"));
	});

	m_model->setHorizontalHeaderLabels({
		QStringLiteral("ID"), QStringLiteral("部门名称"), QStringLiteral("层级"),
		QStringLiteral("上级ID"), QStringLiteral("负责人"), QStringLiteral("联系电话"),
		QStringLiteral("邮箱"), QStringLiteral("状态"), QStringLiteral("备注"),
		QStringLiteral("操作")
		});
	ui->DeptView->header()->setSectionResizeMode(QHeaderView::ResizeMode::Stretch);
	for (int col : { 0, 2, 3, 7 }) {
		ui->DeptView->header()->setSectionResizeMode(col, QHeaderView::Fixed);
	}
	ui->DeptView->setColumnWidth(0, 85);
	ui->DeptView->setColumnWidth(2, 80);
	ui->DeptView->setColumnWidth(3, 85);
	ui->DeptView->setColumnWidth(7, 70);

	// 多选筛选：启用/停用 + 三级层级，同组 OR、跨组 AND
	ui->comboBox->setCheckableItems({
		{ QStringLiteral("启用"), QStringLiteral("active:1") },
		{ QStringLiteral("停用"), QStringLiteral("active:0") },
		{ QStringLiteral("总公司"), QStringLiteral("level:1") },
		{ QStringLiteral("分公司"), QStringLiteral("level:2") },
		{ QStringLiteral("部门"), QStringLiteral("level:3") },
		});

	m_searchTimer.setSingleShot(true);
	m_searchTimer.setInterval(300);
	connect(&m_searchTimer, &QTimer::timeout, this, &DeptMgrPage::on_searchBtn_clicked);
	connect(ui->searchbox, &QLineEdit::textChanged, this, [this] { m_searchTimer.start(); });
	connect(ui->searchbox, &QLineEdit::returnPressed, this, [this] {
		m_searchTimer.stop();
		on_searchBtn_clicked();
	});
	connect(ui->comboBox, &MultiSelectComboBox::checkedChanged,
		this, &DeptMgrPage::on_searchBtn_clicked);

	m_stateOverlay = new ListStateOverlay(ui->DeptView);
	connect(m_stateOverlay, &ListStateOverlay::retryRequested,
		this, &DeptMgrPage::reloadAllDepts);

	connect(new QShortcut(QKeySequence::Refresh, this), &QShortcut::activated,
		this, &DeptMgrPage::on_Renovate_clicked);
	connect(new QShortcut(QKeySequence(Qt::Key_Escape), this), &QShortcut::activated,
		this, &DeptMgrPage::on_ResetBtn_clicked);
	connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] {
		ui->searchbox->setFocus();
		ui->searchbox->selectAll();
	});

	QSettings settings(QStringLiteral("HdyStudentManager"), QStringLiteral("DeptMgrPage"));
	const QByteArray headerState = settings.value(QStringLiteral("DeptViewHeader")).toByteArray();
	if (!headerState.isEmpty()) {
		ui->DeptView->header()->restoreState(headerState);
	}
	// 必须放在 restoreState 之后：旧配置会把操作列宽度带回来，放前面会被它覆盖，
	// 结果是「新增下级/修改/删除」被裁掉一截。ResizeToContents 跟着按钮组实际宽度走。
	ui->DeptView->header()->setSectionResizeMode(9, QHeaderView::ResizeToContents);
}

DeptMgrPage::~DeptMgrPage()
{
	QSettings settings(QStringLiteral("HdyStudentManager"), QStringLiteral("DeptMgrPage"));
	settings.setValue(QStringLiteral("DeptViewHeader"), ui->DeptView->header()->saveState());

	// Coating 弹窗 Hide 时会摘掉 parent，QPointer 只观察，这里手动释放。
	// 弹窗未关就切页时同样要先 dismiss，避免 m_popWidget 悬空。
	if (m_addDlg) {
		Coating::instance()->dismiss(m_addDlg);
		delete m_addDlg.data();
	}
	if (m_msgBox) {
		Coating::instance()->dismiss(m_msgBox);
		delete m_msgBox.data();
	}
	if (m_batchDeleteBox) {
		Coating::instance()->dismiss(m_batchDeleteBox);
		delete m_batchDeleteBox.data();
	}
}

QSet<QString> DeptMgrPage::existingDeptNames() const
{
	QSet<QString> names;
	collectNames(m_allDepts, names);
	return names;
}

void DeptMgrPage::reloadAllDepts()
{
	m_stateOverlay->setState(ListStateOverlay::State::Loading);
	const quint64 token = m_querySerial.next();
	AsyncDb::query<DeptTreeData>(this,
		[]() { return DeptService::instance()->GetDeptTreeWithOrders(); },
		[this, token](const AsyncQueryResult<DeptTreeData>& result) {
			if (!m_querySerial.isCurrent(token)) {
				return;
			}
			if (!result.ok) {
				m_stateOverlay->setState(ListStateOverlay::State::Error, result.message);
				NotifyTipManager::instance()->addNotifyTip(
					NotifyTipBox::IconType::Error, QStringLiteral("加载部门失败"));
				return;
			}
			m_allDepts = result.value.roots;
			m_maxOrderNums = result.value.maxOrderNums;
			on_searchBtn_clicked();
		});
}

void DeptMgrPage::on_searchBtn_clicked()
{
	// 搜索/筛选全在内存树里做，不发 query。
	// 禁止给 m_model 加 QSignalBlocker：视图靠 rowsInserted 建行缓存，
	// 阻塞后数据进了 model 但树是空的，切页才显示。
	m_model->removeRows(0, m_model->rowCount());

	DeptFilter filter;
	filter.name = ui->searchbox->text().trimmed();
	filter.values = ui->comboBox->checkedValues();

	QList<std::shared_ptr<Dept>> hits;
	for (const auto& dept : m_allDepts) {
		filterSubtree(dept, filter, hits);
	}
	// appendTree 会递归把子节点挂到首列，顶层不能再重复挂一遍
	for (const auto& dept : hits) {
		auto row = deptRow(dept);
		if (row.isEmpty()) {
			continue;
		}
		appendTree(dept->children, row.first());
		m_model->appendRow(row);
	}

	m_stateOverlay->setState(m_model->rowCount() == 0
		? ListStateOverlay::State::Empty
		: ListStateOverlay::State::Hidden);
}

void DeptMgrPage::on_Exploded_clicked(bool checked)
{
	if (checked) {
		ui->DeptView->expandAll();
	}
	else {
		ui->DeptView->collapseAll();
	}
}

void DeptMgrPage::on_Add_clicked()
{
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("新增部门"))) {
		return;
	}
	// 找到总公司就从它下面建分公司；库里还没有总公司时才建 ID 1
	std::shared_ptr<Dept> root;
	for (const auto& dept : m_allDepts) {
		if (dept && dept->dept_id == 1) {
			root = dept;
			break;
		}
	}
	openAddDlg(root);
}

void DeptMgrPage::on_Renovate_clicked()
{
	// 勾选模式下刷新会重建所有行、把勾选冲掉，直接忽略（按钮此时也是禁用的，
	// 这里兜住 F5 快捷键）
	if (m_batchSelectMode) {
		return;
	}
	reloadAllDepts();
}

void DeptMgrPage::openAddDlg(const std::shared_ptr<Dept>& parent)
{
	if (!m_addDlg) {
		m_addDlg = new DeptAddDlg;
		connect(m_addDlg.data(), &DeptAddDlg::sig_saved,
			this, &DeptMgrPage::on_Renovate_clicked);
	}
	// 先把各父节点的最大显示顺序喂给弹窗，它才能在切换上级时即时显示「排第几」
	m_addDlg->setMaxOrderNums(m_maxOrderNums);
	if (parent) {
		m_addDlg->setCreateUnder(parent);
	}
	else {
		m_addDlg->setDepts(m_allDepts);
	}
	m_addDlg->setExistingNames(existingDeptNames());
	Coating::instance()->popup(m_addDlg.data());
}

void DeptMgrPage::openEditDlg(const std::shared_ptr<Dept>& dept)
{
	if (!m_addDlg) {
		m_addDlg = new DeptAddDlg;
		connect(m_addDlg.data(), &DeptAddDlg::sig_saved,
			this, &DeptMgrPage::on_Renovate_clicked);
	}
	m_addDlg->setEditDept(dept);
	// 修改态同样靠内存查重：重名判定只看 m_existingNames，不发 query
	m_addDlg->setExistingNames(existingDeptNames());
	Coating::instance()->popup(m_addDlg.data());
}

void DeptMgrPage::showEvent(QShowEvent* event)
{
	QWidget::showEvent(event);
	// Coating 是全局单例，切页后要抢回视口，否则确认框会挂到别的页面
	Coating::instance()->setViewPort(this);
	// 进页面查一次；之后搜索/筛选纯内存，不查库
	// 刷新会重建所有行、勾选状态全丢，所以先把批量模式退干净
	if (m_batchSelectMode) {
		setBatchSelectMode(false);
	}
	reloadAllDepts();
}

void DeptMgrPage::on_ResetBtn_clicked()
{
	// 勾选模式下 Esc / 重置当作「退出批量模式」，不要把筛选条件也一起清了
	if (m_batchSelectMode) {
		setBatchSelectMode(false);
		return;
	}
	ui->searchbox->clear();
	ui->comboBox->clearChecked();
	// clearChecked 不发信号，手动补一次刷新
	on_searchBtn_clicked();
}

std::shared_ptr<Dept> DeptMgrPage::findDeptInAll(quint32 id) const
{
	return findDeptById(m_allDepts, id);
}

void DeptMgrPage::setRowCheckable(QStandardItem* item, bool enabled)
{
	if (!item) {
		return;
	}
	// 有下级的节点不给勾选框：它本来就删不掉，勾上只会被整批拒绝。
	// 是否算叶子以未过滤的全量树为准（页面上的节点 children 可能被裁空）。
	bool canCheck = false;
	if (enabled) {
		const auto node = findDeptInAll(item->data(kRowIdRole).toUInt());
		canCheck = node && node->children.isEmpty();
	}
	item->setCheckable(canCheck);
	if (!canCheck) {
		item->setCheckState(Qt::Unchecked);
	}
	for (int row = 0; row < item->rowCount(); ++row) {
		setRowCheckable(item->child(row, 0), enabled);
	}
}

void DeptMgrPage::setBatchSelectMode(bool enabled)
{
	m_batchSelectMode = enabled;

	// 勾选能力挂在首列（树列）上：原生复选框跟着缩进走，不会压到展开箭头；
	// 退出批量模式时清掉状态，平时和原来一样
	for (int row = 0; row < m_model->rowCount(); ++row) {
		setRowCheckable(m_model->item(row, 0), enabled);
	}
	if (auto* delegate = ui->DeptView->itemDelegateForColumn(0)) {
		static_cast<TreeCheckDelegate*>(delegate)->setCheckable(enabled);
	}

	ui->Confirm->setVisible(enabled);
	ui->Cancel->setVisible(enabled);
	ui->SearchBar->setEnabled(!enabled);   // 勾选期间禁止改筛选，否则行重建会丢勾选
	ui->Add->setEnabled(!enabled);
	ui->Exploded->setEnabled(!enabled);
	ui->Renovate->setEnabled(!enabled);
	ui->delete_batch->setEnabled(!enabled);

	ui->DeptView->viewport()->update();
}

QList<quint32> DeptMgrPage::checkedDeptIds() const
{
	QList<quint32> ids;
	for (int row = 0; row < m_model->rowCount(); ++row) {
		collectCheckedIds(m_model->item(row, 0), ids);
	}
	return ids;
}

void DeptMgrPage::on_delete_batch_clicked()
{
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("批量删除部门"))) {
		return;
	}
	setBatchSelectMode(!m_batchSelectMode);
}

void DeptMgrPage::confirmBatchDelete()
{
	// 超管才可能进入勾选模式，这里再兜一道，防止绕过 UI 直接触发
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("批量删除部门"))) {
		setBatchSelectMode(false);
		return;
	}

	const auto ids = checkedDeptIds();
	if (ids.isEmpty()) {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning,
			QStringLiteral("请先勾选要删除的部门"));
		return;
	}

	// 整批校验：总公司、或任一勾选项还有下级就整批拒绝（超管也不例外）
	for (const quint32 id : ids) {
		if (id == 1) {
			NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning,
				QStringLiteral("总公司不允许删除，请取消勾选"));
			return;
		}
		const auto node = findDeptInAll(id);
		if (node && !node->children.isEmpty()) {
			NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning,
				QStringLiteral("「%1」下还有 %2 个下级部门，请先删除下级部门")
				.arg(node->dept_name).arg(node->children.size()));
			return;
		}
	}

	if (m_batchDeleteBox) {
		m_batchDeleteBox->deleteLater();
	}
	auto* box = new MsgBox(MsgBox::Warning);
	box->setText(QStringLiteral("确定删除选中的 %1 个部门吗？").arg(ids.size()));
	m_batchDeleteBox = box;

	connect(box, &MsgBox::Ok_clicked, this, [this, box, ids] {
		if (!ContextHolder::isSuperAdmin()) {
			m_batchDeleteBox = nullptr;
			box->deleteLater();
			setBatchSelectMode(false);
			return;
		}
		// 点确定立即收起弹窗、退出勾选模式，删库丢后台线程
		m_batchDeleteBox = nullptr;
		box->deleteLater();
		setBatchSelectMode(false);

		Authentication::runVerifiedWrite(
			QStringLiteral("批量删除 %1 个部门").arg(ids.size()), this,
			[ids]() -> AsyncWriteResult {
				QString message;
				const bool ok = DeptService::instance()->deleteDepts(ids, &message);
				return { ok, message };
			},
			[this](const AsyncWriteResult& result) {
				NotifyTipManager::instance()->addNotifyTip(
					result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
					result.message);
				if (result.ok) {
					reloadAllDepts();
				}
			});
	});

	Coating::instance()->popup(box);
}
