#pragma once

#include "core/metadatascantypes.h"
#include <QVector>
#include <functional>

namespace MetadataInspection {

using Progress = std::function<void(int, int)>;
QVector<MetadataScanItem> scan(QVector<MetadataScanItem> items, const Progress &progress = {});
QVector<MetadataHealthIssue> healthCheck(QVector<MetadataScanItem> items, const Progress &progress = {});

}
