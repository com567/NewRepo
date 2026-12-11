#include "ButtonDelegate.h"
#include <QStyleOptionViewItem>
#include <QAbstractItemView>
#include <QMouseEvent>
#include <QHelpEvent>
#include <QToolTip>
#include <QPainter>

namespace {
	// 操作列按钮的预设配色
	const QColor kNormalText(18, 150, 219);
	const QColor kHoverText(10, 110, 185);
	const QColor kHoverBg(232, 244, 255);
	const QColor kDangerText(255, 0, 0);      // rgb(255,0,0) 警告红
	const QColor kDangerBg(255, 235, 235);

	// 每个按钮的默认占地宽度，sizeHint 用它报列宽（3 个按钮 = 90px 的盒子）
	constexpr int kDefaultButtonWidth = 30;
	// 图标与按钮边缘的留白
	constexpr qreal kIconMargin = 2.5;
	// 图标最大边长：30 - 2*2.5，再多就把按钮撑满了
	constexpr int kMaxIconSide = 25;
}

ButtonDelegate::ButtonDelegate(QObject* parent)
	: QStyledItemDelegate(parent)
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
}

ButtonDelegate::~ButtonDelegate() = default;

void ButtonDelegate::addData(const QIcon& icon, const QString& text,
	const QColor& color, const QColor& hoverColor, const QColor& hoverBackground)
{
	auto d = std::make_shared<Data>();
	d->source = icon;
	d->text = text;
	d->color = color.isValid() ? color : kNormalText;
	d->hoverColor = hoverColor.isValid() ? hoverColor : d->color;
	d->hoverBackground = hoverBackground;
	m_buttons.append(d);
}

void ButtonDelegate::addButton(std::shared_ptr<Data> data)
{
	if (data)
		m_buttons.append(std::move(data));
}

void ButtonDelegate::addDefaultData(const QIcon& icon, const QString& text)
{
	// 图标跟着状态一起变色：常态蓝 -> 悬停深蓝，配淡蓝底表明是独立按钮
	addData(icon, text, kNormalText, kHoverText, kHoverBg);
}

void ButtonDelegate::addDangerData(const QIcon& icon, const QString& text)
{
	// 删除这类不可逆操作：悬停时图标、底色一起转红
	addData(icon, text, kNormalText, kDangerText, kDangerBg);
}

QPixmap ButtonDelegate::tintedPixmap(const QPixmap& source, const QColor& color)
{
	if (source.isNull() || !color.isValid()) {
		return source;
	}

	QPixmap out(source.size());
	out.setDevicePixelRatio(source.devicePixelRatio());
	out.fill(Qt::transparent);

	QPainter painter(&out);
	painter.drawPixmap(0, 0, source);
	// SourceIn：保留图标 alpha 蒙版，把有像素的地方整体换成目标色
	painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
	painter.fillRect(out.rect(), color);
	painter.end();

	return out;
}

void ButtonDelegate::ensureCache(Data& data, int side, qreal dpr) const
{
	if (data.cacheSide == side && qFuzzyCompare(data.cacheDpr, dpr) && !data.iconCache.isNull()) {
		return;
	}

	const QPixmap raw = data.source.pixmap(QSize(side, side), dpr);
	data.iconCache = tintedPixmap(raw, data.color);
	data.hoverIconCache = (data.hoverColor == data.color)
		? data.iconCache
		: tintedPixmap(raw, data.hoverColor);
	data.cacheSide = side;
	data.cacheDpr = dpr;
}

int ButtonDelegate::iconSide(const QRect& buttonRect)
{
	// 短边吃满边距后剩下的空间，再受 kMaxIconSide 限制；留白永远 >= kIconMargin
	const int limit = qMin(buttonRect.width(), buttonRect.height());
	const int side = qMin(kMaxIconSide, qFloor(limit - 2 * kIconMargin));
	return qMax(0, side);
}

void ButtonDelegate::layoutRects(const QRect& cellRect) const
{
	const int count = m_buttons.size();
	if (count <= 0) {
		return;
	}

	// 整列宽按按钮数平均分：90px 放 3 个就是每个 30px
	int used = 0;
	for (int i = 0; i < count; ++i) {
		const int w = (i == count - 1) ? (cellRect.width() - used) : cellRect.width() / count;
		m_buttons[i]->rect = QRect(cellRect.x() + used, cellRect.y(), w, cellRect.height());
		used += w;
	}
}

void ButtonDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
	QStyledItemDelegate::paint(painter, option, index);
	if (m_buttons.empty()) {
		return;
	}

	layoutRects(option.rect);
	const bool hoverOnCell = m_hoverModel.isValid() && m_hoverModel == index;
	const qreal dpr = painter->device() ? painter->device()->devicePixelRatio() : 1.0;

	painter->save();
	for (int i = 0; i < m_buttons.size(); ++i) {
		auto& d = m_buttons[i];
		// 每个按钮独立判定 hover：只有一个按钮变红，其它仍按自己的颜色画
		const bool hovered = hoverOnCell && i == m_hoverIndex;
		const QRect rect = d->rect;

		if (hovered && d->hoverBackground.isValid()) {
			painter->setPen(Qt::NoPen);
			painter->setBrush(d->hoverBackground);
			painter->drawRoundedRect(rect.adjusted(1, 3, -1, -3), 6, 6);
			painter->setBrush(Qt::NoBrush);
		}

		const int side = iconSide(rect);
		if (side <= 0) {
			continue;
		}
		ensureCache(*d, side, dpr);

		const QPixmap& pm = (hovered && !d->hoverIconCache.isNull()) ? d->hoverIconCache : d->iconCache;
		// 图标在格子里居中，四周自然留出 >= kIconMargin 的边距
		const QRect iconRect(rect.x() + (rect.width() - side) / 2,
			rect.y() + (rect.height() - side) / 2, side, side);
		painter->drawPixmap(iconRect, pm);
	}
	painter->restore();
}

bool ButtonDelegate::editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index)
{
	QAbstractItemView* view = qobject_cast<QAbstractItemView*>(parent());
	if (m_buttons.empty()) {
		return false;
	}
	layoutRects(option.rect);

	// 记录上一次悬停单元格，用于在改变时刷新它的显示
	QPersistentModelIndex oldModel = m_hoverModel;

	if (event->type() == QEvent::MouseButtonPress) {
		auto ev = dynamic_cast<QMouseEvent*>(event);
		if (ev->button() == Qt::LeftButton) {
			for (int i = 0; i < m_buttons.size(); ++i) {
				if (m_buttons[i]->rect.contains(ev->pos())) {
					m_index = i;
					break;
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
			if (m_buttons[i]->rect.contains(ev->pos())) {
				newHover = i;
				break;
			}
		}

		// 悬停的单元格或按钮序号变了才重绘：重绘旧单元格和当前单元格
		if (newHover != m_hoverIndex || !(m_hoverModel == index)) {
			m_hoverIndex = newHover;
			if (newHover != -1) {
				m_hoverModel = index;
			} else {
				m_hoverModel = QPersistentModelIndex(); // 清除
			}

			if (view && view->viewport()) {
				if (oldModel.isValid()) {
					view->viewport()->update(view->visualRect(oldModel));
				}
				view->viewport()->update(option.rect);
			}
		}
	}
	else if (event->type() == QEvent::Leave) {
		// 鼠标离开视口，清除 hover 并刷新旧单元格
		if (m_hoverModel.isValid() || m_hoverIndex != -1) {
			if (view && view->viewport() && m_hoverModel.isValid()) {
				view->viewport()->update(view->visualRect(m_hoverModel));
			}
			m_hoverIndex = -1;
			m_hoverModel = QPersistentModelIndex();
		}
	}
	return false;
}

bool ButtonDelegate::helpEvent(QHelpEvent* event, QAbstractItemView* view, const QStyleOptionViewItem& option, const QModelIndex& index)
{
	// 按钮只画图标，文字靠 tooltip 补：悬停到哪个按钮就提示哪个按钮的名字
	if (event && event->type() == QEvent::ToolTip && view && !m_buttons.isEmpty()) {
		layoutRects(option.rect);
		for (const auto& d : m_buttons) {
			if (d->rect.contains(event->pos())) {
				if (!d->text.isEmpty()) {
					QToolTip::showText(event->globalPos(), d->text, view);
				}
				return true;
			}
		}
		QToolTip::hideText();
		return true;
	}
	return QStyledItemDelegate::helpEvent(event, view, option, index);
}

QSize ButtonDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
	const QSize base = QStyledItemDelegate::sizeHint(option, index);
	if (m_buttons.isEmpty()) {
		return base;
	}
	return QSize(m_buttons.size() * kDefaultButtonWidth, base.height());
}
