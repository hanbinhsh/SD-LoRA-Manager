#include "utils/applanguage.h"
#include "aboutpage.h"
#include "ui_aboutpage.h"

#include <QDesktopServices>
#include <QPushButton>
#include <QUrl>

AboutPage::AboutPage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::AboutPage)
{
    ui->setupUi(this);
    // 强制让 QSS 的 background-color 生效（否则会显示 Dark 配色方案的默认窗口色 #1e1e1e）。
    setAttribute(Qt::WA_StyledBackground, true);
    connect(ui->btnCheckUpdate, &QPushButton::clicked, this, &AboutPage::checkUpdateRequested);
    connect(ui->btnReleaseNotes, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/hanbinhsh/SD-LoRA-Manager/releases")));
    });
}

AboutPage::~AboutPage()
{
    delete ui;
}

void AboutPage::setVersionText(const QString &version)
{
    ui->lblAboutVersion->setText(AppText::tr("Version ") + version);
}

void AboutPage::setCheckingForUpdates(bool checking)
{
    ui->btnCheckUpdate->setText(checking ? AppText::tr("⏳ Checking...") : AppText::tr("🚀 检查更新 / Check for Updates"));
    ui->btnCheckUpdate->setEnabled(!checking);
}
