#include "Common/Delegate/MappingDelegate.h"
#include "Common/Delegate/ButtonDelegate.h"
#include "Common/Delegate/TreeCheckDelegate.h"
#include <QIcon>
#include "Common/Widgets/MsgBox/MsgBox.h"
#include "Common/Widgets/Authentication/Authentication.h"
#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/Coating.h"
#include "ContextHolder.h"
#include "Service/MenuService.h"
#include "AddMenu/MenuAddDlg.h"
#include "MenuMgrPage.h"
#include <QStandardItem>
#include <QModelIndex>
#include <QShowEvent>
#include <QKeySequence>
#include <QSettings>
#include <QShortcut>

namespace {
	// 行上 id 的自定义 role：勾选状态用 Qt 原生 CheckStateRole，
	// 但「勾的是哪一行」还得靠它，不能从显示文本反推
	constexpr int kRowIdRole = Qt::UserRole + 10;

	// 多选筛选的每个 value 形如 "active:1" / "frame:0" / "perm:admin"。
	// 同组（前缀相同）内是 OR：选了「正常+禁用」等于不筛状态；不同组之间是 AND。
	struct MenuFilter {
		QString name;
		QSet<QString> values;   // 空集合 = 不过滤
	};

	bool inFilter(const MenuFilter& filter, const QString& prefix, const QString& actual)
	{
		// 收集该前缀下被勾选的实际值
		QSet<QString> wanted;
		for (const QString& v : filter.values) {
			if (v.startsWith(prefix + QStringLiteral(":"))) {
				wanted.insert(v.mid(prefix.size() + 1));
			}
		}
		// 该组没有任何勾选 = 不筛；否则实际值必须在勾选集合里
		return wanted.isEmpty() || wanted.contains(actual);
	}

	// 单个菜单是否命中：名称模糊 + 状态/权限/内外链多组 AND。
	bool matchMenu(const std::shared_ptr<Menu>& menu, const MenuFilter& filter)
	{
		if (!menu) {
			return false;
		}
		if (!filter.name.isEmpty() && !menu->function_name.contains(filter.name, Qt::CaseInsensitive)) {
			return false;
		}
		if (!inFilter(filter, QStringLiteral("active"), QString::number(menu->is_active))) {
			return false;
		}
		if (!inFilter(filter, QStringLiteral("frame"), QString::number(menu->is_frame))) {
			return false;
		}
		// perms：common / admin。库里 perms 可能是 "admin" 或自定义标识，
		// 这里按「是否等于 admin」归类，其余都算 common，和角色授权口径一致。
		const QString permGroup = (menu->perms == QStringLiteral("admin"))
			? QStringLiteral("admin") : QStringLiteral("common");
		if (!inFilter(filter, QStringLiteral("perm"), permGroup)) {
			return false;
		}
		return true;
	}

	// 从内存全量树里过滤：命中节点 + 其所有祖先都保留（复刻 MenuService::SearchMenu
	// 的「补祖先再拼树」语义），未命中且子孙也没命中的分支整枝丢弃。纯内存，不查库。
	// 用浅拷贝节点承载过滤后的 children，绝不修改 m_allMenus 里共享的真实树。
	bool filterSubtree(const std::shared_ptr<Menu>& menu, const MenuFilter& filter,
		QList<std::shared_ptr<Menu>>& out)
	{
		if (!menu) {
			return false;
		}
		QList<std::shared_ptr<Menu>> keptChildren;
		bool childHit = false;
		for (const auto& child : menu->children) {
			childHit = filterSubtree(child, filter, keptChildren) || childHit;
		}
		const bool selfHit = matchMenu(menu, filter);
		if (!selfHit && !childHit) {
			return false;
		}
		auto copy = std::make_shared<Menu>(*menu);
		copy->children = keptChildren;
		out.append(copy);
		return true;
	}
}

