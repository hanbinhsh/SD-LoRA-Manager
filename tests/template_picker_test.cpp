#include "tools/prompttemplatelibrarywidget.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QPushButton>
#include <QSemaphore>
#include <QTableView>
#include <QSortFilterProxyModel>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QTextCursor>
#include <QThreadPool>
#include <QTimer>
#include <QtConcurrent>
#include <cstdio>
#include <functional>

namespace {
int failures = 0;
void check(bool ok, const char *message)
{
    if (!ok) { ++failures; qCritical() << "FAIL:" << message; }
}

bool waitUntil(const std::function<bool()> &done)
{
    if (done()) return true;
    QEventLoop loop;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &loop, [&]() { if (done()) loop.quit(); });
    poll.start(1);
    QTimer::singleShot(5000, &loop, &QEventLoop::quit);
    loop.exec();
    return done();
}

void writeFile(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    check(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size(), "write picker fixture");
}

void testPickers(const QString &cachePath)
{
    PromptTemplateLibraryWidget widget;
    auto *generateScope = widget.findChild<QComboBox*>("comboTagScope");
    auto *templateScope = widget.findChild<QComboBox*>("comboTemplateTagScope");
    auto *generateTable = widget.findChild<QTableView*>("tableTagPicker");
    auto *templateTable = widget.findChild<QTableView*>("tableTemplateTagPicker");
    auto *reload = widget.findChild<QPushButton*>("btnRefreshTags");
    check(generateScope && templateScope && generateTable && templateTable && reload, "fixed picker UI is available");
    if (!generateScope || !templateScope || !generateTable || !templateTable || !reload) return;

    QSemaphore entered, release;
    auto blocker = QtConcurrent::run([&]() { entered.release(); release.acquire(); });
    entered.acquire();
    generateScope->setCurrentIndex(1);
    templateScope->setCurrentIndex(2);
    generateScope->setCurrentIndex(0);
    release.release();
    blocker.waitForFinished();
    check(waitUntil([&]() { return generateTable->model()->rowCount() == 2 && templateTable->model()->rowCount() == 3; }),
          "both waiting pickers refresh with their latest, independent scope");
    check(generateTable->model()->index(0, 4).data().toInt() == 1, "repeated tag counts once");
    auto *gen = qobject_cast<QSortFilterProxyModel *>(generateTable->model());
    auto *mgr = qobject_cast<QSortFilterProxyModel *>(templateTable->model());
    check(gen && mgr && gen->sourceModel() == mgr->sourceModel(), "pickers share the same source index");
    QHash<QString, QString> translations{{"alpha", QStringLiteral("测试词")}};
    widget.setTranslationMap(&translations);
    auto *search = widget.findChild<QLineEdit *>("editTagSearch");
    check(search != nullptr, "picker search is available");
    if (search) {
        search->setText(QStringLiteral("测试"));
        check(generateTable->model()->rowCount() == 1 && templateTable->model()->rowCount() == 3,
              "translated search reads the new index without changing the management picker");
        search->clear();
    }
    generateTable->selectRow(0);
    generateScope->setCurrentIndex(1);
    check(generateTable->model()->rowCount() == 1 && generateTable->model()->index(0, 0).data().toString() == "blur"
          && templateTable->model()->rowCount() == 3, "scope switch uses cached data without changing the other picker");
    check(generateTable->selectionModel()->selectedRows().isEmpty(), "filtering does not silently select a different tag at the old row");

    writeFile(cachePath, "{}");
    generateScope->setCurrentIndex(0);
    check(generateTable->model()->rowCount() == 2, "switching scope does not reread the cache");
    reload->click();
    check(waitUntil([&]() { return generateTable->model()->rowCount() == 0 && templateTable->model()->rowCount() == 0; }),
          "manual refresh updates all previously opened pickers, including empty results");
    writeFile(cachePath, R"({"a.png":{"p":"new tag"}})");
    generateScope->setCurrentIndex(1);
    generateScope->setCurrentIndex(0);
    check(generateTable->model()->rowCount() == 0, "an empty successful result is cached too");
    reload->click();
    check(waitUntil([&]() { return generateTable->model()->rowCount() == 1 && templateTable->model()->rowCount() == 1; }),
          "manual refresh can reload after an empty cache");
}

