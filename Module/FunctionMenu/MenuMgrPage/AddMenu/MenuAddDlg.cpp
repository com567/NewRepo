#include "Common/Constants/UserConstant.hpp"
#include "Common/Notify/NotifyTipManager.h"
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
	, ui(new Ui::MenuAddDlgClass())
{
	ui->setupUi(this);

	setAttribute(Qt::WA_StyledBackground);

	connect(ui->Menu, &QRadioButton::clicked, this, [this] { slot_cut_page(UserConstant::TYPE_MENU); });
	connect(ui->Content, &QRadioButton::clicked, this, [this] { slot_cut_page(UserConstant::TYPE_DIR); });
	connect(ui->Button, &QRadioButton::clicked, this, [this] { slot_cut_page(UserConstant::TYPE_BUTTON); });

	setEditMenu(nullptr);
}

MenuAddDlg::~MenuAddDlg()
{
	delete ui;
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
	ui->power->clear();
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
	ui->power->setText(menu->perms);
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

	if (create) {
		// 上级菜单只在新菜单时从下拉取；修改态沿用原 parent_id
		const QString parentName = ui->PreviousMenu->currentText();
		if (parentName == QStringLiteral("主目录")) {
			menu->parent_id = 0;
		}
		else {
			auto parent = MenuService::instance()->NameSearch(parentName);
			if (!parent) {
				return;
			}
			menu->parent_id = static_cast<quint16>(parent->function_id);
		}
	}

	menu->function_name = ui->MenuName->text().trimmed();
	menu->order_num = static_cast<quint8>(ui->show_index->value());
	menu->path = ui->RoutingSite->text().trimmed();
	menu->component = ui->moudle_site->text().trimmed();
	menu->perms = ui->power->text().trimmed();
	menu->is_frame = ui->is_link->isChecked() ? 1 : 0;
	menu->is_visible = ui->is_show->isChecked() ? 0 : 1;
	menu->is_active = ui->MenuStatus_0->isChecked() ? 0 : 1;

	try {
		auto* service = MenuService::instance();
		const bool ok = create ? service->insertMenu(menu) : service->updateMenu(menu);
		if (!ok) {
			NotifyTipManager::instance()->addNotifyTip(
				NotifyTipBox::IconType::Error, QStringLiteral("保存失败，请检查权限或数据库连接"));
			return;
		}
		NotifyTipManager::instance()->addNotifyTip(
			NotifyTipBox::IconType::Success,
			QStringLiteral("保存成功，ID:%1").arg(menu->function_id));
	}
	catch (const std::exception& e) {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Error, e.what());
		return;
	}

	emit sig_saved();
	// 不设 WA_DeleteOnClose：close() 只隐藏，对象由 MenuMgrPage 复用
	close();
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
