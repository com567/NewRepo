#pragma once

#include "ui_UserManagement.h"
#include <QWidget>
#include <QPointer>
#include <QStandardItemModel>

class UserUpdataDlg;
class MsgBox;
struct User;

QT_BEGIN_NAMESPACE
namespace Ui { class UserManagementClass; };
QT_END_NAMESPACE

class UserManagement : public QWidget
{
    Q_OBJECT

public:
    UserManagement(QWidget* parent = nullptr);
    ~UserManagement();

public slots:
    void on_ResetBtn_clicked();
    void on_searchBtn_clicked();
    void on_Exploded_clicked(bool checked);
    void on_Add_clicked();
    void on_Renovate_clicked();
    void on_inverted_order_clicked();
    void on_delete_batch_clicked();
    void on_Confirm_clicked();

protected:
    void showEvent(QShowEvent* event) override;

private:
    Ui::UserManagementClass* ui;
    QStandardItemModel* m_model{};
    QPointer<MsgBox> m_msgBox{};
    QPointer<MsgBox> m_delMsgBox();
    QPointer<MsgBox> m_batchDeleteMsgBox{};
    QPointer<UserUpdataDlg> m_updataDlg{};

    bool m_descending{false};
    bool m_batchSelectMode{false};

    void applySort();
    void setBatchSelectMode(bool enabled);

    int Default_line_Height{25};
};

