#pragma once

#include <QWidget>

class QLabel;
class QPushButton;
class QTimer;
class QTreeView;

// 盖在列表视图上的状态层：加载中 / 空数据 / 加载失败。
// parent 就是 view 自身，随 view 的 resize 同步覆盖 viewport（不盖表头）。
class ListStateOverlay : public QWidget
{
	Q_OBJECT

public:
	enum class State { Hidden, Loading, Empty, Error };
	Q_ENUM(State)

	explicit ListStateOverlay(QTreeView* view);

	void setState(State state, const QString& detail = QString());
	State state() const { return m_state; }

signals:
	void retryRequested();

protected:
	bool eventFilter(QObject* obj, QEvent* event) override;

private:
	void syncGeometry();
	void refreshContent();

	QTreeView* m_view{};
	QLabel* m_title{};
	QLabel* m_detail{};
	QPushButton* m_retry{};
	QTimer* m_animTimer{};
	State m_state{ State::Hidden };
	QString m_detailText;
	int m_dots{ 0 };
};
