#include "settingspage.h"
#include "ui_settingspage.h"
#include "styleconstants.h"
#include "utils/applanguage.h"
#include "utils/modelbrowserurl.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QPalette>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScopeGuard>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QSet>
#include <QTabWidget>
#include <QWidget>

namespace {
constexpr bool kThemeSettingsEnabled = true;
}

SettingsState SettingsState::fromJson(const QJsonObject &root,
                                        const QString &defaultFilterTags,
                                        const QString &defaultGalleryNsfwRules)
{
    SettingsState state;
    state.uiLanguage = AppLanguage::normalized(root["ui_language"].toString());
    state.uiScale = root["ui_scale"].toDouble(1.0);
    state.imageViewerNewWindow = root["image_viewer_new_window"].toBool(false);
    state.filterNSFW = root["nsfw_filter"].toBool(false);
    state.nsfwMode = root["nsfw_mode"].toInt(1);
    state.nsfwLevel = root["nsfw_level_threshold"].toInt(1);
    state.filterGalleryNSFW = root["gallery_nsfw_filter"].toBool(false);
    state.galleryNsfwMode = root["gallery_nsfw_mode"].toInt(1);
    state.galleryRuleMatch = root["gallery_rule_match"].toInt(2);
    if (state.galleryRuleMatch < 0 || state.galleryRuleMatch > 2) state.galleryRuleMatch = 2;
    state.galleryNsfwRulesText = root.contains("gallery_nsfw_rules")
        ? root["gallery_nsfw_rules"].toString()
        : defaultGalleryNsfwRules;
    state.loraRecursive = root["lora_recursive"].toBool(false);
    state.galleryRecursive = root["gallery_recursive"].toBool(false);
    state.blurRadius = root["blur_radius"].toInt(30);
    state.downscaleBlur = root["blur_downscale_enabled"].toBool(true);
    state.blurProcessWidth = root["blur_process_width"].toInt(500);
    state.renderThreadCount = root["render_thread_count"].toInt(4);
    state.restoreTreeState = root["restore_tree_state"].toBool(true);
    state.restoreFilterSortState = root["restore_filter_sort_state"].toBool(true);
    state.splitOnNewline = root["split_on_newline"].toBool(true);
    state.filterTagsText = root["filter_tags_string"].toString(defaultFilterTags);
    state.showEmptyCollections = root["show_empty_collections"].toBool(false);
    state.collectionFolderTopLevel = root["collection_folder_top_level"].toBool(false);
    state.collectionFolderSecondLevel = root["collection_folder_second_level"].toBool(false);
    state.modelListFolderGrouping = root["model_list_folder_grouping"].toBool(false);
    state.useCustomUserAgent = root["use_custom_ua"].toBool(false);
    state.customUserAgent = root["custom_user_agent"].toString();
    state.civitaiApiKey = root["civitai_api_key"].toString();
    state.civitaiBrowserHost = ModelBrowser::normalizedCivitaiHost(root["civitai_browser_host"].toString());
    state.useCivitaiName = root["use_civitai_name"].toBool(false);
    state.suppressLocalWarnings = root["suppress_local_model_warnings"].toBool(false);
    state.userGalleryMatchMode = root["user_gallery_match_mode"].toInt(0);
    state.comfyModelNameFallback = root["comfy_model_name_fallback"].toBool(true);
    state.recalculateKnownMetadataHash = root["recalculate_known_metadata_hash"].toBool(false);
    state.tryCivArchiveOnMetadataFail = root["try_civarchive_on_metadata_fail"].toBool(true);
    state.confirmCloseWhileLauncherRunning = root["confirm_close_launcher_running"].toBool(true);
    state.modelUpdateDownloadPolicy = root["model_update_download_policy"].toInt(0);
    state.autoCheckUpdatesOnStartup = root["auto_check_update_on_startup"].toBool(true);
    state.themeId = kThemeSettingsEnabled ? root["theme_id"].toString("steam_dark") : QStringLiteral("steam_dark");
    state.customThemePath = kThemeSettingsEnabled ? root["custom_theme_path"].toString() : QString();
    state.normalize();
    return state;
}

