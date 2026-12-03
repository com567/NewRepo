#pragma once

#include "ui_UserManagement.h"
#include "Common/Utils/AsyncDbTask.hpp"

#include <QStandardItemModel>
#include <QWidget>
#include <QPointer>
#include <QHash>
#include <memory>

class UserAddDlg;
class MsgBox;
class PagingDevice;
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
    PagingDevice* m_pager{};
    QPointer<MsgBox> m_msgBox{};
    QPointer<MsgBox> m_delMsgBox();
    QPointer<MsgBox> m_batchDeleteMsgBox{};
    // 新增 / 修改共用同一个弹窗实例，按 setUser(nullptr / 用户) 切态
    QPointer<UserAddDlg> m_addDlg{};

    bool m_descending{false};
    bool m_batchSelectMode{false};

    //最近一次查询的条件：翻页、排序翻转时按它重查数据
    QString m_keyword;
    QString m_gender;
    QString m_remark;

    //翻过的页数据留在内存里，跳转时直接命中、不查库；
    //条件或排序一变就整体清空，保证缓存不会过期
    QHash<int, QList<std::shared_ptr<User>>> m_pageCache;

    // 搜索/翻页会连发多个异步查询，只接受最后一次的结果
    AsyncDb::Serial m_querySerial;

    //按当前搜索条件重查总条数并加载当前页（搜索/重置/删除后调用）
    void reload();
    //分页器 pageChanged 信号的槽：带一个新代次请求指定页
    void loadPage(int page);
    //缓存命中直接填模型；未命中后台查库，结果回来仍只填当前代次
    void requestPage(int page, quint64 token);
    void setBatchSelectMode(bool enabled);

    int Default_line_Height{25};
};

