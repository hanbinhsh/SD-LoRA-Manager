#include "tools/llmpromptwidget.h"

#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QSemaphore>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QTimer>

namespace {
bool write(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::NewOnly) && f.write(bytes) == bytes.size();
}

template<class Test>
bool waitFor(Test test)
{
    QEventLoop loop;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &loop, [&] { if (test()) loop.quit(); });
    timer.start(2);
    QTimer::singleShot(5000, &loop, &QEventLoop::quit);
    if (!test()) loop.exec();
    return test();
}

int run(const QString &root)
{
    auto widget = std::make_unique<LlmPromptWidget>();
    auto *loras = widget->findChild<QListWidget *>("listLoraCandidates");
    auto *images = widget->findChild<QListWidget *>("listImageCandidates");
    auto *keywords = widget->findChild<QLineEdit *>("editContextKeywords");
    widget->findChild<QCheckBox *>("chkAutoContext")->setChecked(false);
    widget->findChild<QSpinBox *>("spinCandidateLimit")->setValue(3);
    keywords->setText("bright");
    widget->setLibraryPaths({root}, {});
    if (!waitFor([&] { return loras->count() == 3 && images->count() == 1; })) return 2;
    if (loras->item(0)->text() != "bright_a" || loras->item(1)->text() != "bright_b"
        || loras->item(2)->text() != "bright_c") return 3;
    QSemaphore entered, release;
    auto gate = QtConcurrent::run([&] { entered.release(); release.acquire(); });
    entered.acquire();
    keywords->setText("unused");
    QMetaObject::invokeMethod(widget.get(), "onRefreshCandidatesClicked");
    keywords->setText("moon");
    QMetaObject::invokeMethod(widget.get(), "onRefreshCandidatesClicked");
    auto *loading = widget->findChild<QLabel *>("lblCandidateLoading");
    bool retained = loras->count() == 3 && loading && !loading->isHidden() && !loading->text().isEmpty();
    if (retained) loras->item(1)->setCheckState(Qt::Checked);
    release.release();
    gate.waitForFinished();
    if (!retained || !waitFor([&] { return loras->count() == 2 && loras->item(0)->text() == "moon"
            && images->count() == 1 && images->item(0)->data(Qt::UserRole).toString() == "moon.png"; })) return 4;
    if (!loading->isHidden() || loras->item(1)->text() != "bright_b" || loras->item(1)->checkState() != Qt::Checked) return 5;

    auto closingGate = QtConcurrent::run([&] { entered.release(); release.acquire(); });
    entered.acquire();
    QMetaObject::invokeMethod(widget.get(), "onRefreshCandidatesClicked");
    widget.reset(); // Must not wait for the queued scan.
    release.release();
    closingGate.waitForFinished();
    QThreadPool::globalInstance()->waitForDone();
    QCoreApplication::processEvents();
    return 0;
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QThreadPool::globalInstance()->setMaxThreadCount(1);
    QTemporaryDir models;
    const QString dir = app.applicationDirPath() + "/config";
    const QStringList configFiles{"settings.json", "llm_conversations.json", "user_gallery_cache.json"};
    for (const auto &name : configFiles) if (QFile::exists(dir + "/" + name)) return 1;
    if (!models.isValid() || !QDir().mkpath(dir)) return 1;
    for (const auto &name : {"bright_z", "bright_c", "bright_b", "bright_a", "moon"})
        if (!write(models.filePath(QString(name) + ".safetensors"), {})) return 1;
    if (!write(dir + "/user_gallery_cache.json", R"({"bright.png":{"p":"bright"},"moon.png":{"p":"moon"}})")) return 1;
    const int result = run(models.path());
    for (const auto &name : configFiles) QFile::remove(dir + "/" + name);
    return result;
}
