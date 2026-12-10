#include "NavTreeDelegate.h"
#include "Common/Utils/Utils.h"

#include <QApplication>
#include <QPainter>
#include <QStyle>

NavTreeDelegate::NavTreeDelegate(QObject* parent)
	: QStyledItemDelegate(parent)
{
}

QSize NavTreeDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
	return QSize(option.rect.width(), index.parent().isValid() ? 56 : 62);
}

void NavTreeDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
	const QRect& rect = option.rect;
	const QString text = index.data(Qt::DisplayRole).toString();
	const QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
	const bool hovered = option.state.testFlag(QStyle::State_MouseOver);

	QFont font = painter->font();
	font.setBold(true);
	font.setPixelSize(15);
	painter->setFont(font);

	if (!index.parent().isValid()) {
		// 顶级项
		painter->fillRect(rect, hovered ? d.hoverColor : d.bgColor);
		painter->drawPixmap(40, rect.y() + (rect.height() - d.iconSize) / 2,
			icon.pixmap(d.iconSize, d.iconSize));

		const QColor fg = Utils::isParent(m_currentIndex, index)
			? d.selectFgColor : d.fgColor;
		painter->setPen(fg);
		const int th = painter->fontMetrics().height();
		painter->drawText(40 + d.iconSize + 10,
			rect.y() + (rect.height() - th) / 2 + th - 3, text);
	}
	else {
		// 子级项
		painter->fillRect(rect, hovered ? d.childHoverColor : d.childBgColor);
		const int parentCount = Utils::parentCount(index);
		const int th = painter->fontMetrics().height();
		QPoint textPos;

		if (!icon.isNull()) {
			painter->drawPixmap(d.xOffset + parentCount * d.iconSize,
				rect.y() + (rect.height() - d.iconSize) / 2,
				icon.pixmap(d.iconSize, d.iconSize));
			textPos = { d.xOffset + d.iconSize + d.spacing + parentCount * d.iconSize,
				rect.y() + (rect.height() - th) / 2 + th - 3 };
		}
		else {
			textPos = { d.xOffset + parentCount * d.iconSize,
				rect.y() + (rect.height() - th) / 2 + th - 3 };
		}

		QColor fg = d.childFgColor;
		if (Utils::isParent(m_currentIndex, index)) {
			fg = d.selectFgColor;
		}
		else if (option.state.testFlag(QStyle::State_Selected)) {
			fg = d.childSelectFgColor;
			// 只更新高亮索引，不在 paint 里调用 update()：
			// 绘制期间请求重绘容易演变成重绘循环和闪烁，选中变化由视图自身触发重绘。
			m_currentIndex = index;
		}
		painter->setPen(fg);
		painter->drawText(textPos, text);
	}

	// 展开/折叠标记：用当前样式的标准图标，不再每帧加载不存在的 qrc 资源
	if (option.state.testFlag(QStyle::State_Children)) {
		const QStyle::StandardPixmap which = option.state.testFlag(QStyle::State_Open)
			? QStyle::SP_ArrowUp : QStyle::SP_ArrowDown;
		const QStyle* style = option.widget ? option.widget->style() : QApplication::style();
		const QPixmap pm = style->standardIcon(which).pixmap(d.iconSize);
		painter->drawPixmap(rect.right() - d.iconSize - 8,
			rect.y() + (rect.height() - d.iconSize) / 2, pm);
	}
}
