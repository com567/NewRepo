#pragma once
#include "Common/Widgets/AvatarChoose/AvatarChoose.h"
#include "Common/Notify/NotifyTipManager.h"
#include "ui_PersonallnfoPage.h"
#include "Common/Config/Config.h"
#include "ContextHolder.h"
#include <QWidget>
#include <QPointer>
#include <memory>
struct User;
QT_BEGIN_NAMESPACE
namespace Ui { class PersonallnfoPageClass; };
QT_END_NAMESPACE
class QCalendarWidget;

/*
 * 个人中心：改的是「当前登录者自己的资料」，全部走 AsyncDb::run 直写，
 * **刻意不接 Authentication 的身份验证闸门**（牢大明确要求）——改个头像/昵称
 * 还要再输一遍登录密码属于体验倒退。注销本来就要输密码，同理不接。
 * 管理模块里动别人或动系统数据的写操作才归 Authentication 管。
 */
class PersonallnfoPage : public QWidget
{
	Q_OBJECT

public:

	PersonallnfoPage(QWidget *parent = nullptr);
	~PersonallnfoPage();
	void setUser(std::shared_ptr<User>user);
	void setAvatar(const QPixmap& pix);
	void setNickName(const QString& nick_name);
	void setGender(const qint8& gender);
	void setBirth(const QString& birth);
	void setPhone(const QString& phone);

public slots:
	void on_avatar_clicked();
signals:
	void sig_avatar_update(const QPixmap&);
protected:
	void resizeEvent(QResizeEvent *event) override;
private:
	std::unique_ptr<Ui::PersonallnfoPageClass> ui;

	/* 三个浮层都没有 parent（Qt::Popup 必须独立成窗），QPointer 只负责观察。
	 * 不能指望"点外面就自动释放"——Qt 的 Popup 点外面只是 hide，不 close。
	 * 所以统一在"下次创建前"和"页面析构时"显式 deleteLater。 */
	QPointer<AvatarChoose> m_avatarChoose;
	QPointer<QCalendarWidget> m_calendar;
	QPointer<QWidget> m_phonePanel;
    void birthWidget();
    QWidget*phoneWidget();
};

