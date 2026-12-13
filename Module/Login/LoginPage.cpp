#include "Common/Base/SensitiveWords.hpp"
#include "Common/Notify/NotifyTipManager.h"
#include "Common/Utils/Coating.h"
#include "Common/Utils/SensitiveGuard.hpp"
#include "Common/Widgets/MsgBox/MsgBox.h"
#include "Common/Widgets/ClickLabel.h"
#include "Common/Redis/CacheCodec.hpp"
#include "Common/Redis/RedisCache.h"
#include "Common/Utils/StringUtils.h"
#include "Common/Utils/AsyncDbTask.hpp"
#include "Common/Utils/PasswordObfuscation.hpp"
#include "ContextHolder.h"
#include "Service/UserService.h"
#include "Domain/Entity/User.hpp"
#include "MainWindow.h"
#include <QDateTime>
#include <QJsonObject>
#include <QPainter>

namespace {
	// 找回密码的后台结果：用枚举把业务失败原因带回 GUI，提示类型与原来一致
	enum class ResetPasswordResult { UserNotExist, Banned, Failed, Success };
}

LoginPage::LoginPage(QWidget *parent)
    : QWidget(parent)
    , ui(std::make_unique<Ui::LoginPageClass>()) 
    , copy("版权归洛杉矶湖人队所有")
    , config(Config::instance())
    
{
    ui->setupUi(this);
    setAttribute(Qt::WA_StyledBackground);
    background_ = QPixmap(":/Resources/man.jpg");
    widget=ui->LoginWiget;
    switch_interface(widget);
    connect(ui->RegBtn2, &QPushButton::clicked, this, [this] { switch_interface(ui->RegWiget); });
    connect(ui->LoginBtn2, &QPushButton::clicked, this, [this] { switch_interface(ui->LoginWiget); });
    connect(ui->return_home, &QPushButton::clicked, this, [this] {switch_interface(ui->LoginWiget); });
    connect(ui->ForgetPasswordBtn, &QPushButton::clicked, this, 
        [this] 
        {   switch_interface(ui->ForgetPassword);
            ui->User_ID->setText(config->getValue("Account/account_number").toString());
        });
    connect(ui->verificationCode_2, &ClickLabel::clicked, this,
        [this] {
            Storage_verificationCode(ui->verificationCode_2);
            
        });
    connect(ui->verificationCode_3, &ClickLabel::clicked, this, 
        [this] {
            Storage_verificationCode(ui->verificationCode_3);
            
        });
    connect(ui->verificationCode_4, &ClickLabel::clicked, this,
        [this] {
            Storage_verificationCode(ui->verificationCode_4);
        });
    Storage_verificationCode(ui->verificationCode_4);
    Storage_verificationCode(ui->verificationCode_3);
    Storage_verificationCode(ui->verificationCode_2);


    ui->User_ID_3->setText(config->getValue("Account/account_number").toString());
    ui->Print_password->setText(PasswordObfuscation::decode(
        config->getValue("Account/password").toString()));
    ui->checkBox_1->setChecked(config->getValue("Account/remember_password").toBool());
}

LoginPage::~LoginPage()
{
    //Coating::instance()->deleteLater();
}

void LoginPage::switch_interface(QWidget* w)
{   
    if (!w||!ui)return;
               
    if (w == ui->RegWiget) {
        ui->LoginWiget->hide();
        ui->RegWiget->show();
     }
    else if (w == ui->ForgetPassword) {
        ui->LoginWiget->hide();
        ui->ForgetPassword->show();
    }
    else {
        ui->ForgetPassword->hide();
        ui->RegWiget->hide();
        ui->LoginWiget->show();
    }
    w->move(x, y);
}



