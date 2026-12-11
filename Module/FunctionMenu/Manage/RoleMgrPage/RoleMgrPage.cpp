#include "RoleMgrPage.h"
#include "AddRole/RoleAddDlg.h"
#include "AddRole/AssignRole/AssignRole.h"
#include "ContextHolder.h"
#include "Domain/Entity/Role.hpp"
#include "Service/RoleService.h"
#include "Common/Widgets/PagingDevice/PagingDevice.h"
#include "Common/Delegate/MappingDelegate.h"
#include "Common/Delegate/ButtonDelegate.h"
#include <QIcon>
#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/Coating.h"

#include <QStyledItemDelegate>
#include <QStyleOptionButton>
#include <QStyleOption>
#include <QApplication>
#include <QStandardItem>
#include <QModelIndex>
#include <QShowEvent>
#include <QKeySequence>
#include <QSettings>
#include <QShortcut>
#include <QMouseEvent>
#include <QHeaderView>
#include <QComboBox>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QPainter>
#include <QStyle>
#include <stdexcept>

namespace {
	constexpr int kPageSize = 10;

	// 批量选择框独占第 0 列，其余数据列整体后移一位（与 UserMgrPage 一致）
	enum Column {
		ColSelect = 0,		// 选择（独立列，固定 75px）
		ColId,				// ID
		ColName,			// 角色名称
		ColKey,				// 权限标识
		ColSort,			// 显示排序
		ColCreationTime,	// 创建时间
		ColCreator,			// 创建者
		ColUpdateBy,			// 更新者
		ColState,			// 状态
		ColRemark,			// 备注
		ColOperation		// 操作
	};
	constexpr int kSelectColumnWidth = 75;

	// 勾选状态和行 ID 都放在自定义 role 里，不走 QStandardItem 自带的 CheckStateRole
	constexpr int kCheckRole = Qt::UserRole + 1;
	constexpr int kIdRole = Qt::UserRole + 2;

	// 独立选择列的委托：复选框画在单元格正中，整格点击都能切换
	// （与 UserMgrPage.cpp 内同名的局部类一致；它是 cpp 内类，没法跨 TU 复用）
	class CheckBoxDelegate : public QStyledItemDelegate
	{
	public:
		explicit CheckBoxDelegate(QObject* parent)
			: QStyledItemDelegate(parent) {
		}

		void setCheckable(bool on) { m_checkable = on; }

		void paint(QPainter* painter, const QStyleOptionViewItem& option,
			const QModelIndex& index) const override
		{
			QStyledItemDelegate::paint(painter, option, index);
			if (!m_checkable) {
				return;
			}

			QStyleOptionButton box;
			box.state = option.state & ~QStyle::State_HasFocus;
			if (index.data(kCheckRole).toBool()) {
				box.state |= QStyle::State_On;
			}

			QStyle* style = QApplication::style();
			const int w = style->pixelMetric(QStyle::PM_IndicatorWidth, &box, option.widget);
			const int h = style->pixelMetric(QStyle::PM_IndicatorHeight, &box, option.widget);
			box.rect = QStyle::alignedRect(option.direction, Qt::AlignCenter,
				QSize(w, h), option.rect);
			style->drawControl(QStyle::CE_CheckBox, &box, painter, option.widget);
		}

		bool editorEvent(QEvent* event, QAbstractItemModel* model,
			const QStyleOptionViewItem& option, const QModelIndex& index) override
		{
			if (m_checkable && event->type() == QEvent::MouseButtonRelease) {
				auto* ev = static_cast<QMouseEvent*>(event);
				if (ev->button() == Qt::LeftButton && option.rect.contains(ev->pos())) {
					const bool checked = index.data(kCheckRole).toBool();
					return model->setData(index, !checked, kCheckRole);
				}
			}
			return QStyledItemDelegate::editorEvent(event, model, option, index);
		}

	protected:
		void initStyleOption(QStyleOptionViewItem* option,
			const QModelIndex& index) const override
		{
			QStyledItemDelegate::initStyleOption(option, index);
			// 只让基类画单元格背景，内建复选框交给上面自己画，避免画出两个框
			option->features &= ~QStyleOptionViewItem::HasCheckIndicator;
		}