MenuMgrPage::MenuMgrPage(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::MenuMgrPageClass>())
	,m_model(new QStandardItemModel(this))
{
	ui->setupUi(this);
	ui->Confirm->hide();
	ui->Cancel->hide();
	ui->MenuView->setModel(m_model);
	ui->MenuView->setUniformRowHeights(true);
	ui->MenuView->setAnimated(true);
	ui->MenuView->setEditTriggers(QTreeView::NoEditTriggers);
	ui->MenuView->setSelectionMode(QTreeView::NoSelection);
	ui->MenuView->header()->setSectionResizeMode(QHeaderView::ResizeMode::Stretch);

	auto mapping = new MappingDelegate(ui->MenuView);
	mapping->addMapping({ "0","禁用",QColor(255,237,237),QColor(255,73,73),QColor(255,219,219)});
    mapping->addMapping({ "1","正常",QColor(232,244,255),QColor(91,162,232),QColor(24,144,255)});

	auto button = new ButtonDelegate(ui->MenuView); 
	button->addDefaultData(QIcon(":/Resources/add.svg"), "新增");
	button->addDefaultData(QIcon(":/Resources/update.svg"), "修改");
	button->addDangerData(QIcon(":/Resources/delete.svg"), "删除");

	connect(button, &ButtonDelegate::clicked, this, [this](const QModelIndex& index, int buttonIndex) {
		if (!index.isValid())return;
		// 勾选模式下只让用户勾选，不让误点行内按钮改数据
		if (m_batchSelectMode)return;
		auto menu = index.data(Qt::UserRole).value<std::shared_ptr<Menu>>();
		// 菜单的增删改都属于写操作，统一走 ContextHolder 的超管闸门
		if (buttonIndex == 0) {
			if (!ContextHolder::requireSuperAdmin(QStringLiteral("新增菜单"))) return;
			add_item(menu);
		}
		else if (buttonIndex == 1) {
			if (!ContextHolder::requireSuperAdmin(QStringLiteral("修改菜单"))) return;
			openEditDlg(menu);
		}
		else if (buttonIndex == 2) {
			if (!ContextHolder::requireSuperAdmin(QStringLiteral("删除菜单"))) return;
			// 严格限制：有子菜单的不能删（连超管也不行）。用未过滤的全量树判断，
			// 页面上的节点是过滤后的浅拷贝，children 可能被裁空。
			const auto node = findMenuInAll(menu->function_id);
			if (node && !node->children.isEmpty()) {
				NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning,
					QStringLiteral("「%1」下还有 %2 个子菜单，请先删除子菜单")
					.arg(node->function_name).arg(node->children.size()));
				return;
			}
			auto box = m_delMsgBox();
			// 确认框是复用的，先断开上次连接，避免 Ok_clicked 槽累积
			QObject::disconnect(box.data(), nullptr, this, nullptr);
			box->setText(QStringLiteral("确定要删除菜单「%1」吗？").arg(menu->function_name));
			Coating::instance()->popup(box);
			connect(box, &MsgBox::Ok_clicked, this, [this, menu] {
				// 内部回调静默拒绝，业务层 MenuService 还会再兜一道
				if (!ContextHolder::isSuperAdmin() || !menu) return;
				// 超管写库前先验身；本次登录已验证过就直接执行
				Authentication::runVerifiedWrite(
					QStringLiteral("删除菜单「%1」").arg(menu->function_name), this,
					[menu]() -> AsyncWriteResult {
						return MenuService::instance()->DeleteMenu(menu)
							? AsyncWriteResult{ true, QStringLiteral("删除成功") }
							: AsyncWriteResult{ false, QStringLiteral("该菜单下有子菜单，无法删除") };
					},
					[this](const AsyncWriteResult& result) {
						NotifyTipManager::instance()->addNotifyTip(
							result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
							result.message);
						if (result.ok) {
							reloadAllMenus();
						}
					});
				});
		}
		else {
			return;
		}
	});
	
	ui->MenuView->setItemDelegateForColumn(9,button); // 将委托设置到第 10 列（"操作"）
	ui->MenuView->setItemDelegateForColumn(7,mapping);
	// 首列（树列）的勾选委托：批量模式下整格可点，复选框跟着缩进走
	ui->MenuView->setItemDelegateForColumn(0, new TreeCheckDelegate(ui->MenuView));

	Coating::instance()->setViewPort(this);

	// 批量删除：delete_batch 走自动连接的 on_delete_batch_clicked，
	// 确定/取消在这里显式连（与用户管理页一致）
	connect(ui->Cancel, &QPushButton::clicked, this, [this] { setBatchSelectMode(false); });
	connect(ui->Confirm, &QPushButton::clicked, this, &MenuMgrPage::confirmBatchDelete);

	// 批量模式下点到「有子菜单的父节点」不会有复选框，给一句解释，
	// 不然用户会以为勾选功能坏了
	connect(ui->MenuView, &QTreeView::clicked, this, [this](const QModelIndex& index) {
		if (!m_batchSelectMode || !index.isValid() || index.column() != 0) {
			return;
		}
		if (index.flags() & Qt::ItemIsUserCheckable) {
			return;
		}
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning,
			QStringLiteral("该菜单下还有子菜单，请先删除子菜单；批量删除只支持叶子节点"));
	});

	m_model->setHorizontalHeaderLabels({
		"ID","名称","权限","父ID","菜单类型","是否为外链(1是/0否)","是否可见(1是/0否)","菜单状态","路径","操作"
		});
	
	ui->MenuView->header()->setSectionResizeMode(0, QHeaderView::ResizeMode::Fixed);
	ui->MenuView->header()->setSectionResizeMode(1, QHeaderView::ResizeMode::Fixed);
	ui->MenuView->header()->setSectionResizeMode(3, QHeaderView::ResizeMode::Fixed);
	ui->MenuView->header()->setSectionResizeMode(4, QHeaderView::ResizeMode::Fixed);
	ui->MenuView->setColumnWidth(0, 150);
	ui->MenuView->setColumnWidth(1, 100);
	ui->MenuView->setColumnWidth(3, 80);
	ui->MenuView->setColumnWidth(4, 100);
	connect(ui->MenuView, &QTreeView::expanded, this, [this](const QModelIndex& index) {
		if (!index.isValid()) return;
		QModelIndex firstChild = ui->MenuView->model()->index(0, 0, index);
		if (firstChild.isValid()) {
			ui->MenuView->scrollTo(firstChild, QAbstractItemView::PositionAtTop);
		}
		else {
			// 如果没有子列，确保展开的父项至少可见
			ui->MenuView->scrollTo(index, QAbstractItemView::PositionAtTop);
		}
		});

	// 多选筛选框：状态（正常/禁用）、权限（common/admin）、内外链，同组 OR 跨组 AND
	ui->comboBox->setCheckableItems({
		{ QStringLiteral("正常"), QStringLiteral("active:1") },
		{ QStringLiteral("禁用"), QStringLiteral("active:0") },
		{ QStringLiteral("common"), QStringLiteral("perm:common") },
		{ QStringLiteral("admin"), QStringLiteral("perm:admin") },
		{ QStringLiteral("内链"), QStringLiteral("frame:0") },
		{ QStringLiteral("外链"), QStringLiteral("frame:1") },
		});

	// 输入防抖：连续打字停下 300ms 才过滤；回车/勾选立即生效
	m_searchTimer.setSingleShot(true);
	m_searchTimer.setInterval(300);
	connect(&m_searchTimer, &QTimer::timeout, this, &MenuMgrPage::on_searchBtn_clicked);
	connect(ui->searchbox, &QLineEdit::textChanged, this, [this] { m_searchTimer.start(); });
	connect(ui->searchbox, &QLineEdit::returnPressed, this, [this] {
		m_searchTimer.stop();
		on_searchBtn_clicked();
	});
	connect(ui->comboBox, &MultiSelectComboBox::checkedChanged, this, &MenuMgrPage::on_searchBtn_clicked);

	m_stateOverlay = new ListStateOverlay(ui->MenuView);
	connect(m_stateOverlay, &ListStateOverlay::retryRequested,
		this, &MenuMgrPage::reloadAllMenus);

	connect(new QShortcut(QKeySequence::Refresh, this), &QShortcut::activated,
		this, &MenuMgrPage::on_Renovate_clicked);
	connect(new QShortcut(QKeySequence(Qt::Key_Escape), this), &QShortcut::activated,
		this, &MenuMgrPage::on_ResetBtn_clicked);
	connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] {
		ui->searchbox->setFocus();
		ui->searchbox->selectAll();
	});

	QSettings settings(QStringLiteral("HdyStudentManager"), QStringLiteral("MenuMgrPage"));
	const QByteArray headerState = settings.value(QStringLiteral("MenuViewHeader")).toByteArray();
	if (!headerState.isEmpty()) {
		ui->MenuView->header()->restoreState(headerState);
	}
	// 放 restoreState 之后，避免旧配置把操作列宽度带回来裁掉「新增/修改/删除」
	ui->MenuView->header()->setSectionResizeMode(9, QHeaderView::ResizeToContents);
}

