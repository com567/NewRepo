#pragma once

#include <QMetaObject>
#include <QObject>
#include <QRunnable>
#include <QString>
#include <QThreadPool>

#include <exception>
#include <functional>
#include <utility>

/*
 * 后台写库任务。
 *
 * 用法：在 UI 线程调用 AsyncDb::run(context, job, done)。
 *   job  : 在线程池线程执行，只允许碰 Service / Dao / 实体，禁止碰 QWidget；
 *   done : 用 Qt::QueuedConnection 投回 context 所在线程（一般是 GUI 线程）执行，
 *          可以安全地弹通知、刷新页面。
 *
 * context 传发起操作的页面/弹窗 this：对象析构后 Qt 会丢弃尚未投递的回调，
 * 不会落在已析构的对象上。job 里抛出的异常在这里统一接住，转成失败结果。
 */
struct AsyncWriteResult {
	bool ok{ false };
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
		AsyncWriteResult result;
		try {
			if (m_job) {
				result = m_job();
			}
		}
		catch (const std::exception& e) {
			result = { false, QString::fromUtf8(e.what()) };
		}
		catch (...) {
			result = { false, QStringLiteral("未知错误") };
		}

		// 值捕获：任务对象跑完就 deleteLater，回调里不能依赖它
		const auto done = m_done;
		QMetaObject::invokeMethod(m_context,
			[done, result]() {
				if (done) {
					done(result);
				}
			}, Qt::QueuedConnection);
	}

private:
	QObject* m_context{};
	Job m_job;
	Done m_done;
};

namespace AsyncDb {
	inline void run(QObject* context, DbWriteTask::Job job, DbWriteTask::Done done)
	{
		if (!context) {
			return;
		}
		QThreadPool::globalInstance()->start(
			new DbWriteTask(context, std::move(job), std::move(done)));
	}
}   // namespace AsyncDb
