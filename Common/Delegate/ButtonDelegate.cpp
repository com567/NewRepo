#include "ButtonDelegate.h"
#include <QStyleOptionViewItem>
#include <QAbstractItemView>
#include <QHeaderView>
#include <QMouseEvent>
#include <QTableView>
#include <QTreeView>
#include <QPainter>

ButtonDelegate::ButtonDelegate(QObject* parent)
	: QStyledItemDelegate(parent)
	, m_defaultColor(18, 150, 219)
	, m_spacing(8)
	, m_index(-1)
	, m_hoverIndex(-1)
	, m_hoverModel()
{
	// 启用鼠标跟踪以便接收鼠标移动事件（用于 hover）
	if (parent) {
		if (auto view = qobject_cast<QAbstractItemView*>(parent)) {
			view->setMouseTracking(true);
		}
	}
	if (parent&&headerView()) {
		headerView()->installEventFilter(this);
	}
}

ButtonDelegate::~ButtonDelegate() = default;

void ButtonDelegate::addData(const QPixmap&icon,const QString& text, const QColor& color)
{
	auto d = std::make_shared<Data>();
	d->icon = icon;
	d->text = text;
	d->color = color.isValid() ? color : m_defaultColor;
	m_buttons.append(d);
}

void ButtonDelegate::addButton(std::shared_ptr<Data> data)
{
	if (data)
		m_buttons.append(std::move(data));
}

void ButtonDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
	QStyledItemDelegate::paint(painter, option, index);
	if (m_buttons.empty())return;

	for (int i = 0; i < m_buttons.size(); i++) {
        auto&d = m_buttons[i];
		QRect rect=d->rect.translated(option.rect.topLeft());
		auto iconRect = QRect(rect.x(), rect.y() + (rect.height() - d->icon_size) / 2, d->icon_size, d->icon_size);
		painter->drawPixmap(iconRect, d->icon);

		// 仅当当前绘制的单元格与记录的悬停单元格相同且按钮序号匹配时使用 hover 颜色
		QColor textColor = d->color; // 保持按钮原本颜色
		if (m_hoverModel.isValid() && m_hoverModel == index && i == m_hoverIndex) {
			textColor = QColor(181, 181, 181);
		}
		painter->setPen(textColor);

		painter->drawText(rect.adjusted(d->icon_size, 0, 0, 0), d->text, QTextOption(Qt::AlignCenter));
	}
}

bool ButtonDelegate::editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index)
{
	// Helper: 获取 view 以便触发局部重绘
	QAbstractItemView* view = qobject_cast<QAbstractItemView*>(parent());

	// 记录上一次悬停单元格/按钮，用于在改变时刷新它的显示
	QPersistentModelIndex oldModel = m_hoverModel;
	int oldButton = m_hoverIndex;

	if (event->type() == QEvent::MouseButtonPress) {
		auto ev=dynamic_cast<QMouseEvent*>(event);
		if (ev->button() == Qt::LeftButton) {
			for (int i = 0;i<m_buttons.size();i++) {
				{
				auto rect = m_buttons[i]->rect;
                rect.moveLeft(option.rect.x()+rect.x());
				rect.moveTop(option.rect.y()+rect.y());
					if (rect.contains(ev->pos())) {
						m_index = i;
						break;
					}
				}
			}
		}
	}
	else if (event->type() == QEvent::MouseButtonRelease) {
		auto ev = dynamic_cast<QMouseEvent*>(event);
		if (ev->button() == Qt::LeftButton) {
			if (m_index != -1) {
				emit clicked(index, m_index);
			}
		}
		m_index = -1;
	}
	else if (event->type() == QEvent::MouseMove) {
		auto ev = dynamic_cast<QMouseEvent*>(event);
		int newHover = -1;
		for (int i = 0; i < m_buttons.size(); ++i) {
			auto rect = m_buttons[i]->rect;
			rect.moveLeft(option.rect.x() + rect.x());
			rect.moveTop(option.rect.y() + rect.y());
			if (rect.contains(ev->pos())) {
				newHover = i;
				break;
			}
		}

		// 如果悬停的单元格或按钮序号发生变化，则更新并重绘：重绘旧单元格和当前单元格
		if (newHover != m_hoverIndex || !(m_hoverModel == index)) {
			m_hoverIndex = newHover;
			if (newHover != -1) {
				m_hoverModel = index;
			} else {
				m_hoverModel = QPersistentModelIndex(); // 清除
			}

			// 刷新旧单元格显示
			if (view && view->viewport()) {
				if (oldModel.isValid()) {
					QRect oldRect = view->visualRect(oldModel);
					view->viewport()->update(oldRect);
				}
				// 刷新当前单元格显示
				view->viewport()->update(option.rect);
			}
		}
	}
	else if (event->type() == QEvent::Leave) {
		// 鼠标离开视口，清除 hover 并刷新旧单元格
		if (m_hoverModel.isValid() || m_hoverIndex != -1) {
			if (view && view->viewport()) {
				if (m_hoverModel.isValid()) {
					QRect oldRect = view->visualRect(m_hoverModel);
					view->viewport()->update(oldRect);
				}
			}
			m_hoverIndex = -1;
			m_hoverModel = QPersistentModelIndex();
		}
	}
	return false;
}

bool ButtonDelegate::eventFilter(QObject* object, QEvent* event)
{
	if (event->type() == QEvent::Resize) {
		auto header_view = headerView();
		if (!header_view) {
			qDebug() << "header_view is null";
			return false;
		}

		auto pos = QPoint(header_view->sectionPosition(header_view->count() - 1), header_view->offset());
		auto w=header_view->sectionSize(header_view->count()-1);
		QRect rect(pos, QSize(w, header_view->height()));
		updateButton(rect);
	}
	
	return false;
}

QHeaderView* ButtonDelegate::headerView() const 
{
    auto treeView= dynamic_cast<QTreeView*>(parent());
	if (treeView) {
		return treeView->header();
	}
	auto tableView = dynamic_cast<QTableView*>(parent());
	if (tableView) {
		return tableView->horizontalHeader();
	}
	return nullptr;
}

void ButtonDelegate::updateButton(const QRect& rect)
{
	int totalW = 0;

	for (int i = 0; i < m_buttons.size(); i++) {
		auto&d = m_buttons[i];
		
		auto width=d->icon_size+d->text_size;
		d->rect.setWidth(width);
		d->rect.setHeight(rect.height());
		totalW += d->rect.width();
	}
	// 按钮组从单元格左边缘(x=0)开始排列，不要在整个列宽内居中，否则列宽大于按钮总宽时前面会留出一段空白
	auto x=2;
	auto y=(rect.height()-m_buttons[0]->rect.height())/2;
	totalW = 0;
	for (int i = 0; i < m_buttons.size(); i++) {
		
		m_buttons[i]->rect.moveLeft(x+totalW);
		m_buttons[i]->rect.moveTop(y);
		totalW += m_buttons[i]->rect.width()+m_spacing;
	}
	

}