MenuMgrPage::~MenuMgrPage()
{
	QSettings settings(QStringLiteral("HdyStudentManager"), QStringLiteral("MenuMgrPage"));
	settings.setValue(QStringLiteral("MenuViewHeader"), ui->MenuView->header()->saveState());

	// 弹窗 Hide 时被 Coating 摘掉 parent，QPointer 只是观察，析构时手动释放。
	// 弹窗还开着就销毁页面时，先让 Coating 松开 m_popWidget 再删。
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


static QList<QStandardItem*>GetMenuItem(const std::shared_ptr<Menu>& menu) {
	if (!menu) {
		return {};
	}

	QList<QStandardItem*> itemlist;
	auto idItem = new QStandardItem(QString::number(menu->function_id));
	// 首列同时承载勾选和 id：删除时按 id 收集，不能从显示文本反推
	idItem->setData(menu->function_id, kRowIdRole);
	itemlist.append(idItem);

	itemlist.append(new QStandardItem(menu->function_name));

	itemlist.append(new QStandardItem(menu->perms));

	itemlist.append(new QStandardItem(QString::number(menu->parent_id)));

	itemlist.append(new QStandardItem(menu->menu_type));

	itemlist.append(new QStandardItem(QString::number(menu->is_frame)));

	itemlist.append(new QStandardItem(QString::number(menu->is_visible)));

	itemlist.append(new QStandardItem(QString::number(menu->is_active)));
	//itemlist.append(new QStandardItem(menu->path));
	auto pathItem = new QStandardItem(menu->path);
	// 为路径列设置 tooltip，保证可查看完整地址
	pathItem->setToolTip(menu->path);
	itemlist.append(pathItem);

	// 补一列占位，保证“操作”(索引9)在所有行都存在
	auto opItem = new QStandardItem();
	opItem->setTextAlignment(Qt::AlignCenter);
	opItem->setData(QVariant::fromValue(menu), Qt::UserRole);
	itemlist.append(opItem);
	return itemlist;

}

static void collectMenuNames(const QList<std::shared_ptr<Menu>>& menus, QSet<QString>& names)
{
	for (const auto& menu : menus) {
		if (!menu) {
			continue;
		}
		names.insert(menu->function_name);
		collectMenuNames(menu->children, names);
	}
}

QSet<QString> MenuMgrPage::existingMenuNames() const
{
	QSet<QString> names;
	collectMenuNames(m_allMenus, names);
	return names;
}

static void recursionFn(const QList<std::shared_ptr<Menu>>& menus, QStandardItem* parentItem) {
		for (auto& menu : menus) {
			auto items= GetMenuItem(menu);
			recursionFn(menu->children, items.first());
            parentItem->appendRow(items);
		}
}

// 在全量树里按 id 找节点（递归），没找到返回空
static std::shared_ptr<Menu> findMenuById(const QList<std::shared_ptr<Menu>>& menus, quint32 id)
{
	for (const auto& menu : menus) {
		if (!menu) {
			continue;
		}
		if (menu->function_id == id) {
			return menu;
		}
		if (auto hit = findMenuById(menu->children, id)) {
			return hit;
		}
	}
	return {};
}

// 递归收集被勾选的行 id（勾选状态在首列的原生复选框上）
static void collectCheckedIds(QStandardItem* item, QList<quint32>& ids)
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

void MenuMgrPage::reloadAllMenus()
{
	// 唯一需要查库的地方：首次加载 / 增删改成功后刷新内存全量树。
	m_stateOverlay->setState(ListStateOverlay::State::Loading);
	const quint64 token = m_querySerial.next();
	AsyncDb::query<QList<std::shared_ptr<Menu>>>(this,
		[]() { return MenuService::instance()->GetMenuTree(); },
		[this, token](const AsyncQueryResult<QList<std::shared_ptr<Menu>>>& result) {
			if (!m_querySerial.isCurrent(token)) {
				return;
			}
			if (!result.ok) {
				m_stateOverlay->setState(ListStateOverlay::State::Error, result.message);
				NotifyTipManager::instance()->addNotifyTip(
					NotifyTipBox::IconType::Error, "加载菜单失败");
				return;
			}
			m_allMenus = result.value;
			on_searchBtn_clicked();   // 用最新全量树重跑一次内存过滤
		});
}

void MenuMgrPage::on_searchBtn_clicked()
{
	// 搜索/筛选纯内存：直接过滤常驻的 m_allMenus，不发任何 query。
	// 不能阻塞 model 信号：QTreeView 依赖 rowsInserted 建行缓存，
	// 阻塞后树是空的，必须切页重新布局才显示。
	m_model->removeRows(0, m_model->rowCount());

	MenuFilter filter;
	filter.name = ui->searchbox->text().trimmed();
	filter.values = ui->comboBox->checkedValues();

	QList<std::shared_ptr<Menu>> hits;
	for (const auto& menu : m_allMenus) {
		filterSubtree(menu, filter, hits);
	}
	for (const auto& menu : hits) {
		auto item = GetMenuItem(menu);
		if (item.isEmpty()) {
			continue;
		}
		recursionFn(menu->children, item.first());
		m_model->appendRow(item);
	}

	m_stateOverlay->setState(m_model->rowCount() == 0
		? ListStateOverlay::State::Empty
		: ListStateOverlay::State::Hidden);
}

void MenuMgrPage::on_Exploded_clicked(bool checked)
{
	if(checked)
		ui->MenuView->expandAll();
	else
        ui->MenuView->collapseAll();
}



void MenuMgrPage::on_Add_clicked()
{
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("新增菜单"))) return;
	if (!m_addDlg) {
		m_addDlg = new MenuAddDlg;
		connect(m_addDlg.data(), &MenuAddDlg::sig_saved,
			this, &MenuMgrPage::on_Renovate_clicked);
	}
	m_addDlg->setMenus(m_allMenus);
	m_addDlg->setExistingNames(existingMenuNames());
	Coating::instance()->popup(m_addDlg.data());
}


