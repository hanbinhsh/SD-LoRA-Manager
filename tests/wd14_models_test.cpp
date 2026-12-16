#include "tools/wd14batchmodel.h"
#include "tools/wd14historymodel.h"

#include <QCoreApplication>
#include <QFile>
#include <QImage>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QThreadPool>

#define CHECK(condition) do { if (!(condition)) qFatal("Line %d: %s", __LINE__, #condition); } while (false)

namespace {
using Status = Wd14BatchStatus;

void testTags()
{
    const auto scores = wd14ScoresFromJson({
        QJsonObject{{"tag", "z_tag"}, {"confidence", 0.75}},
        QJsonObject{{"tag", "Z_TAG"}, {"confidence", 0.5}},
        QJsonObject{{"tag", "a_(b)"}, {"category", "general"}, {"confidence", 0.25}},
        QJsonObject{{"tag", "excluded_tag"}}, QJsonObject{{"tag", "other"}}, QJsonObject{}});
    CHECK(scores.size() == 5 && scores.at(2).category == "general");
    Wd14RenderSettings settings;
    settings.defaultExclude = "Excluded Tag";
    settings.excludeTags = "skip,\nother";
    settings.additionalTags = "skip, extra_tag, Z Tag";
    settings.escapeBrackets = true;
    settings.includeConfidence = true;
    settings.sortAlphabetically = true;
    const Wd14TagRenderer renderer(settings);
    QStringList rows;
    const auto text = renderer.render(scores, [&](const auto &, const QString &tag) { rows.append(tag); });
    CHECK(rows == QStringList({"a \\(b\\)", "z tag"}));
    CHECK(text == "a \\(b\\) (25.00%), z tag (75.00%), extra tag");
    CHECK(renderer.render(scores) == text);
    CHECK(wd14BatchCaption("p, ", text, ", s", {}) == "p, " + text + ", s");
    CHECK(wd14BatchCaption("p, ", "a_b, new", ", s", "p, A B, old, s") == "p, A B, old, new, s");
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    CHECK(file.open(QIODevice::ReadOnly));
    return file.readAll();
}

void testFiles(const QTemporaryDir &dir)
{
    CHECK(scanWd14BatchFolder({}, true).isEmpty());
    CHECK(QDir(dir.path()).mkdir("nested"));
    for (const QString &name : {"one.png", "two.jpg", "two.png", "nested/three.webp", "test.bmp"}) {
        QFile file(dir.filePath(name));
        CHECK(file.open(QIODevice::WriteOnly));
    }
    CHECK(scanWd14BatchFolder(dir.path(), false).size() == 3);
    QString error;
    const QString existing = dir.filePath("one.txt");
    CHECK(saveWd14Caption(existing, "user", true, error) == Status::Success);
    Wd14BatchModel batch;
    batch.setItems(scanWd14BatchFolder(dir.path(), true));
    CHECK(batch.rowForPath(QDir::toNativeSeparators(dir.filePath("one.png"))) >= 0);
    CHECK(batch.rowCount() == 4 && batch.counts().skipped == 2);
    batch.applyExistingPolicy(true);
    CHECK(batch.counts().skipped == 3 && batch.counts().waiting == 1);
    batch.applyExistingPolicy(false);
    CHECK(batch.counts().skipped == 2 && batch.counts().waiting == 2);
    const auto cancelled = prepareWd14Batch(batch.items(), dir.filePath("cancel"), false, true,
                                            [](int done) { return done < 3; });
    CHECK(cancelled.pending.isEmpty() && batch.counts().waiting == 2);

    const QString manifest = dir.filePath("manifest");
    auto plan = prepareWd14Batch(batch.items(), manifest, true, false);
    CHECK(plan.error.isEmpty() && plan.pending.size() == 1 && plan.skipped.size() == 1);
    CHECK(readFile(manifest) == dir.filePath("nested/three.webp").toUtf8() + '\n');
    batch.applyPlan(plan);
    CHECK(batch.counts().skipped == 3 && batch.counts().waiting == 1);
    CHECK(!prepareWd14Batch(batch.items(), manifest, false, true).error.isEmpty());
    // Simulate a user writing a caption while the model is running.
    const auto target = batch.itemAt(plan.pending.first())->txtPath;
    CHECK(saveWd14Caption(target, "manual", false, error) == Status::Success);
    CHECK(saveWd14Caption(target, "generated", true, error) == Status::Skipped);
    CHECK(error.isEmpty() && readFile(target) == "manual\n");
    CHECK(saveWd14Caption(target, QString::fromUtf8("caf\xc3\xa9"), false, error) == Status::Success);
    CHECK(readFile(target) == "caf\xc3\xa9\n");
    CHECK(readFile(existing) == "user\n");
    CHECK(QDir(dir.filePath("nested")).entryList(QDir::Files | QDir::Hidden).size() == 2);
}

void testBatch(const QTemporaryDir &dir)
{
    Wd14BatchModel batch;
    QVector<Wd14BatchItem> items(10000);
    for (int i = 0; i < items.size(); ++i)
        items[i].imagePath = dir.filePath(QString::number(i) + ".png");
    batch.setItems(std::move(items));
    batch.markRunning();
    CHECK(batch.counts().running == 10000);
    for (int i = 0; i < 9999; ++i) {
        auto item = *batch.itemAt(i);
        CHECK(batch.rowForPath(item.imagePath) == i);
        item.status = i == 1 ? Status::Failed : Status::Success;
        batch.setResult(i, std::move(item));
        CHECK(batch.counts().completed() == i + 1);
        CHECK(batch.counts().remaining() == 9999 - i);
    }
    batch.finishPending(true, {});
    CHECK(batch.counts().stopped == 1 && batch.counts().failed == 1 && batch.counts().canRetry());
    const auto retry = prepareWd14Batch(batch.items(), dir.filePath("retry"), false, true);
    CHECK(retry.pending == QVector<int>({1, 9999}));
    batch.applyPlan(retry);
    CHECK(batch.counts().waiting == 2 && batch.counts().success == 9998);
    batch.finishPending(false, "error");
    CHECK(batch.counts().failed == 2 && batch.itemAt(1)->error == "error");
    batch.clear();
    CHECK(!batch.counts().canRetry() && !batch.counts().completed());
}

void testHistory(const QTemporaryDir &dir)
{
    Wd14HistoryModel history;
    Wd14HistoryEntry a;
    a.id = "a";
    a.imagePath = dir.filePath("sample.png");
    a.createdAt = QDateTime::fromMSecsSinceEpoch(1);
    a.settings.modelDir = "test/model_name";
    a.result.tags.append(Wd14TagScore{"blue_hair"});
    auto b = a;
    b.id = "b";
    b.result.tags.clear();
    b.createdAt = a.createdAt.addSecs(1);
    history.setEntries({a, b});
    CHECK(history.entryAt(0)->id == "b");
    history.setSearchText("BLUE   hair");
    CHECK(history.rowCount() == 1 && history.entryAt(0)->id == "a");
    auto c = b;
    c.id = "c";
    c.finalTags = "Blue hair";
    history.prependEntry(c);
    CHECK(history.rowCount() == 2 && history.entryAt(0)->id == "c");
    history.setNewestFirst(false);
    CHECK(history.entryAt(0)->id == "a");
    history.setSearchText("model name");
    CHECK(history.rowCount() == 3 && history.entryAt(1)->id == "b");
    history.removeIds({"b"});
    history.setSearchText({});
    CHECK(history.rowCount() == 2 && history.entryAt(1)->id == "c");

    const auto drain = [] {
        CHECK(QThreadPool::globalInstance()->waitForDone(5000));
        QCoreApplication::processEvents();
    };
    int notifications = 0;
    QObject::connect(&history, &QAbstractItemModel::dataChanged, [&] { ++notifications; });
    constexpr int role = Wd14HistoryModel::ThumbnailRole;
    CHECK(!history.index(0).data(role).isValid());
    CHECK(!history.index(1).data(role).isValid());
    drain();
    CHECK(notifications == 2);
    CHECK(history.index(0).data(role).isValid() && history.index(0).data(role).value<QImage>().isNull());
    QImage image(200, 100, QImage::Format_RGB32);
    image.fill(Qt::blue);
    CHECK(image.save(a.imagePath));
    history.setEntries({a});
    CHECK(!history.index(0).data(role).isValid());
    history.clear();
    drain();
    CHECK(notifications == 2);
    history.setEntries({a});
    CHECK(!history.index(0).data(role).isValid());
    drain();
    CHECK(history.index(0).data(role).value<QImage>().size() == QSize(72, 72));
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    CHECK(dir.isValid());
    testTags();
    testFiles(dir);
    testBatch(dir);
    testHistory(dir);
    return 0;
}
