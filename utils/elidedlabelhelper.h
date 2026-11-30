#ifndef ELIDEDLABELHELPER_H
#define ELIDEDLABELHELPER_H

#include <QEvent>
#include <QFontMetrics>
#include <QLabel>
#include <QObject>
#include <QSizePolicy>
#include <QString>
#include <QStringList>
#include <QVariant>

namespace ElidedLabelHelper {

namespace detail {

inline constexpr const char *kFullTextProp = "_elide_full_text";
inline constexpr const char *kModeProp = "_elide_mode";
inline constexpr const char *kCustomToolTipProp = "_elide_custom_tooltip";
inline constexpr const char *kInstalledProp = "_elide_filter_installed";

inline void applyElision(QLabel *label)
{
    if (!label) return;
    const QString fullText = label->property(kFullTextProp).toString();
    const auto mode = static_cast<Qt::TextElideMode>(
        label->property(kModeProp).toInt());
    const QString customToolTip = label->property(kCustomToolTipProp).toString();

    const int availWidth = label->contentsRect().width();
    if (!label->isVisible() || availWidth <= 4) {
        if (label->text() != fullText) {
            label->setText(fullText);
        }
        if (!customToolTip.isEmpty()) {
            label->setToolTip(customToolTip);
        }
        return;
    }

    const QFontMetrics fm = label->fontMetrics();
    const QStringList lines = fullText.split(QLatin1Char('\n'));
    QStringList elidedLines;
    elidedLines.reserve(lines.size());
    bool anyElided = false;
    for (const QString &line : lines) {
        const QString elided = fm.elidedText(line, mode, availWidth);
        if (elided != line) anyElided = true;
        elidedLines.append(elided);
    }
    const QString result = elidedLines.join(QLatin1Char('\n'));
    if (label->text() != result) {
        label->setText(result);
    }

    if (!customToolTip.isEmpty()) {
        label->setToolTip(customToolTip);
    } else {
        label->setToolTip(anyElided ? fullText : QString());
    }
}

class ElideEventFilter final : public QObject
{
public:
    explicit ElideEventFilter(QLabel *parent)
        : QObject(parent)
        , m_label(parent)
    {
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == m_label && event) {
            const QEvent::Type t = event->type();
            if (t == QEvent::Resize || t == QEvent::Show || t == QEvent::FontChange) {
                applyElision(m_label);
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QLabel *m_label = nullptr;
};

} // namespace detail

inline void configure(QLabel *label)
{
    if (!label) return;
    QSizePolicy sp = label->sizePolicy();
    if (sp.horizontalPolicy() != QSizePolicy::Ignored) {
        sp.setHorizontalPolicy(QSizePolicy::Ignored);
        label->setSizePolicy(sp);
    }
    if (label->minimumWidth() > 0) {
        label->setMinimumWidth(0);
    }
    if (!label->property(detail::kInstalledProp).toBool()) {
        label->setProperty(detail::kInstalledProp, true);
        label->installEventFilter(new detail::ElideEventFilter(label));
    }
}

inline void setElidedText(QLabel *label,
                          const QString &fullText,
                          Qt::TextElideMode mode = Qt::ElideMiddle,
                          const QString &customToolTip = QString())
{
    if (!label) return;
    configure(label);
    label->setProperty(detail::kFullTextProp, fullText);
    label->setProperty(detail::kModeProp, static_cast<int>(mode));
    label->setProperty(detail::kCustomToolTipProp, customToolTip);
    detail::applyElision(label);
}

} // namespace ElidedLabelHelper

#endif // ELIDEDLABELHELPER_H
