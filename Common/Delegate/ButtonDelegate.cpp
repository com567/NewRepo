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
	, m_spacing(7)
	, m_index(-1)
{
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
		painter->drawText(rect.adjusted(d->icon_size, 0, 0, 0), d->text,QTextOption(Qt::AlignCenter));
	}

}

bool ButtonDelegate::editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index)
{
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
		m_index = -1;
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
	auto x=(rect.width()-totalW)/2;
	auto y=(rect.height()-m_buttons[0]->rect.height())/2;
	totalW = 0;
	for (int i = 0; i < m_buttons.size(); i++) {
		
		m_buttons[i]->rect.moveLeft(x+totalW);
		m_buttons[i]->rect.moveTop(y);
		totalW += m_buttons[i]->rect.width()+m_spacing;
	}
	

}