void SettingsState::writeToJson(QJsonObject &root) const
{
    SettingsState normalized = *this;
    normalized.normalize();

    root["ui_scale"] = normalized.uiScale;
    root["image_viewer_new_window"] = normalized.imageViewerNewWindow;
    root["ui_language"] = normalized.uiLanguage;
    root["lora_recursive"] = normalized.loraRecursive;
    root["gallery_recursive"] = normalized.galleryRecursive;
    root["blur_radius"] = normalized.blurRadius;
    root["blur_downscale_enabled"] = normalized.downscaleBlur;
    root["blur_process_width"] = normalized.blurProcessWidth;
    root["nsfw_filter"] = normalized.filterNSFW;
    root["nsfw_mode"] = normalized.nsfwMode;
    root["nsfw_level_threshold"] = normalized.nsfwLevel;
    root["gallery_nsfw_filter"] = normalized.filterGalleryNSFW;
    root["gallery_nsfw_mode"] = normalized.galleryNsfwMode;
    root["gallery_rule_match"] = normalized.galleryRuleMatch;
    root["gallery_nsfw_rules"] = normalized.galleryNsfwRulesText;
    root["render_thread_count"] = normalized.renderThreadCount;
    root["restore_tree_state"] = normalized.restoreTreeState;
    root["restore_filter_sort_state"] = normalized.restoreFilterSortState;
    root["split_on_newline"] = normalized.splitOnNewline;
    root["filter_tags_string"] = normalized.filterTagsText;
    root["show_empty_collections"] = normalized.showEmptyCollections;
    root["collection_folder_top_level"] = normalized.collectionFolderTopLevel;
    root["collection_folder_second_level"] = normalized.collectionFolderSecondLevel;
    root["model_list_folder_grouping"] = normalized.modelListFolderGrouping;
    root["use_custom_ua"] = normalized.useCustomUserAgent;
    root["custom_user_agent"] = normalized.customUserAgent;
    root["civitai_api_key"] = normalized.civitaiApiKey;
    root["civitai_browser_host"] = normalized.civitaiBrowserHost;
    root["use_civitai_name"] = normalized.useCivitaiName;
    root["suppress_local_model_warnings"] = normalized.suppressLocalWarnings;
    root["user_gallery_match_mode"] = normalized.userGalleryMatchMode;
    root["comfy_model_name_fallback"] = normalized.comfyModelNameFallback;
    root["recalculate_known_metadata_hash"] = normalized.recalculateKnownMetadataHash;
    root["try_civarchive_on_metadata_fail"] = normalized.tryCivArchiveOnMetadataFail;
    root["confirm_close_launcher_running"] = normalized.confirmCloseWhileLauncherRunning;
    root["model_update_download_policy"] = normalized.modelUpdateDownloadPolicy;
    root["auto_check_update_on_startup"] = normalized.autoCheckUpdatesOnStartup;
    root["theme_id"] = normalized.themeId;
    root["custom_theme_path"] = normalized.customThemePath;
}

void SettingsState::normalize()
{
    uiLanguage = AppLanguage::normalized(uiLanguage);
    civitaiBrowserHost = ModelBrowser::normalizedCivitaiHost(civitaiBrowserHost);
    if (blurRadius < 0) blurRadius = 0;
    if (blurRadius > 100) blurRadius = 100;
    if (renderThreadCount < 1) renderThreadCount = 4;
    if (modelUpdateDownloadPolicy < 0 || modelUpdateDownloadPolicy > 2) modelUpdateDownloadPolicy = 0;
    if (userGalleryMatchMode < 0 || userGalleryMatchMode > 2) userGalleryMatchMode = 0;
    if (collectionFolderTopLevel && collectionFolderSecondLevel) collectionFolderSecondLevel = false;
    if (!kThemeSettingsEnabled) {
        themeId = QStringLiteral("steam_dark");
        customThemePath.clear();
        return;
    }

    // 有效主题 = 注册表已知 id（内置 + 用户）或 custom_qss；否则回退默认。
    themeId = themeId.trimmed();
    if (themeId != QStringLiteral("custom_qss") && !AppStyle::themeExists(themeId))
        themeId = QStringLiteral("steam_dark");
    customThemePath = customThemePath.trimmed();
}

QStringList SettingsState::filterTags() const
{
    QStringList tags = filterTagsText.split(',', Qt::SkipEmptyParts);
    for (QString &tag : tags) tag = tag.trimmed();
    return tags;
}

QStringList SettingsState::galleryNsfwRules() const
{
    QStringList rules;
    QString current;
    int braceDepth = 0;
    int parenDepth = 0;
    bool escaped = false;
    auto flushCurrent = [&]() {
        const QString clean = current.trimmed();
        current.clear();
        if (clean.isEmpty()) return;
        for (const QString &existing : std::as_const(rules)) {
            if (existing.compare(clean, Qt::CaseInsensitive) == 0) return;
        }
        rules.append(clean);
    };
    for (const QChar ch : galleryNsfwRulesText) {
        if (escaped) {
            current.append(ch);
            escaped = false;
            continue;
        }
        if (ch == QLatin1Char('\\')) {
            current.append(ch);
            escaped = true;
            continue;
        }
        if (ch == QLatin1Char('{')) ++braceDepth;
        else if (ch == QLatin1Char('}') && braceDepth > 0) --braceDepth;
        else if (ch == QLatin1Char('(')) ++parenDepth;
        else if (ch == QLatin1Char(')') && parenDepth > 0) --parenDepth;
        const bool isLineBreak = (ch == QLatin1Char('\n') || ch == QLatin1Char('\r'));
        const bool isSeparator = isLineBreak ||
            (braceDepth == 0 && parenDepth == 0 &&
             (ch == QLatin1Char(',') || ch == QChar(0xFF0C) || ch == QLatin1Char(';') || ch == QChar(0xFF1B)));
        if (isSeparator) {
            if (isLineBreak) {
                braceDepth = 0;
                parenDepth = 0;
            }
            flushCurrent();
        } else {
            current.append(ch);
        }
    }
    flushCurrent();
    return rules;
}