void LoginPage::on_LoginBtn1_clicked()
{
    const auto account_number = ui->User_ID_3->text().trimmed();
    const auto password = ui->Print_password->text().trimmed();
    const auto input_verificationCode = ui->verification_4->text().trimmed();

    if (account_number.isEmpty() || password.isEmpty() || input_verificationCode.isEmpty()) {
       NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::Account_isEmpty);
       return;
    }

    // 验证码先在 UI 线程校验：查询是异步的，等结果回来再校验期间验证码可能已刷新
    if (input_verificationCode != m_codes.value(ui->verificationCode_4).second) {
        NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::VerificationCode_error);
        return;
    }

    // 查询丢线程池，界面不卡；按钮暂时禁用，防止连点发出多个登录请求
    ui->LoginBtn1->setEnabled(false);
    AsyncDb::query<std::shared_ptr<User>>(this,
        [account_number]() {
            return UserService::instance()->searchUser_name(account_number);
        },
        [this, account_number, password](const AsyncQueryResult<std::shared_ptr<User>>& result) {
            ui->LoginBtn1->setEnabled(true);
            // 先判空：原代码在 searchUser_name 返回 nullptr 时就解引用 user_state 会崩
            if (!result.ok || !result.value) {
                NotifyTipManager::instance()->addNotifyTip(
                    NotifyTipBox::Message_type::Incorrect_account_or_password);
                return;
            }
            const auto& user = result.value;
            if (user->user_state != 1) {
                NotifyTipManager::instance()->addNotifyTip(
                    NotifyTipBox::IconType::Error, "用户已被封禁，请联系管理员");
                return;
            }
            if (account_number != user->userName || password != user->password) {
                NotifyTipManager::instance()->addNotifyTip(
                    NotifyTipBox::Message_type::Incorrect_account_or_password);
                return;
            }

            config->setValue("Account/account_number", account_number);
            if (ui->checkBox_1->isChecked()) {
                config->setValue("Account/password", PasswordObfuscation::encode(password));
                config->setValue("Account/remember_password", true);
            }
            else {
                config->remove("Account/password");
                config->remove("Account/remember_password");
            }
            ContextHolder::instance()->setSelf(user);
            // 登录状态进 Redis（不设过期时间，按 Redis 默认配置）。
            // 写失败不影响登录：Redis 挂了仍然能正常进主界面。
            QJsonObject session;
            session[QStringLiteral("userId")] = user->id;
            session[QStringLiteral("userName")] = user->userName;
            session[QStringLiteral("nickName")] = user->nickName;
            session[QStringLiteral("remark")] = user->remark;
            session[QStringLiteral("loginTime")] =
                QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
            RedisCache::instance()->saveSession(user->id, session);
            emit sig_login_finished();
        });
}

void LoginPage::on_RegBtn1_clicked()
{
     auto input_nick_name=ui->User_ID_2->text().trimmed();
     new_used_password.first = ui->setNew_password1_2->text().trimmed();
     new_used_password.second= ui->setNew_password2_2->text().trimmed();
     auto input_verificationCode=ui->verification_3->text().trimmed();
     if (input_nick_name.isEmpty() || new_used_password.first.isEmpty() || input_verificationCode.isEmpty() ||
         new_used_password.second.isEmpty()) {
         NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::Account_isEmpty);
         return;
     }
        

     //密码不能少于8位，且必须包含数字和大小写字母
     else if (!StringUtils::is_Password(new_used_password.first)) {
         NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::Password_invalid);
         return;
     }
         

     else if (new_used_password.first != new_used_password.second) {
         NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::Two_password_entries);
         return;
     }
         

     else if (input_verificationCode != m_codes.value(ui->verificationCode_3).second) {
         NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::VerificationCode_error);
         return;
        
     }

     else {
         // 敏感词闸门：注册昵称命中词库就弹警告框拦下，不发注册请求
         if (SensitiveGuard::hit({ { QStringLiteral("用户名"), input_nick_name } }, this, false)) {
             return;
         }
         ui->RegBtn1->setEnabled(false);
         AsyncDb::run(this,
             [input_nick_name, password = new_used_password.first]() -> AsyncWriteResult {
                 if (UserService::instance()->register_user(input_nick_name, password)) {
                     return { true, {} };
                 }
                 return { false, {} };
             },
             [this](const AsyncWriteResult& result) {
                 ui->RegBtn1->setEnabled(true);
                 NotifyTipManager::instance()->addNotifyTip(result.ok
                     ? NotifyTipBox::Message_type::Registered_successfully
                     : NotifyTipBox::Message_type::Registered_failure);
             });
     }
         
         
     
}

