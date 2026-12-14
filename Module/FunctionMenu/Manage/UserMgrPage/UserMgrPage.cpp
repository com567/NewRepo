#include "Common/Widgets/PagingDevice/PagingDevice.h"
#include "Common/Delegate/MappingDelegate.h"
#include "Common/Delegate/ButtonDelegate.h"
#include <QIcon>
#include "Common/Notify/NotifyTipManager.h"
#include "Common/Widgets/MsgBox/MsgBox.h"
#include "Common/Widgets/Authentication/Authentication.h"
#include "AddUser/UserAddDlg.h"
#include "Common/Utils/Coating.h"
#include "Common/Widgets/UploadFiles/UploadFiles.h"
#include "Service/UserService.h"
#include "ContextHolder.h"
#include "Domain/Entity/User.hpp"
#include "UserMgrPage.h"

#include <QStyledItemDelegate>
#include <QStyleOptionButton>
#include <QStyleOptionViewItem>
#include <QApplication>
#include <QStandardItem>
#include <QModelIndex>
#include <QShowEvent>
#include <QMouseEvent>
#include <QHeaderView>
#include <QKeySequence>
#include <QSettings>
#include <QShortcut>
#include <QComboBox>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QPainter>
#include <QStyle>
#include <algorithm>

namespace {
	constexpr int kPageSize = 10;

	// 批量选择框独占第 0 列，其余数据列整体后移一位
	enum Column {
		ColSelect = 0,		// 选择（独立列，固定 75px）
		ColId,				// ID
		ColNickName,		// 昵称
		ColUserName,		// 账号
		ColGender,			// 性别
		ColDateBirth,		// 出生日期
		ColCreationTime,	// 创建时间
		ColPhone,			// 手机号
		ColState,			// 状态
		ColPassword,		// 密码
		ColOperation		// 操作
	};
	constexpr int kSelectColumnWidth = 75;

	// 勾选状态和行 ID 都放在自定义 role 里，不走 QStandardItem 自带的
	// CheckStateRole —— 自带复选框只能贴着单元格左边画，75px 宽会明显偏。
	constexpr int kCheckRole = Qt::UserRole + 1;
	constexpr int kIdRole = Qt::UserRole + 2;

	// 独立选择列的委托：把复选框画在单元格正中，且整格点击都能切换勾选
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
			// 该列没有文字、也没有 CheckStateRole，基类只负责画单元格背景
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
		bool m_checkable{false};
	};
}