void MenuMgrPage::on_Renovate_clicked()
{
	// 勾选模式下刷新会重建所有行、把勾选冲掉，直接忽略（按钮此时也是禁用的，
	// 这里兜住 F5 快捷键）
	if (m_batchSelectMode) {
		return;
	}
	// 增删改成功后数据变了，这时才查库刷新内存全量树
	reloadAllMenus();
}

void MenuMgrPage::showEvent(QShowEvent* event)
{
	QWidget::showEvent(event);
	// Coating 是全局单例，可能被其它页面 setViewPort 重新挂载；切回本页时改回来，
	// 否则权限提示/删除确认框会显示到别的页面上（与 Replenishing 页同款处理）
	Coating::instance()->setViewPort(this);
	// 进入页面时查库刷新一次内存全量树；此后搜索/筛选都在内存里做
	// 刷新会重建所有行、勾选状态全丢，所以先把批量模式退干净
	if (m_batchSelectMode) {
		setBatchSelectMode(false);
	}
	reloadAllMenus();
}

QPointer<MsgBox> MenuMgrPage::m_delMsgBox()
{
	if (!m_msgBox) {
		m_msgBox = new MsgBox(MsgBox::Warning);
		m_msgBox->setText("确定要删除该菜单吗？");
	}
	
	return m_msgBox;
}