void LoginPage::on_affirm_clicked()
{
     const auto input_username = ui->User_ID->text().trimmed();
     const auto new_password = ui->setNew_password1->text().trimmed();
     const auto confirm_password = ui->setNew_password2->text().trimmed();
     const auto input_verificationCode = ui->verification_2->text().trimmed();

     // 本地校验全部前置：原来先查库再校验，输入为空也会白发一次查询
     if (input_username.isEmpty() || new_password.isEmpty() || input_verificationCode.isEmpty()) {
          NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::Account_isEmpty);
          return;
     }
     if (!StringUtils::is_Password(new_password)) {
          NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::Password_invalid);
          return;
     }
     if (new_password != confirm_password) {
         NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::Two_password_entries);
         return;
     }
     if (input_verificationCode != m_codes.value(ui->verificationCode_2).second) {
         NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::VerificationCode_error);
         return;
     }

     // 查用户 + 改密码都在后台线程完成；原来只弹"修改成功"却没真正写库
     ui->affirm->setEnabled(false);
     AsyncDb::query<ResetPasswordResult>(this,
         [input_username, new_password]() {
             auto* service = UserService::instance();
             auto user = service->searchUser_name(input_username);
             if (!user) {
                 return ResetPasswordResult::UserNotExist;
             }
             if (user->user_state != 1) {
                 return ResetPasswordResult::Banned;
             }
             return service->modify_password(input_username, new_password)
                 ? ResetPasswordResult::Success : ResetPasswordResult::Failed;
         },
         [this](const AsyncQueryResult<ResetPasswordResult>& result) {
             ui->affirm->setEnabled(true);
             if (!result.ok) {
                 NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_failure);
                 return;
             }
             switch (result.value) {
             case ResetPasswordResult::UserNotExist:
                 NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::User_not_Exist);
                 break;
             case ResetPasswordResult::Banned:
                 NotifyTipManager::instance()->addNotifyTip(
                     NotifyTipBox::IconType::Error, "用户已被封禁，请联系管理员");
                 break;
             case ResetPasswordResult::Failed:
                 NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_failure);
                 break;
             case ResetPasswordResult::Success:
                 NotifyTipManager::instance()->addNotifyTip(NotifyTipBox::Message_type::modify_successfully);
                 break;
             }
         });
}

void LoginPage::Storage_verificationCode(ClickLabel* label)
{     
        auto code = m_Maker.createText();
        label->setPixmap(m_Maker.createImage(code.first));
        m_codes.insert(label, code);
}

void LoginPage::paintEvent(QPaintEvent* event)
{
    QPainter painter(this);
    if (!background_.isNull()) {
     painter.drawPixmap(rect(), background_);
    }
    
    painter.setPen(Qt::GlobalColor::red);
    painter.drawText(5,height()-5, copy);
}

void LoginPage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (!ui || !ui->LoginWiget) return;
    x = (width() - ui->LoginWiget->width()) / 2;
    y = (height() - ui->LoginWiget->height()) / 2;
    ui->LoginWiget->move(x, y);
    // 若当前显示的是其它 widget，也可统一处理：
    if (widget) widget->move(x, y);
}

void LoginPage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    // Coating 是全局遮罩，视口在页面之间切换；不抢回来，注册时的
    // 敏感词警告框会因为 m_viewPort 为空而直接 return，界面上什么都不出现
    Coating::instance()->setViewPort(this);
}


