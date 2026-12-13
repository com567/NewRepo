#pragma once

#include "ui_UserMgrPage.h"
#include "Common/Utils/AsyncDbTask.hpp"
#include "Common/Widgets/ListStateOverlay/ListStateOverlay.h"

#include <QStandardItemModel>
#include <QWidget>
#include <QPointer>
#include <QHash>
#include <QSet>
#include <QTimer>
#include <memory>

class UserAddDlg;
class UploadFiles;
class MsgBox;
class PagingDevice;
struct User;

QT_BEGIN_NAMESPACE
namespace Ui { class UserMgrPageClass; };
QT_END_NAMESPACE

class UserMgrPage : public QWidget
{
    Q_OBJECT

public:
    UserMgrPage(QWidget* parent = nullptr);
    ~UserMgrPage();

public slots:
    void on_ResetBtn_clicked();
    void on_searchBtn_clicked();
    void on_Exploded_clicked(bool checked);
    void on_Add_clicked();
    void on_Renovate_clicked();
    void on_inverted_order_clicked();
    void on_delete_batch_clicked();
    void on_Confirm_clicked();
    // 工具栏的「上传文件」入口（objectName = upload_files）
    void on_upload_files_clicked();

protected:
    void showEvent(QShowEvent* event) override;

private:
    std::unique_ptr<Ui::UserMgrPageClass> ui;
    QStandardItemModel* m_model{};
    PagingDevice* m_pager{};
    ListStateOverlay* m_stateOverlay{};
    QPointer<MsgBox> m_msgBox{};
    QPointer<MsgBox> m_delMsgBox();
    QPointer<MsgBox> m_batchDeleteMsgBox{};
    // 新增 / 修改共用同一个弹窗实例，按 setUser(nullptr / 用户) 切态
    QPointer<UserAddDlg> m_addDlg{};
    // 上传文件弹窗：同样挂在 Coating 上，析构时先 dismiss 再 delete
    QPointer<UploadFiles> m_uploadDlg{};

    bool m_descending{false};
    bool m_batchSelectMode{false};

    // 搜索/筛选/排序条件：keyword 模糊，其余是 MultiSelectComboBox 的多选 value。
    // 同组（gender/role/state）内 OR，跨组 AND，与菜单页口径一致。
    QString m_keyword;
    QSet<QString> m_filters;

    // 全量用户常驻内存（唯一查库点：进页 / 增删改后刷新），搜索/筛选/分页全在内存做。
    // 三个维度多选组合用单条 SQL 表达不了，且项目铁律是「能内存查就不查库」。
    QList<std::shared_ptr<User>> m_allUsers;
    QList<std::shared_ptr<User>> m_filteredUsers;  // 当前条件下的有序结果

    // 搜索/翻页会连发多个异步加载，只接受最后一次的结果
    AsyncDb::Serial m_querySerial;
    // 输入防抖：连续打字只在停下 300ms 后过滤一次
    QTimer m_searchTimer{};

    // 加载全量用户（进页 / 增删改后调用），完成后重跑内存过滤
    void reload();
    // 纯内存：按 m_keyword + m_filters 过滤 + 排序，刷新分页器并填当前页
    void applyFilterAndFill();
    //分页器 pageChanged 信号的槽：从内存结果里取指定页
    void loadPage(int page);
    void setBatchSelectMode(bool enabled);

    int Default_line_Height{25};
};

