#pragma once

#include <QWidget>
#include <QIcon>
#include <QList>

class QLabel;
class QToolButton;
class QHBoxLayout;

/*
 * 通用分页器（仿常见网页分页条）：
 *
 *   共 N 条   [|<] [<]  1 2 3 ... 10  [>] [>|]
 *
 * - 页码按钮最多同时显示 10 个，超出后随当前页左右滑动；
 * - 首页/上一页/下一页/尾页四个图标按钮（图标由调用方用 setNavIcon 配置）；
 * - 当前页高亮（checked 态），所有按钮悬停手型；
 * - 内容整体在控件内水平居中，放进页面底部即"底部居中"。
 *
 * 用法：
 *   pager->setPageSize(10);
 *   connect(pager, &PagingDevice::pageChanged, this, &Foo::reload);
 *   // 每次查询：
 *   pager->setTotalCount(total);          // 内部重算页数、钳位当前页
 *   auto list = load(page = pager->currentPage(), pager->pageSize());
 *
 * 注意：只有"用户点击"导致的页码变化会发 pageChanged；
 *       setTotalCount / setCurrentPage 这类程序性设置不发信号，避免死循环。
 */
class PagingDevice : public QWidget
{
	Q_OBJECT

public:
	explicit PagingDevice(QWidget* parent = nullptr);

	//总记录数；变化后重算总页数并把当前页钳回合法范围
	void setTotalCount(qint64 total);

	//每页条数（<= 0 视为 1），变化后同样重算
	void setPageSize(int size);

	//程序性跳页（不发 pageChanged），页码会被钳回 [1, pageCount]
	void setCurrentPage(int page);

	//四个导航按钮的图标（首页/上一页/下一页/尾页）；传空 QIcon 则隐藏对应按钮
	void setNavIcon(const QIcon& home, const QIcon& prev, const QIcon& next, const QIcon& end);

	int currentPage() const { return m_page; }
	int pageCount() const;
	int pageSize() const { return m_pageSize; }
	qint64 totalCount() const { return m_total; }

signals:
	//用户点击页码/导航按钮导致页码变化；page 从 1 开始
	void pageChanged(int page);

private:
	//跳页并刷新按钮区；emitSignal = true 时发 pageChanged
	void gotoPage(int page, bool emitSignal);

	//按当前页/总页数重建页码按钮、刷新导航按钮可用态和"共 N 条"
	void rebuild();

	//清掉旧的页码按钮
	void clearPageButtons();

	qint64 m_total{ 0 };
	int m_pageSize{ 10 };
	int m_page{ 1 };

	QLabel* m_totalLabel{};
	QHBoxLayout* m_pagesLayout{};
	QToolButton* m_homeBtn{};
	QToolButton* m_prevBtn{};
	QToolButton* m_nextBtn{};
	QToolButton* m_endBtn{};
	QList<QToolButton*> m_pageButtons;
};
