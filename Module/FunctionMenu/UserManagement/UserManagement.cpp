#include "Common/Delegate/MappingDelegate.h"
#include "Common/Delegate/ButtonDelegate.h"
#include "Common/Widgets/MsgBox/MsgBox.h"
#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/Coating.h"
#include "Service/UserService.h"
#include "UserManagement.h"
#include <QStandardItem>
#include <QModelIndex>
#include <QShowEvent>

UserManagement::UserManagement(QWidget* parent)
	: QWidget(parent)
	, ui(new Ui::UserManagementClass())
	,m_model(new QStandardItemModel(this))
{
	ui->setupUi(this);
	ui->UserView->setModel(m_model);
	ui->UserView->setAnimated(true);
	ui->UserView->setEditTriggers(QTreeView::NoEditTriggers);
	ui->UserView->setSelectionMode(QTreeView::NoSelection);
	ui->UserView->header()->setSectionResizeMode(QHeaderView::ResizeMode::Stretch);

	auto mapping = new MappingDelegate(ui->UserView);
	mapping->addMapping({ "0","禁用",QColor(255,237,237),QColor(255,73,73),QColor(255,219,219)});
    mapping->addMapping({ "1","正常",QColor(232,244,255),QColor(91,162,232),QColor(24,144,255)});

	auto button = new ButtonDelegate(ui->UserView); 
	button->addData(QPixmap(":/Resources/add.svg"), "新增");
	button->addData(QPixmap(":/Resources/update.svg"), "修改");
	button->addData(QPixmap(":/Resources/delete.svg"), "删除");

	connect(button, &ButtonDelegate::clicked, this, [this](const QModelIndex& index, int buttonIndex) {
		if (!index.isValid())return;
		auto user = index.data(Qt::UserRole).value<std::shared_ptr<User>>();
		//添加
		if (buttonIndex == 0) {
			on_Add_clicked();
		}
		else if (buttonIndex == 1) {
			
		}
		else if (buttonIndex == 2) {
			auto box = m_delMsgBox();
			Coating::instance()->popup(box);
			connect(box, &MsgBox::Ok_clicked, this, [this, user] {
				if (!UserService::instance()) {
                    NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Error, "删除失败");
					return;
				}
				NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Success, "删除成功");
				on_searchBtn_clicked();
				});
		}
		else {
			return;
		}
	});
	
	ui->UserView->setItemDelegateForColumn(9,button); // 将委托设置到第 10 列（"操作"）
	ui->UserView->setItemDelegateForColumn(7,mapping);

	Coating::instance()->setViewPort(this);

	m_model->setHorizontalHeaderLabels({
		"ID","昵称","账号","性别","出生日期","创建时间","手机号","状态","密码","操作"
		});
	
	ui->UserView->header()->setSectionResizeMode(0, QHeaderView::ResizeMode::Fixed);
	ui->UserView->header()->setSectionResizeMode(1, QHeaderView::ResizeMode::Fixed);
	ui->UserView->header()->setSectionResizeMode(3, QHeaderView::ResizeMode::Fixed);
	ui->UserView->header()->setSectionResizeMode(4, QHeaderView::ResizeMode::Fixed);
	ui->UserView->setColumnWidth(0, 50);
	ui->UserView->setColumnWidth(1, 150);
	ui->UserView->setColumnWidth(3, 100);
	ui->UserView->setColumnWidth(4, 120);
	connect(ui->UserView, &QTreeView::expanded, this, [this](const QModelIndex& index) {
		if (!index.isValid()) return;
		QModelIndex firstChild = ui->UserView->model()->index(0, 0, index);
		if (firstChild.isValid()) {
			ui->UserView->scrollTo(firstChild, QAbstractItemView::PositionAtTop);
		}
		else {
			// 如果没有子列，确保展开的父项至少可见
			ui->UserView->scrollTo(index, QAbstractItemView::PositionAtTop);
		}
		});

}

UserManagement::~UserManagement()
{
	delete ui;
}


static QList<QStandardItem*>GetUserItem(const std::shared_ptr<User>& user) {
	QList<QStandardItem*> itemlist;
	
	auto idItem = new QStandardItem(QString::number(user->id));
	idItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
	itemlist.append(idItem);

	itemlist.append(new QStandardItem(user->nickName));

	itemlist.append(new QStandardItem(user->userName));

	itemlist.append(new QStandardItem(QString::number(user->gender)));

	itemlist.append(new QStandardItem(user->dateBirth));

	itemlist.append(new QStandardItem(user->creationTime));

	itemlist.append(new QStandardItem(user->phoneNumber));

	itemlist.append(new QStandardItem(user->user_state));
	//itemlist.append(new QStandardItem(user->path));
	auto pathItem = new QStandardItem(user->password);
	// 为路径列设置 tooltip，保证可查看完整地址
	pathItem->setToolTip(user->password);
	itemlist.append(pathItem);

	// 补一列占位，保证“操作”(索引9)在所有行都存在
	auto opItem = new QStandardItem();
	opItem->setTextAlignment(Qt::AlignCenter);
	opItem->setData(QVariant::fromValue(user), Qt::UserRole);
	itemlist.append(opItem);
	return itemlist;

}


void UserManagement::on_searchBtn_clicked()
{
	if (m_model->rowCount() > 0) {
		m_model->removeRows(0, m_model->rowCount());
	}
	auto user = UserService::instance();
	if(!user)return;
    auto list = user->UserList();
	for (auto& user : list) {
		m_model->appendRow(GetUserItem(user));
	}
}

void UserManagement::on_Exploded_clicked(bool checked)
{
	if(checked)
		ui->UserView->expandAll();
	else
        ui->UserView->collapseAll();
}



void UserManagement::on_Add_clicked()
{
	
}


void UserManagement::on_Renovate_clicked()
{
	on_searchBtn_clicked();

}

void UserManagement::showEvent(QShowEvent* event)
{
	QWidget::showEvent(event);
	// 每次进入页面自动刷新，添加菜单后新分配的ID立即可见
	on_searchBtn_clicked();
}

QPointer<MsgBox> UserManagement::m_delMsgBox()
{
	if (!m_msgBox) {
		m_msgBox = new MsgBox(MsgBox::Warning);
		m_msgBox->setText("确定要删除该用户吗？");
	}
	
	return m_msgBox;
}

void UserManagement::screen()
{
	auto condition = ui->comboBox;
	if (condition->currentIndex() == 0) {
		
	}
	else if (condition->currentIndex() == 1) {
	
	}
	else if (condition->currentIndex() == 2) {
		
	}
	else if (condition->currentIndex() == 3) {
	
	}
	else {
        return;
	}
}



void UserManagement::on_ResetBtn_clicked()
{
	ui->searchbox->clear();
	ui->comboBox->setCurrentIndex(0);
}