UserMgrPage::UserMgrPage(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::UserMgrPageClass>())
	, m_model(new QStandardItemModel(this))
{
	ui->setupUi(this);
	ui->Confirm->hide();
	ui->Cancel->hide();
	ui->UserView->setModel(m_model);
	// 所有数据行等高，省掉逐行高度计算；委托也是固定行高，不会冲突
	ui->UserView->setUniformRowHeights(true);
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
	button->addDefaultData(QIcon(":/Resources/add.svg"), "新增");
	button->addDefaultData(QIcon(":/Resources/update.svg"), "修改");
	button->addDangerData(QIcon(":/Resources/delete.svg"), "删除");

	connect(button, &ButtonDelegate::clicked, this, [this](const QModelIndex& index, int buttonIndex) {
		if (!index.isValid())return;
		auto user = index.data(Qt::UserRole).value<std::shared_ptr<User>>();
		// 普通用户在管理页只读：所有写操作入口统一走 ContextHolder 的超管闸门
		//添加（闸门放在 on_Add_clicked() 里，操作列与顶部 Add 共用同一入口）
		if (buttonIndex == 0) {
			on_Add_clicked();
		}
		else if (buttonIndex == 1) {
			// 修改用户：与新增共用同一个弹窗，仅用 setUser 切到修改态。
			// 这里必须拦：弹窗能把角色改成超管，放过就等于给普通用户开提权口子
			if (!ContextHolder::requireSuperAdmin(QStringLiteral("修改用户"))) return;
			if (!m_addDlg) {
				m_addDlg = new UserAddDlg;
				connect(m_addDlg.data(), &UserAddDlg::sig_saved,
					this, &UserMgrPage::on_Renovate_clicked);
			}
			m_addDlg->setUser(user);
			Coating::instance()->popup(m_addDlg.data());
		}
		else if (buttonIndex == 2) {
			// 普通用户不开放删除：入口直接拦住并弹窗提醒，连确认框都不弹
			if (!ContextHolder::requireSuperAdmin(QStringLiteral("删除用户"))) {
				return;
			}

			auto box = m_delMsgBox();
			// 确认框是复用的，每次弹出前先断开上一次的连接，
			// 否则点第 N 次删除会触发 N 个 Ok_clicked 槽（各捕获不同的 user）
			QObject::disconnect(box.data(), nullptr, this, nullptr);
			Coating::instance()->popup(box);
			connect(box, &MsgBox::Ok_clicked, this, [this, user] {
				// 确认框弹出期间身份若变化，这道守卫保证仍删不掉（内部回调静默拒绝）
				if (!ContextHolder::isSuperAdmin() || !user) {
					return;
				}
				const qint32 userId = user->id;
				// 超管写库前先验身；本次登录已验证过就直接执行
				Authentication::runVerifiedWrite(
					QStringLiteral("删除用户「%1」").arg(user->nickName.isEmpty() ? user->userName : user->nickName),
					this,
					[userId]() -> AsyncWriteResult {
						return UserService::instance()->delete_user_by_id(userId)
							? AsyncWriteResult{ true, QStringLiteral("删除成功") }
							: AsyncWriteResult{ false, QStringLiteral("删除失败") };
					},
					[this](const AsyncWriteResult& result) {
						NotifyTipManager::instance()->addNotifyTip(
							result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
							result.message);
						if (result.ok) {
							reload();   // 删除改了库，重新拉全量
						}
					});
				});
		}
		else {
			return;
		}
		});

	ui->UserView->setItemDelegateForColumn(ColOperation, button);
	ui->UserView->setItemDelegateForColumn(ColState, mapping);

	// 选择框单独占一列：居中绘制 + 整格可点，不跟 ID 挤在同一个格子里
	// 委托交给 UserView 托管，需要时从 view 取，别往类里加成员（改头文件布局很坑）
	auto* checkDelegate = new CheckBoxDelegate(ui->UserView);
	ui->UserView->setItemDelegateForColumn(ColSelect, checkDelegate);

	Coating::instance()->setViewPort(this);

	m_model->setHorizontalHeaderLabels({
		"选择","ID","昵称","账号","性别","出生日期","创建时间","手机号","状态","密码","操作"
		});
	//头全部居中
    for (int i = 0; i < m_model->columnCount(); i++) {
        ui->UserView->header()->setDefaultAlignment(Qt::AlignCenter);
    }

	connect(ui->Cancel, &QPushButton::clicked, this, [this] { setBatchSelectMode(false); });
	connect(ui->Confirm, &QPushButton::clicked, this, &UserMgrPage::on_Confirm_clicked);

	// 固定宽的列：选择列 75px，其余保持原来的宽度
	ui->UserView->header()->setSectionResizeMode(ColSelect, QHeaderView::ResizeMode::Fixed);
	ui->UserView->header()->setSectionResizeMode(ColId, QHeaderView::ResizeMode::Fixed);
	ui->UserView->header()->setSectionResizeMode(ColNickName, QHeaderView::ResizeMode::Fixed);
	ui->UserView->header()->setSectionResizeMode(ColGender, QHeaderView::ResizeMode::Fixed);
	ui->UserView->header()->setSectionResizeMode(ColDateBirth, QHeaderView::ResizeMode::Fixed);
	ui->UserView->setColumnWidth(ColSelect, kSelectColumnWidth);
	ui->UserView->setColumnWidth(ColId, 100);
	ui->UserView->setColumnWidth(ColNickName, 150);
	ui->UserView->setColumnWidth(ColGender, 100);
	ui->UserView->setColumnWidth(ColDateBirth, 120);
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

	// 三维多选筛选：性别 / 角色 / 状态。同组 OR，跨组 AND。
	// 例：勾「正常 + 男 + 教职员工」= 只看正常的男性教职员工。
	ui->comboBox->setCheckableItems({
		{ QStringLiteral("男"), QStringLiteral("gender:1") },
		{ QStringLiteral("女"), QStringLiteral("gender:2") },
		{ QStringLiteral("超级管理员"), QStringLiteral("role:admin") },
		{ QStringLiteral("教职员工"), QStringLiteral("role:teacher") },
		{ QStringLiteral("普通用户"), QStringLiteral("role:common") },
		{ QStringLiteral("正常"), QStringLiteral("state:1") },
		{ QStringLiteral("禁用"), QStringLiteral("state:0") },
		});

	// 输入防抖：连续打字停下 300ms 才过滤；回车/勾选则立即生效
	m_searchTimer.setSingleShot(true);
	m_searchTimer.setInterval(300);
	connect(&m_searchTimer, &QTimer::timeout, this, &UserMgrPage::on_searchBtn_clicked);
	connect(ui->searchbox, &QLineEdit::textChanged, this, [this] { m_searchTimer.start(); });
	connect(ui->searchbox, &QLineEdit::returnPressed, this, [this] {
		m_searchTimer.stop();
		on_searchBtn_clicked();
	});
	connect(ui->comboBox, &MultiSelectComboBox::checkedChanged, this, &UserMgrPage::on_searchBtn_clicked);

	//分页器：放进 .ui 里 FooterBar 的 pager 占位框，翻页信号直接切对应页数据
	m_pager = new PagingDevice(ui->pager);
	m_pager->setPageSize(kPageSize);
	auto* pagerLay = new QHBoxLayout(ui->pager);
	pagerLay->setContentsMargins(0, 0, 0, 0);
	pagerLay->addWidget(m_pager);
	connect(m_pager, &PagingDevice::pageChanged, this, &UserMgrPage::loadPage);
	// 每页条数变化：数据全在内存，重跑过滤即可，不查库
	connect(m_pager, &PagingDevice::pageSizeChanged,
		this, &UserMgrPage::applyFilterAndFill);

	// 列表状态层：加载中 / 空数据 / 失败重试，盖在表格数据区上方
	m_stateOverlay = new ListStateOverlay(ui->UserView);
	connect(m_stateOverlay, &ListStateOverlay::retryRequested,
		this, &UserMgrPage::reload);

	// F5 刷新 / Esc 清空搜索 / Ctrl+F 聚焦搜索框
	connect(new QShortcut(QKeySequence::Refresh, this), &QShortcut::activated,
		this, &UserMgrPage::on_Renovate_clicked);
	connect(new QShortcut(QKeySequence(Qt::Key_Escape), this), &QShortcut::activated,
		this, &UserMgrPage::on_ResetBtn_clicked);
	connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] {
		ui->searchbox->setFocus();
		ui->searchbox->selectAll();
	});

	// 列宽/列顺序持久化：只读一次 QSettings，不碰数据库
	QSettings settings(QStringLiteral("HdyStudentManager"), QStringLiteral("UserMgrPage"));
	const QByteArray headerState = settings.value(QStringLiteral("UserViewHeader")).toByteArray();
	if (!headerState.isEmpty()) {
		ui->UserView->header()->restoreState(headerState);
	}
	// 放 restoreState 之后，避免旧配置把操作列宽度带回来裁掉「新增/修改/删除」
	ui->UserView->header()->setSectionResizeMode(ColOperation, QHeaderView::ResizeToContents);
}