	private:
		bool m_checkable{ false };
	};
}   // namespace

RoleMgrPage::RoleMgrPage(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::RoleMgrPageClass>())
	, m_model(new QStandardItemModel(this))
{
	ui->setupUi(this);
	setAttribute(Qt::WA_StyledBackground);
	ui->Confirm->hide();
	ui->Cancel->hide();
	ui->RoleView->setModel(m_model);
	ui->RoleView->setUniformRowHeights(true);
	ui->RoleView->setAnimated(true);
	ui->RoleView->setEditTriggers(QTreeView::NoEditTriggers);
	ui->RoleView->setSelectionMode(QTreeView::NoSelection);
	ui->RoleView->header()->setSectionResizeMode(QHeaderView::ResizeMode::Stretch);

	auto mapping = new MappingDelegate(ui->RoleView);
	mapping->addMapping({ "0","禁用",QColor(255,237,237),QColor(255,73,73),QColor(255,219,219) });
	mapping->addMapping({ "1","正常",QColor(232,244,255),QColor(91,162,232),QColor(24,144,255) });

	auto button = new ButtonDelegate(ui->RoleView);
	button->addDefaultData(QIcon(":/Resources/assign_roles.svg"), "分配");
	button->addDefaultData(QIcon(":/Resources/update.svg"), "修改");
	button->addDangerData(QIcon(":/Resources/delete.svg"), "删除");

	connect(button, &ButtonDelegate::clicked, this,
		[this](const QModelIndex& index, int buttonIndex) {
			if (!index.isValid()) {
				return;
			}
			auto role = index.data(Qt::UserRole).value<std::shared_ptr<Role>>();

			if (buttonIndex == 0) {
				// 操作列第 0 个按钮已是「分配」；顶部 Add 仍走 on_Add_clicked() 新增角色
				openAssignDlg(role);
			}
			else if (buttonIndex == 1) {
				//修改角色：弹编辑框，保存成功后刷新列表
				if (!ContextHolder::requireSuperAdmin(QStringLiteral("修改角色"))) {
					return;
				}
				openEditDlg(role);
			}
			else if (buttonIndex == 2) {
				if (!role) {
					return;
				}
				if (!ContextHolder::requireSuperAdmin(QStringLiteral("删除角色"))) {
					return;
				}
				const qint32 roleId = role->role_id;
				// 统一警告确认：点确定后警告框立刻收起，删除在后台线程执行，
				// 结果回主线程弹通知并刷新列表，期间界面保持可交互
				ContextHolder::confirmSuperAdminWriteAsync(
					QStringLiteral("停用角色「%1」").arg(role->role_name),
					this, nullptr,
					[roleId]() -> AsyncWriteResult {
						if (RoleService::instance()->deleteRoleById(roleId)) {
							return { true, QStringLiteral("删除成功") };
						}
						return { false, QStringLiteral("删除失败") };
					},
					[this](const AsyncWriteResult& result) {
						NotifyTipManager::instance()->addNotifyTip(
							result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
							result.message);
						on_searchBtn_clicked();
					});
			}
		});

	ui->RoleView->setItemDelegateForColumn(ColOperation, button);
	ui->RoleView->setItemDelegateForColumn(ColState, mapping);

	// 选择框单独占一列：委托交给 view 托管，需要时从 view 取，别往类里加成员
	auto* checkDelegate = new CheckBoxDelegate(ui->RoleView);
	ui->RoleView->setItemDelegateForColumn(ColSelect, checkDelegate);

	Coating::instance()->setViewPort(this);

	m_model->setHorizontalHeaderLabels({
		"选择","ID","角色名称","权限标识","显示排序","创建时间","创建者","更新者","状态","备注","操作"
		});
	for (int i = 0; i < m_model->columnCount(); i++) {
		ui->RoleView->header()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
	}

	// 注意：on_*_clicked 槽由 setupUi 里的 connectSlotsByName 自动关联，
	// 这里不要重复 connect（否则一次点击会触发两次槽）
	connect(ui->Cancel, &QPushButton::clicked, this,
		[this] { setBatchSelectMode(false); });

	ui->RoleView->header()->setSectionResizeMode(ColSelect, QHeaderView::ResizeMode::Fixed);
	ui->RoleView->header()->setSectionResizeMode(ColId, QHeaderView::ResizeMode::Fixed);
	ui->RoleView->header()->setSectionResizeMode(ColName, QHeaderView::ResizeMode::Fixed);
	ui->RoleView->header()->setSectionResizeMode(ColSort, QHeaderView::ResizeMode::Fixed);
	ui->RoleView->header()->setSectionResizeMode(ColState, QHeaderView::ResizeMode::Fixed);
	ui->RoleView->setColumnWidth(ColSelect, kSelectColumnWidth);
	ui->RoleView->setColumnWidth(ColId, 80);
	ui->RoleView->setColumnWidth(ColName, 150);
	ui->RoleView->setColumnWidth(ColSort, 100);
	ui->RoleView->setColumnWidth(ColState, 100);

	// 多选状态筛选：正常 / 禁用。两个都勾（或都不勾）= 全部，走原来的分页查询。
	ui->comboBox->setCheckableItems({
		{ QStringLiteral("正常"), QStringLiteral("1") },
		{ QStringLiteral("禁用"), QStringLiteral("0") },
		});

	// 输入防抖：连续打字停下 300ms 才查询；回车/勾选立即触发
	m_searchTimer.setSingleShot(true);
	m_searchTimer.setInterval(300);
	connect(&m_searchTimer, &QTimer::timeout, this, &RoleMgrPage::on_searchBtn_clicked);
	connect(ui->searchbox, &QLineEdit::textChanged, this, [this] { m_searchTimer.start(); });
	connect(ui->searchbox, &QLineEdit::returnPressed, this, [this] {
		m_searchTimer.stop();
		on_searchBtn_clicked();
	});
	connect(ui->comboBox, &MultiSelectComboBox::checkedChanged, this, &RoleMgrPage::on_searchBtn_clicked);

	m_pager = new PagingDevice(ui->pager);
	m_pager->setPageSize(kPageSize);
	auto* pagerLay = new QHBoxLayout(ui->pager);
	pagerLay->setContentsMargins(0, 0, 0, 0);
	pagerLay->addWidget(m_pager);
	connect(m_pager, &PagingDevice::pageChanged, this, &RoleMgrPage::loadPage);
	// 每页条数变了，缓存的整页数据全部作废并重新查询
	connect(m_pager, &PagingDevice::pageSizeChanged, this, [this] {
		m_pageCache.clear();
		reload();
	});

	m_stateOverlay = new ListStateOverlay(ui->RoleView);
	connect(m_stateOverlay, &ListStateOverlay::retryRequested,
		this, &RoleMgrPage::on_Renovate_clicked);

	connect(new QShortcut(QKeySequence::Refresh, this), &QShortcut::activated,
		this, &RoleMgrPage::on_Renovate_clicked);
	connect(new QShortcut(QKeySequence(Qt::Key_Escape), this), &QShortcut::activated,
		this, &RoleMgrPage::on_ResetBtn_clicked);
	connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] {
		ui->searchbox->setFocus();
		ui->searchbox->selectAll();
	});

	QSettings settings(QStringLiteral("HdyStudentManager"), QStringLiteral("RoleMgrPage"));
	const QByteArray headerState = settings.value(QStringLiteral("RoleViewHeader")).toByteArray();
	if (!headerState.isEmpty()) {
		ui->RoleView->header()->restoreState(headerState);
	}
	// 放 restoreState 之后，避免旧配置把操作列宽度带回来裁掉「分配/修改/删除」
	ui->RoleView->header()->setSectionResizeMode(ColOperation, QHeaderView::ResizeToContents);
}

