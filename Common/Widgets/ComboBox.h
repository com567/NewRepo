#pragma once

#include <QComboBox>

class ComboBox  : public QComboBox
{
	Q_OBJECT

public:
	ComboBox(QWidget *parent=nullptr);
	~ComboBox();

protected:
	bool eventFilter(QObject *watched, QEvent *event) override;
	void showPopup() override;
	void hidePopup() override;
private:
	bool m_isAllowedToHidePopup;
};