void MenuMgrPage::add_item(std::shared_ptr<Menu>& menu)
{
	// 私有方法也拦一道：两处入口都走这里，防止以后新增调用点漏掉
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("新增菜单"))) return;
	if (!m_addDlg) {
		m_addDlg = new MenuAddDlg;
		connect(m_addDlg.data(), &MenuAddDlg::sig_saved,
			this, &MenuMgrPage::on_Renovate_clicked);
	}
	m_addDlg->setMenus(menu);
	m_addDlg->setExistingNames(existingMenuNames());
	Coating::instance()->popup(m_addDlg.data());
}

void MenuMgrPage::openEditDlg(const std::shared_ptr<Menu>& menu)
{
	// 与新增共用同一个弹窗，setEditMenu 会把字段填成原值并锁住 ID / 上级菜单
	if (!m_addDlg) {
		m_addDlg = new MenuAddDlg;
		connect(m_addDlg.data(), &MenuAddDlg::sig_saved,
			this, &MenuMgrPage::on_Renovate_clicked);
	}
	m_addDlg->setEditMenu(menu);
	Coating::instance()->popup(m_addDlg.data());
}



void MenuMgrPage::on_ResetBtn_clicked()
{
	// 勾选模式下 Esc / 重置当作「退出批量模式」，不要把筛选条件也一起清了
	if (m_batchSelectMode) {
		setBatchSelectMode(false);
		return;
	}
	ui->searchbox->clear();
	ui->comboBox->clearChecked();
	// clearChecked 不发信号，这里补一次刷新
	on_searchBtn_clicked();
}