RoleMgrPage::~RoleMgrPage()
{
	QSettings settings(QStringLiteral("HdyStudentManager"), QStringLiteral("RoleMgrPage"));
	settings.setValue(QStringLiteral("RoleViewHeader"), ui->RoleView->header()->saveState());

	// 这些弹窗 Hide 时会被 Coating 摘掉 parent，Qt 对象树不再管它们；
	// 用 QPointer 只是观察，析构时手动释放，避免每次弹窗都泄漏一个对象
	if (m_addDlg) {
		Coating::instance()->dismiss(m_addDlg);
		delete m_addDlg.data();
	}
	if (m_assignDlg) {
		Coating::instance()->dismiss(m_assignDlg);
		delete m_assignDlg.data();
	}
}

static QList<QStandardItem*> GetRoleItem(const std::shared_ptr<Role>& role)
{
	QList<QStandardItem*> itemlist;

	// 第 0 列只放选择框；行 ID 也存这里，删除时不依赖 ID 列的显示值
	auto selectItem = new QStandardItem();
	selectItem->setData(false, kCheckRole);
	selectItem->setData(role->role_id, kIdRole);
	selectItem->setTextAlignment(Qt::AlignCenter);
	selectItem->setEditable(false);
	itemlist.append(selectItem);

	auto idItem = new QStandardItem();
	idItem->setData(role->role_id, Qt::DisplayRole);
	idItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
	itemlist.append(idItem);
	itemlist.append(new QStandardItem(role->role_name));
	itemlist.append(new QStandardItem(role->role_key));
	itemlist.append(new QStandardItem(QString::number(role->role_sort)));
	itemlist.append(new QStandardItem(role->creation_time));
	itemlist.append(new QStandardItem(role->creator));
	itemlist.append(new QStandardItem(role->update_by));
	itemlist.append(new QStandardItem(QString::number(role->user_state)));
	itemlist.append(new QStandardItem(role->remark));

	auto opItem = new QStandardItem();
	opItem->setTextAlignment(Qt::AlignCenter);
	opItem->setData(QVariant::fromValue(role), Qt::UserRole);
	itemlist.append(opItem);

	return itemlist;
}

