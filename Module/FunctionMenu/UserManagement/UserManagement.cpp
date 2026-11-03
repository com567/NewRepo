#include "Common/Delegate/MappingDelegate.h"
#include "Common/Delegate/ButtonDelegate.h"
#include "Common/Notify/NotifyTipManager.h"
#include "Common/Widgets/MsgBox/MsgBox.h"
#include "UpdataUser/UserUpdataDlg.h"
#include "Common/Utils/Coating.h"
#include "Service/UserService.h"
#include "UserManagement.h"

#include <QStandardItem>
#include <QModelIndex>
#include <QShowEvent>
#include <QComboBox>
#include <QLineEdit>
#include <QMessageBox>

UserManagement::UserManagement(QWidget* parent)
	: QWidget(parent)
	, ui(new Ui::UserManagementClass())
	, m_model(new QStandardItemModel(this))
{
	ui->setupUi(this);
	ui->Confirm->hide();
	ui->Cancel->hide();
	ui->UserView->setModel(m_model);
	ui->UserView->setAnimated(true);
	ui->UserView->setEditTriggers(QTreeView::NoEditTriggers);
	ui->UserView->setSelectionMode(QTreeView::NoSelection);
	ui->UserView->header()->setSectionResizeMode(QHeaderView::ResizeMode::Stretch);

	//倒序按钮：图标在左、文字在右；悬停换图走 QIcon::Active 模式
	/*{
		QIcon ico;
		ico.addPixmap(QPixmap(":/Resources/inverted_order.svg"), QIcon::Normal);
		ico.addPixmap(QPixmap(":/Resources/inverted_order_clik.svg"), QIcon::Active);
		ui->inverted_order->setIcon(ico);
		ui->inverted_order->setIconSize(QSize(16, 16));
	}*/

	auto mapping = new MappingDelegate(ui->UserView);
	mapping->addMapping({ "0","禁用",QColor(255,237,237),QColor(255,73,73),QColor(255,219,219) });
	mapping->addMapping({ "1","正常",QColor(232,244,255),QColor(91,162,232),QColor(24,144,255) });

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
			//修改用户：弹出编辑对话框，保存成功后刷新列表
			if (m_updataDlg) {
				m_updataDlg->deleteLater();
			}
			m_updataDlg = new UserUpdataDlg;
			m_updataDlg->setUser(user);
			connect(m_updataDlg, &UserUpdataDlg::sig_updated, this, &UserManagement::on_Renovate_clicked);
			Coating::instance()->popup(m_updataDlg);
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

	ui->UserView->setItemDelegateForColumn(9, button); // 将委托设置到第 10 列（"操作"）
	ui->UserView->setItemDelegateForColumn(7, mapping);

	Coating::instance()->setViewPort(this);

	m_model->setHorizontalHeaderLabels({
		"ID","昵称","账号","性别","出生日期","创建时间","手机号","状态","密码","操作"
		});
	//头全部居中
    for (int i = 0; i < m_model->columnCount(); i++) {
        ui->UserView->header()->setDefaultAlignment(Qt::AlignCenter);
    }

	connect(ui->Cancel, &QPushButton::clicked, this, [this] { setBatchSelectMode(false); });
	connect(ui->Confirm, &QPushButton::clicked, this, &UserManagement::on_Confirm_clicked);

	ui->UserView->header()->setSectionResizeMode(0, QHeaderView::ResizeMode::Fixed);
	ui->UserView->header()->setSectionResizeMode(1, QHeaderView::ResizeMode::Fixed);
	ui->UserView->header()->setSectionResizeMode(3, QHeaderView::ResizeMode::Fixed);
	ui->UserView->header()->setSectionResizeMode(4, QHeaderView::ResizeMode::Fixed);
	ui->UserView->setColumnWidth(0, 100);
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

	// 搜索框回车、切换筛选条件时自动查询，不用每次都点搜索按钮
	connect(ui->searchbox, &QLineEdit::returnPressed, this, &UserManagement::on_searchBtn_clicked);
	connect(ui->comboBox, &QComboBox::currentIndexChanged, this, &UserManagement::on_searchBtn_clicked);
}

UserManagement::~UserManagement()
{
	delete ui;
}