SettingsPage::SettingsPage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::SettingsPage)
{
    ui->setupUi(this);
    ui->comboUiLanguage->setItemData(0, "zh_CN");
    ui->comboUiLanguage->setItemData(1, "en_US");
    connect(ui->comboImageViewerOpenMode, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsPage::emitStateChanged);
    ui->comboCivitaiBrowserHost->setItemData(0, "civitai.red");
    ui->comboCivitaiBrowserHost->setItemData(1, "civitai.com");
    connect(ui->comboCivitaiBrowserHost, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsPage::emitStateChanged);
    connect(ui->comboUiLanguage, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsPage::emitStateChanged);

    // 最外层 tab 移到侧边，与工具箱/启动器一致。
    ui->tabSettings->setTabPosition(QTabWidget::West);
    ui->tabSettings->setAutoFillBackground(true);
    applyTheme();

    initThemeComboData();
    if (ui->groupTheme) ui->groupTheme->setVisible(kThemeSettingsEnabled);

    if (ui->btnBrowseLora) connect(ui->btnBrowseLora, &QPushButton::clicked, this, &SettingsPage::loraPathsEditRequested);
    if (ui->btnBrowseGallery) connect(ui->btnBrowseGallery, &QPushButton::clicked, this, &SettingsPage::galleryPathsEditRequested);
    if (ui->btnBrowseTrans) connect(ui->btnBrowseTrans, &QPushButton::clicked, this, &SettingsPage::translationPathsEditRequested);
    if (ui->btnDownloadAiTagTranslate) connect(ui->btnDownloadAiTagTranslate, &QPushButton::clicked,
                                               this, &SettingsPage::downloadAiTagTranslateRequested);
    if (ui->btnClearGalleryCache) connect(ui->btnClearGalleryCache, &QPushButton::clicked, this, &SettingsPage::clearGalleryCacheRequested);

    if (ui->chkRecursiveLora) connect(ui->chkRecursiveLora, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->chkRecursiveGallery) connect(ui->chkRecursiveGallery, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->sliderBlur) {
        connect(ui->sliderBlur, &QSlider::valueChanged, this, [this](int value) {
            if (m_updating) return;
            setBlurValue(value);
            emit blurChanged(value, false);
        });
        connect(ui->sliderBlur, &QSlider::sliderReleased, this, [this]() {
            if (ui->sliderBlur) emit blurChanged(ui->sliderBlur->value(), true);
        });
    }
    if (ui->chkDownscaleBlur) connect(ui->chkDownscaleBlur, &QCheckBox::toggled, this, [this]() {
        updateDependentControls();
        emitStateChanged();
    });
    if (ui->spinBlurWidth) connect(ui->spinBlurWidth, QOverload<int>::of(&QSpinBox::valueChanged), this, &SettingsPage::emitStateChanged);
    if (ui->chkFilterNSFW) connect(ui->chkFilterNSFW, &QCheckBox::toggled, this, [this]() {
        updateDependentControls();
        emitStateChanged();
    });
    if (ui->radioNSFW_Hide) connect(ui->radioNSFW_Hide, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked) emitStateChanged();
    });
    if (ui->radioNSFW_Blur) connect(ui->radioNSFW_Blur, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked) emitStateChanged();
    });
    if (ui->spinNSFWLevel) connect(ui->spinNSFWLevel, QOverload<int>::of(&QSpinBox::valueChanged), this, &SettingsPage::emitStateChanged);
    if (ui->chkFilterGalleryNSFW) connect(ui->chkFilterGalleryNSFW, &QCheckBox::toggled, this, [this]() {
        updateDependentControls();
        emitStateChanged();
    });
    if (ui->radioGalleryNSFW_Hide) connect(ui->radioGalleryNSFW_Hide, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked) emitStateChanged();
    });
    if (ui->radioGalleryNSFW_Blur) connect(ui->radioGalleryNSFW_Blur, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked) emitStateChanged();
    });
    connect(ui->comboGalleryRuleMatch, &QComboBox::currentIndexChanged, this, &SettingsPage::emitStateChanged);
    if (ui->editGalleryNSFWRules) connect(ui->editGalleryNSFWRules, &QLineEdit::editingFinished, this, &SettingsPage::emitStateChanged);
    if (ui->btnResetGalleryNSFWRules) connect(ui->btnResetGalleryNSFWRules, &QPushButton::clicked, this, &SettingsPage::resetGalleryNsfwRulesRequested);
    if (ui->spinRenderThreads) connect(ui->spinRenderThreads, QOverload<int>::of(&QSpinBox::valueChanged), this, &SettingsPage::emitStateChanged);
    if (ui->chkRestoreTreeState) connect(ui->chkRestoreTreeState, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->chkRestoreFilterSortState) connect(ui->chkRestoreFilterSortState, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->chkSplitOnNewline) connect(ui->chkSplitOnNewline, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->editFilterTags) connect(ui->editFilterTags, &QLineEdit::editingFinished, this, &SettingsPage::emitStateChanged);
    if (ui->btnResetFilterTags) connect(ui->btnResetFilterTags, &QPushButton::clicked, this, &SettingsPage::resetFilterTagsRequested);
    if (ui->chkShowEmptyCollections) connect(ui->chkShowEmptyCollections, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->chkCollectionFolderTopLevel) connect(ui->chkCollectionFolderTopLevel, &QCheckBox::toggled, this, [this](bool checked) {
        if (checked && ui->chkCollectionFolderSecondLevel) {
            QSignalBlocker blocker(ui->chkCollectionFolderSecondLevel);
            ui->chkCollectionFolderSecondLevel->setChecked(false);
        }
        emitStateChanged();
    });
    if (ui->chkCollectionFolderSecondLevel) connect(ui->chkCollectionFolderSecondLevel, &QCheckBox::toggled, this, [this](bool checked) {
        if (checked && ui->chkCollectionFolderTopLevel) {
            QSignalBlocker blocker(ui->chkCollectionFolderTopLevel);
            ui->chkCollectionFolderTopLevel->setChecked(false);
        }
        emitStateChanged();
    });
    if (ui->chkModelListFolderGrouping) connect(ui->chkModelListFolderGrouping, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->chkUseCustomUserAgent) connect(ui->chkUseCustomUserAgent, &QCheckBox::toggled, this, [this](bool checked) {
        updateDependentControls();
        if (checked && ui->editUserAgent && ui->editUserAgent->text().trimmed().isEmpty()) {
            emit randomUserAgentRequested();
            return;
        }
        emitStateChanged();
    });
    if (ui->editUserAgent) connect(ui->editUserAgent, &QLineEdit::editingFinished, this, &SettingsPage::emitStateChanged);
    if (ui->btnResetUA) connect(ui->btnResetUA, &QPushButton::clicked, this, &SettingsPage::randomUserAgentRequested);
    if (ui->chkUseCivitaiName) connect(ui->chkUseCivitaiName, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->chkSuppressLocalWarnings) connect(ui->chkSuppressLocalWarnings, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->chkAutoCheckUpdatesOnStartup) connect(ui->chkAutoCheckUpdatesOnStartup, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->chkRecalculateKnownMetadataHash) connect(ui->chkRecalculateKnownMetadataHash, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->chkTryCivArchiveOnMetadataFail) connect(ui->chkTryCivArchiveOnMetadataFail, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->chkConfirmCloseLauncherRunning) connect(ui->chkConfirmCloseLauncherRunning, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->editCivitaiApiKey) connect(ui->editCivitaiApiKey, &QLineEdit::editingFinished, this, [this]() {
        setCivitaiApiStatus(ui->editCivitaiApiKey && ui->editCivitaiApiKey->text().trimmed().isEmpty() ? AppText::tr("API Key 未配置") : AppText::tr("API Key 未测试"));
        emitStateChanged();
    });
    if (ui->btnToggleCivitaiApiKey) connect(ui->btnToggleCivitaiApiKey, &QPushButton::clicked, this, [this]() {
        if (!ui->editCivitaiApiKey || !ui->btnToggleCivitaiApiKey) return;
        const bool showing = ui->editCivitaiApiKey->echoMode() == QLineEdit::Normal;
        ui->editCivitaiApiKey->setEchoMode(showing ? QLineEdit::Password : QLineEdit::Normal);
        ui->btnToggleCivitaiApiKey->setText(showing ? AppText::tr("显示") : AppText::tr("隐藏"));
    });
    if (ui->btnTestCivitaiApiKey) connect(ui->btnTestCivitaiApiKey, &QPushButton::clicked, this, [this]() {
        emit testCivitaiApiKeyRequested(state().civitaiApiKey);
    });
    if (ui->comboModelUpdateDownloadPolicy) connect(ui->comboModelUpdateDownloadPolicy, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SettingsPage::emitStateChanged);
    if (ui->comboUserGalleryMatchMode) connect(ui->comboUserGalleryMatchMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SettingsPage::emitStateChanged);
    if (ui->chkComfyModelNameFallback) connect(ui->chkComfyModelNameFallback, &QCheckBox::toggled, this, &SettingsPage::emitStateChanged);
    if (ui->spinUiScale) connect(ui->spinUiScale, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &SettingsPage::emitStateChanged);
    if (ui->comboTheme) connect(ui->comboTheme, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {
        updateDependentControls();
        emitStateChanged();
    });
    if (ui->editCustomThemePath) connect(ui->editCustomThemePath, &QLineEdit::editingFinished, this, &SettingsPage::emitStateChanged);
    if (ui->btnBrowseCustomTheme) connect(ui->btnBrowseCustomTheme, &QPushButton::clicked, this, [this]() {
        const QString startDir = ui->editCustomThemePath && !ui->editCustomThemePath->text().trimmed().isEmpty()
            ? QFileInfo(ui->editCustomThemePath->text().trimmed()).absolutePath()
            : QString();
        const QString path = QFileDialog::getOpenFileName(this, tr("选择 QSS 主题文件"), startDir, tr("QSS Files (*.qss);;All Files (*.*)"));
        if (path.isEmpty()) return;
        if (ui->comboTheme) {
            const int customIndex = themeIndexForId("custom_qss");
            if (customIndex >= 0) ui->comboTheme->setCurrentIndex(customIndex);
        }
        if (ui->editCustomThemePath) ui->editCustomThemePath->setText(QFileInfo(path).absoluteFilePath());
        emitStateChanged();
    });
    if (ui->btnReloadTheme) connect(ui->btnReloadTheme, &QPushButton::clicked, this, &SettingsPage::emitStateChanged);
    if (ui->btnEditTheme) connect(ui->btnEditTheme, &QPushButton::clicked, this, [this]() {
        // custom_qss 不是调色板主题，编辑器以 steam_dark 为起点。
        QString base = currentThemeId();
        if (base == QStringLiteral("custom_qss")) base = QStringLiteral("steam_dark");
        emit editThemeRequested(base);
    });
    if (ui->btnDeleteTheme) connect(ui->btnDeleteTheme, &QPushButton::clicked, this, [this]() {
        emit deleteThemeRequested(currentThemeId());
    });
    updateDependentControls();
}

