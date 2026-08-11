#include "ComboBox.h"
#include <QHeaderView>
#include <QMouseEvent>
#include <QTreeView>


ComboBox::ComboBox(QWidget *parent)
	: QComboBox(parent)
	,m_isAllowedToHidePopup(true)
{
	auto view=new QTreeView;
	view->header()->hide();
	view->setUniformRowHeights(true);
	QComboBox::setView(view);
	if(view)
		view->viewport()->installEventFilter(this);
	auto frame=findChild<QFrame*>();
	if (frame) {
		frame->installEventFilter(this);
	}
}

ComboBox::~ComboBox()
{}

static int countAllNodes(const QAbstractItemModel* m, const QModelIndex& parent = QModelIndex())
{
	int cnt = m->rowCount(parent);
	for (int r = 0; r < m->rowCount(parent); ++r) {
		cnt += countAllNodes(m, m->index(r, 0, parent));
	}
	return cnt;
}

bool ComboBox::eventFilter(QObject * watched, QEvent * event)
{
	auto frame = findChild<QFrame*>();
	if (watched == view()->viewport()) {
		// 只处理鼠标事件
		if (event->type() == QEvent::MouseButtonRelease) {
			
			auto mouseEvent = static_cast<QMouseEvent*>(event);
			if (!mouseEvent) return false;

			auto tv = qobject_cast<QTreeView*>(view());
			if (!tv) {
				// 回退：若不是树视图，按原逻辑
				m_isAllowedToHidePopup = false;
				return false;
			}

			// 如果点击命中某个索引（包含展开/折叠箭头区域），则不允许隐藏 popup
			QModelIndex idx = tv->indexAt(mouseEvent->pos());
			if (idx.isValid()) {
				m_isAllowedToHidePopup = false;
				return false; // 允许 view 继续处理事件（关键）
			}

			// 点击在 viewport 的空白区域：允许隐藏
			m_isAllowedToHidePopup = true;
			return false;
		}
		return false;
	} else if (watched == frame) {
		if (event->type() == QEvent::MouseButtonRelease) {
			auto mouseEvent = static_cast<QMouseEvent*>(event);
			if (mouseEvent && !frame->geometry().contains(mouseEvent->pos()))
				m_isAllowedToHidePopup = true;
		}
	}
	return false;
}

void ComboBox::showPopup()
{
	QComboBox::showPopup();
	m_isAllowedToHidePopup = false;

	auto tv = qobject_cast<QTreeView*>(view());
	if (!tv) return;

	// 展开所有项（或按需要展开）
	tv->expandAll();

	auto model = tv->model();
	if (!model) return;

	// 计算所需行数（展开后为 model 的所有节点数）
	int totalNodes = countAllNodes(model, QModelIndex());
	if (totalNodes <= 0) return;

	// 每行高度，sizeHintForRow(0) 在 uniformRowHeights 为 true 时可用
	int rowH = tv->sizeHintForRow(0);
	if (rowH <= 0) {
		rowH = tv->fontMetrics().height() + 4;
	}

	int headerH = tv->isHeaderHidden() ? 0 : tv->header()->height();
	int desiredHeight = headerH + totalNodes * rowH;

	// 限制最大高度（可按需要调整）
	const int maxHeight = 400;
	if (desiredHeight > maxHeight) desiredHeight = maxHeight;

	// 应用到 view 与 popup frame
	tv->setMinimumHeight(desiredHeight);
	if (auto frame = findChild<QFrame*>()) {
		frame->setMinimumHeight(desiredHeight);
	}
}

void ComboBox::hidePopup()
{
	if(m_isAllowedToHidePopup)
		QComboBox::hidePopup();
}

