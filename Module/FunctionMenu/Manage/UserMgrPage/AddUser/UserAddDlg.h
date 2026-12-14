#pragma once

#include "ui_UserAddDlg.h"

#include <QWidget>
#include <memory>

struct User;

QT_BEGIN_NAMESPACE
namespace Ui { class UserAddDlgClass; };
QT_END_NAMESPACE

/*
 * 用户新增 / 修改共用一个弹窗，格式对齐 MenuAddDlg：
 *   .ui 里一层 plain QWidget「bg」承载白底样式，字段按行排布，按钮 define / remove。
 *   setUser(nullptr)  → 新增态：昵称、密码必填；账号整行隐藏（由 Service 生成 12 位随机号）
 *   setUser(已有用户) → 修改态：账号只读展示、密码框禁用（改密码走个人中心流程）
 * 角色下拉对应 role 表的三档内置角色：普通用户(common) / 超级管理员(admin) / 教职员工(teacher)，
 * itemData 存角色名（= user.remark 口径），保存时由 UserService 回 role 表核对存在且启用，
 * 再与 user 表同事务写 role_user（remark 是权限来源，role_user 是归属，两张表不能各写各的）。
 * id / creation_time / creator / online_time / is_unsubscribe 这些系统字段由 Service / Dao 统一填，界面不碰。
 */
class UserAddDlg : public QWidget
{
	Q_OBJECT

public:
	explicit UserAddDlg(QWidget* parent = nullptr);
	~UserAddDlg();

	// 传入已有用户 → 修改态；传 nullptr → 新增态。两种态共用同一个实例。
	void setUser(const std::shared_ptr<User>& user);
	bool isCreate() const { return !m_user; }

signals:
	// 保存成功后发出，UserMgrPage 收到后刷新列表（新增/修改共用）
	void sig_saved();

public slots:
	void on_define_clicked();
	void on_remove_clicked();

private:
	static QString titleHtml(const QString& text);

	std::unique_ptr<Ui::UserAddDlgClass> ui;
	std::shared_ptr<User> m_user{};
};