void testClosingDuringLoad()
{
    auto *widget = new PromptTemplateLibraryWidget;
    QSemaphore entered, release;
    auto blocker = QtConcurrent::run([&]() { entered.release(); release.acquire(); });
    entered.acquire();
    widget->findChild<QComboBox*>("comboTagScope")->setCurrentIndex(1);
    const QHash<QString, QString> translations{{"pending", "value"}};
    widget->setTranslationMap(&translations);
    QElapsedTimer elapsed;
    elapsed.start();
    delete widget;
    check(elapsed.elapsed() < 1000, "destroying a picker does not wait for queued file I/O");
    release.release();
    blocker.waitForFinished();
    QThreadPool::globalInstance()->waitForDone();
    QCoreApplication::processEvents();
}

void testAutocompleteReplacedDuringBuild()
{
    struct PopupShown : QObject {
        bool latestShown = false;
        bool eventFilter(QObject *object, QEvent *event) override
        {
            if (event->type() == QEvent::Show && object->objectName() == "templateAutocompletePopup") {
                auto *list = qobject_cast<QListWidget *>(object);
                latestShown = list && list->count() == 1 && list->item(0)->text() == "probe_latest";
            }
            return false;
        }
    } observer;
    // Offscreen platforms may deactivate a tool window immediately after showing it.
    qApp->installEventFilter(&observer);
    PromptTemplateLibraryWidget widget;
    widget.show();
    auto *edit = widget.findChild<QPlainTextEdit *>("textGeneratedPositive");
    edit->setFocus();
    QCoreApplication::processEvents();
    QSemaphore entered, release;
    auto blocker = QtConcurrent::run([&]() { entered.release(); release.acquire(); });
    entered.acquire();
    QHash<QString, QString> map{{"probe_old", "old"}};
    widget.setTranslationMap(&map);
    map = {{"probe_latest", "new"}};
    for (int i = 0; i < 100000; ++i) map.insert(QString("fixture_tag_%1").arg(i), "category-value,123");
    QElapsedTimer timer;
    timer.start();
    widget.setTranslationMap(&map);
    const auto submitUs = timer.nsecsElapsed() / 1000;
    edit->setPlainText("probe");
    edit->moveCursor(QTextCursor::End);
    auto popup = [&]() { return widget.findChild<QListWidget *>("templateAutocompletePopup"); };
    check(!popup() || !popup()->isVisible(), "typing is available before the background index is ready");
    auto *loading = widget.findChild<QLabel *>("lblAutocompleteLoading");
    check(loading && !loading->isHidden() && loading->text().contains(QString::number(map.size())),
          "queued autocomplete reports its actual total");
    release.release();
    blocker.waitForFinished();
    timer.restart();
    bool ready = waitUntil([&]() { return observer.latestShown; });
    check(ready, "new index replays the active token without another keypress");
    check(loading && loading->isHidden(), "finished index clears its loading indicator");
    if (ready) qInfo() << "100k autocomplete: submit" << submitUs << "us; suggestions after worker release" << timer.elapsed() << "ms";
    map.clear();
    widget.setTranslationMap(&map);
    check(!popup() || !popup()->isVisible(), "clearing translations hides stale suggestions");
}
}

int main(int argc, char **argv)
{
    qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &message) {
        std::fprintf(stderr, "%s\n", message.toUtf8().constData());
    });
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    // This executable has its own test-only output directory, never the app's config.
    const QString dir = app.applicationDirPath() + "/config";
    const QString cache = dir + "/user_gallery_cache.json";
    const QString library = dir + "/prompt_templates.json";
    if (QFile::exists(cache) || QFile::exists(library)) {
        qCritical() << "Refusing to overwrite pre-existing test fixtures in" << dir;
        return 1;
    }
    if (!QDir().mkpath(dir)) return 1;
    writeFile(cache, R"({"a.png":{"p":"alpha, alpha, beta","np":"blur"}})");
    writeFile(library, "{}");
    QThreadPool::globalInstance()->setMaxThreadCount(1);
    testPickers(cache);
    testAutocompleteReplacedDuringBuild();
    testClosingDuringLoad();
    QFile::remove(cache);
    QFile::remove(library);
    qInfo() << (failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