UserMgrPage::~UserMgrPage()
{
	QSettings settings(QStringLiteral("HdyStudentManager"), QStringLiteral("UserMgrPage"));
	settings.setValue(QStringLiteral("UserViewHeader"), ui->UserView->header()->saveState());

	// 弹窗 Hide 时会被 Coating 摘掉 parent，QPointer 只是观察，析构时手动释放。
	// 若页面先于弹窗销毁（弹窗还开着），必须先让 Coating 断开 m_popWidget，
	// 否则遮罩下一次 resize 就会拿到已释放指针。
	if (m_addDlg) {
		Coating::instance()->dismiss(m_addDlg);
		delete m_addDlg.data();
	}
	if (m_uploadDlg) {
		Coating::instance()->dismiss(m_uploadDlg);
		delete m_uploadDlg.data();
	}
	if (m_msgBox) {
		Coating::instance()->dismiss(m_msgBox);
		delete m_msgBox.data();
	}
	if (m_batchDeleteMsgBox) {
		Coating::instance()->dismiss(m_batchDeleteMsgBox);
		delete m_batchDeleteMsgBox.data();
	}
}


static QList<QStandardItem*> GetUserItem(const std::shared_ptr<User>& user)
{
    QList<QStandardItem*> itemlist;

    // 第 0 列：只放选择框，不显示文字；行 ID 也存这里，删除时不依赖 ID 列的显示值
    auto selectItem = new QStandardItem();
    selectItem->setData(false, kCheckRole);
    selectItem->setData(user->id, kIdRole);
    selectItem->setTextAlignment(Qt::AlignCenter);
    selectItem->setEditable(false);
    itemlist.append(selectItem);

    auto idItem = new QStandardItem();
    idItem->setData(user->id, Qt::DisplayRole);
    idItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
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


void UserMgrPage::on_searchBtn_clicked()
{
    // 搜索框 / 勾选筛选：纯内存过滤，不查库
    applyFilterAndFill();
}

void UserMgrPage::reload()
{
    // 唯一的查库点：进页 / 增删改成功后拉全量。搜索/筛选/翻页都只用这份内存数据。
    m_stateOverlay->setState(ListStateOverlay::State::Loading);
    const quint64 token = m_querySerial.next();
    AsyncDb::query<QList<std::shared_ptr<User>>>(this,
        []() { return UserService::instance()->UserList(); },
        [this, token](const AsyncQueryResult<QList<std::shared_ptr<User>>>& result) {
            if (!m_querySerial.isCurrent(token)) {
                return;
            }
            if (!result.ok) {
                m_stateOverlay->setState(ListStateOverlay::State::Error,
                    result.message.isEmpty() ? QStringLiteral("加载用户失败") : result.message);
                NotifyTipManager::instance()->addNotifyTip(
                    NotifyTipBox::IconType::Error, "加载用户失败");
                return;
            }
            m_allUsers = result.value;
            applyFilterAndFill();
        });
}

namespace {
    // 从多选 value 里取指定组（前缀）的勾选值；同组内是 OR，没有勾选 = 该组不筛
    QSet<QString> filterGroup(const QSet<QString>& filters, const QString& prefix)
    {
        QSet<QString> out;
        for (const QString& v : filters) {
            if (v.startsWith(prefix + QStringLiteral(":"))) {
                out.insert(v.mid(prefix.size() + 1));
            }
        }
        return out;
    }

    // 用户的角色归类：remark 存的是角色名，和 ContextHolder 的字面量口径一致
    QString userRoleGroup(const std::shared_ptr<User>& user)
    {
        if (ContextHolder::isSuperAdminRole(user->remark)) {
            return QStringLiteral("admin");
        }
        if (ContextHolder::isTeacherRole(user->remark)) {
            return QStringLiteral("teacher");
        }
        return QStringLiteral("common");
    }
}

void UserMgrPage::applyFilterAndFill()
{
    m_keyword = ui->searchbox->text().trimmed();
    m_filters = ui->comboBox->checkedValues();

    const QSet<QString> genders = filterGroup(m_filters, QStringLiteral("gender"));
    const QSet<QString> roles = filterGroup(m_filters, QStringLiteral("role"));
    const QSet<QString> states = filterGroup(m_filters, QStringLiteral("state"));

    m_filteredUsers.clear();
    for (const auto& user : m_allUsers) {
        if (!user) {
            continue;
        }
        if (!m_keyword.isEmpty()
            && !user->userName.contains(m_keyword, Qt::CaseInsensitive)
            && !user->nickName.contains(m_keyword, Qt::CaseInsensitive)) {
            continue;
        }
        if (!genders.isEmpty() && !genders.contains(QString::number(user->gender))) {
            continue;
        }
        if (!roles.isEmpty() && !roles.contains(userRoleGroup(user))) {
            continue;
        }
        if (!states.isEmpty() && !states.contains(QString::number(user->user_state))) {
            continue;
        }
        m_filteredUsers.append(user);
    }

    // 排序：按 id，升序 / 降序
    std::sort(m_filteredUsers.begin(), m_filteredUsers.end(),
        [this](const std::shared_ptr<User>& a, const std::shared_ptr<User>& b) {
            if (!a) return false;
            if (!b) return true;
            return m_descending ? a->id > b->id : a->id < b->id;
        });

    m_pager->setTotalCount(m_filteredUsers.size());
    loadPage(1);

    // 查库成功后由这里收口状态：有数据显示列表，没数据给空状态提示
    m_stateOverlay->setState(m_filteredUsers.isEmpty()
        ? ListStateOverlay::State::Empty
        : ListStateOverlay::State::Hidden);
}

void UserMgrPage::loadPage(int page)
{
    // 纯内存分页：从 m_filteredUsers 里切当前页，不再查库。
    // 不能阻塞 model 信号：QTreeView 靠 rowsInserted/rowsRemoved 同步内部行缓存，
    // 阻塞后数据虽然进了 model，视图却一个也不画，要等切页/缩放重新布局才看得到。
    m_model->removeRows(0, m_model->rowCount());
    const int total = m_filteredUsers.size();
    const int pageSize = m_pager->pageSize();
    const int start = (page - 1) * pageSize;
    for (int i = start; i < start + pageSize && i < total; ++i) {
        m_model->appendRow(GetUserItem(m_filteredUsers.at(i)));
    }
    setBatchSelectMode(m_batchSelectMode);
}

void UserMgrPage::on_Exploded_clicked(bool checked)
{
	if (checked)
		ui->UserView->expandAll();
	else
		ui->UserView->collapseAll();
}



void UserMgrPage::on_Add_clicked()
{
	// 操作列的「新增」和页面顶部的 Add 都走这里，闸门只放一处
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("新增用户"))) return;
	if (!m_addDlg) {
		m_addDlg = new UserAddDlg;
		connect(m_addDlg.data(), &UserAddDlg::sig_saved,
			this, &UserMgrPage::on_Renovate_clicked);
	}
	m_addDlg->setUser(nullptr);   // 顶部 Add / 操作列新增都回到新增态
	Coating::instance()->popup(m_addDlg.data());
}

