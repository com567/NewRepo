#include "Common/Constants/UserConstant.hpp"
#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/SensitiveGuard.hpp"
#include "Common/Widgets/PermissionCombo.hpp"
#include "ContextHolder.h"
#include "Domain/Entity/Menu.hpp"
#include "MenuAddDlg.h"
#include "Service/MenuService.h"

#include <QHeaderView>
#include <QStandardItemModel>
#include <QTreeView>
#include <exception>

MenuAddDlg::MenuAddDlg(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::MenuAddDlgClass>())
{
	ui->setupUi(this);

	setAttribute(Qt::WA_StyledBackground);

	// 权限字符改成下拉选择：只提供 common / admin 两档，
	// teacher 读全部菜单，不需要在菜单表里标识
	PermissionCombo::fill(ui->powerBox, false);
	ui->powerHelp->setToolTip(ContextHolder::permissionHelpText());

	connect(ui->Menu, &QRadioButton::clicked, this, [this] { slot_cut_page(UserConstant::TYPE_MENU); });
	connect(ui->Content, &QRadioButton::clicked, this, [this] { slot_cut_page(UserConstant::TYPE_DIR); });
	connect(ui->Button, &QRadioButton::clicked, this, [this] { slot_cut_page(UserConstant::TYPE_BUTTON); });

	setEditMenu(nullptr);
}

MenuAddDlg::~MenuAddDlg()
{
}

QString MenuAddDlg::titleHtml(const QString& text)
{
	return QStringLiteral("<html><head/><body><p><span style=\" font-size:18pt;\">%1</span></p></body></html>").arg(text);
}

void MenuAddDlg::clearFields()
{
	ui->MenuName->clear();
	ui->RoutingName_2->clear();
	ui->RoutingSite->clear();
	ui->moudle_site->clear();
	PermissionCombo::select(ui->powerBox, ContextHolder::normalRoleKey(), false);
	ui->show_index->setValue(0);
	ui->Menu->setChecked(true);
	ui->Content->setChecked(false);
	ui->Button->setChecked(false);
	ui->is_link->setChecked(false);
	ui->is_show->setChecked(false);
	ui->MenuStatus_1->setChecked(true);
	ui->MenuStatus_0->setChecked(false);
	slot_cut_page(UserConstant::TYPE_MENU);
}

void MenuAddDlg::setExistingNames(const QSet<QString>& names)
{
	// 只做内存比对；页面每次新增前都会重新传入当前全量菜单树里的名字
	m_existingNames = names;
}

void MenuAddDlg::setEditMenu(const std::shared_ptr<Menu>& menu)
{
	m_editMenu = menu;   // 空指针 = 新增态
	const bool create = isCreate();
	ui->label->setText(titleHtml(create ? QStringLiteral("添加菜单") : QStringLiteral("修改菜单")));

	// 上级菜单下拉里放的是名称，重名时反查会歧义；修改态直接沿用原 parent_id，
	// 所以把下拉禁用，避免用户选了却存不进去。
	ui->PreviousMenu->setEnabled(create);
	clearFields();

	if (create) {
		return;
	}

	ui->MenuName->setText(menu->function_name);
	ui->RoutingSite->setText(menu->path);
	ui->moudle_site->setText(menu->component);
	PermissionCombo::select(ui->powerBox, menu->perms, false);
	ui->show_index->setValue(static_cast<int>(menu->order_num));
	ui->is_link->setChecked(menu->is_frame == 1);
	ui->is_show->setChecked(menu->is_visible != 1);
	ui->MenuStatus_1->setChecked(menu->is_active == 1);
	ui->MenuStatus_0->setChecked(menu->is_active != 1);

	if (menu->menu_type == UserConstant::TYPE_DIR) {
		ui->Content->setChecked(true);
		slot_cut_page(UserConstant::TYPE_DIR);
	}
	else if (menu->menu_type == UserConstant::TYPE_BUTTON) {
		ui->Button->setChecked(true);
		slot_cut_page(UserConstant::TYPE_BUTTON);
	}
	else {
		ui->Menu->setChecked(true);
		slot_cut_page(UserConstant::TYPE_MENU);
	}
}

static void recursionFn(const QList<std::shared_ptr<Menu>>& menus, QStandardItem* parentItem)
{
	for (auto& menu : menus) {
		auto item = new QStandardItem(menu->function_name);
		item->setData(QVariant::fromValue(menu), Qt::UserRole);
		recursionFn(menu->children, item);
		parentItem->appendRow(item);
	}
}

void MenuAddDlg::setMenus(const QList<std::shared_ptr<Menu>>& menus)
{
	setEditMenu(nullptr);   // 任何新增入口都先回到新增态，清掉上次修改残留的数据

	auto model = dynamic_cast<QStandardItemModel*>(ui->PreviousMenu->model());
	if (!model) {
		return;
	}
	model->clear();   // 弹窗复用，模型不清会一次次追加重复项
	auto item = new QStandardItem(QStringLiteral("主目录"));
	recursionFn(menus, item);
	model->appendRow(item);
}