SettingsPage::~SettingsPage()
{
    delete ui;
}

SettingsState SettingsPage::state() const
{
    SettingsState s;
    s.loraRecursive = ui->chkRecursiveLora && ui->chkRecursiveLora->isChecked();
    s.galleryRecursive = ui->chkRecursiveGallery && ui->chkRecursiveGallery->isChecked();
    s.blurRadius = ui->sliderBlur ? ui->sliderBlur->value() : 30;
    s.downscaleBlur = !ui->chkDownscaleBlur || ui->chkDownscaleBlur->isChecked();
    s.blurProcessWidth = ui->spinBlurWidth ? ui->spinBlurWidth->value() : 500;
    s.filterNSFW = ui->chkFilterNSFW && ui->chkFilterNSFW->isChecked();
    s.nsfwMode = (ui->radioNSFW_Hide && ui->radioNSFW_Hide->isChecked()) ? 0 : 1;
    s.nsfwLevel = ui->spinNSFWLevel ? ui->spinNSFWLevel->value() : 1;
    s.filterGalleryNSFW = ui->chkFilterGalleryNSFW && ui->chkFilterGalleryNSFW->isChecked();
    s.galleryNsfwMode = (ui->radioGalleryNSFW_Hide && ui->radioGalleryNSFW_Hide->isChecked()) ? 0 : 1;
    s.galleryRuleMatch = ui->comboGalleryRuleMatch->currentIndex();
    s.galleryNsfwRulesText = ui->editGalleryNSFWRules ? ui->editGalleryNSFWRules->text() : QString();
    s.renderThreadCount = ui->spinRenderThreads ? ui->spinRenderThreads->value() : 4;
    s.restoreTreeState = !ui->chkRestoreTreeState || ui->chkRestoreTreeState->isChecked();
    s.restoreFilterSortState = !ui->chkRestoreFilterSortState || ui->chkRestoreFilterSortState->isChecked();
    s.splitOnNewline = !ui->chkSplitOnNewline || ui->chkSplitOnNewline->isChecked();
    s.filterTagsText = ui->editFilterTags ? ui->editFilterTags->text() : QString();
    s.showEmptyCollections = ui->chkShowEmptyCollections && ui->chkShowEmptyCollections->isChecked();
    s.collectionFolderTopLevel = ui->chkCollectionFolderTopLevel && ui->chkCollectionFolderTopLevel->isChecked();
    s.collectionFolderSecondLevel = ui->chkCollectionFolderSecondLevel && ui->chkCollectionFolderSecondLevel->isChecked();
    s.modelListFolderGrouping = ui->chkModelListFolderGrouping && ui->chkModelListFolderGrouping->isChecked();
    s.useCustomUserAgent = ui->chkUseCustomUserAgent && ui->chkUseCustomUserAgent->isChecked();
    s.customUserAgent = ui->editUserAgent ? ui->editUserAgent->text().trimmed() : QString();
    s.civitaiApiKey = ui->editCivitaiApiKey ? ui->editCivitaiApiKey->text().trimmed() : QString();
    s.civitaiBrowserHost = ui->comboCivitaiBrowserHost->currentData().toString();
    s.modelUpdateDownloadPolicy = ui->comboModelUpdateDownloadPolicy ? ui->comboModelUpdateDownloadPolicy->currentIndex() : 0;
    s.autoCheckUpdatesOnStartup = !ui->chkAutoCheckUpdatesOnStartup || ui->chkAutoCheckUpdatesOnStartup->isChecked();
    s.useCivitaiName = ui->chkUseCivitaiName && ui->chkUseCivitaiName->isChecked();
    s.suppressLocalWarnings = ui->chkSuppressLocalWarnings && ui->chkSuppressLocalWarnings->isChecked();
    s.userGalleryMatchMode = ui->comboUserGalleryMatchMode ? ui->comboUserGalleryMatchMode->currentIndex() : 0;
    s.comfyModelNameFallback = !ui->chkComfyModelNameFallback || ui->chkComfyModelNameFallback->isChecked();
    s.recalculateKnownMetadataHash = ui->chkRecalculateKnownMetadataHash && ui->chkRecalculateKnownMetadataHash->isChecked();
    s.tryCivArchiveOnMetadataFail = !ui->chkTryCivArchiveOnMetadataFail || ui->chkTryCivArchiveOnMetadataFail->isChecked();
    s.confirmCloseWhileLauncherRunning = !ui->chkConfirmCloseLauncherRunning || ui->chkConfirmCloseLauncherRunning->isChecked();
    s.uiScale = ui->spinUiScale ? ui->spinUiScale->value() : 1.0;
    s.imageViewerNewWindow = ui->comboImageViewerOpenMode->currentIndex() == 1;
    s.uiLanguage = ui->comboUiLanguage->currentData().toString();
    s.themeId = currentThemeId();
    s.customThemePath = ui->editCustomThemePath ? ui->editCustomThemePath->text().trimmed() : QString();
    return s;
}

