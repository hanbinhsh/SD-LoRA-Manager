#pragma once

#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <utility>
#include <functional>

// Owned by the GUI object. Workers must only capture value snapshots, never the owner.
template<class Result>
class LatestBackgroundJob
{
public:
    void cancel()
    {
        ++m_generation;
        if (m_future.isRunning()) m_future.cancel();
        m_future = {};
    }

    template<class Worker, class Publish>
    void start(QObject *owner, Worker worker, Publish publish,
               std::function<void(const QString &)> progress = {})
    {
        cancel();
        const auto generation = m_generation;
        auto *watcher = new QFutureWatcher<Result>(owner);
        if (progress) QObject::connect(watcher, &QFutureWatcherBase::progressTextChanged, owner,
            [this, generation, watcher, progress = std::move(progress)](const QString &text) {
                if (generation == m_generation && !watcher->isFinished() && !text.isEmpty()) progress(text);
            });
        QObject::connect(watcher, &QFutureWatcherBase::finished, owner,
                         [this, watcher, generation, publish = std::move(publish)]() mutable {
            watcher->deleteLater();
            if (generation != m_generation || watcher->isCanceled()) return;
            publish(watcher->future().takeResult());
        });
        m_future = QtConcurrent::run(std::move(worker));
        watcher->setFuture(m_future);
    }

private:
    quint64 m_generation = 0;
    QFuture<Result> m_future;
};
