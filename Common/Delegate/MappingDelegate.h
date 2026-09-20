#pragma once

#include <QStyledItemDelegate>
#include <QVariant>

class MappingDelegate  : public QStyledItemDelegate
{
	Q_OBJECT

public:
	struct Data {
		QVariant old_val;	//旧值
        QVariant map_val;	//映射值
		QColor background_color;
		QColor text_color;
		QColor border_color;
	};


	MappingDelegate(QObject *parent);
	~MappingDelegate();

	void addMapping(const Data& data);
	std::shared_ptr<Data> getMapping(const QVariant& old_val) const;
protected:
	void paint(QPainter*painter,const QStyleOptionViewItem&option,const QModelIndex&index) const override;

private:
	QList<std::shared_ptr<Data>>m_mapping;
};

