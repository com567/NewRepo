#include "Common/Delegate/MappingDelegate.h"
#include "Common/Delegate/ButtonDelegate.h"
#include "Common/Widgets/MsgBox/MsgBox.h"
#include "Common/Widgets/IconButton/IconButton.h"
#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/Coating.h"
#include "ContextHolder.h"
#include "Service/MenuService.h"
#include "AddMenu/MenuAddDlg.h"
#include "MenuMgrPage.h"
#include <QStandardItem>
#include <QModelIndex>
#include <QShowEvent>

namespace {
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
	, ui(new Ui::MenuMgrPageClass())
	,m_model(new QStandardItemModel(this))
{
	ui->setupUi(this);
	ui->MenuView->setModel(m_model);
	ui->MenuView->setAnimated(true);
	ui->MenuView->setEditTriggers(QTreeView::NoEditTriggers);
	ui->MenuView->setSelectionMode(QTreeView::NoSelection);
	ui->MenuView->header()->setSectionResizeMode(QHeaderView::ResizeMode::Stretch);

	//搜索按钮：IconButton，图标在左文字在右，悬停手型
	ui->searchBtn->setIcon(QIcon(":/Resources/Search.svg"));
	ui->searchBtn->setIconSize(QSize(16, 16));
	ui->searchBtn->setSpacing(8);

	auto mapping = new MappingDelegate(ui->MenuView);
	mapping->addMapping({ "0","禁用",QColor(255,237,237),QColor(255,73,73),QColor(255,219,219)});
    mapping->addMapping({ "1","正常",QColor(232,244,255),QColor(91,162,232),QColor(24,144,255)});

	auto button = new ButtonDelegate(ui->MenuView); 
	button->addData(QPixmap(":/Resources/add.svg"), "新增");
	button->addData(QPixmap(":/Resources/update.svg"), "修改");
	button->addData(QPixmap(":/Resources/delete.svg"), "删除");

	connect(button, &ButtonDelegate::clicked, this, [this](const QModelIndex& index, int buttonIndex) {
		if (!index.isValid())return;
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
			auto box = m_delMsgBox();
			// 确认框是复用的，先断开上次连接，避免 Ok_clicked 槽累积
			QObject::disconnect(box.data(), nullptr, this, nullptr);
			Coating::instance()->popup(box);
			connect(box, &MsgBox::Ok_clicked, this, [this, menu] {
				// 内部回调静默拒绝，业务层 MenuService 还会再兜一道
				if (!ContextHolder::isSuperAdmin() || !menu) return;
				AsyncDb::run(this,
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

	Coating::instance()->setViewPort(this);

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
}

MenuMgrPage::~MenuMgrPage()
{
	// 弹窗 Hide 时被 Coating 摘掉 parent，QPointer 只是观察，析构时手动释放
	if (m_addDlg) {
		delete m_addDlg.data();
	}
	delete ui;
}


static QList<QStandardItem*>GetMenuItem(const std::shared_ptr<Menu>& menu) {
	if (!menu) {
		return {};
	}

	QList<QStandardItem*> itemlist;
	itemlist.append(new QStandardItem(QString::number(menu->function_id)));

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

void MenuMgrPage::reloadAllMenus()
{
	// 唯一需要查库的地方：首次加载 / 增删改成功后刷新内存全量树。
	const quint64 token = m_querySerial.next();
	AsyncDb::query<QList<std::shared_ptr<Menu>>>(this,
		[]() { return MenuService::instance()->GetMenuTree(); },
		[this, token](const AsyncQueryResult<QList<std::shared_ptr<Menu>>>& result) {
			if (!m_querySerial.isCurrent(token)) {
				return;
			}
			if (!result.ok) {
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
	ui->searchbox->clear();
	ui->comboBox->clearChecked();
	// clearChecked 不发信号，这里补一次刷新
	on_searchBtn_clicked();
}