void RoleMgrPage::on_searchBtn_clicked()
{
	reload();
}

void RoleMgrPage::reload()
{
	m_keyword = ui->searchbox->text().trimmed();
	m_state.clear();
	m_roleName.clear();
	// 多选状态归并：只选一种才传单值给 SQL；两种都选或都不选 = 不过滤（全部）。
	// 角色只有状态一个维度，SQL 条件接口够用，不必改分页架构。
	const QSet<QString> states = ui->comboBox->checkedValues();
	if (states.size() == 1) {
		m_state = *states.constBegin();
	}

	//条件变了旧页缓存全部作废；总条数和当前页都在后台线程查
	m_pageCache.clear();
	m_stateOverlay->setState(ListStateOverlay::State::Loading);
	const quint64 token = m_querySerial.next();
	AsyncDb::query<qint64>(this,
		[keyword = m_keyword, state = m_state, roleName = m_roleName]() {
			return RoleService::instance()->search_roles_count(keyword, state, roleName);
		},
		[this, token](const AsyncQueryResult<qint64>& result) {
			if (!m_querySerial.isCurrent(token)) {
				return;
			}
			if (!result.ok) {
				m_stateOverlay->setState(ListStateOverlay::State::Error, result.message);
				NotifyTipManager::instance()->addNotifyTip(
					NotifyTipBox::IconType::Error, "查询角色失败");
				return;
			}
			m_pager->setTotalCount(result.value);
			requestPage(m_pager->currentPage(), token);
		});
}

void RoleMgrPage::loadPage(int page)
{
	// 分页器点页触发：开一个新代次，旧查询的结果会被丢弃
	requestPage(page, m_querySerial.next());
}

