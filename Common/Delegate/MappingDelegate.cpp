#include "MappingDelegate.h"
#include <QPainter>


MappingDelegate::MappingDelegate(QObject *parent)
	: QStyledItemDelegate(parent)
{}

MappingDelegate::~MappingDelegate()
{}

void MappingDelegate::addMapping(const Data & data)
{
	auto d=std::make_shared<Data>(data);
	*d = data;
	m_mapping.append(d);
}

std::shared_ptr<MappingDelegate::Data> MappingDelegate::getMapping(const QVariant& old_val) const
{
	for (auto& it : m_mapping) {
		if (it->old_val == old_val) {
				return it;
		}
	}
	qWarning() << "no mapping for " << old_val;
    return nullptr;
}

void MappingDelegate::paint(QPainter * painter, const QStyleOptionViewItem & option, const QModelIndex& index) const
{
	auto value=index.data(Qt::DisplayRole).toString();
	auto map = getMapping(value);
	if (!map) {
        QStyledItemDelegate::paint(painter, option, index);
		return;
	}
	int x=option.rect.x()+option.rect.width()/6;
    int y=option.rect.y()+option.rect.height()/6;
	auto rect=QRect(x,y,option.rect.width()*2/3,option.rect.height()*2/3);

	painter->setRenderHint(QPainter::Antialiasing);

	painter->setBrush(map->background_color);
	painter->setPen(map->border_color);
	painter->drawRoundedRect(rect,5,5);
    painter->setPen(map->text_color);
    painter->drawText(rect, map->map_val.toString(),QTextOption(Qt::AlignCenter));
}