void SettingsPage::setState(const SettingsState &state)
{
    m_updating = true;
    const auto guard = qScopeGuard([this]() {
        m_updating = false;
        updateDependentControls();
    });

    if (ui->chkRecursiveLora) ui->chkRecursiveLora->setChecked(state.loraRecursive);
    ui->comboUiLanguage->setCurrentIndex(qMax(0, ui->comboUiLanguage->findData(AppLanguage::normalized(state.uiLanguage))));
    ui->comboImageViewerOpenMode->setCurrentIndex(state.imageViewerNewWindow ? 1 : 0);
    ui->comboCivitaiBrowserHost->setCurrentIndex(qMax(0, ui->comboCivitaiBrowserHost->findData(ModelBrowser::normalizedCivitaiHost(state.civitaiBrowserHost))));
    if (ui->chkRecursiveGallery) ui->chkRecursiveGallery->setChecked(state.galleryRecursive);
    if (ui->sliderBlur) ui->sliderBlur->setValue(state.blurRadius);
    setBlurValue(state.blurRadius);
    if (ui->chkDownscaleBlur) ui->chkDownscaleBlur->setChecked(state.downscaleBlur);
    if (ui->spinBlurWidth) ui->spinBlurWidth->setValue(state.blurProcessWidth);
    if (ui->chkFilterNSFW) ui->chkFilterNSFW->setChecked(state.filterNSFW);
    if (ui->radioNSFW_Hide) ui->radioNSFW_Hide->setChecked(state.nsfwMode == 0);
    if (ui->radioNSFW_Blur) ui->radioNSFW_Blur->setChecked(state.nsfwMode != 0);
    if (ui->spinNSFWLevel) ui->spinNSFWLevel->setValue(state.nsfwLevel);
    if (ui->chkFilterGalleryNSFW) ui->chkFilterGalleryNSFW->setChecked(state.filterGalleryNSFW);
    if (ui->radioGalleryNSFW_Hide) ui->radioGalleryNSFW_Hide->setChecked(state.galleryNsfwMode == 0);
    if (ui->radioGalleryNSFW_Blur) ui->radioGalleryNSFW_Blur->setChecked(state.galleryNsfwMode != 0);
    ui->comboGalleryRuleMatch->setCurrentIndex(state.galleryRuleMatch);
    if (ui->editGalleryNSFWRules) ui->editGalleryNSFWRules->setText(state.galleryNsfwRulesText);
    if (ui->spinRenderThreads) ui->spinRenderThreads->setValue(state.renderThreadCount);
    if (ui->chkRestoreTreeState) ui->chkRestoreTreeState->setChecked(state.restoreTreeState);
    if (ui->chkRestoreFilterSortState) ui->chkRestoreFilterSortState->setChecked(state.restoreFilterSortState);
    if (ui->chkSplitOnNewline) ui->chkSplitOnNewline->setChecked(state.splitOnNewline);
    if (ui->editFilterTags) ui->editFilterTags->setText(state.filterTagsText);
    if (ui->chkShowEmptyCollections) ui->chkShowEmptyCollections->setChecked(state.showEmptyCollections);
    if (ui->chkCollectionFolderTopLevel) ui->chkCollectionFolderTopLevel->setChecked(state.collectionFolderTopLevel);
    if (ui->chkCollectionFolderSecondLevel) ui->chkCollectionFolderSecondLevel->setChecked(state.collectionFolderSecondLevel);
    if (ui->chkModelListFolderGrouping) ui->chkModelListFolderGrouping->setChecked(state.modelListFolderGrouping);
    if (ui->chkUseCustomUserAgent) ui->chkUseCustomUserAgent->setChecked(state.useCustomUserAgent);
    if (ui->editUserAgent) ui->editUserAgent->setText(state.customUserAgent);
    if (ui->editCivitaiApiKey) ui->editCivitaiApiKey->setText(state.civitaiApiKey);
    if (ui->comboModelUpdateDownloadPolicy) ui->comboModelUpdateDownloadPolicy->setCurrentIndex(qBound(0, state.modelUpdateDownloadPolicy, 2));
    if (ui->chkAutoCheckUpdatesOnStartup) ui->chkAutoCheckUpdatesOnStartup->setChecked(state.autoCheckUpdatesOnStartup);
    if (ui->chkUseCivitaiName) ui->chkUseCivitaiName->setChecked(state.useCivitaiName);
    if (ui->chkSuppressLocalWarnings) ui->chkSuppressLocalWarnings->setChecked(state.suppressLocalWarnings);
    if (ui->comboUserGalleryMatchMode) ui->comboUserGalleryMatchMode->setCurrentIndex(qBound(0, state.userGalleryMatchMode, 2));
    if (ui->chkComfyModelNameFallback) ui->chkComfyModelNameFallback->setChecked(state.comfyModelNameFallback);
    if (ui->chkRecalculateKnownMetadataHash) ui->chkRecalculateKnownMetadataHash->setChecked(state.recalculateKnownMetadataHash);
    if (ui->chkTryCivArchiveOnMetadataFail) ui->chkTryCivArchiveOnMetadataFail->setChecked(state.tryCivArchiveOnMetadataFail);
    if (ui->chkConfirmCloseLauncherRunning) ui->chkConfirmCloseLauncherRunning->setChecked(state.confirmCloseWhileLauncherRunning);
    if (ui->spinUiScale) ui->spinUiScale->setValue(state.uiScale);
    if (ui->comboTheme) {
        const int themeIndex = themeIndexForId(state.themeId);
        ui->comboTheme->setCurrentIndex(themeIndex >= 0 ? themeIndex : 0);
    }
    if (ui->editCustomThemePath) ui->editCustomThemePath->setText(state.customThemePath);
}

