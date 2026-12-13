#pragma once
#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/CaptchaMaker.h"
#include "Common/Config/Config.h"
#include "ui_LoginPage.h"
#include <QPushButton>
#include <QHash>
#include <memory>



QT_BEGIN_NAMESPACE
namespace Ui { class LoginPageClass; };
QT_END_NAMESPACE

class LoginPage : public QWidget
{
    Q_OBJECT

public:
    LoginPage(QWidget* parent = nullptr);
    ~LoginPage();
    void switch_interface(QWidget*w);


public 

slots:
    void on_LoginBtn1_clicked();
    void on_RegBtn1_clicked();
    void on_affirm_clicked();
    void Storage_verificationCode(ClickLabel*label);

signals:
    void sig_login_finished();

protected:
    void paintEvent(QPaintEvent* event)override;
    void resizeEvent(QResizeEvent* event)override;
    // 登录页也要当 Coating 的视口，否则页面内的警告框（如注册昵称含敏感词）弹不出来
    void showEvent(QShowEvent* event)override;

private:
    std::unique_ptr<Ui::LoginPageClass> ui;
    CaptchaMaker m_Maker;
    Config* config{ Config::instance() };
    QHash<ClickLabel*, QPair<QString, QString>>m_codes;
    QPair<QString, QString>new_used_password{ "","" };
    QString copy;
    QWidget* widget;
    QPixmap background_;
    int x, y;

    
};

