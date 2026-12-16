#include "tools/usageanalysiswidget.h"

#include <QApplication>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFile>
#include <QPushButton>
#include <QTemporaryDir>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QScrollArea>
#include <QTableWidget>
#include <QTabWidget>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    UsageAnalysisWidget widget;
    auto *outer = widget.findChild<QTabWidget *>("tabUsage");
    auto *inner = widget.findChild<QTabWidget *>("tabAnalysisTables");
    auto *all = widget.findChild<QTableWidget *>("tableModels");
    auto *disk = widget.findChild<QTableWidget *>("tableLargestModels");
    auto *tags = widget.findChild<QTableWidget *>("tableTopTags");
    auto *search = widget.findChild<QLineEdit *>("editSearchModels");
    auto *used = widget.findChild<QTableWidget *>("tableTopUsed");
    auto *scope = widget.findChild<QComboBox *>("comboSpaceScope");
    auto *space = widget.findChild<QScrollArea *>("scrollSpace");
    auto *loading = widget.findChild<QLabel *>("lblSpaceLoading");
    if (!(outer && inner && all && disk && tags && search && used && scope && space && loading)) return 1;
    widget.resize(900, 540);
    UsageAnalysisData data;
    for (int i = 0; i < 100; ++i) {
        UsageAnalysisModel model;
        model.displayName = QString("model_%1").arg(i);
        model.rootName = i == 7 ? "target" : "other";
        model.modelFileBytes = i + 1;
        model.usageCount = 100 - i;
        data.models.append(model);
        data.positiveTagCounts.insert(model.displayName, i + 1);
    }
    widget.setAnalysisData(data);
    int refreshes = 0;
    QObject::connect(&widget, &UsageAnalysisWidget::requestRefresh, [&]() { ++refreshes; });
    widget.deferRefreshUntilShown();
    widget.deferRefreshUntilShown();
    widget.show();
    if (refreshes != 1 || all->rowCount() || tags->rowCount() || disk->rowCount()) return 2;
    auto *share = qobject_cast<QProgressBar *>(used->cellWidget(0, 3));
    // The top model has 100 of 5050 uses, not 100% of the library.
    if (!share || share->value() != 20 || used->rowCount() != 20) return 11;
    inner->setCurrentWidget(widget.findChild<QWidget *>("tabTopTags"));
    if (tags->rowCount() != 20) return 3;
    // Verify the actual retained set, independently of the current header sort.
    for (int row = 0; row < tags->rowCount(); ++row)
        if (tags->item(row, 1)->data(Qt::UserRole).toInt() < 81) return 17;
    inner->setCurrentWidget(widget.findChild<QWidget *>("tabAllModels"));
    if (all->rowCount() != 100) return 4;
    search->setText("TARGET");
    all->sortItems(3, Qt::AscendingOrder);
    int visible = 0;
    for (int row = 0; row < all->rowCount(); ++row) {
        if (all->isRowHidden(row)) continue;
        ++visible;
        if (all->item(row, 0)->text() != "model_7") return 5;
    }
    if (visible != 1 || disk->rowCount()) return 6;
    outer->setCurrentWidget(widget.findChild<QWidget *>("tabDiskSpace"));
    if (disk->rowCount() != 50 || disk->item(0, 0)->text() != "model_99"
        || disk->item(49, 0)->text() != "model_50") return 7;
    widget.setAnalysisLoadingText("waiting");
    QApplication::processEvents();
    space->ensureWidgetVisible(disk);
    if (!loading->isVisible() || disk->rowCount() != 50 || disk->viewport()->height() < disk->rowHeight(0) * 3) return 12;
    scope->setCurrentIndex(scope->findData(1));
    if (disk->rowCount() != 0) return 13;
    data.models[7].sidecarBytes = 999;
    widget.setAnalysisData(data);
    if (!loading->isHidden() || disk->rowCount() != 1 || disk->item(0, 0)->text() != "model_7") return 14;
    scope->setCurrentIndex(scope->findData(0));
    if (disk->rowCount() != 50 || disk->item(0, 0)->text() != "model_99") return 15;
    widget.hide();
    data.models.clear();
    widget.setAnalysisData(data);
    if (disk->rowCount() != 50) return 8;
    widget.show();
    if (disk->rowCount() || refreshes != 1) return 9;
    outer->setCurrentWidget(widget.findChild<QWidget *>("tabAnalysis"));
    if (all->rowCount() != 0) return 10;
    inner->setCurrentWidget(widget.findChild<QWidget *>("tabTopTags"));
    if (tags->rowCount() != 20) return 16; // Gallery-only library.

    QTemporaryDir dir;
    if (!dir.isValid()) return 18;
    for (const QString &name : {"workflow.json", "orphan.json", "kept.bin", "kept.bin.metadata.json"}) {
        QFile file(dir.filePath(name));
        if (!file.open(QIODevice::WriteOnly)) return 19;
        file.write(name == "workflow.json" ? R"({"nodes":[]})" : R"({"id":1,"modelId":2})");
    }
    data.loraRootPaths = {dir.path()};
    for (int i = 0; i < 4; ++i) {
        UsageAnalysisModel m;
        m.sha256 = QString(i < 2 ? 16 : 64, 'a');
        m.filePath = dir.filePath(QString::number(i));
        data.models.append(m);
    }
    widget.setAnalysisData(data);
    auto *scan = widget.findChild<QPushButton *>("btnScanCleanup");
    auto *result = widget.findChild<QTableWidget *>("tableSpaceCleanup");
    scan->click();
    QElapsedTimer timer;
    timer.start();
    while (!scan->isEnabled() && timer.elapsed() < 5000)
        QApplication::processEvents(QEventLoop::AllEvents, 10);
    if (!scan->isEnabled() || result->rowCount() != 3) return 20;
    int orphans = 0;
    for (int r = 0; r < result->rowCount(); ++r) {
        const auto *item = result->item(r, 0);
        if (item->data(Qt::UserRole + 1).toBool()) continue;
        if (item->data(Qt::UserRole).toString() != dir.filePath("orphan.json")) return 21;
        ++orphans;
    }
    return orphans == 1 ? 0 : 22;
}
