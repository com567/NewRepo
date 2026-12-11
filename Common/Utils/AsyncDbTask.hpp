#pragma once

#include <QDebug>
#include <QElapsedTimer>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QRunnable>
#include <QString>
#include <QThreadPool>
#include <QtGlobal>

#include <exception>
#include <functional>
#include <memory>
#include <utility>

/*
 * 数据库异步任务框架（所有数据库读写都走这里）。
 *
 * 写：AsyncDb::run(context, job, done)
 *   job  : 线程池线程执行，返回 AsyncWriteResult，只允许碰 Service / Dao / 实体；
 *   done : Qt::QueuedConnection 投回 context 所在线程（GUI），弹通知/刷新。
 *
 * 读：AsyncDb::query<T>(context, job, done)
 *   job  : 线程池线程执行，返回 T（QList / shared_ptr / 数值 / 自定义聚合体）；
 *   done : 收到 AsyncQueryResult<T>{ok, value, message}，同样回 GUI 线程。
 *          失败时 value 是默认构造值，UI 侧不应直接拿它当有效结果。
 *
 * context 传发起操作的页面/弹窗 this：对象析构后 Qt 会丢弃尚未投递的回调，
 * 不会落在已析构的对象上。job 里抛出的异常统一在这里接住。
 */
struct AsyncWriteResult {
	bool ok{ false };
	QString message;
};

template <typename T>
struct AsyncQueryResult {
	bool ok{ false };
	T value{};
	QString message;
};

class DbWriteTask : public QRunnable
{
public:
	using Job = std::function<AsyncWriteResult()>;
	using Done = std::function<void(const AsyncWriteResult&)>;

	DbWriteTask(QObject* context, Job job, Done done)
		: m_context(context)
		, m_job(std::move(job))
		, m_done(std::move(done))
	{
		setAutoDelete(true);
	}

	void run() override
	{
		// 用 shared_ptr 承载结果：invokeMethod 排队的 lambda 只复制一个指针，
		// 大 QList 不再因为跨线程投递被整份复制。
		auto result = std::make_shared<AsyncWriteResult>();
		try {
			if (m_job) {
				*result = m_job();
			}
		}
		catch (const std::exception& e) {
			*result = { false, QString::fromUtf8(e.what()) };
		}
		catch (...) {
			*result = { false, QStringLiteral("未知错误") };
		}

		// 值捕获 shared_ptr：任务对象跑完就 deleteLater，回调里不能依赖它。
		// m_context 用 QPointer：弹窗 close() 后被页面 delete 时，不能向野指针投递结果。
		const auto done = m_done;
		QObject* context = m_context.data();
		if (!context) {
			return;
		}
		QMetaObject::invokeMethod(context,
			[done, result]() {
				if (done) {
					done(*result);
				}
			}, Qt::QueuedConnection);
	}

private:
	QPointer<QObject> m_context{};
	Job m_job;
	Done m_done;
};

template <typename T>
class DbQueryTask : public QRunnable
{
public:
	static constexpr qint64 kSlowQueryMs = 200;

	using Job = std::function<T()>;
	using Done = std::function<void(const AsyncQueryResult<T>&)>;

	DbQueryTask(QObject* context, Job job, Done done)
		: m_context(context)
		, m_job(std::move(job))
		, m_done(std::move(done))
	{
		setAutoDelete(true);
	}

	void run() override
	{
		auto result = std::make_shared<AsyncQueryResult<T>>();
		QElapsedTimer timer;
		timer.start();
		try {
			if (m_job) {
				result->value = m_job();
				result->ok = true;
			}
		}
		catch (const std::exception& e) {
			result->message = QString::fromUtf8(e.what());
		}
		catch (...) {
			result->message = QStringLiteral("未知错误");
		}

		// 慢查询埋点：超过阈值直接告警，便于定位后续退化；只读计时不碰 UI
		const qint64 elapsed = timer.elapsed();
		if (elapsed > kSlowQueryMs) {
			qWarning().nospace() << "[AsyncDb] slow query " << elapsed << "ms";
		}

		const auto done = m_done;
		QObject* context = m_context.data();
		if (!context) {
			return;
		}
		QMetaObject::invokeMethod(context,
			[done, result]() {
				if (done) {
					done(*result);
				}
			}, Qt::QueuedConnection);
	}

private:
	QPointer<QObject> m_context{};
	Job m_job;
	Done m_done;
};

namespace AsyncDb {
	// 请求代次：搜索/翻页/下拉切换会连发多个查询，只接受最后一次的结果，
	// 防止慢查询后返回导致旧数据覆盖新数据。
	class Serial
	{
	public:
		quint64 next() { return ++m_current; }
		bool isCurrent(quint64 token) const { return token == m_current; }

	private:
		quint64 m_current{ 0 };
	};

	inline void run(QObject* context, DbWriteTask::Job job, DbWriteTask::Done done)
	{
		if (!context) {
			return;
		}
		QThreadPool::globalInstance()->start(
			new DbWriteTask(context, std::move(job), std::move(done)));
	}

	template <typename T>
	void query(QObject* context, typename DbQueryTask<T>::Job job,
		typename DbQueryTask<T>::Done done)
	{
		if (!context) {
			return;
		}
		QThreadPool::globalInstance()->start(
			new DbQueryTask<T>(context, std::move(job), std::move(done)));
	}
}   // namespace AsyncDb