void SettingsPage::setPathSummaries(const QString &lora, const QString &gallery, const QString &translation)
{
    if (ui->editLoraPath) ui->editLoraPath->setText(lora);
    if (ui->editGalleryPath) ui->editGalleryPath->setText(gallery);
    if (ui->editTransPath) ui->editTransPath->setText(translation);
}

void SettingsPage::setCivitaiApiStatus(const QString &text)
{
    if (ui->lblCivitaiApiStatus) ui->lblCivitaiApiStatus->setText(AppText::display(text));
}

void SettingsPage::setCivitaiApiTesting(bool testing)
{
    if (ui->btnTestCivitaiApiKey) ui->btnTestCivitaiApiKey->setEnabled(!testing);
}

void SettingsPage::setAiTagTranslateDownloadState(bool downloading, const QString &status)
{
    if (ui->btnDownloadAiTagTranslate) ui->btnDownloadAiTagTranslate->setEnabled(!downloading);
    if (ui->lblAiTagTranslateStatus && !status.isEmpty()) ui->lblAiTagTranslateStatus->setText(AppText::display(status));
}

void SettingsPage::setBlurValue(int value)
{
    if (ui->lblBlurValue) ui->lblBlurValue->setText(QString::number(value) + AppText::tr("px"));
}

void SettingsPage::setFilterTagsText(const QString &text)
{
    if (!ui->editFilterTags) return;
    QSignalBlocker blocker(ui->editFilterTags);
    ui->editFilterTags->setText(text);
}

