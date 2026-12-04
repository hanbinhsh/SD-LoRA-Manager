#ifndef DOWNLOADSPAGE_WIDGET_H
#define DOWNLOADSPAGE_WIDGET_H

#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QWidget>

#include "downloadmodels.h"

class QPixmap;
class QPushButton;
class QTableWidgetItem;
class QVBoxLayout;

namespace Ui {
class DownloadsPage;
}

class DownloadsPage : public QWidget
{
    Q_OBJECT

public:
    explicit DownloadsPage(QWidget *parent = nullptr, const QString &metadataCachePath = {});
    ~DownloadsPage() override;

    QPushButton *checkSelectedButton() const;
    QPushButton *checkAllButton() const;
    QPushButton *downloadSelectedButton() const;
    QPushButton *retryButton() const;
    QPushButton *openFolderButton() const;
    QPushButton *clearCompletedButton() const;
    QPushButton *ignoreSelectedButton() const;

    QVBoxLayout *cardsLayout(const QString &category) const;

    QString currentCategory() const;
    QStringList selectedFilePaths() const;
    QStringList filePathsForCategory(const QString &category) const;
    QStringList visibleFilePathsForCategory(const QString &category) const;
    QStringList sortedFilePathsForCategory(const QString &category) const;
    QString cardStatusText(const QString &filePath) const;
    QString cardTargetPath(const QString &filePath) const;
    bool containsCard(const QString &filePath) const;
    QStringList failedUpdateCheckFilePaths() const;
    bool hasRetryableFailures() const;
    void setStatusText(const QString &text);
    void setCacheRestoring(bool restoring);
    void beginCardBatch();
    void endCardBatch();
    void setUpdateCheckButtonsEnabled(bool enabled);
    void updateSelectionSummary();
    void initializeAppearance();
    void applyTheme(); // 主题切换时重新给 West 标签条空白区与下载卡片视口着色
    void addOrUpdateCard(const ModelUpdateInfo &info, const QString &status, bool sourceAvailable);
    void updateCardStatus(const QString &filePath, const QString &status);
    void updateCardProgress(const QString &filePath, int percent, const QString &speedText);
    void updateCardTargetPath(const QString &filePath, const QString &targetPath);
    void setCardPreview(const QString &filePath, const QPixmap &pixmap);
    void setCardPreviewPlaceholder(const QString &filePath, ModelPreviewState state);
    void setCardSelected(const QString &filePath, bool selected);
    void setCurrentTabSelection(bool checked);
    void clearAllCardSelection();
    void toggleCurrentTabSelection();
    void removeCard(const QString &filePath);
    void applyCardSearchFilter();

    void setMetadataScanRunning(bool running);
    void setMetadataScanProgress(int done, int total);
    void setMetadataScanItems(const QVector<MetadataScanItem> &items);
    QStringList checkedMetadataScanFilePaths() const;
    void updateMetadataScanItemStatus(const QString &filePath, const QString &status, const QString &category, const QString &lastSyncedAt = QString(), const QString &lastSyncedSource = QString());
    void setHealthCheckRunning(bool running);
    void setHealthCheckProgress(int done, int total);
    void setHealthIssues(const QVector<MetadataHealthIssue> &issues);

signals:
    void cardSelectionChanged();
    void sourceRequested(const QString &filePath);
    void civitaiRequested(const QString &filePath);
    void downloadRequested(const QString &filePath);
    void ignoreToggled(const QString &filePath);
    void metadataScanRequested();
    void metadataUpdateRequested(const QStringList &filePaths);
    void metadataCivArchiveRequested(const QStringList &filePaths);
    void metadataOpenModelRequested(const QString &filePath);
    void metadataOpenFolderRequested(const QString &filePath);
    void metadataSelectionChanged();
    void healthCheckRequested();
    void healthOpenModelRequested(const QString &filePath);
    void healthOpenFolderRequested(const QString &filePath);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void sortCardsInCategory(const QString &category);
    void placeCardInCategory(const QString &filePath, const QString &category);
    void flushCardUpdates();
    void updateCardActionButtons(const DownloadCardWidgets &card);
    void updateVersionActionButtons();
    bool cardMatchesSearch(const DownloadCardWidgets &card) const;
    void updateSelectionSummary(int selectedCurrent, int currentTotal, int selectedTotal);
    QString currentMetadataCategory() const;
    void ensureMetadataCacheLoaded();
    void saveMetadataResultCache() const;
    void refreshHealthTable();
    void refreshMetadataScanTable();
    void updateMetadataActionButtons();
    void updateMetadataSelectionSummary();
    void setVisibleMetadataChecks(bool checked);
    void updateSelectedMetadataIdentityLabel();
    void applyMetadataTableColumnLayout();
    void applyHealthTableColumnLayout();
    void updateHealthActionButtons();
    void setCurrentMetadataCategoryChecked(bool checked);
    void clearMetadataSelection();
    void copySelectedHealthIssues() const;
    const QString m_metadataResultCachePath;

    Ui::DownloadsPage *ui = nullptr;
    QHash<QString, DownloadCardWidgets> m_cards;
    QVector<MetadataScanItem> m_metadataScanItems;
    QVector<MetadataHealthIssue> m_healthIssues;
    QHash<QString, int> m_duplicateCounts;
    QHash<QString, QTableWidgetItem *> m_metadataNameItems;
    QTimer m_metadataSaveTimer;
    bool m_metadataCacheLoaded = false;
    bool m_cacheRestoring = false;
    int m_cardBatchDepth = 0;
    QSet<QString> m_dirtyCardCategories;
    bool m_updateCheckBusy = false;
    bool m_metadataScanRunning = false;
    bool m_healthCheckRunning = false;
};

#endif // DOWNLOADSPAGE_WIDGET_H