void RoleMgrPage::requestPage(int page, quint64 token)
{
	auto fill = [this](const QList<std::shared_ptr<Role>>& roles) {
		// 不能阻塞 model 信号：视图靠 rowsInserted 同步行缓存，
		// 阻塞后进入页面只看到空表，切一次页才显示。
		m_model->removeRows(0, m_model->rowCount());
		for (const auto& role : roles) {
			if (role) {
				m_model->appendRow(GetRoleItem(role));
			}
		}
		setBatchSelectMode(m_batchSelectMode);
		m_stateOverlay->setState(roles.isEmpty()
			? ListStateOverlay::State::Empty
			: ListStateOverlay::State::Hidden);
	};

	auto it = m_pageCache.constFind(page);
	if (it != m_pageCache.constEnd()) {
		fill(it.value());
		return;
	}

	// job 在线程池跑，查询条件按值捕获，不能读 this 上的 UI 状态
	const auto keyword = m_keyword;
	const auto state = m_state;
	const auto roleName = m_roleName;
	const bool descending = m_descending;
	const int pageSize = m_pager->pageSize();
	AsyncDb::query<QList<std::shared_ptr<Role>>>(this,
		[page, pageSize, keyword, state, roleName, descending]() {
			return RoleService::instance()->search_roles_page(
				page, pageSize, keyword, state, roleName, descending);
		},
		[this, token, page, fill](const AsyncQueryResult<QList<std::shared_ptr<Role>>>& result) {
			if (!m_querySerial.isCurrent(token)) {
				return;
			}
			if (!result.ok) {
				m_stateOverlay->setState(ListStateOverlay::State::Error, result.message);
				NotifyTipManager::instance()->addNotifyTip(
					NotifyTipBox::IconType::Error, "查询角色失败");
				return;
			}
			auto cached = m_pageCache.insert(page, result.value);
			fill(cached.value());
		});
}

void RoleMgrPage::existingRoleKeys(QSet<QString>& names, QSet<QString>& keys) const
{
	// 只看内存里翻过的页（m_pageCache）+ 当前表格显示的行，不为此查数据库
	for (auto it = m_pageCache.constBegin(); it != m_pageCache.constEnd(); ++it) {
		for (const auto& role : it.value()) {
			if (role) {
				names.insert(role->role_name);
				keys.insert(role->role_key);
			}
		}
	}
	for (int row = 0; row < m_model->rowCount(); ++row) {
		const auto* item = m_model->item(row, ColOperation);
		const auto role = item ? item->data(Qt::UserRole).value<std::shared_ptr<Role>>() : nullptr;
		if (role) {
			names.insert(role->role_name);
			keys.insert(role->role_key);
		}
	}
}

void RoleMgrPage::on_ResetBtn_clicked()
{
	ui->searchbox->clear();
	ui->comboBox->clearChecked();
	on_searchBtn_clicked();
}

void RoleMgrPage::on_Renovate_clicked()
{
	on_searchBtn_clicked();
}

void RoleMgrPage::on_inverted_order_clicked()
{
	//普通按钮的 clicked(bool) 里 checked 永远是 false，每次点击直接翻转
	m_descending = !m_descending;
	m_pageCache.clear();
	loadPage(m_pager->currentPage());
}

void RoleMgrPage::on_Hide_clicked()
{
	const bool wasVisible = ui->SearchBar->isVisible();
	ui->SearchBar->setVisible(!wasVisible);
	ui->Hide->setText(wasVisible
		? QStringLiteral("显示搜索")
		: QStringLiteral("隐藏搜索"));
}

void RoleMgrPage::on_delete_batch_clicked()
{
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("批量删除角色"))) {
		return;
	}
	setBatchSelectMode(!m_batchSelectMode);
}

void RoleMgrPage::on_Add_clicked()
{
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("新增角色"))) {
		return;
	}
	openEditDlg(nullptr);
}

void RoleMgrPage::openEditDlg(const std::shared_ptr<Role>& role)
{
	// role 为空 = 新增，非空 = 修改；同一个弹窗实例复用，只是切态
	if (!m_addDlg) {
		m_addDlg = new RoleAddDlg;
		connect(m_addDlg.data(), &RoleAddDlg::sig_saved,
			this, &RoleMgrPage::on_Renovate_clicked);
	}
	if (!role) {
		// 新增态：把内存缓存里已有的名称/标识交给弹窗查重
		QSet<QString> names;
		QSet<QString> keys;
		existingRoleKeys(names, keys);
		m_addDlg->setExistingKeys(names, keys);
	}
	m_addDlg->setRole(role);
	Coating::instance()->popup(m_addDlg.data());
}

