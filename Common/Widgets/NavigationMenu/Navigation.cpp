#include "Common/Constants/UserConstant.hpp"
#include "Common/Utils/Utils.h"
#include "Navigation.h"
#include <QDesktopServices>
#include <QHeaderView>
#include <QStandardItem>
#include <QTimer>
#include <QUrl>

#include <functional>

Navigation::Navigation(QWidget *parent)
	: QTreeView(parent)
	,m_model(new QStandardItemModel(this))
{
	setAttribute(Qt::WA_StyledBackground);
	setModel(m_model);
    setAnimated(true);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(this, &QTreeView::clicked, this, &Navigation::slot_clicked);
    m_model->setHorizontalHeaderLabels(QStringList() << "道 观 管 理 系 统");
    QFont headerFont;// 保证表头可见并设置固定高度
    headerFont.setPointSize(18); if (header()) {
        m_model->setHeaderData(0, Qt::Horizontal, headerFont, Qt::FontRole);    header()->setFixedHeight(80);
        m_model->setHeaderData(0, Qt::Horizontal, QBrush(QColor(55, 187, 240)), Qt::ForegroundRole);    //文字居中
        header()->setDefaultAlignment(Qt::AlignCenter);
    }
    //通过委托来绘制导航树
    
    // setUniformRowHeights(true); // 优化并强制统一行高

    //connect(this, &QTreeView::clicked, this, &Navigation::onItemClicked);
}

Navigation::~Navigation()
{}

QStringList Navigation::getNavigationList() const
{
    QStringList list;

    auto index = currentIndex();
    while (index.isValid()) {
        list.prepend(index.data(Qt::DisplayRole).toString());
        index = index.parent();
    }

    return list;
}

QList<std::shared_ptr<RouterVo>> Navigation::routersOf(const QModelIndex& index) const
{
    QList<std::shared_ptr<RouterVo>> routers;
    for (QModelIndex i = index; i.isValid(); i = i.parent()) {
        auto router = i.data(Qt::UserRole).value<std::shared_ptr<RouterVo>>();
        if (router) {
            routers.prepend(router);
        }
    }
    return routers;
}

QList<std::shared_ptr<RouterVo>> Navigation::getNavigationRouters() const
{
    return routersOf(currentIndex());
}

void Navigation::setCurrentNavigation(const QString& name)
{
    auto items = m_model->findItems(name, Qt::MatchFlag::MatchRecursive);
    if (items.isEmpty()) {
        qWarning() << "name is " << name << " nav not foun!";
        return;
    }
    activateIndex(items.first()->index());
}

QModelIndex Navigation::indexOfRouter(const std::shared_ptr<RouterVo>& router) const
{
    if (!router) {
        return QModelIndex();
    }

    // 深度优先：路由对象是按树结构逐个 new 出来的，指针相等即同一个节点
    std::function<QModelIndex(const QModelIndex&)> dfs = [&](const QModelIndex& parent) -> QModelIndex {
        const int rows = m_model->rowCount(parent);
        for (int i = 0; i < rows; ++i) {
            const QModelIndex index = m_model->index(i, 0, parent);
            if (index.data(Qt::UserRole).value<std::shared_ptr<RouterVo>>() == router) {
                return index;
            }
            if (m_model->rowCount(index) > 0) {
                const QModelIndex found = dfs(index);
                if (found.isValid()) {
                    return found;
                }
            }
        }
        return QModelIndex();
    };

    return dfs(QModelIndex());
}

bool Navigation::activateByTitle(const QString& title)
{
    auto items = m_model->findItems(title, Qt::MatchFlag::MatchRecursive);
    if (items.isEmpty()) {
        return false;
    }
    return activateIndex(items.first()->index());
}

bool Navigation::activateRouter(const std::shared_ptr<RouterVo>& router)
{
    return activateIndex(indexOfRouter(router));
}

bool Navigation::activateIndex(const QModelIndex& index)
{
    if (!index.isValid()) {
        return false;
    }

    // 先把所有父节点展开，否则被选中项在折叠的子树里根本看不到
    for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent()) {
        setExpanded(parent, true);
    }

    // 目录节点自己没有页面，下钻到第一个叶子（和前端 router 的 redirect 一个意思）
    QModelIndex target = index;
    while (m_model->rowCount(target) > 0) {
        setExpanded(target, true);
        const QModelIndex firstChild = m_model->index(0, 0, target);
        if (!firstChild.isValid()) {
            break;
        }
        target = firstChild;
    }

    setCurrentIndex(target);
    scrollTo(target);
    emit routeChanged(routersOf(target));
    return true;
}

template<typename T>
void recursionFn(const QList<std::shared_ptr<RouterVo>>& routers, T* parentItem) {
    if (routers.isEmpty()) { return; }
// 项目样式：黑色 (0,0,0)，12号字体
    QFont itemFont;
    itemFont.setPointSize(12);
    QBrush itemBrush(QColor(0, 0, 0));
    constexpr int itemHeight = 40;

    auto makeItem = [&](const QString& text) -> QStandardItem* {
        QStandardItem* it = new QStandardItem(text);
        it->setFont(itemFont);
        it->setForeground(itemBrush);
        it->setSizeHint(QSize(0, itemHeight));
        return it;
        };

    for (auto& router : routers) {
        if (router->hidden) {
           continue;
        }
        auto item = makeItem(router->meta ? router->meta->title : router->name);
        item->setData(QVariant::fromValue(router),Qt::UserRole );
        if (router->rdeirct == UserConstant::NO_REDIRECT) {
            item->setSelectable(false);
        }

        // 先把 item 交给 parentItem 托管，再往下递归建子树。
        // 反过来的话，new 与 appendRow 之间隔着一次可能失败的递归调用，
        // 静态分析会判定这条路径上 item 可能泄漏（cpp:S3584）。
        parentItem->appendRow(item);
        recursionFn(router->children, item);
    }
}

void Navigation::setRouterVo(const QList<std::shared_ptr<RouterVo>>&routers)
{
    if (routers.isEmpty()) {
        qDebug() << "routers is empty";
        return;
    }
    

    recursionFn(routers, m_model);
}

void Navigation::autoExpanded(const QModelIndex& index)
{
    //展开或关闭	
    setExpanded(index, !isExpanded(index));

    //关闭其他的
    QTimer::singleShot(100, [this, index] {
        for (int i = 0; i < m_model->rowCount(); i++) {
            auto idx = m_model->index(i, 0);

            //idx是不是index的父级别
            bool isP = Utils::isParent(index, idx);
            if (isP) {
                continue;
            }

            //如果有效并且是展开的，而且不是当前操作的
            if (idx.isValid() && isExpanded(idx) && idx != index) {
                setExpanded(idx, false);
                break;
            }
        }
        });
}

void Navigation::slot_clicked(const QModelIndex& index) {
    if (!index.isValid()) {
        return;
    }

    // 有子节点 = 目录，点击只负责展开/收起，不切页面
    if (m_model->rowCount(index) > 0) {
        autoExpanded(index);
        return;
    }

    // 叶子节点：发出完整路由链，页面切换统一由 HomePage 处理
    emit navigationChanged(getNavigationList());
    emit routeChanged(routersOf(index));
}
