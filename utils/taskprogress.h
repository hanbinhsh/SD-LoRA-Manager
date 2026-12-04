#pragma once

#include <QElapsedTimer>
#include <QPromise>
#include <QFutureWatcher>
#include <limits>

template<class T>
auto taskCounter(QPromise<T> &job)
{
    return [&job, maximum = -1, timer = QElapsedTimer{}](int done, int total) mutable {
        if (maximum != total) {
            job.setProgressRange(0, total);
            maximum = total;
        } else if (done != total && timer.isValid() && timer.elapsed() < 100) {
            return;
        }
        timer.start();
        job.setProgressValue(done);
    };
}

template<class T, class Render>
void observeCount(QFutureWatcher<T> *watcher, QObject *owner, Render render)
{
    QObject::connect(watcher, &QFutureWatcherBase::progressValueChanged, owner, [watcher, render](int done) {
        if (!watcher->isFinished() && watcher->progressMaximum() > 0) render(done, watcher->progressMaximum());
    });
}

template<class T>
auto taskBytePercent(QPromise<T> &job)
{
    job.setProgressRange(0, 100);
    return [&job](qint64 done, qint64 total) {
        if (total > 0) job.setProgressValue(qBound(0, int(100.0 * done / total), 100));
    };
}

// Multi-stage jobs do not have a meaningful overall percentage. The watcher
// receives a throttled status string containing the real count for each stage.
template<class T>
class TaskProgress
{
public:
    explicit TaskProgress(QPromise<T> &job) : m_job(job)
    {
        m_job.setProgressRange(0, std::numeric_limits<int>::max());
    }
    void report(const QString &stage, qsizetype completed = -1, qsizetype total = -1)
    {
        if (stage == m_stage && completed != total && m_timer.isValid() && m_timer.elapsed() < 100) return;
        m_stage = stage;
        m_timer.start();
        QString text = stage;
        if (completed >= 0) text += QStringLiteral("  %1").arg(completed);
        if (total >= 0) text += QStringLiteral(" / %1").arg(total);
        m_job.setProgressValueAndText(++m_sequence, text);
    }
private:
    QPromise<T> &m_job;
    QElapsedTimer m_timer;
    QString m_stage;
    int m_sequence = 0;
};
