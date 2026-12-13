#include "Service/UserService.h"
#include "Common/Utils/AsyncDbTask.hpp"
#include "Common/Utils/Coating.h"
#include "Common/Utils/SensitiveGuard.hpp"
#include "Common/Utils/Utils.h"
#include "PersonallnfoPage.h"
#include "Domain/Entity/User.hpp"
#include <QCalendarWidget>
#include <QPainter>
#include <QBuffer>
#include <QVBoxLayout>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>

PersonallnfoPage::PersonallnfoPage(QWidget* parent)
	: QWidget(parent)
	, ui(std::make_unique<Ui::PersonallnfoPageClass>())
{
	ui->setupUi(this);
	Utils::setDropShadow(this);
	//NotifyTipManager::instance()->setViewPort(ui->Function_zone);

	Coating::instance()->setViewPort(this);

	setWindowFlag(Qt::FramelessWindowHint);
	setAttribute(Qt::WA_TranslucentBackground);
	setUser(ContextHolder::instance()->getSelf());

	connect(ui->birth, &ClickLabel::clicked, this, [this] {birthWidget(); });
	connect(ui->closeBtn, &QToolButton::clicked, this, [this] {this->close();});
	connect(ui->avatar,&ClickLabel::clicked, this, [this] {on_avatar_clicked(); });
	connect(ui->nick_name,&QLineEdit::editingFinished,this,[this] {setNickName(ui->nick_name->text()); });
	connect(ui->genderBtn, &QComboBox::currentTextChanged, this, [this] {setGender(qint8(ui->genderBtn->currentIndex())); });
	//点"手机号"弹出小面板修改，QQ 资料卡同款交互
	connect(ui->phoneBtn, &QPushButton::clicked, this, [this] {phoneWidget(); });
	
}

PersonallnfoPage::~PersonallnfoPage()
{
	// QPointer 不拥有对象：页面销毁时把还活着的浮层收掉。
	// 头像选择框若还挂在 Coating 上，必须先 dismiss 再删，否则 m_popWidget 悬空。
	if (m_avatarChoose) {
		Coating::instance()->dismiss(m_avatarChoose);
        m_avatarChoose->deleteLater();
	}
	if (m_calendar) {
        m_calendar->deleteLater();
	}
	if (m_phonePanel) {
        m_phonePanel->deleteLater();
	}
}

void PersonallnfoPage::setUser(std::shared_ptr<User> user)
{
	if (!user)return;
	if (user->avatar.isEmpty()) {
		ui->avatar->setPixmap(QPixmap(":/Resources/man.jpg"));
	}
	else {
		auto path= Config::instance()->profilePath() + "/" + user->avatar;
		ui->avatar->setPixmap(QPixmap(path));
	}
	ui->avatar->setScaledContents(true);
	ui->nick_name->setText(user->nickName);
	ui->user_name->setText(user->userName);
	ui->genderBtn->setCurrentIndex(user->gender);
	ui->date_birth->setText(user->dateBirth);
	ui->phone_number->setText(user->phoneNumber);
	ui->creation_time->setText(user->creationTime);
	ui->online_time->setText(user->onlineTime);
	ui->user_state->setText(user->user_state == 1 ? QStringLiteral("正常") : QStringLiteral("禁用"));
}


void PersonallnfoPage::setAvatar(const QPixmap& pix)
{
	ui->avatar->setPixmap(pix);
	NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_successfully);
	emit sig_avatar_update(pix);
}

void PersonallnfoPage::setNickName(const QString& nick_name)
{
	// 敏感词闸门：昵称是展示字段，命中就弹警告并把输入框恢复成原昵称，不发写请求
	if (SensitiveGuard::hit({ { QStringLiteral("昵称"), nick_name } }, this, false)) {
		if (auto self = ContextHolder::instance()->getSelf()) {
			ui->nick_name->setText(self->nickName);
		}
		return;
	}
	AsyncDb::run(this,
		[nick_name]() -> AsyncWriteResult {
			return UserService::instance()->modify_nickName(nick_name)
				? AsyncWriteResult{ true, {} } : AsyncWriteResult{ false, {} };
		},
		[this, nick_name](const AsyncWriteResult& result) {
			if (!result.ok) {
				NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_failure);
				return;
			}
			ui->nick_name->setText(nick_name);
			if (auto self = ContextHolder::instance()->getSelf()) {
				self->nickName = nick_name;
			}
			NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_successfully);
		});
}

void PersonallnfoPage::setGender(const qint8& gender)
{
	QString genderStr;
	if (gender == 0)
		genderStr = "";
	else if (gender == 1)
		genderStr = "男";
	else if (gender == 2)
		genderStr = "女";
	else
		return;
	AsyncDb::run(this,
		[genderStr]() -> AsyncWriteResult {
			return UserService::instance()->modify_gender(genderStr)
				? AsyncWriteResult{ true, {} } : AsyncWriteResult{ false, {} };
		},
		[this, gender](const AsyncWriteResult& result) {
			if (!result.ok) {
				NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_failure);
				return;
			}
			if (auto self = ContextHolder::instance()->getSelf()) {
				self->gender = gender;
			}
			NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_successfully);
		});
}

