#include "Common/Constants/UserConstant.hpp"
#include "Common/Notify/NotifyTipManager.h"
#include "Domain/Entity/Menu.hpp"
#include "Service/MenuService.h"
#include "MenuAddDlg.h"

#include <QStandardItemModel>
#include <QHeaderView>
#include <QTreeView>
#include <exception>

MenuAddDlg::MenuAddDlg(QWidget *parent)
	: QWidget(parent)
	, ui(new Ui::MenuAddDlgClass())
{
	ui->setupUi(this);

	setAttribute(Qt::WA_StyledBackground);

	connect(ui->Menu,&QRadioButton::clicked,this,[this]{slot_cut_page(UserConstant::TYPE_MENU);});
	connect(ui->Content, &QRadioButton::clicked, this, [this] {slot_cut_page(UserConstant::TYPE_DIR); });
	connect(ui->Button, &QRadioButton::clicked, this, [this] {slot_cut_page(UserConstant::TYPE_BUTTON); });

}

MenuAddDlg::~MenuAddDlg()
{
	delete ui;
}

static void recursionFn(const QList<std::shared_ptr<Menu>>& menus, QStandardItem* parentItem) {
	for (auto& menu : menus) {
		auto item = new QStandardItem(menu->function_name);
		item->setData(QVariant::fromValue(menu), Qt::UserRole);
		recursionFn(menu->children, item);
		parentItem->appendRow(item);
	}
}


void MenuAddDlg::setMenus(const QList<std::shared_ptr<Menu>>& menus)
{
	auto model = dynamic_cast<QStandardItemModel*>(ui->PreviousMenu->model());
	if (!model)
		return;
	auto item= new QStandardItem("主目录");
	recursionFn(menus, item);
    model->appendRow(item);
}

void MenuAddDlg::setMenus(const std::shared_ptr<Menu>& menu)
{
	auto model = dynamic_cast<QStandardItemModel*>(ui->PreviousMenu->model());
	if (!model)return;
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
	else {
		return;
	}
}



void MenuAddDlg::on_define_clicked()
{
	if (ui->MenuName->text().isEmpty() || ui->RoutingSite->text().isEmpty()) {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Error, "带*为必填项");
		return;
	}
		
	auto menu=std::make_shared<Menu>();

	if (ui->Button->isChecked()) {
		menu->menu_type = UserConstant::TYPE_BUTTON;
	}
	else if (ui->Content->isChecked()) {
		menu->menu_type = UserConstant::TYPE_DIR;
	}
	else if (ui->Menu->isChecked()) {
		menu->menu_type = UserConstant::TYPE_MENU;
	}
	else {return;}

	auto parentName = ui->PreviousMenu->currentText();
	if(parentName=="主目录")
		menu->parent_id = 0;
	else {
		auto praent = MenuService::instance()->NameSearch(parentName);
		if (!praent)
			return;
		menu->parent_id = praent->function_id;
	}

	
		
	menu->function_name = ui->MenuName->text();
	menu->order_num = ui->show_index->value();
	menu->path= ui->RoutingSite->text();
	menu->component = ui->moudle_site->text();
	menu->is_frame=ui->is_link->isChecked() ? 1 : 0;
	menu->is_visible=ui->is_show->isChecked() ? 0 : 1;
	menu->is_active=ui->MenuStatus_0->isChecked() ? 0 : 1;

	try {
		if (MenuService::instance()->insertMenu(menu)) {
			NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Success, QString("添加成功，ID:%1").arg(menu->function_id));
			this->close();
		}
		else
			NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Error, "添加失败");
	}
	catch (const std::exception& e) {
		NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Error, e.what());
	}

}

void MenuAddDlg::on_Previous_clicked()
{
}

void MenuAddDlg::createMenu(const std::shared_ptr<Menu>& parent)
{
	if(!parent)return;
    ui->RoutingSite->setText(parent->path+'/');
	ui->show_index->setValue(parent->children.size()+1);
}

void MenuAddDlg::on_remove_clicked()
{
	this->close();
}