void SettingsPage::setGalleryNsfwRulesText(const QString &text)
{
    if (!ui->editGalleryNSFWRules) return;
    QSignalBlocker blocker(ui->editGalleryNSFWRules);
    ui->editGalleryNSFWRules->setText(text);
}

void SettingsPage::setUserAgentText(const QString &text)
{
    if (!ui->editUserAgent) return;
    QSignalBlocker blocker(ui->editUserAgent);
    ui->editUserAgent->setText(text);
}

void SettingsPage::setThemeStatus(const QString &text)
{
    if (ui->lblThemeStatus) ui->lblThemeStatus->setText(AppText::display(text));
}

void SettingsPage::applyTheme()
{
    if (!ui->tabSettings) return;
    QPalette tabPalette = ui->tabSettings->palette();
    tabPalette.setColor(QPalette::Window, AppStyle::color("sidebarBg"));
    ui->tabSettings->setPalette(tabPalette);
}

void SettingsPage::focusTranslationPath()
{
    if (ui->editTransPath) ui->editTransPath->setFocus();
}

void SettingsPage::emitStateChanged()
{
    if (m_updating) return;
    emit stateChanged(state());
}

void SettingsPage::updateDependentControls()
{
    const bool downscale = ui->chkDownscaleBlur && ui->chkDownscaleBlur->isChecked();
    if (ui->spinBlurWidth) ui->spinBlurWidth->setEnabled(downscale);

    const bool nsfwEnabled = ui->chkFilterNSFW && ui->chkFilterNSFW->isChecked();
    if (ui->radioNSFW_Hide) ui->radioNSFW_Hide->setEnabled(nsfwEnabled);
    if (ui->radioNSFW_Blur) ui->radioNSFW_Blur->setEnabled(nsfwEnabled);
    if (ui->spinNSFWLevel) ui->spinNSFWLevel->setEnabled(nsfwEnabled);

    const bool galleryNsfwEnabled = ui->chkFilterGalleryNSFW && ui->chkFilterGalleryNSFW->isChecked();
    if (ui->radioGalleryNSFW_Hide) ui->radioGalleryNSFW_Hide->setEnabled(galleryNsfwEnabled);
    if (ui->radioGalleryNSFW_Blur) ui->radioGalleryNSFW_Blur->setEnabled(galleryNsfwEnabled);
    if (ui->editGalleryNSFWRules) ui->editGalleryNSFWRules->setEnabled(galleryNsfwEnabled);
    ui->comboGalleryRuleMatch->setEnabled(galleryNsfwEnabled);
    if (ui->btnResetGalleryNSFWRules) ui->btnResetGalleryNSFWRules->setEnabled(galleryNsfwEnabled);

    const bool customUa = ui->chkUseCustomUserAgent && ui->chkUseCustomUserAgent->isChecked();
    if (ui->editUserAgent) ui->editUserAgent->setEnabled(customUa);

    const QString themeId = currentThemeId();
    const bool customTheme = themeId == "custom_qss";
    if (ui->editCustomThemePath) ui->editCustomThemePath->setEnabled(customTheme);
    if (ui->btnBrowseCustomTheme) ui->btnBrowseCustomTheme->setEnabled(customTheme);

    // 删除按钮仅对用户自定义主题可用（内置主题与 custom_qss 不可删）。
    bool deletable = false;
    if (!customTheme) {
        const QList<AppStyle::ThemeInfo> themes = AppStyle::availableThemes();
        for (const AppStyle::ThemeInfo &t : themes) {
            if (t.id == themeId) { deletable = !t.builtin; break; }
        }
    }
    if (ui->btnDeleteTheme) ui->btnDeleteTheme->setEnabled(deletable);
}