void PersonallnfoPage::setBirth(const QString& birth)
{
	AsyncDb::run(this,
		[birth]() -> AsyncWriteResult {
			return UserService::instance()->modify_dateBirth(birth)
				? AsyncWriteResult{ true, {} } : AsyncWriteResult{ false, {} };
		},
		[this, birth](const AsyncWriteResult& result) {
			if (!result.ok) {
				NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_failure);
				return;
			}
			ui->date_birth->setText(birth);
			if (auto self = ContextHolder::instance()->getSelf()) {
				self->dateBirth = birth;
			}
			NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_successfully);
		});
}

void PersonallnfoPage::setPhone(const QString& phone)
{
	AsyncDb::run(this,
		[phone]() -> AsyncWriteResult {
			return UserService::instance()->modify_phoneNumber(phone)
				? AsyncWriteResult{ true, {} } : AsyncWriteResult{ false, {} };
		},
		[this, phone](const AsyncWriteResult& result) {
			if (!result.ok) {
				NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_failure);
				return;
			}
			ui->phone_number->setText(phone);
			//同步内存里的当前用户，别处读 getSelf() 才能拿到新号码
			if (auto self = ContextHolder::instance()->getSelf()) {
				self->phoneNumber = phone;
			}
			NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_successfully);
		});
}

void PersonallnfoPage::resizeEvent(QResizeEvent* event)
{
	int x=(this->width()-ui->Function_zone->width())/2;
	int y=(this->height()-ui->Function_zone->height())/2;
    ui->Function_zone->move(x,y);
}




void PersonallnfoPage::on_avatar_clicked() {
	// 上一轮的选择框可能只是 hide（Coating 的弹窗关掉时是摘 parent + hide），
	// 不复用也不释放的话每点一次就漏一个顶层窗口。
	if (m_avatarChoose) {
		Coating::instance()->dismiss(m_avatarChoose);
		m_avatarChoose->deleteLater();
	}
	m_avatarChoose = new AvatarChoose;
	auto user = ContextHolder::instance()->getSelf();
	if(!user||m_avatarChoose==nullptr)return;
	connect(m_avatarChoose, &AvatarChoose::sig_avatar_affirm,this,
		[this,user](QPixmap& pix) {
				QBuffer buffer;
				if(!pix.save(&buffer, "jpg"))return;
				// QPixmap 只留在 GUI 线程：后台任务只拿编码后的字节
				const QByteArray data = buffer.data();
				const qint32 userId = user->id;
				AsyncDb::run(this,
					[userId, data]() -> AsyncWriteResult {
						return UserService::instance()->modify_avatar(userId, data)
							? AsyncWriteResult{ true, {} } : AsyncWriteResult{ false, {} };
					},
					[this, pix](const AsyncWriteResult& result) {
						if (!result.ok) {
							NotifyTipManager::instance()->addNotifyTip(
								NotifyTipBox::Message_type::modify_failure);
							return;
						}
						setAvatar(pix);
					});
		});
	Coating::instance()->popup(m_avatarChoose);
	
}



void PersonallnfoPage::birthWidget()
{
	// 只有点日期才 deleteLater；点面板外面关闭时 Qt 只 hide，旧日历会一直挂着。
	// 所以每次新建前先收掉上一个，页面析构时再兜一次底。
	if (m_calendar) {
		m_calendar->deleteLater();
	}
	QCalendarWidget* cal = new QCalendarWidget(nullptr);
	m_calendar = cal;
	cal->setWindowFlags(Qt::Popup);
	QPoint p = ui->birth->mapToGlobal(QPoint(0, ui->birth->height()));
	cal->move(p);
	connect(cal, &QCalendarWidget::clicked, this, [this, cal](const QDate& d) {
		QString birthStr = d.toString("yyyy-MM-dd");
		this->setBirth(birthStr);
		cal->deleteLater();
		});
	cal->show();
}

QWidget* PersonallnfoPage::phoneWidget()
{
	// 同上：点"确定"才 deleteLater，点外面关闭不触发，所以新建前先收旧的。
	if (m_phonePanel) {
		m_phonePanel->deleteLater();
	}
	//Qt::Popup：点面板外自动关闭，和生日日历的交互一致
	auto panel = new QWidget(nullptr, Qt::Popup);
	m_phonePanel = panel;
	panel->setAttribute(Qt::WA_StyledBackground);
	panel->setStyleSheet(QStringLiteral(
		"background-color: white; border: 1px solid rgb(220,220,230); border-radius: 4px;"));

	auto edit = new QLineEdit(panel);
	edit->setPlaceholderText(QStringLiteral("请输入新手机号"));
	edit->setValidator(new QRegularExpressionValidator(
		QRegularExpression(QStringLiteral("^1[3-9]\\d{9}$")), edit));

	auto okBtn = new QPushButton(QStringLiteral("确定"), panel);
	okBtn->setStyleSheet(QStringLiteral("background-color: rgb(0, 170, 255); color: white;"));
	connect(okBtn, &QPushButton::clicked, this, [this, panel, edit] {
		const QString phone = edit->text().trimmed();
		if (phone.isEmpty())return;
		setPhone(phone);
		panel->close();
		panel->deleteLater();
		});

	auto lay = new QVBoxLayout(panel);
	lay->setContentsMargins(10, 10, 10, 10);
	lay->addWidget(edit);
	lay->addWidget(okBtn);

	panel->resize(220, 100);
	panel->move(ui->phoneBtn->mapToGlobal(QPoint(0, ui->phoneBtn->height())));
	panel->show();
	return panel;
}



