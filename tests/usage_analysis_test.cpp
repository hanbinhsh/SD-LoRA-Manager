#include "tools/usageanalysiswidget.h"

#include <QApplication>
#include <QLineEdit>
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
    if (!(outer && inner && all && disk && tags && search)) return 1;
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
    inner->setCurrentWidget(widget.findChild<QWidget *>("tabTopTags"));
    if (tags->rowCount() != 20) return 3;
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
    if (disk->rowCount() != 50 || disk->item(0, 0)->text() != "model_99") return 7;
    widget.hide();
    data.models.clear();
    widget.setAnalysisData(data);
    if (disk->rowCount() != 50) return 8;
    widget.show();
    if (disk->rowCount() || refreshes != 1) return 9;
    outer->setCurrentWidget(widget.findChild<QWidget *>("tabAnalysis"));
    return all->rowCount() == 0 ? 0 : 10;
}