void RoleMgrPage::openAssignDlg(const std::shared_ptr<Role>& role)
{
	if (!role) {
		return;
	}
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("分配角色"))) {
		return;
	}
	if (!m_assignDlg) {
		m_assignDlg = new AssignRole;
		connect(m_assignDlg.data(), &AssignRole::sig_saved,
			this, &RoleMgrPage::on_Renovate_clicked);
	}
	// setRole 会在后台查全部用户 + 当前角色已分配的用户，结果回来再勾选
	m_assignDlg->setRole(role);
	Coating::instance()->popup(m_assignDlg.data());
}

void RoleMgrPage::showEvent(QShowEvent* event)
{
	QWidget::showEvent(event);
	// Coating 是全局单例，被别的页面挂走后切回来，弹窗会跑到别的页面上
	Coating::instance()->setViewPort(this);
	on_searchBtn_clicked();   // 每次进入页面自动刷新
}

void RoleMgrPage::setBatchSelectMode(bool enabled)
{
	m_batchSelectMode = enabled;

	// 列常驻（固定 75px），复选框只在批量删除模式出现
	if (auto* delegate = ui->RoleView->itemDelegateForColumn(ColSelect)) {
		static_cast<CheckBoxDelegate*>(delegate)->setCheckable(enabled);
	}

	for (int row = 0; row < m_model->rowCount(); ++row) {
		auto* item = m_model->item(row, ColSelect);
		if (!item) {
			continue;
		}
		if (!enabled) {
			item->setData(false, kCheckRole);
		}
	}

	ui->Confirm->setVisible(enabled);
	ui->Cancel->setVisible(enabled);
	ui->SearchBar->setEnabled(!enabled);
	ui->inverted_order->setEnabled(!enabled);
	ui->Add->setEnabled(!enabled);
	ui->Hide->setEnabled(!enabled);
	ui->delete_batch->setEnabled(!enabled);

	ui->RoleView->viewport()->update();
}

void RoleMgrPage::on_Confirm_clicked()
{
	QList<qint32> selectedIds;
	for (int row = 0; row < m_model->rowCount(); ++row) {
		const auto* item = m_model->item(row, ColSelect);
		if (item && item->data(kCheckRole).toBool()) {
			selectedIds.append(item->data(kIdRole).toInt());
		}
	}
	if (selectedIds.isEmpty()) {
		return;
	}
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("批量删除角色"))) {
		return;
	}

	// 统一警告确认：点确定后先退出批量模式并收起警告框，再在后台线程逐个删除；
	// 结果回主线程弹通知并刷新列表，期间界面保持可交互
	ContextHolder::confirmSuperAdminWriteAsync(
		QStringLiteral("停用选中的 %1 个角色").arg(selectedIds.size()),
		this,
		[this] { setBatchSelectMode(false); },   // 确定后立刻收起批量操作栏，防止重复提交
		[selectedIds]() -> AsyncWriteResult {
			int deletedCount = 0;
			QString error;
			for (const qint32 id : selectedIds) {
				try {
					if (RoleService::instance()->deleteRoleById(id)) {
						++deletedCount;
					}
				}
				catch (const std::exception& e) {
					error = QString::fromUtf8(e.what());   // 例如「系统角色不能删除」
				}
			}

			if (!error.isEmpty()) {
				return { false, error };
			}
			if (deletedCount == selectedIds.size()) {
				return { true, QStringLiteral("删除成功") };
			}
			return { false, QStringLiteral("部分删除失败，成功删除 %1/%2 个角色")
				.arg(deletedCount).arg(selectedIds.size()) };
		},
		[this](const AsyncWriteResult& result) {
			NotifyTipManager::instance()->addNotifyTip(
				result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
				result.message);
			on_searchBtn_clicked();
		});
}