static QList<QStandardItem*> GetUserItem(const std::shared_ptr<User>& user)
{
    QList<QStandardItem*> itemlist;

    auto idItem = new QStandardItem();
    idItem->setData(user->id, Qt::DisplayRole);
    idItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    // 默认不显示批量选择框，进入批量删除模式后再启用
    idItem->setCheckable(false);

    itemlist.append(idItem);
    itemlist.append(new QStandardItem(user->nickName));
    itemlist.append(new QStandardItem(user->userName));
    itemlist.append(new QStandardItem(user->gender == 1 ? "男" : "女"));
    itemlist.append(new QStandardItem(user->dateBirth));
    itemlist.append(new QStandardItem(user->creationTime));
    itemlist.append(new QStandardItem(user->phoneNumber));
    itemlist.append(new QStandardItem(QString::number(user->user_state)));

    auto pathItem = new QStandardItem(user->password);
    pathItem->setToolTip(user->password);
    itemlist.append(pathItem);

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

    auto userService = UserService::instance();
    if (!userService) {
        return;
    }

    const QString keyword = ui->searchbox->text().trimmed();
    QString gender;
    QString remark;

    switch (ui->comboBox->currentIndex()) {
    case 1:
        gender = QStringLiteral("男");
        break;
    case 2:
        gender = QStringLiteral("女");
        break;
    case 3:
        remark = QStringLiteral("超级管理员");
        break;
    default:
        break;
    }

    const auto list = userService->search_users(keyword, gender, remark);
    for (const auto& item : list) {
        m_model->appendRow(GetUserItem(item));
    }

    applySort();
    setBatchSelectMode(m_batchSelectMode);
}

void UserManagement::on_Exploded_clicked(bool checked)
{
	if (checked)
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

void UserManagement::on_inverted_order_clicked()
{
	//普通按钮的 clicked(bool) 里 checked 永远是 false（除非 setCheckable），
	//所以翻转不能放在 if(checked) 里，每次点击直接翻转
	m_descending = !m_descending;
	applySort();
}

void UserManagement::on_delete_batch_clicked()
{   
    setBatchSelectMode(!m_batchSelectMode);
}

void UserManagement::applySort()
{
	m_model->sort(0, m_descending ? Qt::DescendingOrder : Qt::AscendingOrder);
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




void UserManagement::on_ResetBtn_clicked()
{

	ui->searchbox->clear();
	ui->comboBox->setCurrentIndex(0);
	on_searchBtn_clicked();		// 重置后立刻回到全量列表
}


void UserManagement::setBatchSelectMode(bool enabled)
{
	m_batchSelectMode = enabled;

	for (int row = 0; row < m_model->rowCount(); ++row) {
		auto* item = m_model->item(row, 0);
		if (!item) {
			continue;
		}

		item->setCheckable(enabled);
		if (!enabled) {
			item->setCheckState(Qt::Unchecked);
		}
	}

	ui->Confirm->setVisible(enabled);
	ui->Cancel->setVisible(enabled);
	ui->SearchBar->setEnabled(!enabled);
	ui->inverted_order->setEnabled(!enabled);
	ui->Add->setEnabled(!enabled);
	ui->Hide->setEnabled(!enabled);
	ui->delete_batch->setEnabled(!enabled);

	ui->UserView->viewport()->update();
}

void UserManagement::on_Confirm_clicked()
{
	QList<qint32> selectedIds;
	for (int row = 0; row < m_model->rowCount(); ++row) {
		const auto* item = m_model->item(row, 0);
		if (item && item->checkState() == Qt::Checked) {
			selectedIds.append(item->data(Qt::DisplayRole).toInt());
		}
	}

	if (selectedIds.isEmpty()) {
		return;
	}

	if (m_batchDeleteMsgBox) {
		m_batchDeleteMsgBox->deleteLater();
	}

	auto* box = new MsgBox(MsgBox::Warning);
	box->setText(QStringLiteral("确定删除选中的 %1 个用户吗？").arg(selectedIds.size()));
	m_batchDeleteMsgBox = box;

	connect(box, &MsgBox::Ok_clicked, this, [this, box, selectedIds] {
		auto* userService = UserService::instance();
		if (!userService) {
			NotifyTipManager::instance()->addNotifyTip(
				NotifyTipBox::IconType::Error, "删除失败");
			m_batchDeleteMsgBox = nullptr;
			box->deleteLater();
			return;
		}

		int deletedCount = 0;
		for (const qint32 id : selectedIds) {
			if (userService->delete_user_by_id(id)) {
				++deletedCount;
			}
		}

		m_batchDeleteMsgBox = nullptr;
		box->deleteLater();
		setBatchSelectMode(false);
		on_searchBtn_clicked();

		if (deletedCount == selectedIds.size()) {
			NotifyTipManager::instance()->addNotifyTip(
				NotifyTipBox::IconType::Success, "删除成功");
		}
		else {
			NotifyTipManager::instance()->addNotifyTip(
				NotifyTipBox::IconType::Error,
				QStringLiteral("部分删除失败，成功删除 %1/%2 个用户")
					.arg(deletedCount)
					.arg(selectedIds.size()));
		}
	});

	Coating::instance()->popup(box);
}

















