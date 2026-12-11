#include "Utils.h"
#include <QGraphicsDropShadowEffect>
#include <QPainterPath>
#include <QModelIndex>
#include <QPainter>
#include <memory>

void Utils::setDropShadow(QWidget* widget)
{
	if (!widget)return;
	widget->setAttribute(Qt::WA_TranslucentBackground);
	// 先用 unique_ptr 兜住：万一中途抛异常也不会漏掉这个 effect；
	// setGraphicsEffect 会接管所有权，所以最后 release 交给 Qt。
	auto shadow = std::make_unique<QGraphicsDropShadowEffect>();
	shadow->setColor(Qt::black);
	shadow->setBlurRadius(5);
    shadow->setOffset(0, 0);
    widget->setGraphicsEffect(shadow.release());
}

bool Utils::isParent(const QModelIndex& child, const QModelIndex& parent)
{
	if (child.isValid())
		return false;
	auto parentIndex = child.parent();
	while (parentIndex.isValid()) {
		if (parent == parentIndex) {
			return true;
		}
		parentIndex = parentIndex.parent();
	}
	return false;
}

int Utils::parentCount(const QModelIndex& index)
{
	int count = 0;
	auto parentIndex = index.parent();
	while (parentIndex.isValid()) {
		++count;
		parentIndex = parentIndex.parent();
	}
	return count;
}

Utils::Utils()
{}

Utils::~Utils()
{}

