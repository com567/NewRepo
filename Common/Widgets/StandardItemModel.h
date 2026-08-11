#pragma once

#include <QStandardItemModel>

class StandardItemModel  : public QStandardItemModel
{
	Q_OBJECT

public:
	StandardItemModel(QObject *parent= nullptr);
	~StandardItemModel();

private:
	int Default_line_Height{25};
};