void SettingsPage::initThemeComboData()
{
    if (!ui->comboTheme) return;
    // 运行时按注册表（内置 + 用户主题）填充，末尾保留 Custom QSS（外部 .qss 覆盖）。
    const QSignalBlocker blocker(ui->comboTheme);
    ui->comboTheme->clear();
    const QList<AppStyle::ThemeInfo> themes = AppStyle::availableThemes();
    for (const AppStyle::ThemeInfo &t : themes) {
        const QString label = t.builtin ? AppText::display(t.displayName)
                                        : AppText::tr("%1（自定义）").arg(t.displayName);
        ui->comboTheme->addItem(label, t.id);
    }
    ui->comboTheme->addItem(AppText::tr("Custom QSS"), QStringLiteral("custom_qss"));
}

void SettingsPage::refreshThemeList(const QString &selectThemeId)
{
    if (!ui->comboTheme) return;
    m_updating = true;
    const auto guard = qScopeGuard([this]() {
        m_updating = false;
        updateDependentControls();
    });
    initThemeComboData();
    const int idx = themeIndexForId(selectThemeId);
    ui->comboTheme->setCurrentIndex(idx >= 0 ? idx : 0);
}

QString SettingsPage::currentThemeId() const
{
    if (!ui->comboTheme) return "steam_dark";
    const QString id = ui->comboTheme->currentData().toString();
    return id.isEmpty() ? QStringLiteral("steam_dark") : id;
}

int SettingsPage::themeIndexForId(const QString &themeId) const
{
    if (!ui->comboTheme) return -1;
    return ui->comboTheme->findData(themeId);
}