void MenuAddDlg::setMenus(const std::shared_ptr<Menu>& menu)
{
	setEditMenu(nullptr);

	auto model = dynamic_cast<QStandardItemModel*>(ui->PreviousMenu->model());
	if (!model) {
		return;
	}
	model->clear();
	auto item = new QStandardItem(menu->function_name);
	item->setData(QVariant::fromValue(menu), Qt::UserRole);
	model->appendRow(item);
	createMenu(menu);
}

void MenuAddDlg::slot_cut_page(const QString& type)
{
	if (type == UserConstant::TYPE_DIR) {
		ui->widget_2->hide();
	}
	else if (type == UserConstant::TYPE_BUTTON) {
		ui->widget_2->hide();
		ui->widget_3->hide();
	}
	else if (type == UserConstant::TYPE_MENU) {
		ui->widget_2->show();
		ui->widget_3->show();
	}
}

void MenuAddDlg::on_define_clicked()
{
	const bool create = isCreate();
	// UI 闸门：普通用户点了只弹提醒，不写数据
	if (!ContextHolder::requireSuperAdmin(create
		? QStringLiteral("新增菜单") : QStringLiteral("修改菜单"))) {
		return;
	}

	if (ui->MenuName->text().trimmed().isEmpty() || ui->RoutingSite->text().trimmed().isEmpty()) {
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Error, QStringLiteral("带*为必填项"));
		return;
	}

	// 内存查重：菜单树没有分页器，页面保存了一份全量树在内存里，新增时直接比对名字
	if (create && m_existingNames.contains(ui->MenuName->text().trimmed())) {
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Error, QStringLiteral("菜单名称已存在"));
		return;
	}

	// 敏感词闸门：菜单名称 / 路由名称 / 路由地址 / 组件路径都要过词库，命中即弹警告并拦下
	if (SensitiveGuard::hit({ { QStringLiteral("菜单名称"), ui->MenuName->text() },
			{ QStringLiteral("路由名称"), ui->RoutingName_2->text() },
			{ QStringLiteral("路由地址"), ui->RoutingSite->text() },
			{ QStringLiteral("组件路径"), ui->moudle_site->text() } },
		this, true)) {
		return;
	}

	// 修改态在副本上改，保存失败不会污染树里原来的 menu
	auto menu = create ? std::make_shared<Menu>() : std::make_shared<Menu>(*m_editMenu);

	if (ui->Button->isChecked()) {
		menu->menu_type = UserConstant::TYPE_BUTTON;
	}
	else if (ui->Content->isChecked()) {
		menu->menu_type = UserConstant::TYPE_DIR;
	}
	else if (ui->Menu->isChecked()) {
		menu->menu_type = UserConstant::TYPE_MENU;
	}
	else {
		return;
	}

	// 上级菜单只在新菜单时从下拉取；修改态沿用原 parent_id。
	// 名称反查也放到后台任务里做，UI 线程不再同步查库。
	const QString parentName = ui->PreviousMenu->currentText();

	menu->function_name = ui->MenuName->text().trimmed();
	menu->order_num = static_cast<quint8>(ui->show_index->value());
	menu->path = ui->RoutingSite->text().trimmed();
	menu->component = ui->moudle_site->text().trimmed();
	menu->perms = PermissionCombo::currentKey(ui->powerBox);
	menu->is_frame = ui->is_link->isChecked() ? 1 : 0;
	menu->is_visible = ui->is_show->isChecked() ? 0 : 1;
	menu->is_active = ui->MenuStatus_0->isChecked() ? 0 : 1;

	// 超管写操作统一警告确认：校验通过后才提示，取消则什么都不做。
	// 点确定立即关弹窗，写库放到线程池，成功通知与页面刷新回主线程执行。
	ContextHolder::confirmSuperAdminWriteAsync(create
		? QStringLiteral("新增菜单") : QStringLiteral("修改菜单"),
		this,
		[this]() { close(); },   // 不设 WA_DeleteOnClose：close() 只隐藏，对象由 MenuMgrPage 复用
		[menu, create, parentName]() -> AsyncWriteResult {
			auto* service = MenuService::instance();
			if (create) {
				if (parentName == QStringLiteral("主目录")) {
					menu->parent_id = 0;
				}
				else {
					auto parent = service->NameSearch(parentName);
					if (!parent) {
						return { false, QStringLiteral("上级菜单不存在") };
					}
					menu->parent_id = static_cast<quint16>(parent->function_id);
				}
			}
			const bool ok = create ? service->insertMenu(menu) : service->updateMenu(menu);
			if (!ok) {
				return { false, QStringLiteral("保存失败，请检查权限或数据库连接") };
			}
			return { true, QStringLiteral("保存成功，ID:%1").arg(menu->function_id) };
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

void MenuAddDlg::on_Previous_clicked()
{
}

void MenuAddDlg::createMenu(const std::shared_ptr<Menu>& parent)
{
	if (!parent) {
		return;
	}
	ui->RoutingSite->setText(parent->path + QChar(u'/'));
	ui->show_index->setValue(static_cast<int>(parent->children.size()) + 1);
}

void MenuAddDlg::on_remove_clicked()
{
	close();
}