std::shared_ptr<Menu> MenuMgrPage::findMenuInAll(quint32 id) const
{
	return findMenuById(m_allMenus, id);
}

void MenuMgrPage::setRowCheckable(QStandardItem* item, bool enabled)
{
	if (!item) {
		return;
	}
	// 有子菜单的节点不给勾选框：它本来就删不掉，勾上只会被整批拒绝。
	// 是否算叶子以未过滤的全量树为准（页面上的节点 children 可能被裁空）。
	bool canCheck = false;
	if (enabled) {
		const auto node = findMenuInAll(item->data(kRowIdRole).toUInt());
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

void MenuMgrPage::setBatchSelectMode(bool enabled)
{
	m_batchSelectMode = enabled;

	// 勾选能力挂在首列（树列）上：原生复选框跟着缩进走，不会压到展开箭头；
	// 退出批量模式时清掉状态，平时看起来和原来一样
	for (int row = 0; row < m_model->rowCount(); ++row) {
		setRowCheckable(m_model->item(row, 0), enabled);
	}
	if (auto* delegate = ui->MenuView->itemDelegateForColumn(0)) {
		static_cast<TreeCheckDelegate*>(delegate)->setCheckable(enabled);
	}

	ui->Confirm->setVisible(enabled);
	ui->Cancel->setVisible(enabled);
	ui->SearchBar->setEnabled(!enabled);   // 勾选期间禁止改筛选，否则行重建会丢勾选
	ui->Add->setEnabled(!enabled);
	ui->Exploded->setEnabled(!enabled);
	ui->Renovate->setEnabled(!enabled);
	ui->Hide->setEnabled(!enabled);
	ui->delete_batch->setEnabled(!enabled);

	ui->MenuView->viewport()->update();
}

QList<quint32> MenuMgrPage::checkedMenuIds() const
{
	QList<quint32> ids;
	for (int row = 0; row < m_model->rowCount(); ++row) {
		collectCheckedIds(m_model->item(row, 0), ids);
	}
	return ids;
}

void MenuMgrPage::on_delete_batch_clicked()
{
	// 批量删除同样是写操作，普通用户点了只给提示
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("批量删除菜单"))) {
		return;
	}
	setBatchSelectMode(!m_batchSelectMode);
}

void MenuMgrPage::confirmBatchDelete()
{
	// 超管才可能进入勾选模式，这里再兜一道，防止绕过 UI 直接触发
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("批量删除菜单"))) {
		setBatchSelectMode(false);
		return;
	}

	const auto ids = checkedMenuIds();
	if (ids.isEmpty()) {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning,
			QStringLiteral("请先勾选要删除的菜单"));
		return;
	}

	// 整批校验：只要有一个勾选项还有子菜单就整批拒绝（超管也不例外）。
	// 跳过的话用户会以为全删了，实际只删了一部分。
	for (const quint32 id : ids) {
		const auto node = findMenuInAll(id);
		if (node && !node->children.isEmpty()) {
			NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Warning,
				QStringLiteral("「%1」下还有 %2 个子菜单，请先删除它下面所有子菜单")
				.arg(node->function_name).arg(node->children.size()));
			return;
		}
	}

	if (m_batchDeleteBox) {
		m_batchDeleteBox->deleteLater();
	}
	auto* box = new MsgBox(MsgBox::Warning);
	box->setText(QStringLiteral("确定删除选中的 %1 个菜单吗？").arg(ids.size()));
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
			QStringLiteral("批量删除 %1 个菜单").arg(ids.size()), this,
			[ids]() -> AsyncWriteResult {
				QString message;
				const bool ok = MenuService::instance()->DeleteMenus(ids, &message);
				return { ok, message };
			},
			[this](const AsyncWriteResult& result) {
				NotifyTipManager::instance()->addNotifyTip(
					result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
					result.message);
				if (result.ok) {
					reloadAllMenus();
				}
			});
	});

	Coating::instance()->popup(box);
}