void UserMgrPage::on_upload_files_clicked()
{
	// 上传只是把文件落盘，不改任何业务数据，所以不套超管闸门：
	// 能不能进这个页面已经由菜单权限决定了
	if (!m_uploadDlg) {
		m_uploadDlg = new UploadFiles;
		connect(m_uploadDlg.data(), &UploadFiles::uploaded, this,
			[](const QStringList& targetPaths) {
				NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::IconType::Success,
					QStringLiteral("已上传 %1 个文件").arg(targetPaths.size()));
			});
	}
	Coating::instance()->popup(m_uploadDlg.data());
}


void UserMgrPage::on_Renovate_clicked()
{
	reload();   // 弹窗保存改了库，重新拉全量
}

void UserMgrPage::on_inverted_order_clicked()
{
	//普通按钮的 clicked(bool) 里 checked 永远是 false（除非 setCheckable），
	//所以翻转不能放在 if(checked) 里，每次点击直接翻转
	m_descending = !m_descending;
	applyFilterAndFill();   // 排序在内存做，不查库
}

void UserMgrPage::on_delete_batch_clicked()
{
	// 批量删除同样只允许超级管理员进入，普通用户点了只给提示
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("批量删除用户"))) {
		return;
	}
    setBatchSelectMode(!m_batchSelectMode);
}

void UserMgrPage::showEvent(QShowEvent* event)
{
	QWidget::showEvent(event);
	// Coating 是全局单例，可能被其它页面 setViewPort 重新挂载；切回本页时改回来，
	// 否则删除确认框和权限提示会显示到别的页面上（与 Replenishing 页同款处理）
	Coating::instance()->setViewPort(this);
	// 每次进入页面重新拉全量，增删改后的数据立即可见
	reload();
}

QPointer<MsgBox> UserMgrPage::m_delMsgBox()
{
	if (!m_msgBox) {
		m_msgBox = new MsgBox(MsgBox::Warning);
		m_msgBox->setText("确定要删除该用户吗？");
	}

	return m_msgBox;
}




void UserMgrPage::on_ResetBtn_clicked()
{

	ui->searchbox->clear();
	ui->comboBox->clearChecked();
	on_searchBtn_clicked();		// 重置后立刻回到全量列表（纯内存）
}


void UserMgrPage::setBatchSelectMode(bool enabled)
{
	m_batchSelectMode = enabled;

	// 列本身常驻（固定 75px），复选框只在批量删除模式出现
	if (auto* delegate = ui->UserView->itemDelegateForColumn(ColSelect)) {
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

	ui->UserView->viewport()->update();
}

void UserMgrPage::on_Confirm_clicked()
{
	// 超管才可能进入批量模式，这里再兜一道：防止绕过 UI 直接触发槽
	if (!ContextHolder::requireSuperAdmin(QStringLiteral("批量删除用户"))) {
		setBatchSelectMode(false);
		return;
	}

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

	if (m_batchDeleteMsgBox) {
		m_batchDeleteMsgBox->deleteLater();
	}

	auto* box = new MsgBox(MsgBox::Warning);
	box->setText(QStringLiteral("确定删除选中的 %1 个用户吗？").arg(selectedIds.size()));
	m_batchDeleteMsgBox = box;

	connect(box, &MsgBox::Ok_clicked, this, [this, box, selectedIds] {
		// 真正执行删除前的最后一道防线（内部回调静默拒绝，不叠弹窗）
		if (!ContextHolder::isSuperAdmin()) {
			m_batchDeleteMsgBox = nullptr;
			box->deleteLater();
			setBatchSelectMode(false);
			return;
		}

		// 点确定立即收起弹窗、退出批量模式，逐条删除丢后台线程
		m_batchDeleteMsgBox = nullptr;
		box->deleteLater();
		setBatchSelectMode(false);

		Authentication::runVerifiedWrite(
			QStringLiteral("批量删除 %1 个用户").arg(selectedIds.size()), this,
			[selectedIds]() -> AsyncWriteResult {
				int deletedCount = 0;
				for (const qint32 id : selectedIds) {
					// 跨表删：user_state + role_user + remark 同事务
					if (UserService::instance()->delete_user_by_id(id)) {
						++deletedCount;
					}
				}
				const bool allOk = deletedCount == selectedIds.size();
				return { allOk,
					allOk ? QStringLiteral("删除成功")
					      : QStringLiteral("部分删除失败，成功删除 %1/%2 个用户")
							.arg(deletedCount).arg(selectedIds.size()) };
			},
			[this](const AsyncWriteResult& result) {
				NotifyTipManager::instance()->addNotifyTip(
					result.ok ? NotifyTipBox::IconType::Success : NotifyTipBox::IconType::Error,
					result.message);
				if (result.ok) reload();   // 批量删除改了库，重新拉全量
			});
	});

	Coating::instance()->popup(box);
}

















